#include "translationengine.h"
#include "translationmemory.h"
#include "propernounmanager.h"
#include <QJsonDocument>
#include <QJsonArray>
#include <QNetworkRequest>
#include <QUrl>
#include <QRegularExpression>
#include <algorithm>

const QString TranslationEngine::API_ENDPOINT =
    QStringLiteral("https://api.deepseek.com/v1/chat/completions");
const QString TranslationEngine::API_MODEL =
    QStringLiteral("deepseek-chat");

TranslationEngine::TranslationEngine(QObject *parent)
    : QObject(parent)
    , m_networkManager(new QNetworkAccessManager(this))
    , m_systemPrompt(QString())  // 由 MainWindow 在初始化时设置
{
    connect(m_networkManager, &QNetworkAccessManager::finished,
            this, &TranslationEngine::onReplyFinished);
}

void TranslationEngine::setApiKey(const QString &apiKey) { m_apiKey = apiKey; }
QString TranslationEngine::apiKey() const { return m_apiKey; }

void TranslationEngine::setSystemPrompt(const QString &prompt) { m_systemPrompt = prompt; }
QString TranslationEngine::systemPrompt() const { return m_systemPrompt; }

void TranslationEngine::setTranslationMemory(TranslationMemory *memory) { m_memory = memory; }
void TranslationEngine::setProperNounManager(ProperNounManager *manager) { m_properNounManager = manager; }
void TranslationEngine::setModeId(const QString &modeId) { m_modeId = modeId; }
QString TranslationEngine::modeId() const { return m_modeId; }

QString TranslationEngine::preprocessText(const QString &text) const
{
    if (m_properNounManager) {
        return m_properNounManager->preprocessText(text);
    }
    return text;
}

// ============================================================================
// 公开接口
// ============================================================================

void TranslationEngine::startTranslation(const QVector<TranslationBatch> &batches)
{
    if (m_running && !m_paused) {
        emit errorOccurred(QStringLiteral("翻译已在进行中"));
        return;
    }
    if (m_apiKey.isEmpty()) {
        emit errorOccurred(QStringLiteral("请先设置DeepSeek API密钥"));
        return;
    }

    // --- 翻译记忆库查找：过滤出命中的条目，直接返回 ---
    QVector<TranslationBatch> filteredBatches;
    int memoryHits = 0;

    for (const auto &batch : batches) {
        TranslationBatch filteredBatch;
        for (const auto &item : batch.items) {
            if (m_memory) {
                QString cached = m_memory->lookup(m_modeId, item.originalValue);
                if (!cached.isEmpty()) {
                    // 记忆库命中，直接返回结果
                    TranslationResult r;
                    r.key = item.key;
                    r.originalValue = item.originalValue;
                    r.translatedValue = cached;
                    r.success = true;
                    r.errorMessage = QStringLiteral("[记忆库命中]");
                    m_allResults.append(r);
                    m_completedKeys.insert(item.key);
                    memoryHits++;
                    emit itemTranslated(r);
                    continue;
                }
            }
            // 未命中：加入过滤后的批次
            filteredBatch.items.append(item);
            filteredBatch.totalChars += item.originalValue.length();
        }
        if (!filteredBatch.items.isEmpty()) {
            filteredBatches.append(filteredBatch);
        }
    }

    if (filteredBatches.isEmpty()) {
        // 全部命中记忆库
        m_totalItems = memoryHits;
        m_completedItems = memoryHits;
        emit progressUpdated(memoryHits, memoryHits);
        m_running = false;
        emit allCompleted();
        return;
    }

    // 设置状态
    m_pendingBatches = filteredBatches;
    m_nextBatchToSend = 0;
    m_activeRequests = 0;
    m_running = true;
    m_paused = false;
    m_cancelled = false;
    m_replyToBatchIndex.clear();
    m_retryReplies.clear();
    m_replyToRetryItem.clear();

    // 总条目数 = 需要API翻译的 + 记忆库命中的
    m_totalItems = 0;
    for (const auto &b : m_pendingBatches) m_totalItems += b.items.size();
    m_totalItems += memoryHits;
    m_completedItems = memoryHits;

    if (memoryHits > 0) {
        emit progressUpdated(m_completedItems, m_totalItems);
    }

    // 发送初始批次
    for (int i = 0; i < m_maxConcurrency && m_nextBatchToSend < m_pendingBatches.size(); ++i) {
        sendNextBatch();
    }
}

