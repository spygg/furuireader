#include "PlatformAdapter.h"
#include "../core/Settings.h"

#include <QColor>
#include <QDesktopServices>
#include <QUrl>

#ifdef Q_OS_ANDROID
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
#include <QJniObject>
#include <QtCore/qcoreapplication_platform.h>
#else
#include <QAndroidJniObject>
#include <QtAndroid>
#endif
#endif

// 电量查询：桌面 Windows 用 GetSystemPowerStatus；其他平台返回 -1（页脚隐藏）。
#if defined(Q_OS_WIN)
#include <Windows.h>
#endif

// Qt 5.15 起 QWindow 才有 startSystemMove/startSystemResize/windowStates，老版本回退。
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
static inline Qt::WindowStates readerWindowStates(const QQuickWindow *w)
{ return w->windowStates(); }
static inline bool readerStartSystemMove(QQuickWindow *w) { return w->startSystemMove(); }
static inline bool readerStartSystemResize(QQuickWindow *w, Qt::Edges e)
{ return w->startSystemResize(e); }
#else
static inline Qt::WindowStates readerWindowStates(const QQuickWindow *w)
{ return Qt::WindowStates(w->windowState()); }
static inline bool readerStartSystemMove(QQuickWindow *) { return false; }
static inline bool readerStartSystemResize(QQuickWindow *, Qt::Edges) { return false; }
#endif

PlatformAdapter::PlatformAdapter(QObject *parent) : QObject(parent) {}

bool PlatformAdapter::isMobile() const
{
#if defined(Q_OS_ANDROID) || defined(Q_OS_IOS)
    return true;
#else
    return false;
#endif
}

QString PlatformAdapter::platformName() const
{
#if defined(Q_OS_WIN)
    return QStringLiteral("windows");
#elif defined(Q_OS_ANDROID)
    return QStringLiteral("android");
#elif defined(Q_OS_MACOS) || defined(Q_OS_IOS)
    return QStringLiteral("apple");
#else
    return QStringLiteral("linux");
#endif
}

QString PlatformAdapter::dataDir() const
{
    return Settings::dataDir();
}

QString PlatformAdapter::toFileUrl(const QString &path) const
{
    return QUrl::fromLocalFile(path).toString();
}

QString PlatformAdapter::localPath(const QString &url) const
{
    const QUrl u(url);
    return u.isLocalFile() ? u.toLocalFile() : url;
}

void PlatformAdapter::openExternal(const QString &url) const
{
    QDesktopServices::openUrl(QUrl(url));
}

QString PlatformAdapter::titleBarStyle() const
{
#if defined(Q_OS_MACOS) || defined(Q_OS_MAC)
    return QStringLiteral("mac");
#else
    return QStringLiteral("win");
#endif
}

bool PlatformAdapter::startSystemMove(QQuickWindow *window)
{
    if (!window || isMobile())
        return false;
    return readerStartSystemMove(window);
}

bool PlatformAdapter::startSystemResize(QQuickWindow *window, int edges)
{
    if (!window || isMobile() || edges == 0)
        return false;
    return readerStartSystemResize(window, Qt::Edges(edges));
}

bool PlatformAdapter::isMaximized(QQuickWindow *window) const
{
    if (!window)
        return false;
    const Qt::WindowStates s = readerWindowStates(window);
    return s.testFlag(Qt::WindowMaximized) || s.testFlag(Qt::WindowFullScreen);
}

void PlatformAdapter::toggleMaximize(QQuickWindow *window)
{
    if (!window || isMobile())
        return;
    if (isMaximized(window))
        window->showNormal();
    else
        window->showMaximized();
}

void PlatformAdapter::minimizeWindow(QQuickWindow *window)
{
    if (!window || isMobile())
        return;
    window->showMinimized();
}

void PlatformAdapter::closeWindow(QQuickWindow *window)
{
    if (window)
        window->close();
}

void PlatformAdapter::setImmersive(bool on)
{
#ifdef Q_OS_ANDROID
    // 参考 furuimusic：Android 窗口本身已铺满屏幕，全面屏阅读 = 保留状态栏、
    // 隐藏底部导航栏。具体逻辑放在 FuruiActivity（API 30+ WindowInsetsController，
    // 低版本 setSystemUiVisibility），这里只负责跨线程调用。
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    QNativeInterface::QAndroidApplication::runOnAndroidMainThread([on] {
        QJniObject::callStaticMethod<void>(
            "cn/furui/reader/FuruiActivity", "setImmersiveMode", "(Z)V",
            jboolean(on));
    });
#else
    QtAndroid::runOnAndroidThread([on] {
        QAndroidJniObject::callStaticMethod<void>(
            "cn/furui/reader/FuruiActivity", "setImmersiveMode", "(Z)V",
            jboolean(on));
    });
#endif
#else
    Q_UNUSED(on)   // 桌面全面屏由 QML 的 Window.FullScreen 控制
#endif
}

void PlatformAdapter::setStatusBarColor(const QString &color)
{
#ifdef Q_OS_ANDROID
    QColor c(color);
    if (!c.isValid())
        c = QColor(QStringLiteral("#FAFAFA"));
    const jint argb = jint(c.rgba());
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    QNativeInterface::QAndroidApplication::runOnAndroidMainThread([argb] {
        QJniObject::callStaticMethod<void>(
            "cn/furui/reader/FuruiActivity", "setReadingStatusBar", "(I)V",
            argb);
    });
#else
    QtAndroid::runOnAndroidThread([argb] {
        QAndroidJniObject::callStaticMethod<void>(
            "cn/furui/reader/FuruiActivity", "setReadingStatusBar", "(I)V",
            argb);
    });
#endif
#else
    Q_UNUSED(color)
#endif
}

int PlatformAdapter::batteryLevel() const
{
#if defined(Q_OS_WIN)
    SYSTEM_POWER_STATUS sp;
    if (GetSystemPowerStatus(&sp) && sp.BatteryLifePercent <= 100 && sp.BatteryFlag != 128)
        return sp.BatteryLifePercent;
    return -1;
#elif defined(Q_OS_ANDROID)
    // Android 电量需 JNI 读取；页脚暂不显示
    return -1;
#else
    return -1;
#endif
}
