#pragma once
#include <QObject>
#include <QPointer>
#include <QString>
#include <QQuickWindow>

// 平台差异隔离：QML 只通过本对象取路径 / 判断形态，不自己拼 file://
class PlatformAdapter : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool isMobile READ isMobile CONSTANT)
    Q_PROPERTY(bool framelessSupported READ isDesktop CONSTANT)
    Q_PROPERTY(QString titleBarStyle READ titleBarStyle CONSTANT)
    Q_PROPERTY(QString platformName READ platformName CONSTANT)
    Q_PROPERTY(QString dataDir READ dataDir CONSTANT)
    Q_PROPERTY(int batteryLevel READ batteryLevel NOTIFY batteryChanged)
    // Qt 已为状态栏/挖孔让出的顶部高度（Android 状态栏透明后，窗口级背景要
    // 反向延伸这么多才能盖住挖孔条）。桌面恒为 0。
    Q_PROPERTY(qreal osSafeTop READ osSafeTop NOTIFY insetsChanged)
    // Android 底部导航栏高度（沉浸阅读 / 手势导航时为 0），用于避免底部控件被三键栏遮住。
    Q_PROPERTY(qreal osSafeBottom READ osSafeBottom NOTIFY insetsChanged)

public:
    explicit PlatformAdapter(QObject *parent = nullptr);

    bool isMobile() const;
    bool isDesktop() const { return !isMobile(); }
    QString titleBarStyle() const;
    QString platformName() const;
    QString dataDir() const;
    int batteryLevel() const;
    qreal osSafeTop() const { return m_osSafeTop; }
    qreal osSafeBottom() const { return m_osSafeBottom; }

    // 窗口尺寸/旋转/安全区变化时重算顶部安全区（QML 在启动和尺寸变化时调用）
    Q_INVOKABLE void refreshInsets(QQuickWindow *window);

    Q_INVOKABLE QString toFileUrl(const QString &path) const;
    Q_INVOKABLE QString localPath(const QString &url) const;
    Q_INVOKABLE void openExternal(const QString &url) const;
    Q_INVOKABLE QString clipboardText() const;
    // 分享纯文本：Android 走系统分享面板；桌面复制到剪贴板。
    Q_INVOKABLE bool shareText(const QString &text, const QString &title = QString()) const;

    // 本地书籍导入：Android SAF content:// → 应用私有可读取的绝对路径；桌面原样返回本地路径。
    Q_INVOKABLE QString importBookUri(const QString &uri) const;

    // 意见反馈：照片（Android SAF content:// → 应用私有目录）与邮件发送
    Q_INVOKABLE QString attachPhoto(const QString &uri) const;
    Q_INVOKABLE bool sendFeedback(const QString &body, const QStringList &photos,
                                  bool includeLog);

    // 自绘标题栏：原生窗口拖动 / 缩放 / 最大化；Qt < 5.15 由 QML 回退手算。
    Q_INVOKABLE bool startSystemMove(QQuickWindow *window);
    Q_INVOKABLE bool startSystemResize(QQuickWindow *window, int edges);
    Q_INVOKABLE bool isMaximized(QQuickWindow *window) const;
    Q_INVOKABLE void toggleMaximize(QQuickWindow *window);
    Q_INVOKABLE void minimizeWindow(QQuickWindow *window);
    Q_INVOKABLE void closeWindow(QQuickWindow *window);
    // 全面屏阅读：Android 保留顶部状态栏、隐藏底部导航栏；桌面为 no-op（由 QML 控制窗口）。
    Q_INVOKABLE void setImmersive(bool on);
    Q_INVOKABLE void setStatusBarHidden(bool hidden);
    // 阅读状态栏配色：Android 状态栏背景跟随阅读主题，图标自动切换深浅；桌面 no-op。
    Q_INVOKABLE void setStatusBarColor(const QString &color);
    // 底部系统导航栏配色：Android 导航栏底色与图标明暗跟随主题/阅读背景；桌面 no-op。
    Q_INVOKABLE void setNavigationBarColor(const QString &color);
    // 阅读时保持亮屏：0 默认 / 1-3 分钟 / 4 常亮；桌面 no-op。
    Q_INVOKABLE void setKeepLight(int mode);
    // 阅读时屏幕方向：0 跟随系统 / 1 竖屏 / 2 横屏 / 3 自动旋转 / 4 反向竖屏；桌面 no-op。
    Q_INVOKABLE void setScreenOrientation(int mode);

    // 书源登录：Android 启动内嵌 WebView 登录页，桌面用系统浏览器打开。
    Q_INVOKABLE void openLoginPage(const QString &url);
    // 是否支持内嵌 WebView 登录并自动导出 Cookie（Android=true，桌面=false）。
    Q_INVOKABLE bool canCaptureLoginCookie() const;
    // 导出 WebView 登录会话里指定 URL 的 Cookie（Android CookieManager）；桌面返回空串。
    Q_INVOKABLE QString loginCookies(const QString &url) const;
    // 清空 WebView 的登录会话 Cookie，便于重新登录。
    Q_INVOKABLE void clearLoginCookies(const QString &url) const;

signals:
    void batteryChanged();
    void insetsChanged();
    void feedbackResult(bool ok, const QString &message);
    void loginPageFinished(const QString &url);

private:
    qreal m_osSafeTop = 0;
    qreal m_osSafeBottom = 0;
    QPointer<QQuickWindow> m_insetWindow;
};
