#include "JsonStore.h"
#include "Settings.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>

JsonStore::JsonStore()
{
    loadBooks();
    loadSources();
    loadRss();
    loadSearchHistory();
    loadReadStats();
    m_booksSaveTimer.setSingleShot(true);
    m_booksSaveTimer.setInterval(600);
    QObject::connect(&m_booksSaveTimer, &QTimer::timeout,
                     [] { JsonStore::instance()->saveBooks(); });
    if (QCoreApplication::instance()) {
        QObject::connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit,
                         [] { JsonStore::instance()->flushBooks(); });
    }
}

JsonStore *JsonStore::instance()
{
    static JsonStore *s = nullptr;
    if (!s)
        s = new JsonStore;
    return s;
}

static QJsonArray readArray(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return QJsonArray();
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    return doc.isArray() ? doc.array() : QJsonArray();
}

static void writeArray(const QString &path, const QJsonArray &array)
{
    QFile f(path);
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(QJsonDocument(array).toJson(QJsonDocument::Indented));
        f.close();
    }
}

void JsonStore::loadBooks()
{
    const QJsonArray arr = readArray(Settings::filePath(QStringLiteral("books.json")));
    for (const QJsonValue &v : arr)
        m_books.append(Book::fromMap(v.toObject().toVariantMap()));
}

void JsonStore::saveBooks()
{
    m_booksSaveTimer.stop();
    QJsonArray arr;
    for (const Book &b : m_books)
        arr.append(QJsonObject::fromVariantMap(b.toMap()));
    writeArray(Settings::filePath(QStringLiteral("books.json")), arr);
}

void JsonStore::scheduleSaveBooks()
{
    m_booksSaveTimer.start();
}

void JsonStore::flushBooks()
{
    if (m_booksSaveTimer.isActive())
        saveBooks();
}

Book *JsonStore::findBook(const QString &url)
{
    for (Book &b : m_books) {
        if (b.url == url)
            return &b;
    }
    return nullptr;
}

void JsonStore::upsertBook(const Book &book)
{
    if (Book *b = findBook(book.url)) {
        const int pos = b->durChapterPos;
        const int idx = b->durChapterIndex;
        *b = book;
        if (book.durChapterTime == 0) {
            b->durChapterPos = pos;
            b->durChapterIndex = idx;
        }
    } else {
        m_books.append(book);
    }
    scheduleSaveBooks();
}

void JsonStore::removeBook(const QString &url)
{
    for (int i = 0; i < m_books.size(); ++i) {
        if (m_books.at(i).url == url) {
            m_books.removeAt(i);
            scheduleSaveBooks();
            return;
        }
    }
}

void JsonStore::moveBookToFront(const QString &url)
{
    for (int i = 0; i < m_books.size(); ++i) {
        if (m_books.at(i).url == url) {
            if (i > 0)
                m_books.move(i, 0);
            saveBooks();
            return;
        }
    }
}

void JsonStore::loadSources()
{
    const QJsonArray arr = readArray(Settings::filePath(QStringLiteral("sources.json")));
    for (const QJsonValue &v : arr) {
        const QVariantMap m = v.toObject().toVariantMap();
        if (!m.value(QStringLiteral("bookSourceUrl")).toString().isEmpty())
            m_sources.append(BookSource::fromMap(m));
    }
}

void JsonStore::saveSources()
{
    QJsonArray arr;
    for (const BookSource &s : m_sources)
        arr.append(QJsonObject::fromVariantMap(s.raw));
    writeArray(Settings::filePath(QStringLiteral("sources.json")), arr);
}

QString JsonStore::sourcesJson() const
{
    QJsonArray arr;
    for (const BookSource &s : m_sources)
        arr.append(QJsonObject::fromVariantMap(s.raw));
    return QString::fromUtf8(QJsonDocument(arr).toJson(QJsonDocument::Indented));
}

void JsonStore::addSources(const QVector<BookSource> &list)
{
    // 批量导入：一次建立 URL 索引，O(existing + incoming) 而非逐源扫描；
    // 内存只发一次提交，saveSources() 只执行一次。
    QHash<QString, int> indexByUrl;
    indexByUrl.reserve(m_sources.size() + list.size());
    for (int i = 0; i < m_sources.size(); ++i) {
        const QString key = m_sources.at(i).url();
        if (!indexByUrl.contains(key))
            indexByUrl.insert(key, i);
    }
    m_sources.reserve(m_sources.size() + list.size());
    for (const BookSource &in : list) {
        QHash<QString, int>::iterator it = indexByUrl.find(in.url());
        if (it != indexByUrl.end()) {
            m_sources[it.value()].raw = in.raw;
        } else {
            const int pos = m_sources.size();
            m_sources.append(in);
            indexByUrl.insert(in.url(), pos);
        }
    }
    saveSources();
}

