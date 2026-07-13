#ifndef TRANSLATIONENGINE_H
#define TRANSLATIONENGINE_H

#include <QObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QJsonObject>
#include <QVector>
#include <QMap>
#include <QSet>
#include "jsonpreprocessor.h"

class TranslationMemory;
class ProperNounManager;

/**
 * @brief 单条翻译结果
 */
struct TranslationResult {
    QString key;
    QString originalValue;
    QString translatedValue;
    bool success = false;
    QString errorMessage;
};

/**
 * @brief DeepSeek API 翻译引擎
 *
 * 流水线: 记忆库查找 → 专有名词预处理 → 批次拆分 → API调用 → 存储记忆库
 */
class TranslationEngine : public QObject
{
    Q_OBJECT

public:
    explicit TranslationEngine(QObject *parent = nullptr);

    void setApiKey(const QString &apiKey);
    QString apiKey() const;

    /// 设置系统提示词（由 TranslationModeManager 提供）
    void setSystemPrompt(const QString &prompt);
    QString systemPrompt() const;

    /// 设置翻译记忆库（可选，由 MainWindow 注入）
    void setTranslationMemory(TranslationMemory *memory);

    /// 设置专有名词管理器（可选，由 MainWindow 注入）
    void setProperNounManager(ProperNounManager *manager);

    /// 获取模式标识（用于记忆库key前缀）
    void setModeId(const QString &modeId);
    QString modeId() const;

    /// 开始翻译所有批次
    void startTranslation(const QVector<TranslationBatch> &batches);

    void pauseTranslation();
    void resumeTranslation();
    void cancelTranslation();

    bool isRunning() const;
    bool isPaused() const;

    void setMaxConcurrency(int n);

    QSet<QString> completedKeys() const;
    QVector<TranslationResult> completedResults() const;

signals:
    void itemTranslated(const TranslationResult &result);
    void batchStarted(int batchIndex, int totalBatches);
    void allCompleted();
    void translationPaused();
    void translationCancelled();
    void errorOccurred(const QString &errorMessage);
    void progressUpdated(int completedItems, int totalItems);

private slots:
    void onReplyFinished(QNetworkReply *reply);

private:
    QJsonObject buildRequestBody(const TranslationBatch &batch) const;
    QJsonObject buildSingleRequestBody(const TranslationItem &item) const;
    void sendNextBatch();
    void sendRetryItem(const TranslationItem &item);
    QVector<TranslationResult> parseBatchResponse(const QByteArray &responseData,
                                                   const TranslationBatch &batch);
    TranslationResult parseSingleResponse(const QByteArray &responseData,
                                           const TranslationItem &item);
    void checkAllDone();

    /// 预处理文本：应用专有名词替换
    QString preprocessText(const QString &text) const;

    QNetworkAccessManager *m_networkManager;
    QString m_apiKey;
    QString m_systemPrompt;                          // 当前模式的系统提示词
    QString m_modeId;                                // 当前模式ID（用于记忆库key）
    TranslationMemory *m_memory = nullptr;
    ProperNounManager *m_properNounManager = nullptr;

    QVector<TranslationBatch> m_pendingBatches;
    QMap<QNetworkReply*, int> m_replyToBatchIndex;
    QMap<QNetworkReply*, TranslationItem> m_replyToRetryItem;
    QSet<QNetworkReply*> m_retryReplies;
    int m_nextBatchToSend = 0;
    int m_activeRequests = 0;
    int m_maxConcurrency = 2;

    int m_completedItems = 0;
    int m_totalItems = 0;
    QVector<TranslationResult> m_allResults;
    QSet<QString> m_completedKeys;

    bool m_running = false;
    bool m_paused = false;
    bool m_cancelled = false;

    static const QString API_ENDPOINT;
    static const QString API_MODEL;
};

#endif // TRANSLATIONENGINE_H
