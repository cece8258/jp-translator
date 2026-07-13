#ifndef JSONPREPROCESSOR_H
#define JSONPREPROCESSOR_H

#include <QObject>
#include <QString>
#include <QJsonObject>
#include <QVector>
#include <QPair>

/**
 * @brief 翻译条目
 */
struct TranslationItem {
    QString key;
    QString originalValue;
};

/**
 * @brief 翻译批次
 */
struct TranslationBatch {
    QVector<TranslationItem> items;
    int totalChars = 0;
};

/**
 * @brief 日语检测过滤模式
 */
enum class JapaneseFilterMode {
    Standard,   // 假名+汉字+标点：用于全新翻译（包含纯汉字日文）
    KanaOnly    // 仅假名：用于补翻译已部分翻译的文件（已译中文必无假名）
};

/**
 * @brief JSON文件分析结果
 */
struct JsonAnalysisResult {
    int totalPairs = 0;           // 总键值对数
    int japaneseCount = 0;        // 需翻译的日语条数
    int alreadyChineseCount = 0;  // 已是中文（已翻译）的条数
    int nonLanguageCount = 0;     // 纯英文/数字/符号条数
    bool isPartiallyTranslated = false; // 是否为部分翻译文件
};

/**
 * @brief JSON预处理和日语检测
 *
 * 功能：
 * - 从文件加载JSON并校验格式
 * - 检测文本是否包含日语字符（平假名/片假名/汉字）
 * - 区分「未翻译的日文」和「已翻译的中文」（通过假名检测）
 * - 智能拆分为适合API调用的批次
 * - 分析文件翻译状态
 */
class JsonPreprocessor : public QObject
{
    Q_OBJECT

public:
    explicit JsonPreprocessor(QObject *parent = nullptr);

    /// 从文件加载JSON
    QJsonObject loadFromFile(const QString &filePath, QString &errorMsg);

    /// 判断文本是否包含日语假名（平假名/片假名）—— 100%可靠，中文不会误判
    static bool containsKana(const QString &text);

    /// 判断文本是否包含日语字符（假名+汉字+标点）—— 宽泛检测
    static bool containsJapanese(const QString &text);

    /// 从JSON对象中提取需要翻译的条目
    /// @param obj JSON对象
    /// @param mode 过滤模式：Standard(新翻译) / KanaOnly(补翻译失败条目)
    QVector<TranslationItem> extractTranslatableItems(
        const QJsonObject &obj,
        JapaneseFilterMode mode = JapaneseFilterMode::Standard);

    /// 分析JSON文件的翻译状态
    /// @return 分析结果（总数/日语数/已中文数/是否部分翻译）
    JsonAnalysisResult analyzeFile(const QJsonObject &obj);

    /// 将翻译条目智能拆分为批次
    QVector<TranslationBatch> splitIntoBatches(
        const QVector<TranslationItem> &items,
        int maxCharsPerBatch = 1500);

    /// 验证JSON文件格式
    static bool validateJsonFormat(const QString &filePath, QString &errorMsg);

private:
    static bool isKanaChar(QChar ch);
    static bool isJapaneseChar(QChar ch);
};

#endif // JSONPREPROCESSOR_H
