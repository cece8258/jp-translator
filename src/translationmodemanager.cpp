#include "translationmodemanager.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QFile>
#include <QSaveFile>
#include <QDir>
#include <QStandardPaths>

TranslationModeManager::TranslationModeManager(QObject *parent)
    : QObject(parent)
{
}

QString TranslationModeManager::dataDir()
{
    QString path = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    QDir dir(path);
    if (!dir.exists()) {
        dir.mkpath(".");
    }
    return path;
}

QString TranslationModeManager::filePath()
{
    return dataDir() + "/translation_modes.json";
}

QVector<TranslationMode> TranslationModeManager::builtInModes()
{
    return {
        {
            "game",
            QStringLiteral("游戏文本"),
            QStringLiteral(
                "你是一名专业的日语到简体中文翻译专家，专门翻译日式游戏（特别是RPG、动作游戏）相关的文本内容。\n\n"
                "翻译规则：\n"
                "1. 将日语文本翻译为自然流畅的简体中文，符合中国大陆游戏玩家习惯用语。\n"
                "2. 严格保留所有特殊标记符号，包括但不限于：【】、《》、\\n、/、[]、()、％、※、★等。\n"
                "3. 游戏技能名称使用简洁有力的中文译名，体现技能特点。\n"
                "4. 游戏术语使用国内玩家通用的中文说法（如：ダメージ→伤害、バフ→增益、デバフ→减益、"
                "スタン→眩晕、クリティカル→暴击、HP→HP/生命值）。\n"
                "5. 数字、百分比、数值范围等保持不变，如\"0.4\"、\"8％\"、\"1.5\"。\n"
                "6. 属性标记如【物理】、【魔法】等保留中文括号格式。\n"
                "7. 对于拟声词和特效词（如\"プレイフルラッシュ\"），翻译为有游戏感的中文表达。\n"
                "8. 只输出翻译结果，不要添加任何解释、注释或前缀后缀。\n"
                "9. 如果输入使用了特殊分隔符格式，你必须严格保持分隔符和编号不变，只替换原文为译文。\n"
                "10. 保持原文的语气和风格，不添加不存在的修饰。"
            ),
            true
        },
        {
            "general",
            QStringLiteral("通用文本"),
            QStringLiteral(
                "你是一名专业的日语到简体中文翻译专家。\n\n"
                "翻译规则：\n"
                "1. 将日语文本翻译为自然流畅的简体中文。\n"
                "2. 保留原文的格式、换行和标点风格。\n"
                "3. 对于专有名词（人名、地名、品牌名），音译或使用通用译名。\n"
                "4. 数字、日期、单位等保持不变。\n"
                "5. 只输出翻译结果，不要添加任何解释或注释。\n"
                "6. 保持原文的语气和正式程度。"
            ),
            true
        },
        {
            "literary",
            QStringLiteral("文学/剧本"),
            QStringLiteral(
                "你是一名专业的日本文学翻译专家，擅长翻译小说、剧本、诗歌等文学作品。\n\n"
                "翻译规则：\n"
                "1. 将日语文本翻译为优美的简体中文，保留文学性和艺术感。\n"
                "2. 注重原文的语气、情感色彩和修辞手法，力求传达原文的文学效果。\n"
                "3. 对话翻译要自然口语化，符合角色性格和说话风格。\n"
                "4. 比喻、象征等修辞手法要恰当转化为中文表达习惯。\n"
                "5. 保留原文的段落结构和换行。\n"
                "6. 对于文化特定的表达，考虑使用中文读者能理解的等价表达或加简注。\n"
                "7. 诗词和韵文尽量保持韵律感。\n"
                "8. 只输出翻译结果，不要添加任何解释。"
            ),
            true
        }
    };
}

bool TranslationModeManager::load()
{
    QFile file(filePath());
    if (!file.exists()) {
        // 首次运行：从内置默认创建
        m_modes = builtInModes();
        m_currentIndex = 0;
        return save();
    }

    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        m_modes = builtInModes();
        m_currentIndex = 0;
        return false;
    }

    QJsonParseError err;
    QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &err);
    file.close();

    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        m_modes = builtInModes();
        m_currentIndex = 0;
        return false;
    }

    QJsonObject root = doc.object();
    QJsonArray modesArr = root["modes"].toArray();

    m_modes.clear();
    for (const QJsonValue &val : modesArr) {
        QJsonObject obj = val.toObject();
        TranslationMode mode;
        mode.id = obj["id"].toString();
        mode.name = obj["name"].toString();
        mode.systemPrompt = obj["systemPrompt"].toString();
        mode.isBuiltIn = obj["isBuiltIn"].toBool(false);
        m_modes.append(mode);
    }

    // 确保内置模式存在且内容最新
    ensureBuiltInsExist();

    if (m_modes.isEmpty()) {
        m_modes = builtInModes();
    }
    if (m_currentIndex >= m_modes.size()) {
        m_currentIndex = 0;
    }

    return true;
}

