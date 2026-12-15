#include "ShidianClient.h"
#include "ChineseConverter.h"
#include "HttpClient.h"

#include <QDateTime>
#include <QDebug>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QPointer>
#include <QTimer>
#include <algorithm>

#ifdef Q_OS_ANDROID
#include <QJniObject>
#endif

namespace {

const char *kApiBase = "https://www.shidianguji.com";
const char *kBrowserUa =
    "Mozilla/5.0 (Linux; Android 13; Pixel 7) AppleWebKit/537.36 "
    "(KHTML, like Gecko) Chrome/120.0.0.0 Mobile Safari/537.36";

QString authorsText(const QJsonArray &authors)
{
    QStringList names;
    for (const QJsonValue &v : authors) {
        const QJsonObject o = v.toObject();
        QString n = o.value(QStringLiteral("persName")).toString().trimmed();
        if (n.isEmpty())
            n = o.value(QStringLiteral("orgName")).toString().trimmed();
        if (n.isEmpty())
            continue;
        n = ChineseConverter::t2s(n);
        if (!names.contains(n))
            names << n;
    }
    return names.join(QStringLiteral("、"));
}

// bookInfo 的 abstract 是字符串；搜索结果的 abstract 是 [{lines:[{content}]}]
QString abstractText(const QJsonValue &val)
{
    if (val.isString())
        return ChineseConverter::t2s(val.toString()).trimmed();
    if (val.isArray()) {
        QStringList blocks;
        for (const QJsonValue &bv : val.toArray()) {
            const QJsonArray lines = bv.toObject().value(QStringLiteral("lines")).toArray();
            QString line;
            for (const QJsonValue &lv : lines)
                line += lv.toObject().value(QStringLiteral("content")).toString();
            line = line.trimmed();
            if (!line.isEmpty())
                blocks << ChineseConverter::t2s(line);
        }
        return blocks.join(QStringLiteral("\n"));
    }
    return QString();
}

QString coverUrlOf(const QJsonObject &o, bool preferAppCover)
{
    if (preferAppCover) {
        const QJsonObject appCover = o.value(QStringLiteral("appCover")).toObject();
        QString u = appCover.value(QStringLiteral("webpUrl")).toString();
        if (!u.isEmpty())
            return u;
        u = appCover.value(QStringLiteral("pngUrl")).toString();
        if (!u.isEmpty())
            return u;
    }
    const QJsonObject cover = o.value(QStringLiteral("cover")).toObject();
    QString u = cover.value(QStringLiteral("webpUrl")).toString();
    if (!u.isEmpty())
        return u;
    u = cover.value(QStringLiteral("pngUrl")).toString();
    if (!u.isEmpty())
        return u;
    const QJsonValue cv = o.value(QStringLiteral("coverUrl"));
    if (cv.isString())
        return cv.toString();
    if (cv.isArray()) {
        const QJsonArray arr = cv.toArray();
        if (!arr.isEmpty())
            return arr.first().toString();
    }
    return QString();
}

QString editionIntro(const QJsonObject &o)
{
    QStringList lines;
    const QJsonValue ed = o.value(QStringLiteral("edition"));
    QString edition;
    if (ed.isString())
        edition = ed.toString();
    else if (ed.isObject())
        edition = ed.toObject().value(QStringLiteral("edition")).toString();
    edition = ChineseConverter::t2s(edition).trimmed();
    if (!edition.isEmpty())
        lines << QStringLiteral("版本：") + edition;
    const QJsonObject pub = o.value(QStringLiteral("publicationStmt")).toObject();
    QString distributor = pub.value(QStringLiteral("distributor")).toString();
    if (distributor.isEmpty())
        distributor = o.value(QStringLiteral("distributor")).toString();
    distributor = ChineseConverter::t2s(distributor).trimmed();
    if (!distributor.isEmpty())
        lines << QStringLiteral("来源：") + distributor;
    return lines.join(QStringLiteral("\n"));
}

// 统一解析接口响应：成功时回调 data 对象；失败时返回错误描述并标记是否值得重试
// （空响应 / 31000 / 40001 多为站点安全校验未就绪，可刷新页面后重试）。
void deliverResponse(const QByteArray &rawBody, int httpStatus, const QString &netError,
                     const std::function<void(const QJsonObject &, const QString &)> &cb,
                     QString *errorOut, bool *retryableOut)
{
    if (errorOut)
        errorOut->clear();
    if (retryableOut)
        *retryableOut = false;
    if (!netError.isEmpty()) {
        if (errorOut)
            *errorOut = QStringLiteral("网络请求失败：") + netError;
        return;
    }
    if (httpStatus < 200 || httpStatus >= 300) {
        if (errorOut)
            *errorOut = QStringLiteral("识典古籍接口 HTTP %1").arg(httpStatus);
        return;
    }
    const QByteArray trimmed = rawBody.trimmed();
    if (trimmed.isEmpty()) {
        if (errorOut)
            *errorOut = QStringLiteral("识典古籍接口返回空响应（可能触发访问验证，请稍后重试）");
        if (retryableOut)
            *retryableOut = true;
        return;
    }
    QJsonParseError perr;
    const QJsonDocument doc = QJsonDocument::fromJson(trimmed, &perr);
    if (perr.error != QJsonParseError::NoError || !doc.isObject()) {
        if (errorOut)
            *errorOut = QStringLiteral("识典古籍返回数据解析失败");
        if (retryableOut)
            *retryableOut = true;
        return;
    }
    const QJsonObject root = doc.object();
    const int code = root.value(QStringLiteral("errorCode")).toInt(0);
    if (code != 0) {
        const QString msg = root.value(QStringLiteral("errorMsg")).toString();
        if (errorOut) {
            *errorOut = msg.isEmpty()
                ? QStringLiteral("识典古籍接口错误（%1）").arg(code)
                : QStringLiteral("识典古籍接口错误（%1）：%2").arg(code).arg(msg);
        }
        if (retryableOut)
            *retryableOut = (code == 31000 || code == 40001);
        return;
    }
    const QJsonValue dataVal = root.value(QStringLiteral("data"));
    const QJsonObject data = dataVal.isObject() ? dataVal.toObject() : root;
    cb(data, QString());
}

struct ParagraphBlock {
    int order = 0;
    QString text;
};

} // namespace

