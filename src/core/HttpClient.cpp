#include "HttpClient.h"

#include <QEventLoop>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>
#include <QUrl>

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

static void applyHeaders(QNetworkRequest &req, const QVariantMap &headers)
{
    bool hasUserAgent = false;
    for (auto it = headers.constBegin(); it != headers.constEnd(); ++it) {
        if (it.key().compare(QStringLiteral("User-Agent"), Qt::CaseInsensitive) == 0)
            hasUserAgent = true;
        req.setRawHeader(it.key().toUtf8(), it.value().toString().toUtf8());
    }
    if (!hasUserAgent) {
        req.setRawHeader("User-Agent",
                         "Mozilla/5.0 (Linux; Android 13; Pixel 7) AppleWebKit/537.36 "
                         "(KHTML, like Gecko) Chrome/120.0.0.0 Mobile Safari/537.36");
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
