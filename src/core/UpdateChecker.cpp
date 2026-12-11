#include "UpdateChecker.h"

#include "Logger.h"
#include "Settings.h"
#include "Version.h"

#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>

#if defined(Q_OS_ANDROID)
#include <QJniEnvironment>
#include <QJniObject>
#endif

namespace {
const QString kReleaseApi =
    QStringLiteral("https://api.github.com/repos/spygg/furuireader/releases/latest");
}

int compareVersions(const QString &a, const QString &b)
{
    auto parts = [](const QString &v) {
        QString s = v.trimmed();
        if (s.startsWith(QLatin1Char('v'), Qt::CaseInsensitive))
            s.remove(0, 1);
        QList<int> out;
        for (const QString &seg : s.split(QLatin1Char('.')))
            out.append(seg.section(QLatin1Char('-'), 0, 0).toInt());
        while (out.size() < 3)
            out.append(0);
        return out;
    };
    const QList<int> pa = parts(a), pb = parts(b);
    for (int i = 0; i < qMax(pa.size(), pb.size()); ++i) {
        const int va = i < pa.size() ? pa.at(i) : 0;
        const int vb = i < pb.size() ? pb.at(i) : 0;
        if (va != vb)
            return va > vb ? 1 : -1;
    }
    return 0;
}

UpdateChecker::UpdateChecker(QObject *parent)
    : QObject(parent), m_net(new QNetworkAccessManager(this))
{
}

QString UpdateChecker::currentVersion() const
{
    return QString::fromLatin1(FURUI_READER_VERSION);
}

void UpdateChecker::setStatus(const QString &text)
{
    m_statusText = text;
    emit stateChanged();
}

void UpdateChecker::check(bool silent)
{
    if (m_checking || m_downloading)
        return;
    m_silentCheck = silent;
    m_checking = true;
    m_hasUpdate = false;
    m_downloadedPath.clear();
    m_statusText = QStringLiteral("正在检查更新…");
    emit stateChanged();

    QNetworkRequest req{QUrl(kReleaseApi)};
    req.setHeader(QNetworkRequest::UserAgentHeader,
                  QStringLiteral("FuruiReader/%1").arg(currentVersion()));
    req.setRawHeader("Accept", "application/vnd.github+json");
    qInfo() << "检查更新:" << kReleaseApi;
    m_checkReply = m_net->get(req);
    connect(m_checkReply, &QNetworkReply::finished, this, [this]() {
        QNetworkReply *reply = m_checkReply;
        m_checkReply = nullptr;
        m_checking = false;
        const QByteArray data = reply->readAll();
        const int code = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QNetworkReply::NetworkError err = reply->error();
        reply->deleteLater();
        if (err != QNetworkReply::NoError || code != 200) {
            qWarning() << "检查更新失败:" << code << err << data.left(200);
            if (code == 404)
                setStatus(QStringLiteral("代码仓库还没有发布版本（GitHub Releases 为空）"));
            else
                setStatus(QStringLiteral("检查更新失败（网络或 GitHub 限制，稍后再试）"));
            return;
        }
        finishCheckFromJson(data);
    });
}