ShidianClient::ShidianClient(QObject *parent)
    : QObject(parent)
{
    m_pollTimer = new QTimer(this);
    m_pollTimer->setInterval(80);
    connect(m_pollTimer, &QTimer::timeout, this, &ShidianClient::pollPending);
}

ShidianClient::~ShidianClient() = default;

QString ShidianClient::origin() { return QStringLiteral("shidianguji"); }
QString ShidianClient::originName() { return QStringLiteral("识典古籍"); }

bool ShidianClient::isShidianOrigin(const QString &origin)
{
    return origin == QStringLiteral("shidianguji");
}

QString ShidianClient::bookUrl(const QString &bookId)
{
    return QStringLiteral("https://www.shidianguji.com/book/") + bookId;
}

QString ShidianClient::bookIdFromUrl(const QString &url)
{
    QString u = url.trimmed();
    if (u.isEmpty())
        return QString();
    const int q = u.indexOf(QLatin1Char('?'));
    if (q >= 0)
        u = u.left(q);
    const int marker = u.lastIndexOf(QStringLiteral("/book/"));
    if (marker >= 0)
        u = u.mid(marker + 6);
    while (u.endsWith(QLatin1Char('/')))
        u.chop(1);
    const int slash = u.lastIndexOf(QLatin1Char('/'));
    if (slash >= 0)
        u = u.mid(slash + 1);
    return u;
}

void ShidianClient::prewarm()
{
#ifdef Q_OS_ANDROID
    QJniObject::callStaticMethod<void>("cn/furui/reader/ShidianBridge", "prewarm", "()V");
#endif
}

