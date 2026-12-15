#include "PlatformAdapter.h"
#include "../core/Logger.h"
#include "../core/Settings.h"
#include "../core/Version.h"

#include <QClipboard>
#include <QColor>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QScreen>
#include <QTimer>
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

QString PlatformAdapter::clipboardText() const
{
    QClipboard *clip = QGuiApplication::clipboard();
    return clip ? clip->text() : QString();
}

bool PlatformAdapter::shareText(const QString &text, const QString &title) const
{
    if (text.trimmed().isEmpty())
        return false;
#ifdef Q_OS_ANDROID
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    return QJniObject::callStaticMethod<jboolean>(
               "cn/furui/reader/FuruiActivity", "shareText",
               "(Ljava/lang/String;Ljava/lang/String;)Z",
               QJniObject::fromString(text).object<jstring>(),
               QJniObject::fromString(title).object<jstring>())
        == JNI_TRUE;
#else
    return QAndroidJniObject::callStaticMethod<jboolean>(
               "cn/furui/reader/FuruiActivity", "shareText",
               "(Ljava/lang/String;Ljava/lang/String;)Z",
               QAndroidJniObject::fromString(text).object<jstring>(),
               QAndroidJniObject::fromString(title).object<jstring>())
        == JNI_TRUE;
#endif
#else
    Q_UNUSED(title)
    QGuiApplication::clipboard()->setText(text);
    return true;
#endif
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
    // 系统栏显隐是异步的，稍后重算一次底部 inset，否则退出阅读后底部留白不恢复。
    if (m_insetWindow)
        QTimer::singleShot(320, this, [this] { refreshInsets(m_insetWindow.data()); });
#else
    Q_UNUSED(on)   // 桌面全面屏由 QML 的 Window.FullScreen 控制
#endif
}