void UpdateChecker::finishCheckFromJson(const QByteArray &data)
{
    const QJsonObject root = QJsonDocument::fromJson(data).object();
    QString tag = root.value(QStringLiteral("tag_name")).toString();
    if (tag.isEmpty()) {
        setStatus(QStringLiteral("未找到可用版本信息"));
        return;
    }
    if (tag.startsWith(QLatin1Char('v'), Qt::CaseInsensitive))
        tag.remove(0, 1);
    m_latestVersion = tag;
    m_releaseNotes = root.value(QStringLiteral("body")).toString().trimmed();

    // 按平台挑资产：Android 取 apk（优先 arm64），桌面按平台后缀 + 平台关键字挑
    const QJsonArray assets = root.value(QStringLiteral("assets")).toArray();
    QString url, name;
    for (const QJsonValue &v : assets) {
        const QJsonObject a = v.toObject();
        const QString n = a.value(QStringLiteral("name")).toString();
        const QString u = a.value(QStringLiteral("browser_download_url")).toString();
        if (n.isEmpty() || u.isEmpty())
            continue;
        const QString lower = n.toLower();
#if defined(Q_OS_ANDROID)
        if (!lower.endsWith(QStringLiteral(".apk")))
            continue;
        if (name.isEmpty() || lower.contains(QStringLiteral("arm64"))) {
            name = n;
            url = u;
        }
#else
#  if defined(Q_OS_WIN)
        const QString platformKey = QStringLiteral("windows");
        if (!lower.endsWith(QStringLiteral(".zip")) && !lower.endsWith(QStringLiteral(".exe")))
            continue;
#  elif defined(Q_OS_MACOS)
        const QString platformKey = QStringLiteral("macos");
        if (!lower.endsWith(QStringLiteral(".zip")) && !lower.endsWith(QStringLiteral(".dmg")))
            continue;
#  else
        const QString platformKey = QStringLiteral("linux");
        if (!lower.endsWith(QStringLiteral(".appimage")) && !lower.endsWith(QStringLiteral(".tar.gz"))
            && !lower.endsWith(QStringLiteral(".zip")))
            continue;
#  endif
        // 同一个 Release 里有多个平台包，优先选名字带当前平台关键字的那个
        if (name.isEmpty() || (lower.contains(platformKey) && !name.toLower().contains(platformKey))) {
            name = n;
            url = u;
        }
#endif
    }
    m_assetName = name;
    m_assetUrl = url;

    if (compareVersions(m_latestVersion, currentVersion()) <= 0) {
        m_hasUpdate = false;
        setStatus(QStringLiteral("已是最新版本（%1）").arg(currentVersion()));
        return;
    }
    if (Settings::string(QStringLiteral("updateIgnoreVersion")) == m_latestVersion) {
        m_hasUpdate = false;
        setStatus(QStringLiteral("新版本 %1 已被忽略").arg(m_latestVersion));
        return;
    }
    m_hasUpdate = true;
    setStatus(QStringLiteral("发现新版本 %1").arg(m_latestVersion));
    qInfo() << "发现新版本" << m_latestVersion << m_assetName;
}

void UpdateChecker::download()
{
    if (!m_hasUpdate || m_assetUrl.isEmpty() || m_downloading)
        return;
    const QString dir = Settings::dataDir() + QStringLiteral("/updates");
    QDir().mkpath(dir);
    const QString path = dir + QLatin1Char('/') + m_assetName;
    QFile::remove(path);

    m_file = new QFile(path, this);
    if (!m_file->open(QIODevice::WriteOnly)) {
        setStatus(QStringLiteral("无法创建更新文件：%1").arg(path));
        delete m_file;
        m_file = nullptr;
        return;
    }
    m_downloading = true;
    m_progress = 0;
    m_received = 0;
    m_total = 0;
    m_statusText = QStringLiteral("开始下载 %1").arg(m_assetName);
    emit stateChanged();

    QNetworkRequest req{QUrl(m_assetUrl)};
    req.setHeader(QNetworkRequest::UserAgentHeader,
                  QStringLiteral("FuruiReader/%1").arg(currentVersion()));
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                     QNetworkRequest::NoLessSafeRedirectPolicy);
    m_downloadReply = m_net->get(req);
    connect(m_downloadReply, &QNetworkReply::readyRead, this, &UpdateChecker::onDownloadReadyRead);
    connect(m_downloadReply, &QNetworkReply::downloadProgress, this,
            [this](qint64 received, qint64 total) {
                m_received = received;
                m_total = total;
                if (total > 0)
                    m_progress = double(received) / double(total);
                emit stateChanged();
            });
    connect(m_downloadReply, &QNetworkReply::finished, this, &UpdateChecker::onDownloadFinished);
}

void UpdateChecker::onDownloadReadyRead()
{
    if (!m_downloadReply || !m_file)
        return;
    m_file->write(m_downloadReply->readAll());
}

