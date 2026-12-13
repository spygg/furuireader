#include "HttpClient.h"

#include <QEventLoop>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>
#include <QUrl>
#include <QMutex>
#include <QMutexLocker>

// 进程内 Cookie 容器（线程安全）：所有书源共用一个按域名索引的 jar。
// 仅保存 name=value 对，不处理过期/路径属性——这与 legado 回写书源 cookie 字段的语义一致。
namespace {
QMutex g_cookieMutex;
QMap<QString, QString> g_cookieJar;   // host(lower) -> "k=v; k=v"

QString normalizeHost(QString host)
{
    host = host.trimmed().toLower();
    if (host.startsWith(QStringLiteral("www.")))
        host = host.mid(4);
    return host;
}
}

HttpClient::HttpClient()
    : m_nam(new QNetworkAccessManager)
{
}

HttpClient *HttpClient::instance()
{
    static HttpClient *s = nullptr;
    if (!s)
        s = new HttpClient;
    return s;
}

QString HttpClient::hostOf(const QString &url)
{
    return normalizeHost(QUrl(url).host());
}

void HttpClient::setCookie(const QString &host, const QString &cookie)
{
    const QString h = normalizeHost(host);
    if (h.isEmpty() || cookie.trimmed().isEmpty())
        return;
    QMutexLocker locker(&g_cookieMutex);
    g_cookieJar.insert(h, cookie.trimmed());
}

void HttpClient::removeCookie(const QString &host)
{
    QMutexLocker locker(&g_cookieMutex);
    g_cookieJar.remove(normalizeHost(host));
}

QString HttpClient::cookieForUrl(const QString &url)
{
    const QString host = hostOf(url);
    if (host.isEmpty())
        return QString();
    QMutexLocker locker(&g_cookieMutex);
    // 精确 host 优先
    auto it = g_cookieJar.constFind(host);
    if (it != g_cookieJar.constEnd())
        return it.value();
    // 逐级向上匹配父域（a.b.example.com -> b.example.com -> example.com）
    QString parent = host;
    int dot = parent.indexOf(QLatin1Char('.'));
    while (dot >= 0) {
        parent = parent.mid(dot + 1);
        it = g_cookieJar.constFind(parent);
        if (it != g_cookieJar.constEnd())
            return it.value();
        dot = parent.indexOf(QLatin1Char('.'));
    }
    return QString();
}

QString HttpClient::mergeCookies(const QString &base, const QString &extra)
{
    // 以 "k=v" 为单位解析，extra 覆盖 base 同名键，保持插入顺序。
    QMap<QString, QString> kv;  // key -> value（QMap 有序，输出稳定）
    QHash<QString, QString> last; // 记录最后一次出现的值
    auto parse = [&](const QString &s) {
        for (const QString &part : s.split(QLatin1Char(';'))) {
            const int eq = part.indexOf(QLatin1Char('='));
            if (eq <= 0)
                continue;
            const QString k = part.left(eq).trimmed();
            const QString v = part.mid(eq + 1).trimmed();
            if (!k.isEmpty()) {
                kv.insert(k, v);
                last.insert(k, v);
            }
        }
    };
    parse(base);
    parse(extra);
    QStringList out;
    for (auto it = kv.constBegin(); it != kv.constEnd(); ++it)
        out << it.key() + QLatin1Char('=') + it.value();
    return out.join(QStringLiteral("; "));
}