void TranslationModeManager::ensureBuiltInsExist()
{
    QVector<TranslationMode> builtins = builtInModes();

    for (const auto &builtin : builtins) {
        bool found = false;
        for (auto &existing : m_modes) {
            if (existing.id == builtin.id && existing.isBuiltIn) {
                // 更新内置模式的提示词（应用升级后可能改进的提示词）
                existing.systemPrompt = builtin.systemPrompt;
                existing.name = builtin.name;
                found = true;
                break;
            }
        }
        if (!found) {
            // 新增的内置模式
            m_modes.append(builtin);
        }
    }
}

bool TranslationModeManager::save() const
{
    QDir().mkpath(dataDir());

    QJsonArray modesArr;
    for (const auto &mode : m_modes) {
        QJsonObject obj;
        obj["id"] = mode.id;
        obj["name"] = mode.name;
        obj["systemPrompt"] = mode.systemPrompt;
        obj["isBuiltIn"] = mode.isBuiltIn;
        modesArr.append(obj);
    }

    QJsonObject root;
    root["version"] = 1;
    root["modes"] = modesArr;

    QSaveFile file(filePath());
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) return false;

    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    return file.commit();
}

QVector<TranslationMode> TranslationModeManager::modes() const
{
    return m_modes;
}

TranslationMode TranslationModeManager::currentMode() const
{
    if (m_currentIndex >= 0 && m_currentIndex < m_modes.size()) {
        return m_modes[m_currentIndex];
    }
    return {};
}

int TranslationModeManager::modeCount() const
{
    return m_modes.size();
}

bool TranslationModeManager::setCurrentMode(const QString &id)
{
    for (int i = 0; i < m_modes.size(); ++i) {
        if (m_modes[i].id == id) {
            if (m_currentIndex != i) {
                m_currentIndex = i;
                emit modeChanged(m_modes[i]);
            }
            return true;
        }
    }
    return false;
}

bool TranslationModeManager::setCurrentModeByIndex(int index)
{
    if (index >= 0 && index < m_modes.size()) {
        if (m_currentIndex != index) {
            m_currentIndex = index;
            emit modeChanged(m_modes[index]);
        }
        return true;
    }
    return false;
}

int TranslationModeManager::currentIndex() const
{
    return m_currentIndex;
}

QString TranslationModeManager::addCustomMode(const QString &name, const QString &prompt)
{
    // 生成唯一ID
    int maxIdx = 0;
    for (const auto &mode : m_modes) {
        if (mode.id.startsWith("custom_")) {
            bool ok;
            int idx = mode.id.mid(7).toInt(&ok);
            if (ok && idx >= maxIdx) maxIdx = idx + 1;
        }
    }

    TranslationMode mode;
    mode.id = QString("custom_%1").arg(maxIdx);
    mode.name = name;
    mode.systemPrompt = prompt;
    mode.isBuiltIn = false;

    m_modes.append(mode);
    save();
    emit modesListChanged();
    return mode.id;
}

bool TranslationModeManager::updateCustomMode(const QString &id,
                                               const QString &name,
                                               const QString &prompt)
{
    for (auto &mode : m_modes) {
        if (mode.id == id && !mode.isBuiltIn) {
            mode.name = name;
            mode.systemPrompt = prompt;
            save();

            // 如果更新的是当前模式，通知变更
            if (m_currentIndex < m_modes.size() && m_modes[m_currentIndex].id == id) {
                emit modeChanged(mode);
            }
            emit modesListChanged();
            return true;
        }
    }
    return false;
}

bool TranslationModeManager::removeCustomMode(const QString &id)
{
    for (int i = 0; i < m_modes.size(); ++i) {
        if (m_modes[i].id == id && !m_modes[i].isBuiltIn) {
            m_modes.removeAt(i);
            if (m_currentIndex >= m_modes.size()) {
                m_currentIndex = qMax(0, m_modes.size() - 1);
            }
            save();
            emit modesListChanged();
            if (m_currentIndex < m_modes.size()) {
                emit modeChanged(m_modes[m_currentIndex]);
            }
            return true;
        }
    }
    return false;
}

bool TranslationModeManager::isCustomMode(const QString &id) const
{
    for (const auto &mode : m_modes) {
        if (mode.id == id) return !mode.isBuiltIn;
    }
    return false;
}
