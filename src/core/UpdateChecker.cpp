#include "UpdateChecker.h"

#include "Logger.h"
#include "Settings.h"
#include "Version.h"

#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QUrl>

#include <algorithm>
#include <memory>

#if defined(Q_OS_ANDROID)
#include <QJniEnvironment>
#include <QJniObject>
#endif

namespace {
const QString kReleaseApi =
    QStringLiteral("https://api.github.com/repos/spygg/furuireader/releases/latest");

// GitHub Releases 在国内经常慢/超时/打不开。这里维护一组公开反代前缀，下载前先用
// Range 取 2KB 探测，挑最快且返回真安装包的一条；约定用法是「前缀 + 完整原链」。
// 探测在运行时做，某条失效不影响其它条，也不写死顺序。
QStringList githubProxyPrefixes()
{
    return {
        QStringLiteral("https://gh-proxy.com/"),
        QStringLiteral("https://gh-proxy.org/"),
        QStringLiteral("https://ghproxy.net/"),
        QStringLiteral("https://ghfast.top/"),
        QStringLiteral("https://githubproxy.cc/"),
        QStringLiteral("https://gh.llkk.cc/"),
        QStringLiteral("https://mirror.ghproxy.com/"),
        QStringLiteral("https://github.moeyy.xyz/"),
        QStringLiteral("https://ghp.ci/"),
    };
}

// 下载候选线路：GitHub 原链放首位兜底，再追加各加速前缀拼出的地址
QStringList downloadCandidates(const QString &original)
{
    QStringList urls{original};
    if (original.startsWith(QStringLiteral("https://github.com/"))) {
        for (const QString &prefix : githubProxyPrefixes()) {
            const QString mirrored = prefix + original;
            if (!urls.contains(mirrored))
                urls << mirrored;
        }
    }
    return urls;
}

// 探测回来的文件头是不是真的安装包：zip/APK 是 "PK"，AppImage 是 ELF。
// 代理返回 HTML 错误页（<!DOCTYPE…）会被这里挡掉，避免把错误页当更新包。
bool looksLikePackage(const QByteArray &head)
{
    if (head.size() >= 2 && head.at(0) == 'P' && head.at(1) == 'K')
        return true;
    if (head.size() >= 4 && static_cast<unsigned char>(head.at(0)) == 0x7f
        && head.at(1) == 'E' && head.at(2) == 'L' && head.at(3) == 'F')
        return true;
    return false;
}

QString humanSize(qint64 bytes)
{
    if (bytes <= 0)
        return QString();
    if (bytes >= 1024LL * 1024 * 1024)
        return QStringLiteral("%1 GB").arg(bytes / (1024.0 * 1024 * 1024), 0, 'f', 1);
    if (bytes >= 1024 * 1024)
        return QStringLiteral("%1 MB").arg(bytes / (1024.0 * 1024), 0, 'f', 1);
    return QStringLiteral("%1 KB").arg(bytes / 1024.0, 0, 'f', 0);
}

// 一轮并行测速的共享状态：pending 归零时按耗时排序出结论
struct ProbeState {
    int pending = 0;
    struct Candidate {
        QString url;
        bool valid = false;
        qint64 elapsedMs = 0;
    };
    QList<Candidate> results;
};

// 只是取 2KB 文件头，6s 还没回包的线路对整包下载也没有意义
constexpr int kProbeTimeoutMs = 6000;
constexpr int kProbeBytes = 2048;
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

QString cleanReleaseNotes(const QString &raw)
{
    const QString fallback =
        QStringLiteral("本次更新包含功能改进与问题修复，建议升级以获得最佳体验。");
    if (raw.trimmed().isEmpty())
        return fallback;

    static const QRegularExpression linkRe(QStringLiteral("\\[([^\\]]*)\\]\\(([^)]*)\\)"));
    static const QRegularExpression headingRe(QStringLiteral("^#{1,6}\\s*"));
    static const QRegularExpression emphasisRe(QStringLiteral("[*_`]{1,3}"));
    // 裸 URL（含 GitHub 的 compare 链接）：弹窗里没地方放，一律去掉
    static const QRegularExpression urlRe(QStringLiteral("<?https?://[^\\s)>\\]]+>?"));
    // 「完整比对：https://…」「Full Changelog: https://…」这类只有标签+链接的行
    static const QRegularExpression labelUrlRe(
        QStringLiteral("^[^:：]{0,16}[:：]\\s*<?https?://"));

    QString text = raw;
    text.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    QStringList out;
    const QStringList lines = text.split(QLatin1Char('\n'));
    for (QString line : lines) {
        line = line.trimmed();
        if (line.isEmpty()) {
            // 只保留一个空行，GitHub 正文里经常连续三四个换行
            if (!out.isEmpty() && !out.last().isEmpty())
                out << QString();
            continue;
        }
        const QString lower = line.toLower();
        // GitHub 自动生成的正文往往只有这一行，等于没写，整行丢掉
        if (lower.contains(QStringLiteral("full changelog")))
            continue;
        if (lower == QStringLiteral("what's changed") || lower == QStringLiteral("## what's changed"))
            continue;
        // Markdown 表格在手机弹窗里就是一堆竖线，整体丢掉（表头/分隔行/数据行都是以 | 开头）
        if (line.startsWith(QLatin1Char('|')))
            continue;
        // 「完整比对：https://…」这类只挂着链接的行，去掉 URL 就什么都不剩，整行丢掉
        if (labelUrlRe.match(line).hasMatch())
            continue;
        line.replace(linkRe, QStringLiteral("\\1"));
        line.remove(urlRe);
        line.remove(headingRe);
        line.remove(emphasisRe);
        line = line.trimmed();
        if (line.isEmpty())
            continue;
        if (line.startsWith(QStringLiteral("- ")) || line.startsWith(QStringLiteral("* ")))
            line = QStringLiteral("· ") + line.mid(2);
        else if (line.startsWith(QStringLiteral("+ ")))
            line = QStringLiteral("· ") + line.mid(2);
        out << line;
    }
    while (!out.isEmpty() && out.last().isEmpty())
        out.removeLast();

    QString result = out.join(QLatin1Char('\n')).trimmed();
    // 清洗后可能什么都不剩（例如只有一行 Full Changelog），这时给兜底文案
    if (result.isEmpty())
        return fallback;
    constexpr int kMaxNotes = 900;
    if (result.size() > kMaxNotes)
        result = result.left(kMaxNotes).trimmed() + QStringLiteral("…");
    return result;
}

UpdateChecker::UpdateChecker(QObject *parent)
    : QObject(parent), m_net(new QNetworkAccessManager(this))
{
}

QString UpdateChecker::currentVersion() const
{
    return QString::fromLatin1(FURUI_READER_VERSION);
}

QString UpdateChecker::assetSizeText() const
{
    return humanSize(m_assetSize);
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
    // 正文先清洗成弹窗能直接读的纯文本，避免把 Markdown 星号和长链接原样显示
    m_releaseNotes = cleanReleaseNotes(root.value(QStringLiteral("body")).toString());
    m_releaseUrl = root.value(QStringLiteral("html_url")).toString();

    // 按平台挑资产：Android 取 apk（优先 arm64），桌面按平台后缀 + 平台关键字挑
    const QJsonArray assets = root.value(QStringLiteral("assets")).toArray();
    QString url, name;
    qint64 size = 0;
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
            size = a.value(QStringLiteral("size")).toVariant().toLongLong();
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
            size = a.value(QStringLiteral("size")).toVariant().toLongLong();
        }
#endif
    }
    m_assetName = name;
    m_assetUrl = url;
    m_assetSize = size;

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