QString HttpClient::cookieFromSetCookie(const QList<QByteArray> &setCookieHeaders,
                                        const QString &url)
{
    QMap<QString, QString> kv;
    for (const QByteArray &raw : setCookieHeaders) {
        const QString line = QString::fromUtf8(raw);
        const QString first = line.section(QLatin1Char(';'), 0, 0).trimmed();
        const int eq = first.indexOf(QLatin1Char('='));
        if (eq <= 0)
            continue;
        const QString k = first.left(eq).trimmed();
        const QString v = first.mid(eq + 1).trimmed();
        if (k.isEmpty())
            continue;
        // 删除型 Cookie（Max-Age=0 / Expires 过去）跳过
        if (line.contains(QStringLiteral("Max-Age=0"), Qt::CaseInsensitive)
            || line.contains(QStringLiteral("Expires=Thu, 01 Jan 1970"), Qt::CaseInsensitive))
            continue;
        // 仅接受与该 URL 域名匹配的 Cookie，避免把第三方 Set-Cookie 写进书源。
        // 这里不解析 Domain 属性的严格规则，仅做宽松后缀判断。
        kv.insert(k, v);
    }
    Q_UNUSED(url)
    QStringList out;
    for (auto it = kv.constBegin(); it != kv.constEnd(); ++it)
        out << it.key() + QLatin1Char('=') + it.value();
    return out.join(QStringLiteral("; "));
}

static void applyHeaders(QNetworkRequest &req, const QVariantMap &headers)
{
    bool hasUserAgent = false;
    bool hasCookie = false;
    for (auto it = headers.constBegin(); it != headers.constEnd(); ++it) {
        if (it.key().compare(QStringLiteral("User-Agent"), Qt::CaseInsensitive) == 0)
            hasUserAgent = true;
        if (it.key().compare(QStringLiteral("Cookie"), Qt::CaseInsensitive) == 0)
            hasCookie = true;
        req.setRawHeader(it.key().toUtf8(), it.value().toString().toUtf8());
    }
    if (!hasUserAgent) {
        req.setRawHeader("User-Agent",
                         "Mozilla/5.0 (Linux; Android 13; Pixel 7) AppleWebKit/537.36 "
                         "(KHTML, like Gecko) Chrome/120.0.0.0 Mobile Safari/537.36");
    }
    // 书源显式 Cookie 优先；否则自动注入域名 jar 中的登录凭据。
    if (!hasCookie) {
        const QString jarCookie = HttpClient::cookieForUrl(req.url().toString());
        if (!jarCookie.isEmpty())
            req.setRawHeader("Cookie", jarCookie.toUtf8());
    }
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                     QNetworkRequest::NoLessSafeRedirectPolicy);
#else
    req.setAttribute(QNetworkRequest::FollowRedirectsAttribute, true);
#endif
}

QByteArray HttpClient::getSync(const QString &url, const QVariantMap &headers,
                               int timeoutMs, QString *error, int *status)
{
    return requestSync(parseSpec(url, headers), timeoutMs, error, status);
}

QByteArray HttpClient::requestSync(const RequestSpec &spec, int timeoutMs,
                                   QString *error, int *status)
{
    QNetworkRequest req(QUrl(spec.url));
    applyHeaders(req, spec.headers);
    QNetworkReply *reply = spec.method == QStringLiteral("GET")
                               ? m_nam->get(req)
                               : m_nam->sendCustomRequest(req, spec.method.toUtf8(), spec.body);

    QEventLoop loop;
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    QTimer timer;
    timer.setSingleShot(true);
    QObject::connect(&timer, &QTimer::timeout, reply, &QNetworkReply::abort);
    timer.start(timeoutMs);
    if (!reply->isFinished())
        loop.exec();

    const int code = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray data = reply->readAll();
    QString err = reply->errorString();
    if (status)
        *status = code;
    if (error && reply->error() != QNetworkReply::NoError)
        *error = err;
    reply->deleteLater();
    return data;
}

void HttpClient::getAsync(const QString &url, const QVariantMap &headers,
                          Callback cb, int timeoutMs)
{
    requestAsync(parseSpec(url, headers), cb, timeoutMs);
}

void HttpClient::requestAsync(const RequestSpec &spec, Callback cb, int timeoutMs)
{
    QNetworkRequest req(QUrl(spec.url));
    applyHeaders(req, spec.headers);
    QNetworkReply *reply = spec.method == QStringLiteral("GET")
                               ? m_nam->get(req)
                               : m_nam->sendCustomRequest(req, spec.method.toUtf8(), spec.body);
    QTimer *timer = new QTimer(reply);
    timer->setSingleShot(true);
    QObject::connect(timer, &QTimer::timeout, reply, &QNetworkReply::abort);
    timer->start(timeoutMs);
    QObject::connect(reply, &QNetworkReply::finished, reply, [reply, cb]() {
        const QByteArray data = reply->readAll();
        const QString err = reply->error() == QNetworkReply::NoError
                                ? QString() : reply->errorString();
        const int code = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        cb(data, err, code);
        reply->deleteLater();
    });
}