bool JsonStore::updateSource(const QString &url, const QVariantMap &raw)
{
    for (BookSource &s : m_sources) {
        if (s.url() == url) {
            s.raw = raw;
            saveSources();
            return true;
        }
    }
    return false;
}

void JsonStore::setSourceEnabled(const QString &url, bool enabled)
{
    for (BookSource &s : m_sources) {
        if (s.url() == url) {
            s.setEnabled(enabled);
            saveSources();
            return;
        }
    }
}

void JsonStore::setSourcesEnabled(const QStringList &urls, bool enabled)
{
    if (urls.isEmpty())
        return;
    const QSet<QString> set = QSet<QString>(urls.begin(), urls.end());
    bool changed = false;
    for (BookSource &s : m_sources) {
        if (set.contains(s.url()) && s.enabled() != enabled) {
            s.setEnabled(enabled);
            changed = true;
        }
    }
    if (changed)
        saveSources();
}

void JsonStore::setSourcesGroup(const QStringList &urls, const QString &group)
{
    if (urls.isEmpty())
        return;
    const QSet<QString> set = QSet<QString>(urls.begin(), urls.end());
    const QString g = group.trimmed();
    bool changed = false;
    for (BookSource &s : m_sources) {
        if (!set.contains(s.url()))
            continue;
        if (s.group() == g)
            continue;
        s.raw.insert(QStringLiteral("bookSourceGroup"), g);
        changed = true;
    }
    if (changed)
        saveSources();
}

void JsonStore::removeSource(const QString &url)
{
    for (int i = 0; i < m_sources.size(); ++i) {
        if (m_sources.at(i).url() == url) {
            m_sources.removeAt(i);
            saveSources();
            return;
        }
    }
}

void JsonStore::removeSources(const QStringList &urls)
{
    if (urls.isEmpty())
        return;
    const QSet<QString> set = QSet<QString>(urls.begin(), urls.end());
    const int before = m_sources.size();
    QVector<BookSource> kept;
    kept.reserve(m_sources.size());
    for (const BookSource &s : m_sources) {
        if (!set.contains(s.url()))
            kept.append(s);
    }
    if (kept.size() != before) {
        m_sources = kept;
        saveSources();
    }
}

void JsonStore::loadRss()
{
    const QJsonArray srcArr = readArray(Settings::filePath(QStringLiteral("rss_sources.json")));
    for (const QJsonValue &v : srcArr) {
        const QVariantMap m = v.toObject().toVariantMap();
        if (!m.value(QStringLiteral("sourceUrl")).toString().isEmpty())
            m_rssSources.append(RssSource::fromMap(m));
    }
    const QJsonArray artArr = readArray(Settings::filePath(QStringLiteral("rss_articles.json")));
    for (const QJsonValue &v : artArr)
        m_rssArticles.append(RssArticle::fromMap(v.toObject().toVariantMap()));
}

void JsonStore::saveRssSources()
{
    QJsonArray arr;
    for (const RssSource &s : m_rssSources)
        arr.append(QJsonObject::fromVariantMap(s.raw));
    writeArray(Settings::filePath(QStringLiteral("rss_sources.json")), arr);
}

QString JsonStore::rssSourcesJson() const
{
    QJsonArray arr;
    for (const RssSource &s : m_rssSources)
        arr.append(QJsonObject::fromVariantMap(s.raw));
    return QString::fromUtf8(QJsonDocument(arr).toJson(QJsonDocument::Indented));
}

void JsonStore::addRssSources(const QVector<RssSource> &list)
{
    for (const RssSource &in : list) {
        bool found = false;
        for (RssSource &s : m_rssSources) {
            if (s.url() == in.url()) {
                s.raw = in.raw;
                found = true;
                break;
            }
        }
        if (!found)
            m_rssSources.append(in);
    }
    saveRssSources();
}

void JsonStore::setRssSourceEnabled(const QString &url, bool enabled)
{
    for (RssSource &s : m_rssSources) {
        if (s.url() == url) {
            s.setEnabled(enabled);
            saveRssSources();
            return;
        }
    }
}