void TranslationEngine::pauseTranslation()
{
    if (!m_running || m_paused) return;
    m_paused = true;
    if (m_activeRequests == 0) {
        emit translationPaused();
    }
}

void TranslationEngine::resumeTranslation()
{
    if (!m_paused) return;
    m_paused = false;
    for (int i = 0; i < m_maxConcurrency && m_nextBatchToSend < m_pendingBatches.size(); ++i) {
        sendNextBatch();
    }
    if (m_nextBatchToSend >= m_pendingBatches.size() && m_activeRequests == 0) {
        m_running = false;
        emit allCompleted();
    }
}

void TranslationEngine::cancelTranslation()
{
    if (!m_running) return;
    m_cancelled = true;
    m_paused = false;
    for (auto it = m_replyToBatchIndex.begin(); it != m_replyToBatchIndex.end(); ++it) {
        if (it.key()->isRunning()) it.key()->abort();
    }
    for (auto *reply : m_retryReplies) {
        if (reply->isRunning()) reply->abort();
    }
    m_running = false;
    m_activeRequests = 0;
    m_replyToBatchIndex.clear();
    m_retryReplies.clear();
    m_replyToRetryItem.clear();
    emit translationCancelled();
}

bool TranslationEngine::isRunning() const { return m_running; }
bool TranslationEngine::isPaused() const { return m_paused; }
void TranslationEngine::setMaxConcurrency(int n) { m_maxConcurrency = qBound(1, n, 5); }

QSet<QString> TranslationEngine::completedKeys() const { return m_completedKeys; }
QVector<TranslationResult> TranslationEngine::completedResults() const { return m_allResults; }

// ============================================================================
// 请求构建
// ============================================================================

QJsonObject TranslationEngine::buildRequestBody(const TranslationBatch &batch) const
{
    QString userContent;

    if (batch.items.size() == 1) {
        // 单条目：预处理专有名词后发送
        QString processedText = preprocessText(batch.items[0].originalValue);
        userContent = QStringLiteral(
            "请将以下日语文本翻译为简体中文，只返回翻译结果，不要任何解释：\n\n%1")
            .arg(processedText);
    } else {
        // 多条目：使用 <<<N>>> 分隔符格式
        QStringList itemList;
        for (int i = 0; i < batch.items.size(); ++i) {
            QString processedText = preprocessText(batch.items[i].originalValue);
            itemList.append(QStringLiteral("<<<%1>>>\n%2").arg(i + 1).arg(processedText));
        }
        userContent = QStringLiteral(
            "请将以下每条日语文本翻译为简体中文。\n"
            "输出格式要求极其严格，必须遵守：\n"
            "  - 每条翻译以 <<<N>>> 开头（N为编号，与输入完全一致）\n"
            "  - 紧接着输出该条的译文\n"
            "  - 不要添加任何解释、说明或额外文字\n"
            "  - 不要使用markdown代码块\n\n"
            "%1\n\n"
            "请严格按照上述格式输出翻译（保持 <<<N>>> 编号对应）：")
            .arg(itemList.join(QStringLiteral("\n\n")));
    }

    // 构建系统提示词：当前模式提示词 + 专有名词提醒
    QString fullSystemPrompt = m_systemPrompt;
    if (m_properNounManager) {
        QString reminder = m_properNounManager->buildPromptReminder();
        if (!reminder.isEmpty()) {
            fullSystemPrompt += QStringLiteral("\n\n") + reminder;
        }
    }

    QJsonObject requestBody;
    requestBody["model"] = API_MODEL;
    requestBody["temperature"] = 0.3;
    requestBody["max_tokens"] = 4096;
    requestBody["top_p"] = 0.95;

    QJsonArray messages;
    QJsonObject sysMsg;
    sysMsg["role"] = QStringLiteral("system");
    sysMsg["content"] = fullSystemPrompt;
    messages.append(sysMsg);

    QJsonObject userMsg;
    userMsg["role"] = QStringLiteral("user");
    userMsg["content"] = userContent;
    messages.append(userMsg);

    requestBody["messages"] = messages;
    return requestBody;
}