void ShidianClient::requestApi(const QString &method, const QString &path,
                               const QJsonObject &body, ApiCallback cb, int retry)
{
#ifdef Q_OS_ANDROID
    static int s_nextId = 0;
    const int id = ++s_nextId;
    Pending p;
    p.cb = cb;
    p.method = method;
    p.path = path;
    p.body = body;
    p.createdAt = QDateTime::currentMSecsSinceEpoch();
    p.retry = retry;
    m_pending.insert(id, p);

    const QString bodyStr = body.isEmpty()
        ? QString()
        : QString::fromUtf8(QJsonDocument(body).toJson(QJsonDocument::Compact));
    QJniObject jmethod = QJniObject::fromString(method);
    QJniObject jpath = QJniObject::fromString(path);
    QJniObject jbody = QJniObject::fromString(bodyStr);
    const jboolean ok = QJniObject::callStaticMethod<jboolean>(
        "cn/furui/reader/ShidianBridge", "request",
        "(ILjava/lang/String;Ljava/lang/String;Ljava/lang/String;)Z",
        jint(id), jmethod.object<jstring>(), jpath.object<jstring>(),
        jbody.object<jstring>());
    if (ok != JNI_TRUE) {
        m_pending.remove(id);
        if (cb)
            cb(QJsonObject(), QStringLiteral("无法启动识典古籍请求组件"));
        return;
    }
    if (!m_pollTimer->isActive())
        m_pollTimer->start();
    qWarning("[shidian] request id=%d %s %s retry=%d", id, qPrintable(method),
             qPrintable(path), retry);
#else
    Q_UNUSED(retry)
    RequestSpec spec;
    spec.url = QString::fromLatin1(kApiBase) + path;
    spec.method = method;
    spec.headers.insert(QStringLiteral("accept"), QStringLiteral("application/json"));
    spec.headers.insert(QStringLiteral("Client-Type"), QStringLiteral("web"));
    spec.headers.insert(QStringLiteral("x-scm-version"), QStringLiteral("1.0.1.3086"));
    spec.headers.insert(QStringLiteral("User-Agent"), QString::fromLatin1(kBrowserUa));
    if (method == QStringLiteral("POST")) {
        spec.headers.insert(QStringLiteral("Content-Type"), QStringLiteral("application/json"));
        spec.body = QJsonDocument(body).toJson(QJsonDocument::Compact);
    }
    HttpClient::instance()->requestAsync(spec, [cb](const QByteArray &data, const QString &error,
                                                    int status) {
        QString err;
        deliverResponse(data, status, error, cb, &err, nullptr);
        if (!err.isEmpty() && cb)
            cb(QJsonObject(), err);
    }, 30000);
#endif
}

void ShidianClient::pollPending()
{
    if (m_pending.isEmpty()) {
        m_pollTimer->stop();
        return;
    }
    const QList<int> ids = m_pending.keys();
    for (int id : ids) {
        if (!m_pending.contains(id))
            continue;
#ifdef Q_OS_ANDROID
        QJniObject out = QJniObject::callStaticObjectMethod(
            "cn/furui/reader/ShidianBridge", "pollResult",
            "(I)Ljava/lang/String;", jint(id));
        const QString payload = out.isValid() ? out.toString() : QString();
        if (!payload.isEmpty()) {
            resolvePending(id, payload);
            continue;
        }
#endif
        const Pending &p = m_pending.value(id);
        if (QDateTime::currentMSecsSinceEpoch() - p.createdAt > 40000) {
            Pending timedOut = m_pending.take(id);
            if (timedOut.cb)
                timedOut.cb(QJsonObject(), QStringLiteral("识典古籍请求超时"));
        }
    }
    if (m_pending.isEmpty())
        m_pollTimer->stop();
}

void ShidianClient::resolvePending(int id, const QString &payload)
{
    if (!m_pending.contains(id))
        return;
    const Pending p = m_pending.take(id);

    QJsonParseError perr;
    const QJsonDocument wdoc = QJsonDocument::fromJson(payload.toUtf8(), &perr);
    if (!wdoc.isObject()) {
        if (p.cb)
            p.cb(QJsonObject(), QStringLiteral("识典古籍返回数据异常"));
        return;
    }
    const QJsonObject w = wdoc.object();
    const int status = w.value(QStringLiteral("status")).toInt();
    const QString jsError = w.value(QStringLiteral("error")).toString();
    const QString body = w.value(QStringLiteral("body")).toString();
    QString err;
    bool retryable = false;
    if (status < 200 || status >= 300) {
        if (status <= 0)
            err = QStringLiteral("网络请求失败：") + (jsError.isEmpty() ? QStringLiteral("fetch 失败") : jsError);
        else
            err = QStringLiteral("识典古籍接口 HTTP %1").arg(status);
        retryable = (status <= 0);
    } else {
        deliverResponse(body.toUtf8(), status, QString(), p.cb, &err, &retryable);
        if (err.isEmpty())
            return;
    }
    if (retryable && p.retry < 1) {
        qWarning("[shidian] retry id=%d %s %s after reload (%s)", id, qPrintable(p.method),
                 qPrintable(p.path), qPrintable(err));
#ifdef Q_OS_ANDROID
        QJniObject::callStaticMethod<void>("cn/furui/reader/ShidianBridge", "reload", "()V");
#endif
        QPointer<ShidianClient> self(this);
        QTimer::singleShot(2600, this, [self, p]() {
            if (!self)
                return;
            self->requestApi(p.method, p.path, p.body, p.cb, p.retry + 1);
        });
        return;
    }
    if (p.cb)
        p.cb(QJsonObject(), err);
}

