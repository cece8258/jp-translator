#include "translationmemory.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QFile>
#include <QSaveFile>
#include <QDir>
#include <QStandardPaths>
#include <QDateTime>

TranslationMemory::TranslationMemory(QObject *parent)
    : QObject(parent)
{
}

QString TranslationMemory::dataDir()
{
    QString path = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    QDir dir(path);
    if (!dir.exists()) {
        dir.mkpath(".");
    }
    return path;
}

QString TranslationMemory::filePath()
{
    return dataDir() + "/translation_memory.json";
}

QString TranslationMemory::makeKey(const QString &modeId, const QString &sourceText)
{
    return modeId + "::" + sourceText;
}

QString TranslationMemory::lookup(const QString &modeId, const QString &sourceText) const
{
    QString key = makeKey(modeId, sourceText);
    auto it = m_cache.find(key);
    if (it != m_cache.end()) {
        m_sessionHits++;
        return it.value();
    }
    return {};
}

bool TranslationMemory::store(const QString &modeId, const QString &sourceText,
                               const QString &translatedText)
{
    QString key = makeKey(modeId, sourceText);
    if (m_cache.contains(key) && m_cache[key] == translatedText) {
        return false; // 已存在相同的翻译
    }
    m_cache.insert(key, translatedText);
    m_dirty = true;
    return true;
}

void TranslationMemory::storeBatch(const QString &modeId,
                                    const QVector<TranslationResult> &results)
{
    int added = 0;
    for (const auto &r : results) {
        if (r.success && store(modeId, r.originalValue, r.translatedValue)) {
            added++;
        }
    }
    if (added > 0) {
        m_dirty = true;
    }
}

bool TranslationMemory::save()
{
    if (!m_dirty) return true;

    QDir().mkpath(dataDir());

    QJsonObject entriesObj;
    for (auto it = m_cache.begin(); it != m_cache.end(); ++it) {
        entriesObj.insert(it.key(), it.value());
    }

    QJsonObject root;
    root["version"] = 1;
    root["updated"] = QDateTime::currentDateTime().toString(Qt::ISODate);
    root["total_entries"] = static_cast<int>(m_cache.size());
    root["entries"] = entriesObj;

    QSaveFile file(filePath());
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        emit saved(false);
        return false;
    }

    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    bool ok = file.commit();
    if (ok) {
        m_dirty = false;
    }
    emit saved(ok);
    return ok;
}

bool TranslationMemory::load()
{
    QFile file(filePath());
    if (!file.exists()) {
        m_cache.clear();
        m_sessionHits = 0;
        emit loaded(0);
        return false; // 文件不存在是正常情况（首次运行）
    }

    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        emit loaded(0);
        return false;
    }

    QJsonParseError err;
    QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &err);
    file.close();

    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        m_cache.clear();
        emit loaded(0);
        return false;
    }

    QJsonObject root = doc.object();
    QJsonObject entriesObj = root["entries"].toObject();

    m_cache.clear();
    m_cache.reserve(entriesObj.size());

    for (auto it = entriesObj.begin(); it != entriesObj.end(); ++it) {
        m_cache.insert(it.key(), it.value().toString());
    }

    m_sessionHits = 0;
    m_dirty = false;
    emit loaded(m_cache.size());
    emit statsChanged(m_cache.size(), 0);
    return true;
}

int TranslationMemory::totalEntries() const
{
    return m_cache.size();
}

int TranslationMemory::sessionHits() const
{
    return m_sessionHits;
}

void TranslationMemory::resetSessionHits()
{
    m_sessionHits = 0;
    emit statsChanged(m_cache.size(), 0);
}
