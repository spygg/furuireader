#pragma once
#include <QString>
#include <QVariant>

class QSettings;

// 数据目录与设置：与 furuimusic 一样统一走 QStandardPaths，
// 不写 exe 目录，便于 Windows / Linux / Android 共用同一份代码。
class Settings {
public:
    static QString dataDir();
    static QString cacheDir(const QString &key);
    static QString filePath(const QString &name);
    static QSettings *store();

    static QString string(const QString &key, const QString &fallback = QString());
    static bool boolean(const QString &key, bool fallback = false);
    static int integer(const QString &key, int fallback = 0);
    static void setValue(const QString &key, const QVariant &value);
};
