#pragma once
// 福瑞阅读 - 开放 API（本机/局域网 HTTP + JSON 服务）
// 供第三方脚本、书源工具或网页控制台读取书架、目录、正文与日志。
// 参考福瑞音乐的 OpenApiServer：QTcpServer + 一次性请求响应，端点均为 GET。
#include <QByteArray>
#include <QHash>
#include <QObject>
#include <QString>

class AppController;
class QTcpServer;
class QTcpSocket;

class OpenApiServer : public QObject {
    Q_OBJECT
public:
    explicit OpenApiServer(AppController *app, QObject *parent = nullptr);

    Q_PROPERTY(bool running READ running NOTIFY stateChanged)
    Q_PROPERTY(int port READ port NOTIFY stateChanged)
    Q_PROPERTY(QString address READ address NOTIFY stateChanged)
    Q_PROPERTY(QString url READ url NOTIFY stateChanged)

    bool running() const { return m_running; }
    int port() const { return m_port; }
    QString address() const { return lanAddress(); }
    QString url() const { return QStringLiteral("http://%1:%2").arg(address()).arg(m_port); }

    // 设置页调用：按开关启停，端口变化时重启监听
    Q_INVOKABLE void apply(bool enabled, int port);
    Q_INVOKABLE void start();
    Q_INVOKABLE void stop();

signals:
    void stateChanged();
    void toast(const QString &message);

private:
    void onNewConnection();
    void onReadyRead();
    void handleRequest(QTcpSocket *socket, const QByteArray &request);
    void respond(QTcpSocket *socket, int code, const QString &contentType,
                 const QByteArray &body, const QByteArray &extraHeaders = QByteArray());
    QByteArray statusJson() const;
    QByteArray shelfJson() const;
    QByteArray chaptersJson() const;
    QByteArray apiDocJson() const;
    QString lanAddress() const;

    AppController *m_app = nullptr;
    QTcpServer *m_server = nullptr;
    QHash<QTcpSocket *, QByteArray> m_buffers;
    bool m_running = false;
    int m_port = 23331;
};