void UpdateChecker::onDownloadFinished()
{
    QNetworkReply *reply = m_downloadReply;
    m_downloadReply = nullptr;
    m_downloading = false;
    const QNetworkReply::NetworkError err = reply->error();
    const QString path = m_file ? m_file->fileName() : QString();
    if (m_file) {
        m_file->close();
        m_file->deleteLater();
        m_file = nullptr;
    }
    reply->deleteLater();
    if (err != QNetworkReply::NoError || path.isEmpty() || !QFileInfo(path).size()) {
        qWarning() << "更新下载失败:" << err;
        setStatus(QStringLiteral("下载失败，请检查网络后重试"));
        return;
    }
    m_downloadedPath = path;
    m_progress = 1;
    m_statusText = QStringLiteral("下载完成，点击安装");
    qInfo() << "更新包已下载:" << path;
    emit stateChanged();
}

void UpdateChecker::install()
{
    if (m_downloadedPath.isEmpty())
        return;
#if defined(Q_OS_ANDROID)
    // Android 7+ 必须用 FileProvider 把私有目录的 APK 转成 content:// 再拉起安装器
    QJniEnvironment env;
    QJniObject context = QJniObject::callStaticObjectMethod(
        "org/qtproject/qt/android/QtNative", "activity", "()Landroid/app/Activity;");
    if (!context.isValid()) {
        setStatus(QStringLiteral("无法获取 Android 上下文"));
        return;
    }
    QJniObject jpath = QJniObject::fromString(m_downloadedPath);
    QJniObject file("java/io/File", "(Ljava/lang/String;)V", jpath.object());
    const QJniObject pkgObj = context.callObjectMethod("getPackageName", "()Ljava/lang/String;");
    const QString authority = pkgObj.toString() + QStringLiteral(".qtprovider");
    QJniObject uri = QJniObject::callStaticObjectMethod(
        "androidx/core/content/FileProvider", "getUriForFile",
        "(Landroid/content/Context;Ljava/lang/String;Ljava/io/File;)Landroid/net/Uri;",
        context.object(), QJniObject::fromString(authority).object(), file.object());
    if (!uri.isValid() || env->ExceptionCheck()) {
        env->ExceptionClear();
        setStatus(QStringLiteral("生成安装意图失败（FileProvider 未配置）"));
        return;
    }
    QJniObject intent("android/content/Intent", "()V");
    intent.callObjectMethod("setAction", "(Ljava/lang/String;)Landroid/content/Intent;",
                            QJniObject::fromString(QStringLiteral("android.intent.action.VIEW")).object());
    intent.callObjectMethod("setDataAndType",
                            "(Landroid/net/Uri;Ljava/lang/String;)Landroid/content/Intent;",
                            uri.object(),
                            QJniObject::fromString(
                                QStringLiteral("application/vnd.android.package-archive")).object());
    intent.callObjectMethod("addFlags", "(I)Landroid/content/Intent;", jint(0x00000001));
    intent.callObjectMethod("addFlags", "(I)Landroid/content/Intent;", jint(0x10000000));
    if (env->ExceptionCheck()) {
        env->ExceptionClear();
        setStatus(QStringLiteral("拉起安装器失败"));
        return;
    }
    context.callMethod<void>("startActivity", "(Landroid/content/Intent;)V", intent.object());
    if (env->ExceptionCheck()) {
        env->ExceptionClear();
        setStatus(QStringLiteral("系统未允许安装未知来源应用，请在系统设置里开启后重试"));
        return;
    }
    setStatus(QStringLiteral("已拉起系统安装器"));
#else
    const QFileInfo info(m_downloadedPath);
    QDesktopServices::openUrl(QUrl::fromLocalFile(info.absolutePath()));
    setStatus(QStringLiteral("已打开所在目录：%1").arg(info.absolutePath()));
#endif
}

void UpdateChecker::ignoreThisVersion()
{
    if (m_latestVersion.isEmpty())
        return;
    Settings::setValue(QStringLiteral("updateIgnoreVersion"), m_latestVersion);
    m_hasUpdate = false;
    setStatus(QStringLiteral("已忽略版本 %1，下次手动检查仍会提示").arg(m_latestVersion));
}