void ShidianClient::fetchRecommend(ApiCallback cb)
{
    requestApi(QStringLiteral("GET"),
               QStringLiteral("/api/ancientlib/read/get/recommend/"),
               QJsonObject(), cb, 0);
}

void ShidianClient::fetchSearch(const QString &query, int pageNum, const QString &searchId,
                                ApiCallback cb)
{
    QJsonObject body;
    body.insert(QStringLiteral("queryText"), query);
    body.insert(QStringLiteral("bookName"), QJsonArray());
    body.insert(QStringLiteral("author"), QJsonArray());
    body.insert(QStringLiteral("traditionalCategory"), QJsonArray());
    body.insert(QStringLiteral("dynastyCategory"), QJsonArray());
    body.insert(QStringLiteral("pageNum"), pageNum);
    body.insert(QStringLiteral("pageSize"), 10);
    body.insert(QStringLiteral("searchId"), searchId);
    body.insert(QStringLiteral("useAccurateSearch"), false);
    body.insert(QStringLiteral("sortField"), 0);
    body.insert(QStringLiteral("sortOrder"), 0);
    body.insert(QStringLiteral("isWebpSupported"), true);
    body.insert(QStringLiteral("coverResizeWidth"), 120);
    body.insert(QStringLiteral("coverQvalue"), 75);
    body.insert(QStringLiteral("modernCategory"), QJsonArray());
    requestApi(QStringLiteral("POST"),
               QStringLiteral("/api/ancientlib/read/search/book/v1"), body, cb, 0);
}

void ShidianClient::fetchBookInfo(const QString &bookId, ApiCallback cb)
{
    QJsonObject pagination;
    pagination.insert(QStringLiteral("pageSize"), 8000);
    pagination.insert(QStringLiteral("currentPage"), 0);
    QJsonObject body;
    body.insert(QStringLiteral("bookId"), bookId);
    body.insert(QStringLiteral("isWebpSupported"), true);
    body.insert(QStringLiteral("coverResizeWidth"), 160);
    body.insert(QStringLiteral("coverQvalue"), 75);
    body.insert(QStringLiteral("flatCatalog"), true);
    body.insert(QStringLiteral("catalogPagination"), pagination);
    body.insert(QStringLiteral("needCatalog"), true);
    requestApi(QStringLiteral("POST"),
               QStringLiteral("/api/ancientlib/read/reader-book/get/v2"), body, cb, 0);
}

void ShidianClient::fetchChapterText(const QString &bookId, const QString &chapterId,
                                     TextCallback cb)
{
    fetchParagraphPage(bookId, chapterId, 0,
                       QSharedPointer<QStringList>(new QStringList()),
                       QSharedPointer<int>(new int(0)), cb);
}

