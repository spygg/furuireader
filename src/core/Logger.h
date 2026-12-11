#pragma once
// 福瑞阅读 - 运行日志
// 统一接管 qDebug/qInfo/qWarning/qCritical：内存里保留最近若干行供界面/API 查看，
// 可选落盘到 <数据目录>/logs/furui.log（超过 8MB 自动滚存为 .1）。
#include <QObject>
#include <QString>
#include <QVector>

class Logger : public QObject {
    Q_OBJECT
public:
    static Logger *instance();

    // 在 main() 里尽早调用：安装 Qt 消息处理器
    static void install();

    Q_PROPERTY(bool fileEnabled READ fileEnabled WRITE setFileEnabled NOTIFY fileEnabledChanged)
    Q_PROPERTY(QString logFilePath READ logFilePath NOTIFY fileEnabledChanged)

    bool fileEnabled() const { return m_fileEnabled; }
    void setFileEnabled(bool enabled);
    QString logFilePath() const;

    // 最近日志文本（供设置页与 /logs 接口使用），filter 为空表示不过滤
    Q_INVOKABLE QString recentText(int lines = 400, const QString &filter = QString()) const;
    Q_INVOKABLE void clear();
    // 当前日志文件内容（下载用）；文件不存在时退回内存日志
    QString fileText() const;

    void append(const QString &line);

signals:
    void fileEnabledChanged();

private:
    explicit Logger(QObject *parent = nullptr);
    static void messageHandler(QtMsgType type, const QMessageLogContext &ctx, const QString &msg);

    QVector<QString> m_lines;
    bool m_fileEnabled = false;
    static const int kMaxLines = 2000;
    static const qint64 kMaxFileBytes = 8 * 1024 * 1024;
};