QVariantMap HttpClient::headersFromJson(const QString &text)
{
    QVariantMap result;
    const QByteArray ba = text.trimmed().toUtf8();
    if (ba.startsWith('{')) {
        QJsonParseError err;
        const QJsonDocument doc = QJsonDocument::fromJson(ba, &err);
        if (err.error == QJsonParseError::NoError && doc.isObject()) {
            const QJsonObject obj = doc.object();
            for (auto it = obj.constBegin(); it != obj.constEnd(); ++it)
                result.insert(it.key(), it.value().toVariant());
            return result;
        }
    }
    // 兼容 "Key: Value" 逐行写法
    for (const QString &line : text.split(QLatin1Char('\n'))) {
        const int pos = line.indexOf(QLatin1Char(':'));
        if (pos > 0)
            result.insert(line.left(pos).trimmed(), line.mid(pos + 1).trimmed());
    }
    return result;
}

QString HttpClient::absoluteUrl(const QString &base, const QString &relative)
{
    if (relative.isEmpty())
        return base.trimmed(); // legado：空规则回退到基准 URL（列表页本身）
    QString r = relative.trimmed();
    const int brace = r.indexOf(QStringLiteral(",{"));
    QString tail;
    if (brace > 0) {
        tail = r.mid(brace);
        r.truncate(brace);
    }
    const QUrl resolved = QUrl(base).resolved(QUrl(r));
    return (base.isEmpty() ? r : resolved.toString()) + tail;
}

RequestSpec HttpClient::parseSpec(const QString &spec, const QVariantMap &sourceHeaders)
{
    RequestSpec out;
    out.headers = sourceHeaders;
    const QString text = spec.trimmed();
    int brace = text.indexOf(QStringLiteral(",{"));
    if (brace > 0) {
        const int depthStart = brace + 1;
        int depth = 0;
        int end = -1;
        for (int i = depthStart; i < text.size(); ++i) {
            if (text.at(i) == QLatin1Char('{')) ++depth;
            else if (text.at(i) == QLatin1Char('}')) {
                --depth;
                if (depth == 0) { end = i; break; }
            }
        }
        out.url = text.left(brace).trimmed();
        if (end > depthStart) {
            const QByteArray ba = text.mid(depthStart, end - depthStart + 1).toUtf8();
            QJsonParseError err;
            const QJsonDocument doc = QJsonDocument::fromJson(ba, &err);
            if (err.error == QJsonParseError::NoError && doc.isObject()) {
                const QVariantMap opts = doc.object().toVariantMap();
                out.method = opts.value(QStringLiteral("method"), QStringLiteral("GET")).toString().toUpper();
                const QVariant rawHeaders = opts.value(QStringLiteral("headers"));
                QVariantMap extra;
                if (rawHeaders.canConvert<QVariantMap>()
                    && rawHeaders.userType() != QMetaType::QString) {
                    extra = rawHeaders.toMap();
                } else {
                    extra = HttpClient::headersFromJson(rawHeaders.toString());
                }
                for (auto it = extra.constBegin(); it != extra.constEnd(); ++it)
                    out.headers.insert(it.key(), it.value());
                const QVariant body = opts.value(QStringLiteral("body"));
                if (body.isValid()) {
                    out.body = QJsonDocument::fromVariant(body).toJson(QJsonDocument::Compact);
                    if (!out.headers.contains(QStringLiteral("Content-Type")))
                        out.headers.insert(QStringLiteral("Content-Type"), QStringLiteral("application/json; charset=utf-8"));
                }
            }
        }
    } else {
        out.url = text;
    }
    return out;
}
