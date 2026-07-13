#include "jsonpreprocessor.h"
#include <QFile>
#include <QJsonDocument>
#include <QJsonParseError>

JsonPreprocessor::JsonPreprocessor(QObject *parent)
    : QObject(parent)
{
}

QJsonObject JsonPreprocessor::loadFromFile(const QString &filePath, QString &errorMsg)
{
    QFile file(filePath);
    if (!file.exists()) {
        errorMsg = QStringLiteral("文件不存在: %1").arg(filePath);
        return {};
    }
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        errorMsg = QStringLiteral("无法打开文件: %1\n%2").arg(filePath, file.errorString());
        return {};
    }

    QByteArray data = file.readAll();
    file.close();

    if (data.startsWith("\xEF\xBB\xBF")) {
        data.remove(0, 3);
    }

    QJsonParseError parseError;
    QJsonDocument doc = QJsonDocument::fromJson(data, &parseError);

    if (parseError.error != QJsonParseError::NoError) {
        errorMsg = QStringLiteral("JSON解析错误 (位置 %1): %2")
                       .arg(parseError.offset)
                       .arg(parseError.errorString());
        return {};
    }
    if (!doc.isObject()) {
        errorMsg = QStringLiteral("JSON格式错误: 根元素必须是对象({})，而不是数组或其他类型");
        return {};
    }
    return doc.object();
}

// ============================================================================
// 日语字符检测
// ============================================================================

bool JsonPreprocessor::isKanaChar(QChar ch)
{
    ushort code = ch.unicode();
    // 平假名: U+3040 - U+309F
    if (code >= 0x3040 && code <= 0x309F) return true;
    // 片假名: U+30A0 - U+30FF
    if (code >= 0x30A0 && code <= 0x30FF) return true;
    // 片假名语音扩展: U+31F0 - U+31FF
    if (code >= 0x31F0 && code <= 0x31FF) return true;
    // 半角片假名: U+FF65 - U+FF9F
    if (code >= 0xFF65 && code <= 0xFF9F) return true;
    return false;
}

bool JsonPreprocessor::isJapaneseChar(QChar ch)
{
    ushort code = ch.unicode();
    // 假名
    if (isKanaChar(ch)) return true;
    // CJK统一汉字: U+4E00 - U+9FFF
    if (code >= 0x4E00 && code <= 0x9FFF) return true;
    // CJK扩展A: U+3400 - U+4DBF
    if (code >= 0x3400 && code <= 0x4DBF) return true;
    // 日文标点: U+3000 - U+303F（「」、。〒等）
    if (code >= 0x3000 && code <= 0x303F) return true;
    return false;
}

bool JsonPreprocessor::containsKana(const QString &text)
{
    for (const QChar &ch : text) {
        if (isKanaChar(ch)) return true;
    }
    return false;
}

bool JsonPreprocessor::containsJapanese(const QString &text)
{
    for (const QChar &ch : text) {
        if (isJapaneseChar(ch)) return true;
    }
    return false;
}

// ============================================================================
// 提取与拆分
// ============================================================================

QVector<TranslationItem> JsonPreprocessor::extractTranslatableItems(
    const QJsonObject &obj, JapaneseFilterMode mode)
{
    QVector<TranslationItem> items;

    for (auto it = obj.begin(); it != obj.end(); ++it) {
        const QString &key = it.key();
        const QJsonValue &val = it.value();

        if (!val.isString()) continue;

        const QString &value = val.toString();
        if (value.trimmed().isEmpty()) continue;

        bool needsTranslation = false;

        switch (mode) {
        case JapaneseFilterMode::Standard:
            // 宽泛模式：假名/汉字/日文标点都算日语
            // 用于全新翻译，可以捕获纯汉字日文词汇
            needsTranslation = containsJapanese(value);
            break;

        case JapaneseFilterMode::KanaOnly:
            // 严格模式：仅假名=日语
            // 已翻译的中文绝不包含假名，所以不会误判
            // 纯汉字日文（如"攻撃"）在这种模式下会被跳过，
            // 但实践中日文游戏文本几乎都有假名掺杂（语法需要）
            needsTranslation = containsKana(value);
            break;
        }

        if (needsTranslation) {
            items.append({key, value});
        }
    }

    return items;
}

JsonAnalysisResult JsonPreprocessor::analyzeFile(const QJsonObject &obj)
{
    JsonAnalysisResult result;
    result.totalPairs = obj.size();

    for (auto it = obj.begin(); it != obj.end(); ++it) {
        const QJsonValue &val = it.value();
        if (!val.isString()) continue;

        const QString &value = val.toString();
        if (value.trimmed().isEmpty()) continue;

        if (containsKana(value)) {
            // 包含假名 → 确定是未翻译的日文
            result.japaneseCount++;
        } else if (containsJapanese(value)) {
            // 无假名但有汉字 → 可能是已翻译的中文，也可能是纯汉字日文
            // 保守处理：算作"已是中文"
            result.alreadyChineseCount++;
        } else {
            // 无假名无汉字 → 纯英文/数字/符号
            result.nonLanguageCount++;
        }
    }

    // 如果同时存在假名文本和汉字文本，说明是部分翻译的文件
    result.isPartiallyTranslated =
        (result.japaneseCount > 0 && result.alreadyChineseCount > 0);

    return result;
}

QVector<TranslationBatch> JsonPreprocessor::splitIntoBatches(
    const QVector<TranslationItem> &items, int maxCharsPerBatch)
{
    QVector<TranslationBatch> batches;
    if (items.isEmpty()) return batches;

    for (const auto &item : items) {
        int itemChars = item.originalValue.length();

        if (itemChars >= maxCharsPerBatch) {
            TranslationBatch batch;
            batch.items.append(item);
            batch.totalChars = itemChars;
            batches.append(batch);
        } else if (!batches.isEmpty() &&
                   batches.last().totalChars + itemChars <= maxCharsPerBatch &&
                   batches.last().items.size() < 8) {  // 每批最多8条（更保守）
            batches.last().items.append(item);
            batches.last().totalChars += itemChars;
        } else {
            TranslationBatch batch;
            batch.items.append(item);
            batch.totalChars = itemChars;
            batches.append(batch);
        }
    }
    return batches;
}

bool JsonPreprocessor::validateJsonFormat(const QString &filePath, QString &errorMsg)
{
    QFile file(filePath);
    if (!file.exists()) {
        errorMsg = QStringLiteral("文件不存在");
        return false;
    }
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        errorMsg = QStringLiteral("无法打开文件: ") + file.errorString();
        return false;
    }

    QByteArray data = file.readAll();
    file.close();

    if (data.startsWith("\xEF\xBB\xBF")) {
        data.remove(0, 3);
    }

    QJsonParseError parseError;
    QJsonDocument doc = QJsonDocument::fromJson(data, &parseError);

    if (parseError.error != QJsonParseError::NoError) {
        errorMsg = QStringLiteral("JSON解析错误(位置%1): %2")
                       .arg(parseError.offset)
                       .arg(parseError.errorString());
        return false;
    }
    if (!doc.isObject()) {
        errorMsg = QStringLiteral("JSON根元素必须是对象({})格式");
        return false;
    }
    if (doc.object().isEmpty()) {
        errorMsg = QStringLiteral("JSON对象为空，没有可翻译的内容");
        return false;
    }
    return true;
}
