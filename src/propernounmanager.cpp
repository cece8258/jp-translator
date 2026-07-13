#include "propernounmanager.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QFile>
#include <QSaveFile>
#include <QDir>
#include <QStandardPaths>
#include <algorithm>

ProperNounManager::ProperNounManager(QObject *parent)
    : QObject(parent)
{
}

QString ProperNounManager::dataDir()
{
    QString path = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    QDir dir(path);
    if (!dir.exists()) {
        dir.mkpath(".");
    }
    return path;
}

QString ProperNounManager::filePath()
{
    return dataDir() + "/proper_nouns.json";
}

// ============================================================================
// CRUD
// ============================================================================

QVector<ProperNounEntry> ProperNounManager::entries() const
{
    return m_entries;
}

void ProperNounManager::setEntries(const QVector<ProperNounEntry> &entries)
{
    m_entries = entries;
    sortForReplacement();
    save();
    emit entriesChanged();
}

void ProperNounManager::addEntry(const ProperNounEntry &entry)
{
    m_entries.append(entry);
    sortForReplacement();
    save();
    emit entriesChanged();
}

void ProperNounManager::updateEntry(int index, const ProperNounEntry &entry)
{
    if (index >= 0 && index < m_entries.size()) {
        m_entries[index] = entry;
        sortForReplacement();
        save();
        emit entriesChanged();
    }
}

void ProperNounManager::removeEntry(int index)
{
    if (index >= 0 && index < m_entries.size()) {
        m_entries.removeAt(index);
        sortForReplacement();
        save();
        emit entriesChanged();
    }
}

int ProperNounManager::entryCount() const
{
    return m_entries.size();
}

// ============================================================================
// 核心功能
// ============================================================================

void ProperNounManager::sortForReplacement()
{
    // 按日文长度降序排列：长词优先替换，避免 "東京都" 被 "東京" 先替换残留 "都"
    std::sort(m_entries.begin(), m_entries.end(),
              [](const ProperNounEntry &a, const ProperNounEntry &b) {
                  // 首先按日文长度降序
                  int lenA = a.japanese.length();
                  int lenB = b.japanese.length();
                  if (lenA != lenB) return lenA > lenB;
                  // 长度相同按字母序
                  return a.japanese < b.japanese;
              });
}

QString ProperNounManager::preprocessText(const QString &text) const
{
    if (m_entries.isEmpty()) return text;

    QString result = text;
    for (const auto &entry : m_entries) {
        // 仅当原文中包含该条目时才替换（避免不必要的字符串操作）
        if (result.contains(entry.japanese)) {
            result.replace(entry.japanese, entry.chinese, Qt::CaseSensitive);
        }
    }
    return result;
}

QString ProperNounManager::buildPromptReminder() const
{
    if (m_entries.isEmpty()) return {};

    QStringList lines;
    lines.append(QStringLiteral("已知专有名词对照表（请严格使用以下译名）："));

    // 按分类分组
    QStringList cats = categories();
    for (const QString &cat : cats) {
        QStringList catLines;
        for (const auto &entry : m_entries) {
            if (entry.category == cat) {
                catLines.append(QStringLiteral("  %1 → %2").arg(entry.japanese, entry.chinese));
            }
        }
        if (!catLines.isEmpty()) {
            lines.append(QStringLiteral("【%1】").arg(cat));
            lines.append(catLines);
        }
    }

    return lines.join('\n');
}

QStringList ProperNounManager::categories() const
{
    QStringList cats;
    for (const auto &entry : m_entries) {
        if (!cats.contains(entry.category)) {
            cats.append(entry.category);
        }
    }
    cats.sort();
    return cats;
}

// ============================================================================
// 持久化
// ============================================================================

bool ProperNounManager::load()
{
    QFile file(filePath());
    if (!file.exists()) {
        m_entries.clear();
        emit loaded(0);
        return false;
    }

    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        emit loaded(0);
        return false;
    }

    QJsonParseError err;
    QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &err);
    file.close();

    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        m_entries.clear();
        emit loaded(0);
        return false;
    }

    QJsonObject root = doc.object();
    QJsonArray entriesArr = root["entries"].toArray();

    m_entries.clear();
    m_entries.reserve(entriesArr.size());

    for (const QJsonValue &val : entriesArr) {
        QJsonObject obj = val.toObject();
        ProperNounEntry entry;
        entry.japanese = obj["japanese"].toString();
        entry.chinese = obj["chinese"].toString();
        entry.category = obj["category"].toString();
        if (!entry.japanese.isEmpty() && !entry.chinese.isEmpty()) {
            m_entries.append(entry);
        }
    }

    sortForReplacement();
    emit loaded(m_entries.size());
    return true;
}

bool ProperNounManager::save() const
{
    QDir().mkpath(dataDir());

    QJsonArray entriesArr;
    for (const auto &entry : m_entries) {
        QJsonObject obj;
        obj["japanese"] = entry.japanese;
        obj["chinese"] = entry.chinese;
        obj["category"] = entry.category;
        entriesArr.append(obj);
    }

    QJsonObject root;
    root["version"] = 1;
    root["entries"] = entriesArr;

    QSaveFile file(filePath());
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) return false;

    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    return file.commit();
}
