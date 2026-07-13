#ifndef TRANSLATIONMEMORY_H
#define TRANSLATIONMEMORY_H

#include <QObject>
#include <QHash>
#include <QString>
#include <QVector>
#include "translationengine.h"  // for TranslationResult

/**
 * @brief 翻译记忆库
 *
 * - QHash 内存索引实现 O(1) 查找
 * - JSON 文件持久化（QSaveFile 原子写入）
 * - Key 格式: "modeId::sourceText" 支持不同模式独立记忆
 * - 统计命中次数和总条目数
 *
 * 存储位置: QStandardPaths::AppLocalDataLocation/translation_memory.json
 */
class TranslationMemory : public QObject
{
    Q_OBJECT

public:
    explicit TranslationMemory(QObject *parent = nullptr);

    /// 查找缓存的翻译，未找到返回空字符串
    QString lookup(const QString &modeId, const QString &sourceText) const;

    /// 存储单条翻译
    bool store(const QString &modeId, const QString &sourceText, const QString &translatedText);

    /// 批量存储翻译结果
    void storeBatch(const QString &modeId, const QVector<TranslationResult> &results);

    /// 持久化到磁盘
    bool save();

    /// 从磁盘加载
    bool load();

    /// 统计
    int totalEntries() const;
    int sessionHits() const;
    void resetSessionHits();

    /// 路径
    static QString filePath();
    static QString dataDir();

    /// 构建记忆库key
    static QString makeKey(const QString &modeId, const QString &sourceText);

signals:
    void loaded(int entryCount);
    void saved(bool success);
    void statsChanged(int totalEntries, int sessionHits);

private:
    QHash<QString, QString> m_cache;
    mutable int m_sessionHits = 0;
    bool m_dirty = false;
};

#endif // TRANSLATIONMEMORY_H
