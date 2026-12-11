// FuruiReader - 统一 QML 入口（桌面 / Android 共用）
#include "PlatformAdapter.h"
#include "../core/AppController.h"
#include "../core/Logger.h"
#include "../core/OpenApiServer.h"
#include "../core/Settings.h"
#include "../core/UpdateChecker.h"
#include "../core/Version.h"

#include <QGuiApplication>
#include <QDir>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>

int main(int argc, char *argv[])
{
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
    // 接管 qDebug/qInfo/qWarning：内存环形缓冲 + 可选落盘，供设置页与 /logs 接口查看
    Logger::install();

    AppController controller;
    PlatformAdapter platform;
    OpenApiServer openApi(&controller);
    UpdateChecker updates;

    // legado 使用 Material Design；显式指定样式，否则 Qt 6 在 Windows 上会选
    // 不支持 contentItem/background 自定义的原生样式。
    QQuickStyle::setStyle(QStringLiteral("Material"));

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("app"), &controller);
    engine.rootContext()->setContextProperty(QStringLiteral("platform"), &platform);
    engine.rootContext()->setContextProperty(QStringLiteral("openApi"), &openApi);
    engine.rootContext()->setContextProperty(QStringLiteral("updates"), &updates);
    engine.rootContext()->setContextProperty(QStringLiteral("logger"), Logger::instance());
    engine.load(QUrl(QStringLiteral("qrc:/qml/Main.qml")));
    if (engine.rootObjects().isEmpty()) {
        qWarning("[FuruiReader] QML 加载失败");
        return -1;
    }
    return app.exec();
}
