#include "Settings.h"

#include <QDir>
#include <QSettings>
#include <QStandardPaths>

QString Settings::dataDir()
{
    static QString dir;
    if (dir.isEmpty()) {
        dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        if (dir.isEmpty())
            dir = QDir::homePath() + QStringLiteral("/.furuireader");
        QDir().mkpath(dir);
    }
    return dir;
}

QString Settings::filePath(const QString &name)
{
    return dataDir() + QLatin1Char('/') + name;
}

QString Settings::cacheDir(const QString &key)
{
    const QString dir = dataDir() + QStringLiteral("/cache/") + key;
    QDir().mkpath(dir);
    return dir;
}

QSettings *Settings::store()
{
    static QSettings *s = nullptr;
    if (!s)
        s = new QSettings(filePath(QStringLiteral("settings.ini")), QSettings::IniFormat);
    return s;
}

QString Settings::string(const QString &key, const QString &fallback)
{
    return store()->value(key, fallback).toString();
}

bool Settings::boolean(const QString &key, bool fallback)
{
    return store()->value(key, fallback).toBool();
}

int Settings::integer(const QString &key, int fallback)
{
    const QVariant v = store()->value(key);
    if (!v.isValid())
        return fallback;
    // 旧备份/异常配置里可能保存成 @Variant 容器，toInt() 会静默变成 0
    //（例如 brightness=0 导致整页压暗），转换失败时回落到默认值。
    bool ok = false;
    const int value = v.toInt(&ok);
    return ok ? value : fallback;
}

void Settings::setValue(const QString &key, const QVariant &value)
{
    store()->setValue(key, value);
    store()->sync();
}