QJsonObject TranslationEngine::buildSingleRequestBody(const TranslationItem &item) const
{
    QString processedText = preprocessText(item.originalValue);
    QString userContent = QStringLiteral(
        "请将以下日语文本翻译为简体中文，只返回翻译结果，不要任何解释：\n\n%1")
        .arg(processedText);

    QString fullSystemPrompt = m_systemPrompt;
    if (m_properNounManager) {
        QString reminder = m_properNounManager->buildPromptReminder();
        if (!reminder.isEmpty()) {
            fullSystemPrompt += QStringLiteral("\n\n") + reminder;
        }
    }

    QJsonObject requestBody;
    requestBody["model"] = API_MODEL;
    requestBody["temperature"] = 0.3;
    requestBody["max_tokens"] = 2048;
    requestBody["top_p"] = 0.95;

    QJsonArray messages;
    QJsonObject sysMsg;
    sysMsg["role"] = QStringLiteral("system");
    sysMsg["content"] = fullSystemPrompt;
    messages.append(sysMsg);

    QJsonObject userMsg;
    userMsg["role"] = QStringLiteral("user");
    userMsg["content"] = userContent;
    messages.append(userMsg);

    requestBody["messages"] = messages;
    return requestBody;
}

// ============================================================================
// 网络请求发送
// ============================================================================

void TranslationEngine::sendNextBatch()
{
    if (m_cancelled || m_paused) return;
    if (m_nextBatchToSend >= m_pendingBatches.size()) return;

    int batchIdx = m_nextBatchToSend;
    m_nextBatchToSend++;
    m_activeRequests++;

    const TranslationBatch &batch = m_pendingBatches[batchIdx];
    emit batchStarted(batchIdx + 1, m_pendingBatches.size());

    QNetworkRequest request{QUrl(API_ENDPOINT)};
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    request.setRawHeader("Authorization",
                         QString("Bearer %1").arg(m_apiKey).toUtf8());
    request.setTransferTimeout(180000);

    QJsonObject body = buildRequestBody(batch);
    QByteArray postData = QJsonDocument(body).toJson(QJsonDocument::Compact);

    QNetworkReply *reply = m_networkManager->post(request, postData);
    m_replyToBatchIndex.insert(reply, batchIdx);
}

void TranslationEngine::sendRetryItem(const TranslationItem &item)
{
    if (m_cancelled) return;
    m_activeRequests++;

    QNetworkRequest request{QUrl(API_ENDPOINT)};
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    request.setRawHeader("Authorization",
                         QString("Bearer %1").arg(m_apiKey).toUtf8());
    request.setTransferTimeout(120000);

    QJsonObject body = buildSingleRequestBody(item);
    QByteArray postData = QJsonDocument(body).toJson(QJsonDocument::Compact);

    QNetworkReply *reply = m_networkManager->post(request, postData);
    m_retryReplies.insert(reply);
    m_replyToRetryItem.insert(reply, item);
}

// ============================================================================
// 响应解析
// ============================================================================

