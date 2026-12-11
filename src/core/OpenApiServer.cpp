#include "OpenApiServer.h"

#include "AppController.h"
#include "Logger.h"
#include "Settings.h"
#include "Version.h"

#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkInterface>
#include <QTcpServer>
#include <QTcpSocket>
#include <QUrl>
#include <QUrlQuery>

namespace {
const int kDefaultPort = 23331;
} // namespace

OpenApiServer::OpenApiServer(AppController *app, QObject *parent)
    : QObject(parent), m_app(app)
{
    m_port = Settings::integer(QStringLiteral("openApiPort"), kDefaultPort);
    if (m_port <= 0 || m_port > 65535)
        m_port = kDefaultPort;
    m_server = new QTcpServer(this);
    connect(m_server, &QTcpServer::newConnection, this, &OpenApiServer::onNewConnection);
    if (Settings::boolean(QStringLiteral("openApiEnabled"), false))
        start();
}

void OpenApiServer::apply(bool enabled, int port)
{
    if (port > 0 && port <= 65535)
        m_port = port;
    Settings::setValue(QStringLiteral("openApiEnabled"), enabled);
    Settings::setValue(QStringLiteral("openApiPort"), m_port);
    if (!enabled) {
        stop();
        return;
    }
    // 已经在目标端口监听时不要先 stop 再 start：QML 的 Switch 绑定了 running，
    // 中途的状态翻转会再触发一次 toggled，形成反复启停
    if (m_running && m_server->isListening() && m_server->serverPort() == m_port)
        return;
    stop();
    start();
}

void OpenApiServer::start()
{
    if (m_running && m_server->isListening() && m_server->serverPort() == m_port)
        return;
    if (m_server->isListening())
        m_server->close();
    if (m_server->listen(QHostAddress::Any, quint16(m_port))) {
        m_running = true;
        qInfo() << "开放 API 已启动:" << url() << "/";
    } else {
        m_running = false;
        emit toast(QStringLiteral("开放 API 启动失败：端口 %1 被占用").arg(m_port));
    }
    emit stateChanged();
}

void OpenApiServer::stop()
{
    if (m_server->isListening())
        m_server->close();
    if (m_running)
        qInfo() << "开放 API 已停止";
    m_running = false;
    emit stateChanged();
}

QString OpenApiServer::lanAddress() const
{
    const QList<QHostAddress> list = QNetworkInterface::allAddresses();
    for (const QHostAddress &addr : list) {
        if (addr.protocol() == QAbstractSocket::IPv4Protocol && !addr.isLoopback()) {
            const QString ip = addr.toString();
            // 169.254.x.x 是没拿到 DHCP 的链路本地地址，不能给用户看
            if (!ip.startsWith(QStringLiteral("169.254.")))
                return ip;
        }
    }
    return QStringLiteral("127.0.0.1");
}

void OpenApiServer::onNewConnection()
{
    while (QTcpSocket *socket = m_server->nextPendingConnection()) {
        connect(socket, &QTcpSocket::readyRead, this, &OpenApiServer::onReadyRead);
        connect(socket, &QTcpSocket::disconnected, this, [this, socket]() {
            m_buffers.remove(socket);
            socket->deleteLater();
        });
    }
}

void OpenApiServer::onReadyRead()
{
    QTcpSocket *socket = qobject_cast<QTcpSocket *>(sender());
    if (!socket)
        return;
    m_buffers[socket].append(socket->readAll());
    const QByteArray &buf = m_buffers[socket];
    const int end = buf.indexOf("\r\n\r\n");
    if (end < 0) {
        if (buf.size() > 64 * 1024) {
            m_buffers[socket].clear();
            respond(socket, 400, QStringLiteral("text/plain"), "Bad Request");
        }
        return;
    }
    const QByteArray request = buf.left(end + 4);
    // 全部端点都是 GET，header 之后的字节直接丢弃，避免和下一条请求粘连
    m_buffers[socket].clear();
    handleRequest(socket, request);
}

