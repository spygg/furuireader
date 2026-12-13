#pragma once
#include "Types.h"
#include <QTimer>
#include <QVector>

// 轻量 JSON 持久化：P0 用与 legado 同构的 JSON 文件替代 Room，
// 好处是书源 / 书籍文件可直接与阅读互相导入导出。
class JsonStore {
public:
    static JsonStore *instance();

    const QVector<Book> &books() const { return m_books; }
    const QVector<BookSource> &sources() const { return m_sources; }

    Book *findBook(const QString &url);
    void upsertBook(const Book &book);
    void removeBook(const QString &url);
    void moveBookToFront(const QString &url);
    void saveBooks();
    // 阅读进度等高频写入用防抖落盘，避免翻页/换源时同步重写整本 books.json。
    void scheduleSaveBooks();
    void flushBooks();
    // 备份恢复：整体替换数据集
    void replaceBooks(const QVector<Book> &books) { m_books = books; saveBooks(); }
    void replaceSources(const QVector<BookSource> &sources) { m_sources = sources; saveSources(); }
    void replaceRss(const QVector<RssSource> &sources, const QVector<RssArticle> &articles)
    { m_rssSources = sources; m_rssArticles = articles; saveRssSources(); saveRssArticles(); }

    void addSources(const QVector<BookSource> &list);
    bool updateSource(const QString &url, const QVariantMap &raw);
    void setSourceEnabled(const QString &url, bool enabled);
    void setSourcesEnabled(const QStringList &urls, bool enabled);
    void setSourcesGroup(const QStringList &urls, const QString &group);
    void removeSource(const QString &url);
    void removeSources(const QStringList &urls);
    void saveSources();
    QString sourcesJson() const;

    // RSS 订阅
    const QVector<RssSource> &rssSources() const { return m_rssSources; }
    const QVector<RssArticle> &rssArticles() const { return m_rssArticles; }
    void addRssSources(const QVector<RssSource> &list);
    void setRssSourceEnabled(const QString &url, bool enabled);
    void removeRssSource(const QString &url);
    void saveRssSources();
    QString rssSourcesJson() const;
    void addRssArticles(const QVector<RssArticle> &list);
    void setRssArticleContent(const QString &origin, const QString &link, const QString &content);
    void setRssRead(const QString &origin, const QString &link, bool read);
    void setRssStarred(const QString &origin, const QString &link, bool starred);
    void markAllRssRead(const QString &origin, bool read);
    void saveRssArticles();

    QStringList searchHistory() const { return m_searchHistory; }
    void addSearchHistory(const QString &key);
    void saveSearchHistory();

    // 阅读记录（对应 legado ReadRecord）
    const QVector<ReadingStat> &readStats() const { return m_readStats; }
    void addReadTime(const QString &url, const QString &name, qint64 seconds);
    void clearReadStats();
    void saveReadStats();
    void replaceReadStats(const QVector<ReadingStat> &stats) { m_readStats = stats; saveReadStats(); }
    void replaceSearchHistory(const QStringList &history) { m_searchHistory = history; saveSearchHistory(); }

private:
    JsonStore();
    void loadBooks();
    void loadSources();
    void loadRss();
    void loadSearchHistory();
    void loadReadStats();

    QVector<Book> m_books;
    QVector<BookSource> m_sources;
    QVector<RssSource> m_rssSources;
    QVector<RssArticle> m_rssArticles;
    QStringList m_searchHistory;
    QVector<ReadingStat> m_readStats;
    QTimer m_booksSaveTimer;
};