void PlatformAdapter::setStatusBarHidden(bool hidden)
{
#ifdef Q_OS_ANDROID
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    QNativeInterface::QAndroidApplication::runOnAndroidMainThread([hidden] {
        QJniObject::callStaticMethod<void>(
            "cn/furui/reader/FuruiActivity", "setStatusBarHidden", "(Z)V",
            jboolean(hidden));
    });
#else
    QtAndroid::runOnAndroidThread([hidden] {
        QAndroidJniObject::callStaticMethod<void>(
            "cn/furui/reader/FuruiActivity", "setStatusBarHidden", "(Z)V",
            jboolean(hidden));
    });
#endif
    if (m_insetWindow)
        QTimer::singleShot(320, this, [this] { refreshInsets(m_insetWindow.data()); });
#else
    Q_UNUSED(hidden)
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

void PlatformAdapter::setNavigationBarColor(const QString &color)
{
#ifdef Q_OS_ANDROID
    QColor c(color);
    if (!c.isValid())
        return;
    const jint argb = jint(c.rgba());
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    QNativeInterface::QAndroidApplication::runOnAndroidMainThread([argb] {
        QJniObject::callStaticMethod<void>(
            "cn/furui/reader/FuruiActivity", "setReadingNavBar", "(I)V",
            argb);
    });
#else
    QtAndroid::runOnAndroidThread([argb] {
        QAndroidJniObject::callStaticMethod<void>(
            "cn/furui/reader/FuruiActivity", "setReadingNavBar", "(I)V",
            argb);
    });
#endif
#else
    Q_UNUSED(color)
#endif
}

void PlatformAdapter::setKeepLight(int mode)
{
#ifdef Q_OS_ANDROID
    const jint arg = jint(mode);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    QNativeInterface::QAndroidApplication::runOnAndroidMainThread([arg] {
        QJniObject::callStaticMethod<void>(
            "cn/furui/reader/FuruiActivity", "setKeepLight", "(I)V", arg);
    });
#else
    QtAndroid::runOnAndroidThread([arg] {
        QAndroidJniObject::callStaticMethod<void>(
            "cn/furui/reader/FuruiActivity", "setKeepLight", "(I)V", arg);
    });
#endif
#else
    Q_UNUSED(mode)
#endif
}

void PlatformAdapter::setScreenOrientation(int mode)
{
#ifdef Q_OS_ANDROID
    const jint arg = jint(mode);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    QNativeInterface::QAndroidApplication::runOnAndroidMainThread([arg] {
        QJniObject::callStaticMethod<void>(
            "cn/furui/reader/FuruiActivity", "setScreenOrientation", "(I)V", arg);
    });
#else
    QtAndroid::runOnAndroidThread([arg] {
        QAndroidJniObject::callStaticMethod<void>(
            "cn/furui/reader/FuruiActivity", "setScreenOrientation", "(I)V", arg);
    });
#endif
#else
    Q_UNUSED(mode)
#endif
}

void PlatformAdapter::refreshInsets(QQuickWindow *window)
{
    if (!window)
        return;
#if defined(Q_OS_ANDROID)
    // 顶部安全区（状态栏/挖孔条）取系统资源 status_bar_height 换算成 dp。
    // 不能直接用 Qt 的 safeAreaMargins()：部分 ROM（本机 Android 14 GSI）冷启动
    // 首次上报 160px（真实 48px），会把整个界面往下顶 56dp，直到旋转屏幕才恢复。
    jint px = 0;
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    px = QJniObject::callStaticMethod<jint>("cn/furui/reader/FuruiActivity",
                                           "statusBarHeightPx", "()I");
#endif
    jint navPx = 0;
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    navPx = QJniObject::callStaticMethod<jint>("cn/furui/reader/FuruiActivity",
                                              "navigationBarHeightPx", "()I");
#endif
    const qreal dpr = window->devicePixelRatio() > 0.0 ? window->devicePixelRatio() : 1.0;
    const qreal top = px > 0 ? px / dpr : 24.0;
    // 底部安全区要扣除窗口本身已经避开的部分：三键导航机型上系统会把窗口底边
    // 停在导航栏上方（如 360x806 屏幕的窗口是 360x758），此时窗口内无需再留白；
    // 只有窗口真正铺到导航栏下方（edge-to-edge）时才需要按 navPx 让出空间，
    // 否则会像之前那样多出一条 48dp 白边。
    qreal bottomPx = qMax(0, navPx);
    if (const QScreen *scr = window->screen()) {
        const QRect sg = scr->geometry();
        const QRect wg = window->geometry();
        const qreal screenBottomPx = (sg.y() + sg.height()) * dpr;
        const qreal winBottomPx = (wg.y() + wg.height()) * dpr;
        const qreal uncoveredPx = qMax<qreal>(0.0, screenBottomPx - winBottomPx);
        bottomPx = qMax<qreal>(0.0, static_cast<qreal>(navPx) - uncoveredPx);
    }
    const qreal bottom = bottomPx / dpr;
    if (!qFuzzyCompare(top + 1.0, m_osSafeTop + 1.0)
        || !qFuzzyCompare(bottom + 1.0, m_osSafeBottom + 1.0)) {
        m_osSafeTop = top;
        m_osSafeBottom = bottom;
        emit insetsChanged();
    }
    // 旋转/分屏/系统栏显隐都会触发安全区变化，每个窗口只接一次。
    if (window != m_insetWindow) {
        m_insetWindow = window;
        QPointer<QQuickWindow> guard(window);
        QObject::connect(window, &QWindow::safeAreaMarginsChanged, this, [this, guard] {
            if (guard)
                refreshInsets(guard);
        });
    }
#elif QT_VERSION >= QT_VERSION_CHECK(6, 9, 0)
    const qreal top = window->safeAreaMargins().top();
    if (!qFuzzyCompare(top + 1.0, m_osSafeTop + 1.0)) {
        m_osSafeTop = top;
        emit insetsChanged();
    }
    // 旋转/分屏/系统栏显隐都会触发安全区变化，每个窗口只接一次。
    if (window != m_insetWindow) {
        m_insetWindow = window;
        QPointer<QQuickWindow> guard(window);
        QObject::connect(window, &QWindow::safeAreaMarginsChanged, this, [this, guard] {
            if (guard)
                refreshInsets(guard);
        });
    }
#else
    Q_UNUSED(window)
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

QString PlatformAdapter::importBookUri(const QString &uri) const
{
    if (uri.isEmpty())
        return QString();
#ifdef Q_OS_ANDROID
    // Android 文件选择器返回 content://，Qt 的 QFile 读不了；交给 Activity 复制到
    // files/imports/ 后返回真实路径，书源解析 / 章节读取都沿用原有本地流程。
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    QJniObject out = QJniObject::callStaticObjectMethod(
        "cn/furui/reader/FuruiActivity", "copyUriToBook",
        "(Ljava/lang/String;)Ljava/lang/String;",
        QJniObject::fromString(uri).object<jstring>());
#else
    QAndroidJniObject out = QAndroidJniObject::callStaticObjectMethod(
        "cn/furui/reader/FuruiActivity", "copyUriToBook",
        "(Ljava/lang/String;)Ljava/lang/String;",
        QAndroidJniObject::fromString(uri).object<jstring>());
#endif
    return out.toString();
#else
    return localPath(uri);
#endif
}

QString PlatformAdapter::attachPhoto(const QString &uri) const
{
    if (uri.isEmpty())
        return QString();
#ifdef Q_OS_ANDROID
    // Android SAF 返回 content://，复制到 files/feedback/ 后才能经 FileProvider 发给邮件 App。
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    QJniObject out = QJniObject::callStaticObjectMethod(
        "cn/furui/reader/FuruiActivity", "copyUriToFeedback",
        "(Ljava/lang/String;)Ljava/lang/String;",
        QJniObject::fromString(uri).object<jstring>());
#else
    QAndroidJniObject out = QAndroidJniObject::callStaticObjectMethod(
        "cn/furui/reader/FuruiActivity", "copyUriToFeedback",
        "(Ljava/lang/String;)Ljava/lang/String;",
        QAndroidJniObject::fromString(uri).object<jstring>());
#endif
    return out.toString();
#else
    return localPath(uri);
#endif
}

bool PlatformAdapter::sendFeedback(const QString &body, const QStringList &photos,
                                   bool includeLog)
{
    QStringList paths;
    for (const QString &p : photos) {
        if (!p.isEmpty() && QFile::exists(p))
            paths.append(p);
    }
    if (includeLog) {
        const QString dir = Settings::dataDir() + QStringLiteral("/feedback");
        QDir().mkpath(dir);
        const QString logPath = dir + QStringLiteral("/furui_log.txt");
        QFile f(logPath);
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            f.write(Logger::instance()->fileText().toUtf8());
            f.close();
            paths.append(logPath);
        }
    }

    // 附上版本与平台，便于开发者定位问题
    const QString fullBody = body.trimmed()
        + QStringLiteral("\n\n---\n福瑞阅读 v%1 · %2")
              .arg(QStringLiteral(FURUI_READER_VERSION), platformName());

#ifdef Q_OS_ANDROID
    const QString joined = paths.join(QLatin1Char('\n'));
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    QNativeInterface::QAndroidApplication::runOnAndroidMainThread([this, fullBody, joined] {
        const jboolean ok = QJniObject::callStaticMethod<jboolean>(
            "cn/furui/reader/FuruiActivity", "sendFeedback",
            "(Ljava/lang/String;Ljava/lang/String;)Z",
            QJniObject::fromString(fullBody).object<jstring>(),
            QJniObject::fromString(joined).object<jstring>());
        emit feedbackResult(ok == JNI_TRUE,
                            ok == JNI_TRUE ? QString()
                                           : QStringLiteral("无法启动邮件应用，请确认已安装邮件客户端"));
    });
#else
    QtAndroid::runOnAndroidThread([this, fullBody, joined] {
        const jboolean ok = QAndroidJniObject::callStaticMethod<jboolean>(
            "cn/furui/reader/FuruiActivity", "sendFeedback",
            "(Ljava/lang/String;Ljava/lang/String;)Z",
            QAndroidJniObject::fromString(fullBody).object<jstring>(),
            QAndroidJniObject::fromString(joined).object<jstring>());
        emit feedbackResult(ok == JNI_TRUE,
                            ok == JNI_TRUE ? QString() : QStringLiteral("无法启动邮件应用"));
    });
#endif
    return true;   // 结果通过 feedbackResult 异步回传
#else
    // 桌面：mailto 打开默认邮件客户端；附件无法经 mailto 传递，路径放剪贴板供手动附加。
    QUrl url(QStringLiteral("mailto:justrock@outlook.com"));
    url.setQuery(QStringLiteral("subject=%1&body=%2")
                     .arg(QString::fromUtf8(QUrl::toPercentEncoding(QStringLiteral("福瑞阅读反馈"))),
                          QString::fromUtf8(QUrl::toPercentEncoding(fullBody))));
    bool ok = QDesktopServices::openUrl(url);
    QString msg;
    if (ok) {
        if (!paths.isEmpty()) {
            QGuiApplication::clipboard()->setText(paths.join(QLatin1Char('\n')));
            msg = QStringLiteral("已打开邮件客户端；附件路径已复制，请在邮件中手动添加");
        } else {
            msg = QStringLiteral("已打开邮件客户端");
        }
    } else {
        msg = QStringLiteral("无法打开邮件客户端，请手动发送邮件至 justrock@outlook.com");
    }
    emit feedbackResult(ok, msg);
    return ok;
#endif
}

void PlatformAdapter::openLoginPage(const QString &url)
{
    if (url.trimmed().isEmpty())
        return;
#ifdef Q_OS_ANDROID
    // 内嵌 WebView 登录：Java 侧启动 LoginActivity，登录后可通过 CookieManager 导出凭据。
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    QJniObject::callStaticMethod<void>("cn/furui/reader/FuruiActivity", "openLoginPage",
                                       "(Ljava/lang/String;)V",
                                       QJniObject::fromString(url.trimmed()).object<jstring>());
#else
    QAndroidJniObject::callStaticMethod<void>("cn/furui/reader/FuruiActivity", "openLoginPage",
                                              "(Ljava/lang/String;)V",
                                              QAndroidJniObject::fromString(url.trimmed()).object<jstring>());
#endif
#else
    openExternal(url.trimmed());
#endif
}

bool PlatformAdapter::canCaptureLoginCookie() const
{
#ifdef Q_OS_ANDROID
    return true;
#else
    return false;
#endif
}

QString PlatformAdapter::loginCookies(const QString &url) const
{
#ifdef Q_OS_ANDROID
    if (url.trimmed().isEmpty())
        return QString();
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    QJniObject out = QJniObject::callStaticObjectMethod(
        "cn/furui/reader/FuruiActivity", "loginCookies",
        "(Ljava/lang/String;)Ljava/lang/String;",
        QJniObject::fromString(url.trimmed()).object<jstring>());
    return out.isValid() ? out.toString() : QString();
#else
    QAndroidJniObject out = QAndroidJniObject::callStaticObjectMethod(
        "cn/furui/reader/FuruiActivity", "loginCookies",
        "(Ljava/lang/String;)Ljava/lang/String;",
        QAndroidJniObject::fromString(url.trimmed()).object<jstring>());
    return out.isValid() ? out.toString() : QString();
#endif
#else
    Q_UNUSED(url)
    return QString();   // 桌面无 WebView 会话，走手动粘贴
#endif
}

void PlatformAdapter::clearLoginCookies(const QString &url) const
{
#ifdef Q_OS_ANDROID
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    QJniObject::callStaticMethod<void>("cn/furui/reader/FuruiActivity", "clearLoginCookies",
                                       "(Ljava/lang/String;)V",
                                       QJniObject::fromString(url.trimmed()).object<jstring>());
#else
    QAndroidJniObject::callStaticMethod<void>("cn/furui/reader/FuruiActivity", "clearLoginCookies",
                                              "(Ljava/lang/String;)V",
                                              QAndroidJniObject::fromString(url.trimmed()).object<jstring>());
#endif
#else
    Q_UNUSED(url)
#endif
}