void OpenApiServer::handleRequest(QTcpSocket *socket, const QByteArray &request)
{
    const QString firstLine = QString::fromUtf8(request.left(request.indexOf('\r')));
    const QStringList parts = firstLine.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (parts.size() < 2) {
        respond(socket, 400, QStringLiteral("text/plain; charset=utf-8"), "Bad Request");
        return;
    }
    const QString method = parts.at(0);
    const QUrl url(parts.at(1));
    // 同时接受 /content 与 /api/content 两种前缀
    QString path = url.path();
    if (path.startsWith(QStringLiteral("/api/")))
        path = path.mid(4);
    const QUrlQuery query(url);

    if (method == QLatin1String("OPTIONS")) {
        respond(socket, 200, QStringLiteral("text/plain"), "OK");
        return;
    }
    if (method != QLatin1String("GET")) {
        respond(socket, 405, QStringLiteral("application/json; charset=utf-8"),
                R"({"error":"method not allowed"})");
        return;
    }

    if (path == QLatin1String("/") || path == QLatin1String("/index.html")) {
        const QString html = QStringLiteral(
            "<!doctype html><html><head><meta charset=\"utf-8\">"
            "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
            "<title>福瑞阅读 开放 API</title><style>"
            "body{font-family:system-ui,sans-serif;max-width:720px;margin:24px auto;padding:0 16px;"
            "background:#f6f7f4;color:#243024;line-height:1.7}"
            "code{background:#e8ebe4;padding:1px 6px;border-radius:4px}"
            "a{color:#2f6b3a}</style></head><body>"
            "<h2>福瑞阅读 开放 API</h2>"
            "<p>版本 %1 · 服务端口 <code>%2</code></p>"
            "<ul>"
            "<li><a href=\"/status\">/status</a> 当前阅读状态</li>"
            "<li><a href=\"/shelf\">/shelf</a> 书架列表</li>"
            "<li><a href=\"/chapters\">/chapters</a> 当前书目录</li>"
            "<li><a href=\"/content\">/content</a> 当前章节正文（纯文本）</li>"
            "<li><a href=\"/logs\">/logs?lines=400</a> 最近日志</li>"
            "<li><a href=\"/logs/download\">/logs/download</a> 下载日志文件</li>"
            "<li><a href=\"/api\">/api</a> 接口清单（JSON）</li>"
            "</ul></body></html>")
            .arg(QString::fromLatin1(FURUI_READER_VERSION)).arg(m_port);
        respond(socket, 200, QStringLiteral("text/html; charset=utf-8"), html.toUtf8());
        return;
    }
    if (path == QLatin1String("/favicon.ico")) {
        respond(socket, 204, QStringLiteral("text/plain"), QByteArray());
        return;
    }
    if (path == QLatin1String("/status")) {
        respond(socket, 200, QStringLiteral("application/json; charset=utf-8"), statusJson());
        return;
    }
    if (path == QLatin1String("/shelf")) {
        respond(socket, 200, QStringLiteral("application/json; charset=utf-8"), shelfJson());
        return;
    }
    if (path == QLatin1String("/chapters")) {
        respond(socket, 200, QStringLiteral("application/json; charset=utf-8"), chaptersJson());
        return;
    }
    if (path == QLatin1String("/content")) {
        const QByteArray body = m_app->currentContent().toUtf8();
        respond(socket, 200, QStringLiteral("text/plain; charset=utf-8"), body);
        return;
    }
    if (path == QLatin1String("/read")) {
        const int index = query.queryItemValue(QStringLiteral("index")).toInt();
        if (index < 0 || index >= m_app->chapterCount()) {
            respond(socket, 400, QStringLiteral("application/json; charset=utf-8"),
                    R"({"error":"invalid index"})");
            return;
        }
        m_app->loadChapter(index);
        respond(socket, 200, QStringLiteral("application/json; charset=utf-8"),
                QStringLiteral("{\"ok\":true,\"index\":%1}").arg(index).toUtf8());
        return;
    }
    if (path == QLatin1String("/logs") || path == QLatin1String("/logs/download")) {
        int lines = query.queryItemValue(QStringLiteral("lines")).toInt();
        if (lines <= 0)
            lines = 400;
        lines = qBound(20, lines, 2000);
        QString filter = query.queryItemValue(QStringLiteral("filter")).trimmed();
        if (filter.size() > 40)
            filter = filter.left(40);
        const bool download = path.endsWith(QStringLiteral("download"));
        QByteArray body = download ? Logger::instance()->fileText().toUtf8()
                                   : Logger::instance()->recentText(lines, filter).toUtf8();
        if (body.isEmpty()) {
            body = filter.isEmpty()
                ? QStringLiteral("（暂无日志：在设置页打开「写入日志文件」可长期保留）").toUtf8()
                : QStringLiteral("（没有匹配「%1」的日志）").arg(filter).toUtf8();
        }
        QByteArray extra;
        if (download) {
            extra = "Content-Disposition: attachment; filename=\"furui-reader.log\"\r\n";
        }
        respond(socket, 200, QStringLiteral("text/plain; charset=utf-8"), body, extra);
        return;
    }
    if (path == QLatin1String("/api") || path == QLatin1String("/help")) {
        if (path == QLatin1String("/api")) {
            respond(socket, 200, QStringLiteral("application/json; charset=utf-8"), apiDocJson());
        } else {
            const QString text = QStringLiteral(
                "福瑞阅读 开放 API（均为 GET）\n"
                "  /status              当前阅读状态（JSON）\n"
                "  /shelf               书架列表（JSON）\n"
                "  /chapters            当前书目录（JSON）\n"
                "  /content             当前章节正文（text/plain）\n"
                "  /read?index=0        切换到第 index 章\n"
                "  /logs?lines=400      最近日志；可加 filter=关键字\n"
                "  /logs/download       下载日志文件\n"
                "  /api                 接口清单（JSON）\n");
            respond(socket, 200, QStringLiteral("text/plain; charset=utf-8"), text.toUtf8());
        }
        return;
    }
    respond(socket, 404, QStringLiteral("application/json; charset=utf-8"),
            R"({"error":"not found"})");
}

