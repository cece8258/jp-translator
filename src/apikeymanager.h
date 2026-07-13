#ifndef APIKEYMANAGER_H
#define APIKEYMANAGER_H

#include <QObject>
#include <QString>

/**
 * @brief 管理DeepSeek API密钥的存储和读取
 *
 * 使用QSettings进行持久化存储，支持：
 * - 密钥的保存/加载/清除
 * - 密钥变更通知
 * - 密钥有效性基本校验
 */
class ApiKeyManager : public QObject
{
    Q_OBJECT

public:
    explicit ApiKeyManager(QObject *parent = nullptr);

    /// 获取已保存的API密钥，若无则返回空字符串
    QString apiKey() const;

    /// 检查是否有已保存的密钥
    bool hasApiKey() const;

    /// 保存API密钥到本地配置
    void saveApiKey(const QString &key);

    /// 清除已保存的API密钥
    void clearApiKey();

    /// 基本校验密钥格式（DeepSeek key 以 sk- 开头）
    static bool isValidFormat(const QString &key);

signals:
    /// API密钥已变更
    void apiKeyChanged(const QString &key);

    /// API密钥已清除
    void apiKeyCleared();

private:
    static const QString SETTINGS_KEY;
};

#endif // APIKEYMANAGER_H