void ShidianClient::fetchParagraphPage(const QString &bookId, const QString &chapterId, int page,
                                       QSharedPointer<QStringList> parts,
                                       QSharedPointer<int> count, TextCallback cb)
{
    QJsonObject pagination;
    pagination.insert(QStringLiteral("pageSize"), 100);
    pagination.insert(QStringLiteral("currentPage"), page);
    QJsonObject body;
    body.insert(QStringLiteral("bookId"), bookId);
    body.insert(QStringLiteral("chapterId"), chapterId);
    body.insert(QStringLiteral("paragraphId"), QString());
    body.insert(QStringLiteral("pagination"), pagination);
    body.insert(QStringLiteral("forwardParaNum"), 10);
    body.insert(QStringLiteral("needCheckVersion"), false);
    body.insert(QStringLiteral("isWebpSupported"), true);
    body.insert(QStringLiteral("charPicResizeWidth"), 40);
    body.insert(QStringLiteral("charPicQvalue"), 75);
    body.insert(QStringLiteral("figureResizeWidth"), 750);
    body.insert(QStringLiteral("figureQvalue"), 75);
    body.insert(QStringLiteral("translateLanguage"), 0);
    body.insert(QStringLiteral("omitContent"), false);
    body.insert(QStringLiteral("omitTranslate"), false);
    body.insert(QStringLiteral("needPinYin"), true);
    body.insert(QStringLiteral("requestMode"), 1);
    body.insert(QStringLiteral("bookVersion"), 0);
    body.insert(QStringLiteral("preloadType"), 2);

    QPointer<ShidianClient> self(this);
    requestApi(QStringLiteral("POST"),
               QStringLiteral("/api/ancientlib/read/book/paragraphs/v3/"), body,
               [self, bookId, chapterId, page, parts, count, cb](
                   const QJsonObject &data, const QString &error) {
        if (!self)
            return;
        if (!error.isEmpty()) {
            if (cb)
                cb(QString(), error);
            return;
        }
        const QJsonArray arr = data.value(QStringLiteral("paragraphData")).toArray();
        const QString pageText = extractParagraphText(data);
        if (!pageText.isEmpty())
            parts->append(pageText);
        *count += arr.size();
        const int total = data.value(QStringLiteral("totalParaNum")).toInt(-1);
        const bool finished = arr.isEmpty()
            || (total >= 0 && *count >= total)
            || arr.size() < 100
            || page >= 200;
        if (!finished) {
            self->fetchParagraphPage(bookId, chapterId, page + 1, parts, count, cb);
            return;
        }
        if (cb)
            cb(parts->join(QStringLiteral("\n")), QString());
    }, 0);
}

Book ShidianClient::parseRecommendBook(const QJsonObject &o)
{
    Book b;
    const QString bookId = o.value(QStringLiteral("bookId")).toString().trimmed();
    b.url = bookUrl(bookId);
    b.tocUrl = b.url;
    b.origin = origin();
    b.originName = originName();
    b.name = ChineseConverter::t2s(o.value(QStringLiteral("bookName")).toString()).trimmed();
    b.author = authorsText(o.value(QStringLiteral("authorList")).toArray());
    b.kind = ChineseConverter::t2s(o.value(QStringLiteral("dynastyCategoryName")).toString()).trimmed();
    b.coverUrl = coverUrlOf(o, true);
    b.intro = editionIntro(o);
    b.type = 0;
    return b;
}

Book ShidianClient::parseSearchBook(const QJsonObject &o)
{
    Book b;
    const QString bookId = o.value(QStringLiteral("bookId")).toString().trimmed();
    b.url = bookUrl(bookId);
    b.tocUrl = b.url;
    b.origin = origin();
    b.originName = originName();
    b.name = ChineseConverter::t2s(o.value(QStringLiteral("bookName")).toString()).trimmed();
    b.author = authorsText(o.value(QStringLiteral("authors")).toArray());
    b.kind = ChineseConverter::t2s(o.value(QStringLiteral("dynastyCategoryName")).toString()).trimmed();
    b.coverUrl = coverUrlOf(o, false);
    b.intro = abstractText(o.value(QStringLiteral("abstract")));
    if (b.intro.isEmpty())
        b.intro = editionIntro(o);
    b.type = 0;
    return b;
}

void ShidianClient::applyBookInfo(Book &book, const QJsonObject &bookInfo)
{
    if (bookInfo.isEmpty())
        return;
    const QString name = ChineseConverter::t2s(
        bookInfo.value(QStringLiteral("bookName")).toString()).trimmed();
    if (!name.isEmpty())
        book.name = name;
    QJsonArray authors = bookInfo.value(QStringLiteral("authorList")).toArray();
    if (authors.isEmpty())
        authors = bookInfo.value(QStringLiteral("authors")).toArray();
    const QString author = authorsText(authors);
    if (!author.isEmpty())
        book.author = author;
    const QString kind = ChineseConverter::t2s(
        bookInfo.value(QStringLiteral("dynastyCategoryName")).toString()).trimmed();
    if (!kind.isEmpty())
        book.kind = kind;
    const QString cover = coverUrlOf(bookInfo, false);
    if (!cover.isEmpty())
        book.coverUrl = cover;
    QString intro = abstractText(bookInfo.value(QStringLiteral("abstract")));
    if (intro.isEmpty())
        intro = editionIntro(bookInfo);
    if (!intro.isEmpty())
        book.intro = intro;
    book.origin = origin();
    book.originName = originName();
    book.type = 0;
}

