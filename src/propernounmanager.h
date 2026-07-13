#ifndef PROPERNOUNMANAGER_H
#define PROPERNOUNMANAGER_H

#include <QObject>
#include <QString>
#include <QVector>
#include <QStringList>

/**
 * @brief 专有名词条目
 */
struct ProperNounEntry {
    QString japanese;   // 日文原文
    QString chinese;    // 中文翻译
    QString category;   // 分类（人名、地名、组织名等）
};

/**
 * @brief 专有名词管理器
 *
 * - CRUD 管理专有名词对照表
 * - 核心功能：preprocessText() 在发送API前替换所有已知专有名词
 * - 按日文长度降序替换，防止 "東京都" 被 "東京" 先替换残留 "都"
 * - buildPromptReminder() 生成提示词提醒文本
 * - JSON文件持久化到 AppLocalDataLocation
 */
class ProperNounManager : public QObject
{
    Q_OBJECT

public:
    explicit ProperNounManager(QObject *parent = nullptr);

    // CRUD
    QVector<ProperNounEntry> entries() const;
    void setEntries(const QVector<ProperNounEntry> &entries);
    void addEntry(const ProperNounEntry &entry);
    void updateEntry(int index, const ProperNounEntry &entry);
    void removeEntry(int index);

    /// 核心：替换文本中所有已知专有名词（长度降序）
    QString preprocessText(const QString &text) const;

    /// 构建提示词提醒（追加到系统提示词末尾）
    QString buildPromptReminder() const;

    // 分类
    QStringList categories() const;

    // 持久化
    bool load();
    bool save() const;
    static QString filePath();
    static QString dataDir();

    int entryCount() const;

signals:
    void entriesChanged();
    void loaded(int entryCount);

private:
    /// 按日文长度降序排列（在每次修改后调用）
    void sortForReplacement();

    QVector<ProperNounEntry> m_entries;
};

#endif // PROPERNOUNMANAGER_H