void JsonStore::removeRssSource(const QString &url)
{
    for (int i = 0; i < m_rssSources.size(); ++i) {
        if (m_rssSources.at(i).url() == url) {
            m_rssSources.removeAt(i);
            break;
        }
    }
    for (int i = m_rssArticles.size() - 1; i >= 0; --i) {
        if (m_rssArticles.at(i).origin == url)
            m_rssArticles.removeAt(i);
    }
    saveRssSources();
    saveRssArticles();
}

void JsonStore::addRssArticles(const QVector<RssArticle> &list)
{
    for (const RssArticle &in : list) {
        bool found = false;
        for (const RssArticle &a : m_rssArticles) {
            if (a.origin == in.origin && a.link == in.link) {
                found = true;
                break;
            }
        }
        if (!found)
            m_rssArticles.prepend(in);
    }
    while (m_rssArticles.size() > 2000)
        m_rssArticles.removeLast();
    saveRssArticles();
}

void JsonStore::setRssArticleContent(const QString &origin, const QString &link,
                                     const QString &content)
{
    for (RssArticle &a : m_rssArticles) {
        if (a.origin == origin && a.link == link) {
            a.content = content;
            saveRssArticles();
            return;
        }
    }
}

void JsonStore::setRssRead(const QString &origin, const QString &link, bool read)
{
    for (RssArticle &a : m_rssArticles) {
        if (a.origin == origin && a.link == link) {
            if (a.read == read)
                return;
            a.read = read;
            saveRssArticles();
            return;
        }
    }
}

void JsonStore::setRssStarred(const QString &origin, const QString &link, bool starred)
{
    for (RssArticle &a : m_rssArticles) {
        if (a.origin == origin && a.link == link) {
            a.starred = starred;
            saveRssArticles();
            return;
        }
    }
}

void JsonStore::markAllRssRead(const QString &origin, bool read)
{
    for (RssArticle &a : m_rssArticles) {
        if (a.origin == origin)
            a.read = read;
    }
    saveRssArticles();
}

void JsonStore::saveRssArticles()
{
    QJsonArray arr;
    for (const RssArticle &a : m_rssArticles)
        arr.append(QJsonObject::fromVariantMap(a.toMap()));
    writeArray(Settings::filePath(QStringLiteral("rss_articles.json")), arr);
}

void JsonStore::loadSearchHistory()
{
    const QJsonArray arr = readArray(Settings::filePath(QStringLiteral("search_history.json")));
    for (const QJsonValue &v : arr)
        m_searchHistory.append(v.toString());
}

void JsonStore::addSearchHistory(const QString &key)
{
    if (key.isEmpty())
        return;
    m_searchHistory.removeAll(key);
    m_searchHistory.prepend(key);
    while (m_searchHistory.size() > 30)
        m_searchHistory.removeLast();
    saveSearchHistory();
}

void JsonStore::saveSearchHistory()
{
    QJsonArray arr;
    for (const QString &s : m_searchHistory)
        arr.append(s);
    writeArray(Settings::filePath(QStringLiteral("search_history.json")), arr);
}

void JsonStore::loadReadStats()
{
    const QJsonArray arr = readArray(Settings::filePath(QStringLiteral("read_stats.json")));
    for (const QJsonValue &v : arr) {
        const ReadingStat s = ReadingStat::fromMap(v.toObject().toVariantMap());
        if (!s.url.isEmpty())
            m_readStats.append(s);
    }
}

void JsonStore::addReadTime(const QString &url, const QString &name, qint64 seconds)
{
    if (url.isEmpty() || seconds <= 0)
        return;
    for (ReadingStat &s : m_readStats) {
        if (s.url == url) {
            s.name = name.isEmpty() ? s.name : name;
            s.seconds += seconds;
            s.lastRead = QDateTime::currentMSecsSinceEpoch();
            saveReadStats();
            return;
        }
    }
    ReadingStat s;
    s.url = url;
    s.name = name;
    s.seconds = seconds;
    s.lastRead = QDateTime::currentMSecsSinceEpoch();
    m_readStats.prepend(s);
    saveReadStats();
}

void JsonStore::clearReadStats()
{
    m_readStats.clear();
    saveReadStats();
}

void JsonStore::saveReadStats()
{
    QJsonArray arr;
    for (const ReadingStat &s : m_readStats)
        arr.append(QJsonObject::fromVariantMap(s.toMap()));
    writeArray(Settings::filePath(QStringLiteral("read_stats.json")), arr);
}
