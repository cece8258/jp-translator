#include "apikeymanager.h"
#include <QSettings>
#include <QCryptographicHash>
#include <QByteArray>

const QString ApiKeyManager::SETTINGS_KEY = "deepseek/api_key";

ApiKeyManager::ApiKeyManager(QObject *parent)
    : QObject(parent)
{
}

QString ApiKeyManager::apiKey() const
{
    QSettings settings;
    return settings.value(SETTINGS_KEY, QString()).toString();
}

bool ApiKeyManager::hasApiKey() const
{
    return !apiKey().isEmpty();
}

void ApiKeyManager::saveApiKey(const QString &key)
{
    QSettings settings;
    settings.setValue(SETTINGS_KEY, key.trimmed());
    settings.sync();
    emit apiKeyChanged(key.trimmed());
}

void ApiKeyManager::clearApiKey()
{
    QSettings settings;
    settings.remove(SETTINGS_KEY);
    settings.sync();
    emit apiKeyCleared();
}

bool ApiKeyManager::isValidFormat(const QString &key)
{
    // DeepSeek API key 通常以 "sk-" 开头
    QString trimmed = key.trimmed();
    return trimmed.length() >= 20 && trimmed.startsWith("sk-");
}