QVector<Chapter> ShidianClient::parseCatalog(const QJsonObject &bookInfo, const Book &book)
{
    QVector<Chapter> out;
    const QJsonArray chapters = bookInfo.value(QStringLiteral("catalog")).toObject()
                                    .value(QStringLiteral("chapters")).toArray();
    if (chapters.isEmpty())
        return out;
    const QString bookId = bookIdFromUrl(book.url);

    auto collect = [&out, &book, &bookId](const QJsonArray &arr, bool requireMain,
                                          bool recurse) {
        std::function<void(const QJsonArray &)> walk = [&](const QJsonArray &list) {
            for (const QJsonValue &v : list) {
                const QJsonObject c = v.toObject();
                const QString chapterId = c.value(QStringLiteral("chapterId")).toString().trimmed();
                if (!chapterId.isEmpty()
                    && (!requireMain || c.value(QStringLiteral("hasMainContent")).toBool(true))) {
                    Chapter ch;
                    ch.bookUrl = book.url;
                    ch.url = chapterId;
                    ch.baseUrl = bookId;
                    ch.index = out.size();
                    ch.title = ChineseConverter::t2s(
                        c.value(QStringLiteral("strChapterName")).toString()).trimmed();
                    if (ch.title.isEmpty())
                        ch.title = QStringLiteral("第 %1 章").arg(out.size() + 1);
                    out.append(ch);
                }
                if (recurse) {
                    const QJsonArray subs = c.value(QStringLiteral("subChapters")).toArray();
                    if (!subs.isEmpty())
                        walk(subs);
                }
            }
        };
        walk(arr);
    };
    collect(chapters, true, true);
    if (out.isEmpty()) {
        out.clear();
        collect(chapters, false, true);
    }
    return out;
}

QString ShidianClient::extractParagraphText(const QJsonObject &data)
{
    QVector<ParagraphBlock> blocks;
    const QJsonArray arr = data.value(QStringLiteral("paragraphData")).toArray();
    blocks.reserve(arr.size());
    int seq = 0;
    for (const QJsonValue &pv : arr) {
        const QJsonObject item = pv.toObject();
        const QString contentStr = item.value(QStringLiteral("content")).toString();
        if (contentStr.trimmed().isEmpty())
            continue;
        QJsonParseError perr;
        const QJsonDocument cdoc = QJsonDocument::fromJson(contentStr.toUtf8(), &perr);
        if (perr.error != QJsonParseError::NoError || !cdoc.isObject())
            continue;
        const QJsonObject c = cdoc.object();
        const QJsonArray lines = c.value(QStringLiteral("content")).toObject()
                                     .value(QStringLiteral("lines")).toArray();
        QStringList titles, authors, mains, notes;
        for (const QJsonValue &lv : lines) {
            const QJsonObject lo = lv.toObject();
            const int lineType = lo.value(QStringLiteral("lineType")).toInt();
            const QString text = lo.value(QStringLiteral("content")).toString();
            if (text.trimmed().isEmpty())
                continue;
            if (lineType == 4)
                titles << text;
            else if (lineType == 7)
                authors << text;
            else if (lineType == 1)
                mains << text;
            else
                notes << text;
        }
        QStringList parts;
        if (!titles.isEmpty())
            parts << titles.join(QStringLiteral(" "));
        if (!authors.isEmpty())
            parts << authors.join(QString());
        if (!mains.isEmpty())
            parts << mains.join(QString());
        if (!notes.isEmpty())
            parts << notes.join(QString());
        if (parts.isEmpty())
            continue;
        ParagraphBlock b;
        b.order = c.value(QStringLiteral("inChapterOrder")).toInt(seq);
        b.text = ChineseConverter::t2s(parts.join(QStringLiteral("\n")));
        blocks.append(b);
        ++seq;
    }
    std::stable_sort(blocks.begin(), blocks.end(),
                     [](const ParagraphBlock &a, const ParagraphBlock &b) {
                         return a.order < b.order;
                     });
    QStringList out;
    out.reserve(blocks.size());
    for (const ParagraphBlock &b : blocks)
        out << b.text;
    return out.join(QStringLiteral("\n"));
}
