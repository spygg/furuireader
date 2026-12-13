#pragma once
// 与 legado 实体字段对齐的数据结构。
// 键名沿用 legado 的 Room 列名，方便日后直接导入阅读数据库 / 书源 JSON。
#include <QVariantMap>
#include <QVector>

struct Book {
    QString url;               // bookUrl，本地书为完整文件路径
    QString tocUrl;
    QString origin;            // 书源 bookSourceUrl；本地书为 loc_book
    QString originName;
    QString name;
    QString author;
    QString kind;
    QString coverUrl;
    QString intro;
    QString charset;
    QString customTag;
    QString customCoverUrl;
    QString customIntro;
    QString latestChapterTitle;
    QString durChapterTitle;
    QString variable;
    int type = 0;              // 0 文本 / 1 音频 / 2 图片
    int group = 0;
    int totalChapterNum = 0;
    int durChapterIndex = 0;
    int durChapterPos = 0;     // 阅读位置：本章滚动百分比 0..100
    qint64 durChapterTime = 0;
    qint64 latestChapterTime = 0;
    int order = 0;
    bool canUpdate = true;
    bool inShelf = false;      // 运行期标记，非持久化字段

    QVariantMap toMap() const;
    static Book fromMap(const QVariantMap &m);
    QString displayCover() const { return customCoverUrl.isEmpty() ? coverUrl : customCoverUrl; }
    QString displayIntro() const { return customIntro.isEmpty() ? intro : customIntro; }
};

struct Chapter {
    QString url;
    QString title;
    QString baseUrl;
    QString bookUrl;
    int index = 0;
    bool isVolume = false;
    bool isVip = false;
    qint64 start = 0;   // 本地书：正文字节/字符区间
    qint64 end = 0;

    QVariantMap toMap() const;
    static Chapter fromMap(const QVariantMap &m);
};

// 书源整体保留 legado 原始 JSON（rule 内字段由规则引擎按需读取），
// 这样导入 / 导出与社区书源完全同构。
struct BookSource {
    QVariantMap raw;

    QString url() const { return raw.value(QStringLiteral("bookSourceUrl")).toString(); }
    QString name() const { return raw.value(QStringLiteral("bookSourceName")).toString(); }
    QString group() const { return raw.value(QStringLiteral("bookSourceGroup")).toString(); }
    int type() const { return raw.value(QStringLiteral("bookSourceType")).toInt(); }
    bool enabled() const { return raw.value(QStringLiteral("enabled"), true).toBool(); }
    void setEnabled(bool v) { raw.insert(QStringLiteral("enabled"), v); }

    QString header() const { return raw.value(QStringLiteral("header")).toString(); }
    QString searchUrl() const { return raw.value(QStringLiteral("searchUrl")).toString(); }
    // 登录（legado BookSource 同构字段）：loginUrl 为登录页地址，cookie 为用户登录后保存的凭据。
    QString loginUrl() const { return raw.value(QStringLiteral("loginUrl")).toString(); }
    QString cookie() const { return raw.value(QStringLiteral("cookie")).toString(); }
    void setCookie(const QString &v) { raw.insert(QStringLiteral("cookie"), v); }
    QVariantMap rule(const QString &key) const
    {
        return raw.value(QStringLiteral("rule") + key).toMap();
    }
    static BookSource fromMap(const QVariantMap &m) { return BookSource{m}; }
};

// RSS 订阅源（对应 legado RssSource），规则字段为平铺字符串。
struct RssSource {
    QVariantMap raw;

    QString url() const { return raw.value(QStringLiteral("sourceUrl")).toString(); }
    QString name() const { return raw.value(QStringLiteral("sourceName")).toString(); }
    QString group() const { return raw.value(QStringLiteral("sourceGroup")).toString(); }
    bool enabled() const { return raw.value(QStringLiteral("enabled"), true).toBool(); }
    void setEnabled(bool v) { raw.insert(QStringLiteral("enabled"), v); }
    QString header() const { return raw.value(QStringLiteral("header")).toString(); }
    QString sortUrl() const { return raw.value(QStringLiteral("sortUrl")).toString(); }
    QString singleUrl() const { return raw.value(QStringLiteral("singleUrl")).toString(); }
    QString rule(const QString &key) const
    {
        return raw.value(QStringLiteral("rule") + key).toString();
    }
    static RssSource fromMap(const QVariantMap &m) { return RssSource{m}; }
};

// 订阅文章（对应 legado RssArticle）。
struct RssArticle {
    QString origin;    // 所属订阅源 sourceUrl
    QString sort;      // 分类
    QString title;
    QString pubDate;
    QString link;
    QString content;
    QString image;
    QString variable;
    bool read = false;
    bool starred = false;

    QVariantMap toMap() const;
    static RssArticle fromMap(const QVariantMap &m);
};

// 阅读记录（对应 legado ReadRecord）：按书累计阅读时长与最后阅读时间。
struct ReadingStat {
    QString url;
    QString name;
    qint64 seconds = 0;
    qint64 lastRead = 0;

    QVariantMap toMap() const;
    static ReadingStat fromMap(const QVariantMap &m);
};
