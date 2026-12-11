// FuruiReader - 统一 QML 入口（桌面 / Android 共用）
#include "PlatformAdapter.h"
#include "../core/AppController.h"
#include "../core/Settings.h"
#include "../core/Version.h"

#include <QGuiApplication>
#include <QFile>
#include <QIcon>
#include <QMutex>
#include <QMutexLocker>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QDir>
#include <QQuickStyle>
#include <QTextStream>

namespace {
QMutex logMutex;
QFile *logFile = nullptr;

void fileMessageHandler(QtMsgType, const QMessageLogContext &, const QString &message)
{
    if (!logFile)
        return;
    QMutexLocker locker(&logMutex);
    QTextStream out(logFile);
    out << message << "\n";
    out.flush();
}
} // namespace

int main(int argc, char *argv[])
{
    // GUI 子系统在 Windows 上会吞掉 stderr；排查 QML 加载失败时置 FURUI_LOG_FILE 落盘。
    const QByteArray logPath = qgetenv("FURUI_LOG_FILE");
    if (!logPath.isEmpty()) {
        logFile = new QFile(QString::fromLocal8Bit(logPath.constData()));
        if (logFile->open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text))
            qInstallMessageHandler(fileMessageHandler);
    }

#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    QGuiApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QGuiApplication::setHighDpiScaleFactorRoundingPolicy(
        Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);
#endif
    QGuiApplication app(argc, argv);
    QGuiApplication::setApplicationName(QStringLiteral(FURUI_READER_NAME));
    QGuiApplication::setOrganizationName(QStringLiteral("Furui"));
    QGuiApplication::setApplicationVersion(QStringLiteral(FURUI_READER_VERSION));
    QGuiApplication::setWindowIcon(QIcon(QStringLiteral(":/icons/app.png")));

    // 数据目录在引擎创建前初始化好，QML 第一次读 app.dataDir 就有值
    QDir().mkpath(Settings::dataDir());

    AppController controller;
    PlatformAdapter platform;

    // legado 使用 Material Design；显式指定样式，否则 Qt 6 在 Windows 上会选
    // 不支持 contentItem/background 自定义的原生样式。
    QQuickStyle::setStyle(QStringLiteral("Material"));

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("app"), &controller);
    engine.rootContext()->setContextProperty(QStringLiteral("platform"), &platform);
    engine.load(QUrl(QStringLiteral("qrc:/qml/Main.qml")));
    if (engine.rootObjects().isEmpty()) {
        qWarning("[FuruiReader] QML 加载失败");
        return -1;
    }
    return app.exec();
}