QVector<TranslationResult> TranslationEngine::parseBatchResponse(
    const QByteArray &responseData, const TranslationBatch &batch)
{
    QVector<TranslationResult> results;

    QJsonParseError parseErr;
    QJsonDocument responseDoc = QJsonDocument::fromJson(responseData, &parseErr);
    if (parseErr.error != QJsonParseError::NoError) {
        for (const auto &item : batch.items) {
            results.append({item.key, item.originalValue, item.originalValue,
                            false, QStringLiteral("API响应JSON解析失败")});
        }
        return results;
    }

    QJsonObject responseObj = responseDoc.object();
    QJsonArray choices = responseObj["choices"].toArray();
    if (choices.isEmpty()) {
        for (const auto &item : batch.items) {
            results.append({item.key, item.originalValue, item.originalValue,
                            false, QStringLiteral("API返回空choices")});
        }
        return results;
    }

    QString content = choices[0].toObject()["message"].toObject()["content"].toString();
    if (content.isEmpty()) {
        for (const auto &item : batch.items) {
            results.append({item.key, item.originalValue, item.originalValue,
                            false, QStringLiteral("API返回空内容")});
        }
        return results;
    }

    // 单条目：整个响应即为译文
    if (batch.items.size() == 1) {
        results.append({batch.items[0].key, batch.items[0].originalValue,
                        content.trimmed(), true, QString()});
        return results;
    }

    // 多条目：<<<N>>> 分隔符解析
    struct ParsedItem { int index; QString text; };
    QVector<ParsedItem> parsed;

    static QRegularExpression delimiter(R"(<<<(\d+)>>>)");
    QRegularExpressionMatchIterator it = delimiter.globalMatch(content);
    int lastEnd = -1, lastIdx = -1;

    while (it.hasNext()) {
        QRegularExpressionMatch match = it.next();
        int idx = match.captured(1).toInt();
        int matchStart = match.capturedStart();
        int matchEnd = match.capturedEnd();
        if (lastIdx >= 0) {
            parsed.append({lastIdx, content.mid(lastEnd, matchStart - lastEnd).trimmed()});
        }
        lastIdx = idx;
        lastEnd = matchEnd;
    }
    if (lastIdx >= 0) {
        parsed.append({lastIdx, content.mid(lastEnd).trimmed()});
    }

    // 策略A: 分隔符解析成功且数量匹配
    if (parsed.size() == batch.items.size()) {
        std::sort(parsed.begin(), parsed.end(),
                  [](const ParsedItem &a, const ParsedItem &b) { return a.index < b.index; });
        for (int i = 0; i < batch.items.size(); ++i) {
            results.append({batch.items[i].key, batch.items[i].originalValue,
                            parsed[i].text, parsed[i].index == i + 1, QString()});
        }
        return results;
    }

    // 策略B: 数量不匹配，但至少解析出一些
    if (!parsed.isEmpty()) {
        QMap<int, QString> parsedMap;
        for (const auto &p : parsed) parsedMap.insert(p.index, p.text);
        for (int i = 0; i < batch.items.size(); ++i) {
            int num = i + 1;
            if (parsedMap.contains(num)) {
                results.append({batch.items[i].key, batch.items[i].originalValue,
                                parsedMap[num], true, QString()});
            } else {
                results.append({batch.items[i].key, batch.items[i].originalValue,
                                batch.items[i].originalValue, false,
                                QStringLiteral("AI未返回此条目（分隔符缺失第%1条）").arg(num)});
            }
        }
        return results;
    }

    // 策略C: JSON格式回退
    QJsonParseError jsonErr;
    QJsonDocument translatedDoc = QJsonDocument::fromJson(content.toUtf8(), &jsonErr);
    if (jsonErr.error == QJsonParseError::NoError && translatedDoc.isObject()) {
        QJsonObject translatedObj = translatedDoc.object();
        for (const auto &item : batch.items) {
            if (translatedObj.contains(item.key)) {
                results.append({item.key, item.originalValue,
                                translatedObj[item.key].toString(), true, QString()});
            } else {
                results.append({item.key, item.originalValue, item.originalValue,
                                false, QStringLiteral("JSON键名不匹配：%1").arg(item.key)});
            }
        }
        return results;
    }

    // 策略D: [N] 旧格式回退
    static QRegularExpression bracketNum(R"(\[(\d+)\]\s*)");
    QRegularExpressionMatchIterator bit = bracketNum.globalMatch(content);
    parsed.clear(); lastEnd = -1; lastIdx = -1;
    while (bit.hasNext()) {
        QRegularExpressionMatch match = bit.next();
        int idx = match.captured(1).toInt();
        if (lastIdx >= 0)
            parsed.append({lastIdx, content.mid(lastEnd, match.capturedStart() - lastEnd).trimmed()});
        lastIdx = idx;
        lastEnd = match.capturedEnd();
    }
    if (lastIdx >= 0)
        parsed.append({lastIdx, content.mid(lastEnd).trimmed()});

    if (!parsed.isEmpty()) {
        QMap<int, QString> parsedMap;
        for (const auto &p : parsed) parsedMap.insert(p.index, p.text);
        for (int i = 0; i < batch.items.size(); ++i) {
            int num = i + 1;
            if (parsedMap.contains(num)) {
                results.append({batch.items[i].key, batch.items[i].originalValue,
                                parsedMap[num], true, QString()});
            } else {
                results.append({batch.items[i].key, batch.items[i].originalValue,
                                batch.items[i].originalValue, false,
                                QStringLiteral("响应行数不足（期望%1条，实际%2条）")
                                    .arg(batch.items.size()).arg(parsed.size())});
            }
        }
        return results;
    }

    // 策略E: 全部失败
    for (const auto &item : batch.items) {
        results.append({item.key, item.originalValue, item.originalValue,
                        false, QStringLiteral("无法解析AI响应格式")});
    }
    return results;
}