void OpenApiServer::respond(QTcpSocket *socket, int code, const QString &contentType,
                            const QByteArray &body, const QByteArray &extraHeaders)
{
    if (!socket || socket->state() != QAbstractSocket::ConnectedState)
        return;
    QByteArray reason = "OK";
    switch (code) {
    case 200: reason = "OK"; break;
    case 204: reason = "No Content"; break;
    case 400: reason = "Bad Request"; break;
    case 403: reason = "Forbidden"; break;
    case 404: reason = "Not Found"; break;
    case 405: reason = "Method Not Allowed"; break;
    default: reason = "Error"; break;
    }
    QByteArray header;
    header += "HTTP/1.1 " + QByteArray::number(code) + " " + reason + "\r\n";
    header += "Content-Type: " + contentType.toUtf8() + "\r\n";
    header += "Content-Length: " + QByteArray::number(body.size()) + "\r\n";
    if (!extraHeaders.isEmpty()) {
        header += extraHeaders;
        if (!extraHeaders.endsWith("\r\n"))
            header += "\r\n";
    }
    header += "Access-Control-Allow-Origin: *\r\n";
    header += "Access-Control-Allow-Methods: GET, OPTIONS\r\n";
    header += "Cache-Control: no-cache\r\n";
    header += "Connection: close\r\n\r\n";
    socket->write(header);
    socket->write(body);
    socket->flush();
    socket->disconnectFromHost();
}