// 第一步：并行测速所有候选线路（Range 取 2KB 文件头，校验魔数 + 计时）；
// 第二步：按耗时排序后从最快的开始下载，失败则顺着队列逐条回退。
void UpdateChecker::download()
{
    if (!m_hasUpdate || m_assetUrl.isEmpty() || m_downloading)
        return;
    ++m_downloadGen;
    m_downloading = true;
    m_downloadQueue.clear();
    m_downloadIndex = 0;
    m_progress = 0;
    m_received = 0;
    m_total = 0;
    m_downloadedPath.clear();

    const QStringList candidates = downloadCandidates(m_assetUrl);
    m_statusText = candidates.size() > 1
        ? QStringLiteral("正在测速 %1 条下载线路…").arg(candidates.size())
        : QStringLiteral("开始下载 %1").arg(m_assetName);
    emit stateChanged();
    qInfo() << "更新下载测速:" << candidates.size() << "条线路";

    auto state = std::make_shared<ProbeState>();
    state->pending = candidates.size();
    const quint64 gen = m_downloadGen;
    for (const QString &url : candidates) {
        auto timer = std::make_shared<QElapsedTimer>();
        timer->start();
        auto head = std::make_shared<QByteArray>();
        QNetworkRequest req{QUrl(url)};
        req.setHeader(QNetworkRequest::UserAgentHeader,
                      QStringLiteral("FuruiReader/%1").arg(currentVersion()));
        req.setRawHeader("Range", "bytes=0-2047");
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::NoLessSafeRedirectPolicy);
        req.setTransferTimeout(kProbeTimeoutMs);
        QNetworkReply *reply = m_net->get(req);
        // 只留文件头：代理忽略 Range 时也不至于把整包拖下来
        connect(reply, &QNetworkReply::readyRead, this, [reply, head]() {
            if (head->size() < kProbeBytes)
                head->append(reply->read(kProbeBytes - head->size()));
            if (head->size() >= kProbeBytes)
                reply->abort();
        });
        connect(reply, &QNetworkReply::finished, this,
                [this, reply, url, timer, head, state, gen, candidates]() {
            const int code = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            const QNetworkReply::NetworkError err = reply->error();
            // 取满 2KB 后我们会主动 abort，这不算线路失败
            const bool networkOk = err == QNetworkReply::NoError
                                   || err == QNetworkReply::OperationCanceledError
                                   || err == QNetworkReply::RemoteHostClosedError;
            const bool valid = networkOk && (code == 200 || code == 206)
                               && looksLikePackage(*head);
            reply->deleteLater();
            if (gen != m_downloadGen)
                return; // 已被新一轮下载作废
            ProbeState::Candidate c;
            c.url = url;
            c.valid = valid;
            c.elapsedMs = timer->elapsed();
            state->results.append(c);
            qInfo() << "更新线路探测:" << url << (valid ? "可用" : "不可用")
                    << "status=" << code << c.elapsedMs << "ms";
            if (--state->pending > 0)
                return;

            QList<QPair<qint64, QString>> ranked;
            for (const ProbeState::Candidate &x : state->results) {
                if (x.valid)
                    ranked.append(qMakePair(x.elapsedMs, x.url));
            }
            std::sort(ranked.begin(), ranked.end(),
                      [](const QPair<qint64, QString> &a, const QPair<qint64, QString> &b) {
                          return a.first < b.first;
                      });
            for (const QPair<qint64, QString> &x : ranked) {
                if (!m_downloadQueue.contains(x.second))
                    m_downloadQueue << x.second;
            }
            // 全部探测失败（或全超时）：退回 GitHub 原链硬试一次
            if (m_downloadQueue.isEmpty())
                m_downloadQueue << candidates.first();
            qInfo() << "更新下载线路顺序:" << m_downloadQueue;
            m_downloadIndex = 0;
            startDownload(m_downloadQueue.first(), gen);
        });
    }
}