TranslationResult TranslationEngine::parseSingleResponse(
    const QByteArray &responseData, const TranslationItem &item)
{
    TranslationResult r;
    r.key = item.key;
    r.originalValue = item.originalValue;

    QJsonParseError parseErr;
    QJsonDocument responseDoc = QJsonDocument::fromJson(responseData, &parseErr);
    if (parseErr.error != QJsonParseError::NoError) {
        r.translatedValue = item.originalValue;
        r.success = false;
        r.errorMessage = QStringLiteral("重试响应解析失败");
        return r;
    }

    QJsonObject responseObj = responseDoc.object();
    QJsonArray choices = responseObj["choices"].toArray();
    if (choices.isEmpty()) {
        r.translatedValue = item.originalValue;
        r.success = false;
        r.errorMessage = QStringLiteral("重试返回空结果");
        return r;
    }

    QString content = choices[0].toObject()["message"].toObject()["content"].toString().trimmed();
    if (content.isEmpty()) {
        r.translatedValue = item.originalValue;
        r.success = false;
        r.errorMessage = QStringLiteral("重试返回空内容");
        return r;
    }

    r.translatedValue = content;
    r.success = true;
    return r;
}

// ============================================================================
// 响应处理
// ============================================================================

void TranslationEngine::onReplyFinished(QNetworkReply *reply)
{
    reply->deleteLater();

    // 重试请求处理
    bool isRetry = m_retryReplies.contains(reply);
    m_retryReplies.remove(reply);

    if (isRetry) {
        m_activeRequests--;
        auto retryIt = m_replyToRetryItem.find(reply);
        TranslationItem retryItem = (retryIt != m_replyToRetryItem.end()) ? retryIt.value() : TranslationItem{};
        m_replyToRetryItem.remove(reply);

        if (m_cancelled) { checkAllDone(); return; }

        TranslationResult r;
        if (reply->error() != QNetworkReply::NoError) {
            r.key = retryItem.key;
            r.originalValue = retryItem.originalValue;
            r.translatedValue = retryItem.originalValue;
            r.success = false;
            r.errorMessage = QStringLiteral("重试失败: %1").arg(reply->errorString());
        } else {
            r = parseSingleResponse(reply->readAll(), retryItem);
        }

        if (!m_completedKeys.contains(r.key)) {
            m_allResults.append(r);
            m_completedKeys.insert(r.key);
            m_completedItems++;
            emit itemTranslated(r);
            emit progressUpdated(m_completedItems, m_totalItems);

            // 存入翻译记忆库
            if (r.success && m_memory) {
                m_memory->store(m_modeId, r.originalValue, r.translatedValue);
                m_memory->save();
            }
        }
        checkAllDone();
        return;
    }

    // 正常批次请求
    auto it = m_replyToBatchIndex.find(reply);
    if (it == m_replyToBatchIndex.end()) {
        m_activeRequests--;
        checkAllDone();
        return;
    }

    int batchIdx = it.value();
    m_replyToBatchIndex.erase(it);
    m_activeRequests--;

    if (reply->error() != QNetworkReply::NoError) {
        QString errorStr = reply->errorString();
        QByteArray responseBody = reply->readAll();
        QJsonParseError parseErr;
        QJsonDocument errDoc = QJsonDocument::fromJson(responseBody, &parseErr);
        if (parseErr.error == QJsonParseError::NoError && errDoc.isObject()) {
            QJsonObject errObj = errDoc.object();
            if (errObj.contains("error")) {
                errorStr = errObj["error"].toObject()["message"].toString(errorStr);
            }
        }
        emit errorOccurred(QStringLiteral("批次%1请求失败: %2 → 将逐条重试").arg(batchIdx + 1).arg(errorStr));

        // 批次网络错误：不直接标记失败，而是将每个条目单独重试
        // （超时/网络波动时，逐条重试比整批重试成功率更高）
        const TranslationBatch &batch = m_pendingBatches[batchIdx];
        for (const auto &item : batch.items) {
            if (m_completedKeys.contains(item.key)) continue;
            if (!m_cancelled && !m_paused) {
                sendRetryItem(item);
            } else {
                // 已暂停/取消：标记为失败，下次可恢复重试
                TranslationResult r{item.key, item.originalValue, item.originalValue,
                                    false, errorStr};
                m_allResults.append(r);
                m_completedKeys.insert(item.key);
                m_completedItems++;
                emit itemTranslated(r);
            }
        }
        emit progressUpdated(m_completedItems, m_totalItems);

        // 继续发送后续批次（不会因一个批次超时就停掉整个翻译）
        if (!m_cancelled && !m_paused) {
            if (m_nextBatchToSend < m_pendingBatches.size()) sendNextBatch();
            checkAllDone();
        } else if (m_paused && m_activeRequests == 0) {
            emit translationPaused();
        }
        return;
    }

    // 成功响应
    QByteArray responseData = reply->readAll();
    const TranslationBatch &batch = m_pendingBatches[batchIdx];
    QVector<TranslationResult> results = parseBatchResponse(responseData, batch);

    QVector<TranslationItem> failedItems;
    QVector<TranslationResult> successResults; // 用于记忆库存储

    for (const auto &result : results) {
        if (m_completedKeys.contains(result.key)) continue;
        m_allResults.append(result);
        m_completedKeys.insert(result.key);
        m_completedItems++;

        if (!result.success) {
            failedItems.append({result.key, result.originalValue});
        } else {
            successResults.append(result);
        }

        emit itemTranslated(result);
    }
    emit progressUpdated(m_completedItems, m_totalItems);

    // 存储成功的翻译到记忆库
    if (m_memory && !successResults.isEmpty()) {
        m_memory->storeBatch(m_modeId, successResults);
        m_memory->save();
    }

    // 重试失败条目
    for (const auto &item : failedItems) {
        if (!m_cancelled && !m_paused) sendRetryItem(item);
    }

    if (!m_cancelled && !m_paused) {
        if (m_nextBatchToSend < m_pendingBatches.size()) sendNextBatch();
        checkAllDone();
    } else if (m_paused && m_activeRequests == 0) {
        emit translationPaused();
    } else if (m_cancelled) {
        checkAllDone();
    }
}

void TranslationEngine::checkAllDone()
{
    if (m_activeRequests > 0) return;
    if (m_nextBatchToSend < m_pendingBatches.size()) return;
    m_running = false;
    if (m_cancelled) emit translationCancelled();
    else emit allCompleted();
}
