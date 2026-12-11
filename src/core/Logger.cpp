#include "Logger.h"

#include "Settings.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMutex>
#include <QMutexLocker>
#include <QTextStream>

#include <cstdio>

namespace {
QMutex g_mutex;
Logger *g_instance = nullptr;
}

Logger::Logger(QObject *parent) : QObject(parent)
{
    m_fileEnabled = Settings::boolean(QStringLiteral("logToFile"), true);
}

Logger *Logger::instance()
{
    QMutexLocker lock(&g_mutex);
    if (!g_instance)
        g_instance = new Logger();
    return g_instance;
}

void Logger::install()
{
    qInstallMessageHandler(&Logger::messageHandler);
    // 安装时就应用一次落盘开关，保证启动早期日志也能保留
    instance()->setFileEnabled(instance()->m_fileEnabled);
}

QString Logger::logFilePath() const
{
    return Settings::dataDir() + QStringLiteral("/logs/furui.log");
}

void Logger::setFileEnabled(bool enabled)
{
    if (m_fileEnabled == enabled && QFile::exists(logFilePath()))
        return;
    m_fileEnabled = enabled;
    Settings::setValue(QStringLiteral("logToFile"), enabled);
    if (enabled) {
        QDir().mkpath(Settings::dataDir() + QStringLiteral("/logs"));
        // 写一行启动标记，便于确认落盘生效
        QFile f(logFilePath());
        if (f.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
            QTextStream out(&f);
            out << QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd hh:mm:ss"))
                << QStringLiteral(" [I] 日志写入已开启\n");
        }
    }
    emit fileEnabledChanged();
}

QString Logger::fileText() const
{
    QFile f(logFilePath());
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
        return recentText(2000);
    return QString::fromUtf8(f.readAll());
}

QString Logger::recentText(int lines, const QString &filter) const
{
    QVector<QString> copy;
    {
        QMutexLocker lock(&g_mutex);
        copy = m_lines;
    }
    QStringList out;
    for (const QString &line : copy) {
        if (!filter.isEmpty() && !line.contains(filter, Qt::CaseInsensitive))
            continue;
        out.append(line);
    }
    const int from = qMax(0, out.size() - qBound(1, lines, 2000));
    return out.mid(from).join(QLatin1Char('\n'));
}

void Logger::clear()
{
    QMutexLocker lock(&g_mutex);
    m_lines.clear();
}

void Logger::append(const QString &line)
{
    {
        QMutexLocker lock(&g_mutex);
        m_lines.append(line);
        if (m_lines.size() > kMaxLines)
            m_lines.remove(0, m_lines.size() - kMaxLines);
        if (!m_fileEnabled)
            return;
    }
    const QString path = logFilePath();
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text))
        return;
    f.write(line.toUtf8());
    f.write("\n");
    f.close();
    if (QFileInfo(path).size() > kMaxFileBytes) {
        const QString old = path + QStringLiteral(".1");
        QFile::remove(old);
        QFile::rename(path, old);
    }
}

void Logger::messageHandler(QtMsgType type, const QMessageLogContext &, const QString &msg)
{
    const char *level = "D";
    switch (type) {
    case QtDebugMsg: level = "D"; break;
    case QtInfoMsg: level = "I"; break;
    case QtWarningMsg: level = "W"; break;
    case QtCriticalMsg: level = "C"; break;
    case QtFatalMsg: level = "F"; break;
    }
    const QString line = QStringLiteral("%1 [%2] %3")
        .arg(QDateTime::currentDateTime().toString(QStringLiteral("MM-dd hh:mm:ss")),
             QLatin1String(level), msg);
    fprintf(stderr, "%s\n", line.toUtf8().constData());
    fflush(stderr);
    instance()->append(line);
}
