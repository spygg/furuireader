#include "Types.h"

QVariantMap Book::toMap() const
{
    QVariantMap m;
    m.insert(QStringLiteral("bookUrl"), url);
    m.insert(QStringLiteral("tocUrl"), tocUrl);
    m.insert(QStringLiteral("origin"), origin);
    m.insert(QStringLiteral("originName"), originName);
    m.insert(QStringLiteral("name"), name);
    m.insert(QStringLiteral("author"), author);
    m.insert(QStringLiteral("kind"), kind);
    m.insert(QStringLiteral("coverUrl"), coverUrl);
    m.insert(QStringLiteral("intro"), intro);
    m.insert(QStringLiteral("charset"), charset);
    m.insert(QStringLiteral("customTag"), customTag);
    m.insert(QStringLiteral("customCoverUrl"), customCoverUrl);
    m.insert(QStringLiteral("customIntro"), customIntro);
    m.insert(QStringLiteral("latestChapterTitle"), latestChapterTitle);
    m.insert(QStringLiteral("durChapterTitle"), durChapterTitle);
    m.insert(QStringLiteral("variable"), variable);
    m.insert(QStringLiteral("type"), type);
    m.insert(QStringLiteral("group"), group);
    m.insert(QStringLiteral("totalChapterNum"), totalChapterNum);
    m.insert(QStringLiteral("durChapterIndex"), durChapterIndex);
    m.insert(QStringLiteral("durChapterPos"), durChapterPos);
    m.insert(QStringLiteral("durChapterTime"), durChapterTime);
    m.insert(QStringLiteral("latestChapterTime"), latestChapterTime);
    m.insert(QStringLiteral("order"), order);
    m.insert(QStringLiteral("canUpdate"), canUpdate);
    return m;
}

Book Book::fromMap(const QVariantMap &m)
{
    Book b;
    b.url = m.value(QStringLiteral("bookUrl")).toString();
    b.tocUrl = m.value(QStringLiteral("tocUrl")).toString();
    b.origin = m.value(QStringLiteral("origin")).toString();
    b.originName = m.value(QStringLiteral("originName")).toString();
    b.name = m.value(QStringLiteral("name")).toString();
    b.author = m.value(QStringLiteral("author")).toString();
    b.kind = m.value(QStringLiteral("kind")).toString();
    b.coverUrl = m.value(QStringLiteral("coverUrl")).toString();
    b.intro = m.value(QStringLiteral("intro")).toString();
    b.charset = m.value(QStringLiteral("charset")).toString();
    b.customTag = m.value(QStringLiteral("customTag")).toString();
    b.customCoverUrl = m.value(QStringLiteral("customCoverUrl")).toString();
    b.customIntro = m.value(QStringLiteral("customIntro")).toString();
    b.latestChapterTitle = m.value(QStringLiteral("latestChapterTitle")).toString();
    b.durChapterTitle = m.value(QStringLiteral("durChapterTitle")).toString();
    b.variable = m.value(QStringLiteral("variable")).toString();
    b.type = m.value(QStringLiteral("type")).toInt();
    b.group = m.value(QStringLiteral("group")).toInt();
    b.totalChapterNum = m.value(QStringLiteral("totalChapterNum")).toInt();
    b.durChapterIndex = m.value(QStringLiteral("durChapterIndex")).toInt();
    b.durChapterPos = m.value(QStringLiteral("durChapterPos")).toInt();
    b.durChapterTime = static_cast<qint64>(m.value(QStringLiteral("durChapterTime")).toLongLong());
    b.latestChapterTime = static_cast<qint64>(m.value(QStringLiteral("latestChapterTime")).toLongLong());
    b.order = m.value(QStringLiteral("order")).toInt();
    b.canUpdate = m.value(QStringLiteral("canUpdate"), true).toBool();
    b.inShelf = true;
    return b;
}

QVariantMap Chapter::toMap() const
{
    QVariantMap m;
    m.insert(QStringLiteral("url"), url);
    m.insert(QStringLiteral("title"), title);
    m.insert(QStringLiteral("baseUrl"), baseUrl);
    m.insert(QStringLiteral("bookUrl"), bookUrl);
    m.insert(QStringLiteral("index"), index);
    m.insert(QStringLiteral("isVolume"), isVolume);
    m.insert(QStringLiteral("isVip"), isVip);
    m.insert(QStringLiteral("start"), start);
    m.insert(QStringLiteral("end"), end);
    return m;
}

Chapter Chapter::fromMap(const QVariantMap &m)
{
    Chapter c;
    c.url = m.value(QStringLiteral("url")).toString();
    c.title = m.value(QStringLiteral("title")).toString();
    c.baseUrl = m.value(QStringLiteral("baseUrl")).toString();
    c.bookUrl = m.value(QStringLiteral("bookUrl")).toString();
    c.index = m.value(QStringLiteral("index")).toInt();
    c.isVolume = m.value(QStringLiteral("isVolume")).toBool();
    c.isVip = m.value(QStringLiteral("isVip")).toBool();
    c.start = static_cast<qint64>(m.value(QStringLiteral("start")).toLongLong());
    c.end = static_cast<qint64>(m.value(QStringLiteral("end")).toLongLong());
    return c;
}

QVariantMap RssArticle::toMap() const
{
    QVariantMap m;
    m.insert(QStringLiteral("origin"), origin);
    m.insert(QStringLiteral("sort"), sort);
    m.insert(QStringLiteral("title"), title);
    m.insert(QStringLiteral("pubDate"), pubDate);
    m.insert(QStringLiteral("link"), link);
    m.insert(QStringLiteral("content"), content);
    m.insert(QStringLiteral("image"), image);
    m.insert(QStringLiteral("variable"), variable);
    m.insert(QStringLiteral("read"), read);
    m.insert(QStringLiteral("starred"), starred);
    return m;
}

RssArticle RssArticle::fromMap(const QVariantMap &m)
{
    RssArticle a;
    a.origin = m.value(QStringLiteral("origin")).toString();
    a.sort = m.value(QStringLiteral("sort")).toString();
    a.title = m.value(QStringLiteral("title")).toString();
    a.pubDate = m.value(QStringLiteral("pubDate")).toString();
    a.link = m.value(QStringLiteral("link")).toString();
    a.content = m.value(QStringLiteral("content")).toString();
    a.image = m.value(QStringLiteral("image")).toString();
    a.variable = m.value(QStringLiteral("variable")).toString();
    a.read = m.value(QStringLiteral("read")).toBool();
    a.starred = m.value(QStringLiteral("starred")).toBool();
    return a;
}

QVariantMap ReadingStat::toMap() const
{
    QVariantMap m;
    m.insert(QStringLiteral("bookUrl"), url);
    m.insert(QStringLiteral("name"), name);
    m.insert(QStringLiteral("seconds"), seconds);
    m.insert(QStringLiteral("lastRead"), lastRead);
    return m;
}

ReadingStat ReadingStat::fromMap(const QVariantMap &m)
{
    ReadingStat s;
    s.url = m.value(QStringLiteral("bookUrl")).toString();
    s.name = m.value(QStringLiteral("name")).toString();
    s.seconds = static_cast<qint64>(m.value(QStringLiteral("seconds")).toLongLong());
    s.lastRead = static_cast<qint64>(m.value(QStringLiteral("lastRead")).toLongLong());
    return s;
}
