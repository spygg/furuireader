#pragma once
#include <QByteArray>
#include <QMap>
#include <QString>
#include <QVariantMap>
#include <functional>

class QNetworkAccessManager;
class QNetworkReply;

struct RequestSpec {
    QString url;
    QString method = QStringLiteral("GET");
    QVariantMap headers;
    QByteArray body;
};

// 网络访问统一入口。异步回调在主线程触发，QML 模型可直接更新。
class HttpClient {
public:
    using Callback = std::function<void(const QByteArray &, const QString &error, int status)>;

    static HttpClient *instance();

    QByteArray getSync(const QString &url, const QVariantMap &headers = QVariantMap(),
                       int timeoutMs = 15000, QString *error = nullptr, int *status = nullptr);
    void getAsync(const QString &url, const QVariantMap &headers, Callback cb,
                  int timeoutMs = 15000);
    QByteArray requestSync(const RequestSpec &spec, int timeoutMs = 15000,
                           QString *error = nullptr, int *status = nullptr);
    void requestAsync(const RequestSpec &spec, Callback cb, int timeoutMs = 15000);

    // 解析 legado 的 url,{...} 请求描述，并叠加书源 header
    static RequestSpec parseSpec(const QString &spec, const QVariantMap &sourceHeaders = QVariantMap());
    static QVariantMap headersFromJson(const QString &text);
    static QString absoluteUrl(const QString &base, const QString &relative);

    // 按域名注入书源 Cookie（legado CookieDao 等价物）：host -> "k=v; k=v"。
    // 精确 host 优先，其次匹配父域（www.example.com 继承 example.com）。
    static void setCookie(const QString &host, const QString &cookie);
    static void removeCookie(const QString &host);
    static QString cookieForUrl(const QString &url);
    static QString hostOf(const QString &url);
    // 从响应头 Set-Cookie 解析出可回写的 Cookie 串，供 WebView 登录后回写。
    static QString cookieFromSetCookie(const QList<QByteArray> &setCookieHeaders,
                                       const QString &url);
    // 合并两个 Cookie 串（同名键以 second 覆盖），用于登录增量 Cookie 拼接。
    static QString mergeCookies(const QString &base, const QString &extra);

private:
    HttpClient();
    QNetworkAccessManager *m_nam;
};
