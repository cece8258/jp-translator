#ifndef TRANSLATIONMODEMANAGER_H
#define TRANSLATIONMODEMANAGER_H

#include <QObject>
#include <QString>
#include <QVector>

/**
 * @brief 翻译模式定义
 */
struct TranslationMode {
    QString id;           // 唯一标识: "game", "general", "literary", "custom_0"...
    QString name;         // 显示名称: "游戏文本", "通用文本", "文学/剧本"
    QString systemPrompt; // 系统提示词
    bool isBuiltIn = false;
};

/**
 * @brief 翻译模式管理器
 *
 * - 管理内置和自定义翻译模式
 * - JSON文件持久化到 AppLocalDataLocation
 * - 首次运行自动创建默认模式文件
 * - 后续运行更新内置模式提示词（保留自定义模式）
 */
class TranslationModeManager : public QObject
{
    Q_OBJECT

public:
    explicit TranslationModeManager(QObject *parent = nullptr);

    /// 获取所有模式列表
    QVector<TranslationMode> modes() const;

    /// 获取当前选中的模式
    TranslationMode currentMode() const;

    /// 获取模式数量
    int modeCount() const;

    /// 切换当前模式（按ID）
    bool setCurrentMode(const QString &id);

    /// 切换当前模式（按索引）
    bool setCurrentModeByIndex(int index);

    /// 获取当前模式索引
    int currentIndex() const;

    // 自定义模式管理
    QString addCustomMode(const QString &name, const QString &prompt);
    bool updateCustomMode(const QString &id, const QString &name, const QString &prompt);
    bool removeCustomMode(const QString &id);
    bool isCustomMode(const QString &id) const;

    // 持久化
    bool load();           // 文件不存在时从内置默认创建
    bool save() const;
    static QString filePath();
    static QString dataDir();

    /// 内置默认模式定义
    static QVector<TranslationMode> builtInModes();

signals:
    void modeChanged(const TranslationMode &mode);
    void modesListChanged();

private:
    void ensureBuiltInsExist();
    QVector<TranslationMode> m_modes;
    int m_currentIndex = 0;
};

#endif // TRANSLATIONMODEMANAGER_H