void UpdateChecker::startDownload(const QString &urlString, quint64 gen)
{
    if (gen != m_downloadGen)
        return;
    const QUrl url(urlString);
    if (!url.isValid() || url.scheme() != QLatin1String("https")) {
        m_downloading = false;
        m_progress = 0;
        setStatus(QStringLiteral("未找到可用的下载线路"));
        return;
    }
    const QString dir = Settings::dataDir() + QStringLiteral("/updates");
    QDir().mkpath(dir);
    const QString path = dir + QLatin1Char('/') + m_assetName;
    QFile::remove(path);

    m_file = new QFile(path, this);
    if (!m_file->open(QIODevice::WriteOnly)) {
        qWarning() << "无法创建更新文件:" << path;
        delete m_file;
        m_file = nullptr;
        m_downloading = false;
        m_progress = 0;
        setStatus(QStringLiteral("无法创建更新文件：%1").arg(path));
        return;
    }
    m_received = 0;
    m_total = 0;
    m_statusText = m_downloadQueue.size() > 1
        ? QStringLiteral("线路 %1/%2 下载中 · %3")
              .arg(m_downloadIndex + 1)
              .arg(m_downloadQueue.size())
              .arg(m_assetName)
        : QStringLiteral("正在下载 %1").arg(m_assetName);
    emit stateChanged();
    qInfo() << "更新下载:" << urlString;

    QNetworkRequest req{url};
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
    const QNetworkReply::NetworkError err = reply->error();
    const QUrl url = reply->url();
    const QString path = m_file ? m_file->fileName() : QString();
    if (m_file) {
        m_file->close();
        m_file->deleteLater();
        m_file = nullptr;
    }
    reply->deleteLater();
    if (err != QNetworkReply::NoError || path.isEmpty() || !QFileInfo(path).size()) {
        qWarning() << "更新线路下载失败:" << err << url;
        if (!path.isEmpty())
            QFile::remove(path);
        // 顺着测速排好的队列回退到下一条线路
        if (m_downloadIndex + 1 < m_downloadQueue.size()) {
            ++m_downloadIndex;
            m_progress = 0;
            startDownload(m_downloadQueue.at(m_downloadIndex), m_downloadGen);
            return;
        }
        m_downloading = false;
        m_progress = 0;
        setStatus(QStringLiteral("下载失败，请检查网络后重试"));
        return;
    }
    m_downloading = false;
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
