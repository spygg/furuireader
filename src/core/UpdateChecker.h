#pragma once
// 福瑞阅读 - 在线升级
// 检查 GitHub 最新 Release，比较版本号；Android 下载 APK 后经 FileProvider 拉起安装器，
// 桌面端下载后打开所在目录。参考福瑞音乐的 UpdateChecker（简化：不做多镜像/签名校验）。
#include <QObject>
#include <QString>

class QNetworkAccessManager;
class QNetworkReply;
class QFile;

class UpdateChecker : public QObject {
    Q_OBJECT
public:
    explicit UpdateChecker(QObject *parent = nullptr);

    Q_PROPERTY(QString currentVersion READ currentVersion CONSTANT)
    Q_PROPERTY(bool checking READ checking NOTIFY stateChanged)
    Q_PROPERTY(bool downloading READ downloading NOTIFY stateChanged)
    Q_PROPERTY(bool hasUpdate READ hasUpdate NOTIFY stateChanged)
    Q_PROPERTY(QString latestVersion READ latestVersion NOTIFY stateChanged)
    Q_PROPERTY(QString releaseNotes READ releaseNotes NOTIFY stateChanged)
    Q_PROPERTY(QString assetName READ assetName NOTIFY stateChanged)
    Q_PROPERTY(QString statusText READ statusText NOTIFY stateChanged)
    Q_PROPERTY(double progress READ progress NOTIFY stateChanged)
    Q_PROPERTY(bool installReady READ installReady NOTIFY stateChanged)

    QString currentVersion() const;
    bool checking() const { return m_checking; }
    bool downloading() const { return m_downloading; }
    bool hasUpdate() const { return m_hasUpdate; }
    QString latestVersion() const { return m_latestVersion; }
    QString releaseNotes() const { return m_releaseNotes; }
    QString assetName() const { return m_assetName; }
    QString statusText() const { return m_statusText; }
    double progress() const { return m_progress; }
    bool installReady() const { return !m_downloadedPath.isEmpty(); }

    Q_INVOKABLE void check(bool silent = false);
    Q_INVOKABLE void download();
    Q_INVOKABLE void install();
    // 本次启动不再提醒该版本（检查更新时跳过，但手动检查仍会显示）
    Q_INVOKABLE void ignoreThisVersion();

signals:
    void stateChanged();

private:
    void setStatus(const QString &text);
    void finishCheckFromJson(const QByteArray &data);
    void onDownloadReadyRead();
    void onDownloadFinished();

    QNetworkAccessManager *m_net = nullptr;
    QNetworkReply *m_checkReply = nullptr;
    QNetworkReply *m_downloadReply = nullptr;
    QFile *m_file = nullptr;

    bool m_checking = false;
    bool m_downloading = false;
    bool m_hasUpdate = false;
    bool m_silentCheck = false;
    QString m_latestVersion;
    QString m_releaseNotes;
    QString m_assetName;
    QString m_assetUrl;
    QString m_statusText;
    QString m_downloadedPath;
    double m_progress = 0;
    qint64 m_received = 0;
    qint64 m_total = 0;
};

// 版本号比较：1.2.3 与 v1.2.10 → 前者小；返回 >0 表示 a 更新
int compareVersions(const QString &a, const QString &b);