QByteArray OpenApiServer::statusJson() const
{
    QJsonObject o;
    o.insert(QStringLiteral("app"), QStringLiteral("福瑞阅读"));
    o.insert(QStringLiteral("version"), QString::fromLatin1(FURUI_READER_VERSION));
    o.insert(QStringLiteral("book"), m_app->currentBookName());
    o.insert(QStringLiteral("chapter"), m_app->currentChapterTitle());
    o.insert(QStringLiteral("chapterIndex"), m_app->currentChapterIndex());
    o.insert(QStringLiteral("chapterCount"), m_app->chapterCount());
    o.insert(QStringLiteral("progress"), m_app->progress());
    o.insert(QStringLiteral("busy"), m_app->busy());
    o.insert(QStringLiteral("shelfCount"), m_app->shelf()->rowCount());
    o.insert(QStringLiteral("contentLength"), m_app->currentContent().size());
    return QJsonDocument(o).toJson(QJsonDocument::Compact);
}

QByteArray OpenApiServer::shelfJson() const
{
    QJsonArray arr;
    BookListModel *shelf = m_app->shelf();
    for (int i = 0; i < shelf->rowCount(); ++i)
        arr.append(QJsonObject::fromVariantMap(shelf->get(i)));
    return QJsonDocument(arr).toJson(QJsonDocument::Compact);
}

QByteArray OpenApiServer::chaptersJson() const
{
    QJsonArray arr;
    ChapterListModel *chapters = m_app->chapters();
    for (int i = 0; i < chapters->rowCount(); ++i) {
        const QModelIndex idx = chapters->index(i);
        QJsonObject o;
        o.insert(QStringLiteral("index"), chapters->data(idx, ChapterListModel::IndexRole).toInt());
        o.insert(QStringLiteral("title"), chapters->data(idx, ChapterListModel::TitleRole).toString());
        o.insert(QStringLiteral("url"), chapters->data(idx, ChapterListModel::UrlRole).toString());
        if (chapters->data(idx, ChapterListModel::CurrentRole).toBool())
            o.insert(QStringLiteral("current"), true);
        arr.append(o);
    }
    return QJsonDocument(arr).toJson(QJsonDocument::Compact);
}

QByteArray OpenApiServer::apiDocJson() const
{
    QJsonArray endpoints;
    auto add = [&endpoints](const QString &path, const QString &desc, const QString &params = QString()) {
        QJsonObject o;
        o.insert(QStringLiteral("method"), QStringLiteral("GET"));
        o.insert(QStringLiteral("path"), path);
        o.insert(QStringLiteral("description"), desc);
        if (!params.isEmpty())
            o.insert(QStringLiteral("params"), params);
        endpoints.append(o);
    };
    add(QStringLiteral("/status"), QStringLiteral("当前阅读状态（JSON）"));
    add(QStringLiteral("/shelf"), QStringLiteral("书架列表（JSON）"));
    add(QStringLiteral("/chapters"), QStringLiteral("当前书目录（JSON）"));
    add(QStringLiteral("/content"), QStringLiteral("当前章节正文（text/plain）"));
    add(QStringLiteral("/read"), QStringLiteral("切换章节"), QStringLiteral("index=0"));
    add(QStringLiteral("/logs"), QStringLiteral("最近日志"), QStringLiteral("lines=400&filter=关键字"));
    add(QStringLiteral("/logs/download"), QStringLiteral("下载日志文件"));
    add(QStringLiteral("/api"), QStringLiteral("接口清单（JSON）"));
    QJsonObject root;
    root.insert(QStringLiteral("app"), QStringLiteral("福瑞阅读"));
    root.insert(QStringLiteral("version"), QString::fromLatin1(FURUI_READER_VERSION));
    root.insert(QStringLiteral("baseUrl"), url());
    root.insert(QStringLiteral("endpoints"), endpoints);
    return QJsonDocument(root).toJson(QJsonDocument::Indented);
}
