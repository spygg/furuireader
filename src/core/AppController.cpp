#include "AppController.h"
#include "BookSourceManager.h"
#include "ChineseConverter.h"
#include "EpubBook.h"
#include "HttpClient.h"
#include "JsonStore.h"
#include "LocalBook.h"
#include "Paginator.h"
#include "ReadConfig.h"
#include "ReplaceRule.h"
#include "RuleEngine.h"
#include "Settings.h"
#include "ShidianClient.h"
#include "TtsController.h"

#include <QCryptographicHash>
#include <QColor>
#include <QCoreApplication>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFontDatabase>
#include <QFontMetrics>
#include <QImage>
#include <QImageReader>
#include <QPainter>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPointer>
#include <memory>
#include <QRegularExpression>
#include <QSettings>
#include <QTimer>
#include <QUrl>
#include <QtConcurrent>

#include <algorithm>
#include <exception>

// ---------------------------------------------------------------------------
// 模型
// ---------------------------------------------------------------------------
// legado 主题 id：default/blue/black/amoled。旧版曾用 paper/sepia/green/dark，
// 首次加载时做一次兼容映射，避免升级后界面掉回默认。
static QString normalizeThemeId(const QString &theme)
{
    if (theme == QLatin1String("default") || theme == QLatin1String("blue")
        || theme == QLatin1String("black") || theme == QLatin1String("amoled"))
        return theme;
    if (theme == QLatin1String("dark"))
        return QStringLiteral("black");
    return QStringLiteral("default");
}

BookListModel::BookListModel(QObject *parent) : QAbstractListModel(parent) {}

int BookListModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_books.size();
}

QHash<int, QByteArray> BookListModel::roleNames() const
{
    return {{UrlRole, "url"}, {NameRole, "name"}, {AuthorRole, "author"},
            {CoverRole, "cover"}, {OriginRole, "origin"}, {OriginNameRole, "originName"},
            {IntroRole, "intro"}, {LatestRole, "latest"}, {ProgressRole, "progress"},
            {ChapterCountRole, "chapterCount"}, {ChapterIndexRole, "chapterIndex"},
            {DurChapterTitleRole, "durChapterTitle"}, {LatestTimeRole, "latestChapterTime"}};
}

QVariant BookListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_books.size())
        return QVariant();
    const Book &b = m_books.at(index.row());
    switch (role) {
    case UrlRole: return b.url;
    case NameRole: return b.name;
    case AuthorRole: return b.author;
    case CoverRole: return b.displayCover();
    case OriginRole: return b.origin;
    case OriginNameRole: return b.originName;
    case IntroRole: return b.displayIntro();
    case LatestRole: return b.latestChapterTitle;
    case ProgressRole: return b.totalChapterNum > 0
                ? int((b.durChapterIndex + 1) * 100 / b.totalChapterNum) : 0;
    case ChapterCountRole: return b.totalChapterNum;
    case ChapterIndexRole: return b.durChapterIndex;
    case DurChapterTitleRole: return b.durChapterTitle;
    case LatestTimeRole: return b.latestChapterTime;
    }
    return QVariant();
}

QVariantMap BookListModel::get(int row) const
{
    QVariantMap m;
    if (row < 0 || row >= m_books.size())
        return m;
    const Book &b = m_books.at(row);
    m.insert(QStringLiteral("url"), b.url);
    m.insert(QStringLiteral("origin"), b.origin);
    m.insert(QStringLiteral("name"), b.name);
    m.insert(QStringLiteral("author"), b.author);
    m.insert(QStringLiteral("intro"), b.displayIntro());
    m.insert(QStringLiteral("cover"), b.displayCover());
    m.insert(QStringLiteral("coverUrl"), b.displayCover());
    m.insert(QStringLiteral("originName"), b.originName);
    m.insert(QStringLiteral("latest"), b.latestChapterTitle);
    m.insert(QStringLiteral("kind"), b.kind);
    m.insert(QStringLiteral("inShelf"), true);
    return m;
}

void BookListModel::setBooks(const QVector<Book> &books)
{
    beginResetModel();
    m_books = books;
    endResetModel();
    emit countChanged();
}

SearchListModel::SearchListModel(QObject *parent) : QAbstractListModel(parent) {}

int SearchListModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_books.size();
}

QHash<int, QByteArray> SearchListModel::roleNames() const
{
    return {{UrlRole, "url"}, {NameRole, "name"}, {AuthorRole, "author"},
            {CoverRole, "cover"}, {OriginRole, "origin"}, {OriginNameRole, "originName"},
            {IntroRole, "intro"}, {LatestRole, "latest"}, {KindRole, "kind"},
            {InShelfRole, "inShelf"}};
}

QVariant SearchListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_books.size())
        return QVariant();
    const Book &b = m_books.at(index.row());
    switch (role) {
    case UrlRole: return b.url;
    case NameRole: return b.name;
    case AuthorRole: return b.author;
    case CoverRole: return b.coverUrl;
    case OriginRole: return b.origin;
    case OriginNameRole: return b.originName;
    case IntroRole: return b.intro;
    case LatestRole: return b.latestChapterTitle;
    case KindRole: return b.kind;
    case InShelfRole: return b.inShelf;
    }
    return QVariant();
}

QVariantMap SearchListModel::get(int row) const
{
    QVariantMap m;
    if (row < 0 || row >= m_books.size())
        return m;
    const Book &b = m_books.at(row);
    m.insert(QStringLiteral("url"), b.url);
    m.insert(QStringLiteral("origin"), b.origin);
    m.insert(QStringLiteral("name"), b.name);
    m.insert(QStringLiteral("author"), b.author);
    m.insert(QStringLiteral("intro"), b.intro);
    m.insert(QStringLiteral("cover"), b.coverUrl);
    m.insert(QStringLiteral("coverUrl"), b.coverUrl);
    m.insert(QStringLiteral("originName"), b.originName);
    m.insert(QStringLiteral("latest"), b.latestChapterTitle);
    m.insert(QStringLiteral("kind"), b.kind);
    m.insert(QStringLiteral("type"), b.type);
    m.insert(QStringLiteral("inShelf"), b.inShelf);
    return m;
}

void SearchListModel::setBooks(const QVector<Book> &books)
{
    beginResetModel();
    m_books = books;
    endResetModel();
    emit countChanged();
}

void SearchListModel::appendBooks(const QVector<Book> &books)
{
    if (books.isEmpty())
        return;
    const int first = m_books.size();
    beginInsertRows(QModelIndex(), first, first + books.size() - 1);
    m_books += books;
    endInsertRows();
    emit countChanged();
}

void SearchListModel::setInShelf(const QString &url, bool inShelf)
{
    for (int i = 0; i < m_books.size(); ++i) {
        if (m_books.at(i).url != url || m_books.at(i).inShelf == inShelf)
            continue;
        m_books[i].inShelf = inShelf;
        const QModelIndex changed = index(i, 0);
        emit dataChanged(changed, changed, {InShelfRole});
    }
}

ChapterListModel::ChapterListModel(QObject *parent) : QAbstractListModel(parent) {}

int ChapterListModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_chapters.size();
}

QHash<int, QByteArray> ChapterListModel::roleNames() const
{
    return {{UrlRole, "url"}, {TitleRole, "title"}, {IndexRole, "index"},
            {CurrentRole, "current"}, {VolumeRole, "volume"}, {VipRole, "vip"}};
}

QVariant ChapterListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_chapters.size())
        return QVariant();
    const Chapter &c = m_chapters.at(index.row());
    switch (role) {
    case UrlRole: return c.url;
    case TitleRole: return c.title;
    case IndexRole: return c.index;
    case CurrentRole: return c.index == m_current;
    case VolumeRole: return c.isVolume;
    case VipRole: return c.isVip;
    }
    return QVariant();
}

void ChapterListModel::setChapters(const QVector<Chapter> &chapters)
{
    beginResetModel();
    m_chapters = chapters;
    m_current = -1;
    endResetModel();
}

void ChapterListModel::setCurrentIndex(int index)
{
    if (m_current == index)
        return;
    m_current = index;
    if (!m_chapters.isEmpty())
        emit dataChanged(this->index(0), this->index(int(m_chapters.size()) - 1),
                         {CurrentRole});
}

void ChapterListModel::refreshCurrent()
{
    emit dataChanged(index(0), index(qMax(0, m_chapters.size() - 1)), {CurrentRole});
}

SourceListModel::SourceListModel(QObject *parent) : QAbstractListModel(parent) {}

int SourceListModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_sources.size();
}

QHash<int, QByteArray> SourceListModel::roleNames() const
{
    return {{UrlRole, "url"}, {NameRole, "name"}, {GroupRole, "group"},
            {TypeRole, "type"}, {EnabledRole, "enabled"}};
}

QVariant SourceListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_sources.size())
        return QVariant();
    const BookSource &s = m_sources.at(index.row());
    switch (role) {
    case UrlRole: return s.url();
    case NameRole: return s.name();
    case GroupRole: return s.group();
    case TypeRole: return s.type();
    case EnabledRole: return s.enabled();
    }
    return QVariant();
}

namespace {

const QRegularExpression &sourceGroupSeparator()
{
    // legado 书源分组用中英文逗号 / 顿号分隔，如「玄幻,都市、完结」
    static const QRegularExpression sep(QStringLiteral("[,，、]"));
    return sep;
}

QStringList splitSourceGroups(const QString &group)
{
    QStringList out;
    const QStringList parts = group.split(sourceGroupSeparator(), Qt::SkipEmptyParts);
    for (const QString &part : parts) {
        const QString g = part.trimmed();
        if (!g.isEmpty() && !out.contains(g))
            out << g;
    }
    return out;
}

bool sourceInGroup(const BookSource &source, const QString &group)
{
    if (group.isEmpty())
        return true;
    return splitSourceGroups(source.group()).contains(group);
}

} // namespace

QVector<BookSource> SourceListModel::filteredSources() const
{
    const bool noFilter = m_groupFilter.isEmpty() && m_searchFilter.isEmpty();
    if (noFilter)
        return m_allSources;
    const QString kw = m_searchFilter.trimmed();
    QVector<BookSource> out;
    out.reserve(m_allSources.size());
    for (const BookSource &s : m_allSources) {
        if (!sourceInGroup(s, m_groupFilter))
            continue;
        if (!kw.isEmpty()) {
            const Qt::CaseSensitivity cs = Qt::CaseInsensitive;
            if (!s.name().contains(kw, cs) && !s.group().contains(kw, cs)
                && !s.url().contains(kw, cs))
                continue;
        }
        out.append(s);
    }
    return out;
}

void SourceListModel::setSources(const QVector<BookSource> &sources)
{
    beginResetModel();
    m_allSources = sources;
    m_sources = filteredSources();
    endResetModel();
    emit countChanged();
}

void SourceListModel::mergeSources(const QVector<BookSource> &sources)
{
    if (sources.isEmpty())
        return;

    QHash<QString, int> indexByUrl;
    indexByUrl.reserve(m_allSources.size() + sources.size());
    for (int i = 0; i < m_allSources.size(); ++i) {
        const QString key = m_allSources.at(i).url();
        if (!indexByUrl.contains(key))
            indexByUrl.insert(key, i);
    }

    QVector<BookSource> additions;
    additions.reserve(sources.size());
    for (const BookSource &in : sources) {
        QHash<QString, int>::iterator it = indexByUrl.find(in.url());
        if (it != indexByUrl.end()) {
            m_allSources[it.value()].raw = in.raw;
        } else {
            indexByUrl.insert(in.url(), m_allSources.size() + additions.size());
            additions.append(in);
        }
    }
    for (const BookSource &source : additions)
        m_allSources.append(source);

    // 分组筛选会改变可见行顺序，统一 reset 保证行索引一致。
    beginResetModel();
    m_sources = filteredSources();
    endResetModel();
    emit countChanged();
}

void SourceListModel::setGroupFilter(const QString &group)
{
    if (m_groupFilter == group)
        return;
    beginResetModel();
    m_groupFilter = group;
    m_sources = filteredSources();
    endResetModel();
    emit countChanged();
}

void SourceListModel::setSearchFilter(const QString &text)
{
    if (m_searchFilter == text)
        return;
    beginResetModel();
    m_searchFilter = text;
    m_sources = filteredSources();
    endResetModel();
    emit countChanged();
}

QStringList SourceListModel::groups() const
{
    QStringList out;
    for (const BookSource &s : m_allSources) {
        for (const QString &g : splitSourceGroups(s.group())) {
            if (!out.contains(g))
                out.append(g);
        }
    }
    out.sort(Qt::CaseInsensitive);
    return out;
}

QVariantMap SourceListModel::get(int row) const
{
    QVariantMap m;
    if (row < 0 || row >= m_sources.size())
        return m;
    const BookSource &s = m_sources.at(row);
    m.insert(QStringLiteral("url"), s.url());
    m.insert(QStringLiteral("name"), s.name());
    m.insert(QStringLiteral("group"), s.group());
    m.insert(QStringLiteral("type"), s.type());
    m.insert(QStringLiteral("enabled"), s.enabled());
    return m;
}

// ---------------------------------------------------------------------------
// 门面
// ---------------------------------------------------------------------------
AppController::AppController(QObject *parent)
    : QObject(parent)
{
    m_readConfig = new ReadConfig(this);
    m_tts = new TtsController(this);
    m_fontSize = Settings::integer(QStringLiteral("fontSize"), 22);
    m_lineHeight = Settings::store()->value(QStringLiteral("lineHeight"), 1.7).toDouble();
    m_paragraphIndent = Settings::integer(QStringLiteral("paragraphIndent"), 0);
    m_brightness = Settings::integer(QStringLiteral("brightness"), 100);
    m_theme = normalizeThemeId(Settings::string(QStringLiteral("theme"), QStringLiteral("default")));
    m_shelfSort = Settings::string(QStringLiteral("shelfSort"), QStringLiteral("recent"));
    m_shelfGrid = Settings::boolean(QStringLiteral("shelfGrid"), true);
    m_sourceGroup = Settings::string(QStringLiteral("sourceGroup"));
    connect(qApp, &QCoreApplication::aboutToQuit, this, [this]() { endReading(); });
    refreshShelf();
    refreshSources();
    m_sources.setGroupFilter(m_sourceGroup);
    refreshRssSources();
    loadBookmarks();
    syncSourceCookies();
    m_shidian = new ShidianClient(this);
    QTimer::singleShot(800, this, [this]() { m_shidian->prewarm(); });
}

void AppController::setStatus(const QString &text)
{
    m_status = text;
    emit statusChanged();
}

void AppController::clearStatus() { setStatus(QString()); }

void AppController::setBusy(bool busy)
{
    if (m_busy == busy)
        return;
    m_busy = busy;
    emit busyChanged();
}

void AppController::invalidateBookRequests()
{
    ++m_bookGeneration;
    // 旧书预取同样不能继续污染新书；主目录 / 主正文由 m_bookGeneration 保护。
    ++m_prefetchToken;
    m_prefetchQueue.clear();
    m_prefetchBookUrl.clear();
    // 换源加载期间用户又打开别的书 / 返回书架：结束等待，避免弹窗一直转圈。
    if (m_changeSourcePending) {
        m_changeSourcePending = false;
        m_changeSourcePendingUrl.clear();
        m_changeSourceOldUrl.clear();
        m_changeSourceNewWasOnShelf = false;
        emit changeSourcePendingChanged();
        emit changeSourceFinished(false, QStringLiteral("已取消换源"));
    }
}

bool AppController::isBookRequestCurrent(int bookGeneration, const QString &bookUrl,
                                         const QString &origin) const
{
    return bookGeneration == m_bookGeneration
        && m_currentBook.url == bookUrl
        && m_currentBook.origin == origin;
}

bool AppController::isChapterRequestCurrent(int bookGeneration, const QString &bookUrl,
                                            const QString &origin, const QString &chapterUrl,
                                            int chapterIndex) const
{
    if (!isBookRequestCurrent(bookGeneration, bookUrl, origin))
        return false;
    if (m_currentChapterIndex != chapterIndex)
        return false;
    if (chapterIndex < 0 || chapterIndex >= m_chaptersList.size())
        return false;
    return m_chaptersList.at(chapterIndex).url == chapterUrl;
}

void AppController::finishBookRequest(int bookGeneration)
{
    // 失效回调不能替新世代收尾；setBusy 只接受最新世代的请求。
    if (bookGeneration == m_bookGeneration)
        setBusy(false);
}

void AppController::finishChapterRequest(int bookGeneration, const QString &bookUrl,
                                         const QString &origin, const QString &chapterUrl,
                                         int chapterIndex)
{
    if (isChapterRequestCurrent(bookGeneration, bookUrl, origin, chapterUrl, chapterIndex))
        setBusy(false);
}

void AppController::setFontSize(int size)
{
    size = qBound(12, size, 42);
    if (size == m_fontSize)
        return;
    m_fontSize = size;
    Settings::setValue(QStringLiteral("fontSize"), size);
    emit readerChanged();
}

void AppController::setTheme(const QString &theme)
{
    const QString id = normalizeThemeId(theme);
    if (m_theme == id)
        return;
    m_theme = id;
    Settings::setValue(QStringLiteral("theme"), id);
    emit readerChanged();
}

void AppController::setLineHeight(double value)
{
    value = qBound(1.2, value, 2.4);
    if (qFuzzyCompare(value, m_lineHeight))
        return;
    m_lineHeight = value;
    Settings::setValue(QStringLiteral("lineHeight"), value);
    emit readerChanged();
}

void AppController::setParagraphIndent(int value)
{
    value = qBound(0, value, 4);
    if (value == m_paragraphIndent)
        return;
    m_paragraphIndent = value;
    Settings::setValue(QStringLiteral("paragraphIndent"), value);
    emit readerChanged();
}

void AppController::setBrightness(int value)
{
    value = qBound(20, value, 100);
    if (value == m_brightness)
        return;
    m_brightness = value;
    Settings::setValue(QStringLiteral("brightness"), value);
    emit readerChanged();
}

QStringList AppController::searchHistory() const
{
    return JsonStore::instance()->searchHistory();
}

QString AppController::dataDir() const
{
    return Settings::dataDir();
}

void AppController::refreshShelf()
{
    QVector<Book> books = JsonStore::instance()->books();
    for (Book &b : books)
        b.inShelf = true;
    if (m_shelfSort == QStringLiteral("name")) {
        std::stable_sort(books.begin(), books.end(), [](const Book &a, const Book &b) {
            return a.name.localeAwareCompare(b.name) < 0;
        });
    } else if (m_shelfSort == QStringLiteral("update")) {
        std::stable_sort(books.begin(), books.end(), [](const Book &a, const Book &b) {
            return a.latestChapterTime > b.latestChapterTime;
        });
    } else if (m_shelfSort == QStringLiteral("recent")) {
        std::stable_sort(books.begin(), books.end(), [](const Book &a, const Book &b) {
            return a.durChapterTime > b.durChapterTime;
        });
    }
    if (!m_shelfGroup.isEmpty()) {
        QVector<Book> filtered;
        for (const Book &b : books) {
            if (groupName(b.group) == m_shelfGroup)
                filtered << b;
        }
        books = filtered;
    }
    m_shelf.setBooks(books);
    emit shelfChanged();
}

void AppController::setShelfGroup(const QString &group)
{
    if (m_shelfGroup == group)
        return;
    m_shelfGroup = group;
    refreshShelf();
}

void AppController::saveBookGroups(const QStringList &names)
{
    QJsonArray arr;
    for (const QString &n : names)
        arr.append(n);
    Settings::setValue(QStringLiteral("bookGroups"),
                       QString::fromUtf8(QJsonDocument(arr).toJson(QJsonDocument::Compact)));
    emit bookGroupsChanged();
}

QStringList AppController::bookGroups() const
{
    QStringList out;
    const QString raw = Settings::string(QStringLiteral("bookGroups"));
    if (!raw.isEmpty()) {
        const QJsonDocument doc = QJsonDocument::fromJson(raw.toUtf8());
        for (const QJsonValue &v : doc.array()) {
            const QString n = v.toString();
            if (!n.isEmpty() && !out.contains(n))
                out << n;
        }
    }
    return out;
}

int AppController::ensureGroupIndex(const QString &name)
{
    const QString n = name.trimmed();
    if (n.isEmpty() || n == QStringLiteral("未分组"))
        return 0;
    QStringList names = bookGroups();
    int idx = names.indexOf(n);
    if (idx < 0) {
        names << n;
        saveBookGroups(names);
        idx = names.size() - 1;
    }
    return idx + 1;
}

QString AppController::groupName(int group) const
{
    if (group <= 0)
        return QStringLiteral("未分组");
    const QStringList names = bookGroups();
    if (group - 1 < names.size())
        return names.at(group - 1);
    return QStringLiteral("分组 %1").arg(group);
}

QVariantList AppController::shelfGroupCounts() const
{
    QMap<QString, int> counts;
    for (const Book &b : JsonStore::instance()->books())
        counts[groupName(b.group)] += 1;
    QVariantList out;
    QVariantMap all;
    all.insert(QStringLiteral("name"), QString());
    all.insert(QStringLiteral("label"), QStringLiteral("全部"));
    all.insert(QStringLiteral("count"), JsonStore::instance()->books().size());
    out << all;
    for (const QString &n : bookGroups()) {
        if (counts.value(n) <= 0)
            continue;
        QVariantMap m;
        m.insert(QStringLiteral("name"), n);
        m.insert(QStringLiteral("label"), n);
        m.insert(QStringLiteral("count"), counts.value(n));
        out << m;
    }
    if (counts.value(QStringLiteral("未分组")) > 0) {
        QVariantMap m;
        m.insert(QStringLiteral("name"), QStringLiteral("未分组"));
        m.insert(QStringLiteral("label"), QStringLiteral("未分组"));
        m.insert(QStringLiteral("count"), counts.value(QStringLiteral("未分组")));
        out << m;
    }
    return out;
}

void AppController::setSourceGroup(const QString &group)
{
    const QString g = group.trimmed();
    if (m_sourceGroup == g)
        return;
    m_sourceGroup = g;
    Settings::setValue(QStringLiteral("sourceGroup"), g);
    m_sources.setGroupFilter(g);
    emit sourceGroupsChanged();
}

QStringList AppController::sourceGroups() const
{
    // 登记表里可能有还没有书源的空分组，派生分组则来自已导入书源。
    QStringList out = sourceGroupRegistry();
    for (const QString &g : m_sources.groups()) {
        if (!out.contains(g))
            out << g;
    }
    out.sort(Qt::CaseInsensitive);
    return out;
}

QVariantList AppController::sourceGroupCounts() const
{
    QVariantList out;
    const QVector<BookSource> all = JsonStore::instance()->sources();
    QVariantMap total;
    total.insert(QStringLiteral("name"), QString());
    total.insert(QStringLiteral("label"), QStringLiteral("全部"));
    total.insert(QStringLiteral("count"), all.size());
    out << total;
    for (const QString &g : sourceGroups()) {
        int count = 0;
        for (const BookSource &s : all) {
            if (sourceInGroup(s, g))
                ++count;
        }
        QVariantMap m;
        m.insert(QStringLiteral("name"), g);
        m.insert(QStringLiteral("label"), g);
        // 空分组也保留，否则刚新建的分组在筛选栏里看不到。
        m.insert(QStringLiteral("count"), count);
        out << m;
    }
    return out;
}

QStringList AppController::sourceGroupRegistry() const
{
    QStringList out;
    const QString raw = Settings::string(QStringLiteral("sourceGroups"));
    if (!raw.isEmpty()) {
        const QJsonDocument doc = QJsonDocument::fromJson(raw.toUtf8());
        for (const QJsonValue &v : doc.array()) {
            const QString n = v.toString().trimmed();
            if (!n.isEmpty() && !out.contains(n))
                out << n;
        }
    }
    return out;
}

void AppController::saveSourceGroupRegistry(const QStringList &names)
{
    QJsonArray arr;
    for (const QString &n : names)
        arr.append(n);
    Settings::setValue(QStringLiteral("sourceGroups"),
                       QString::fromUtf8(QJsonDocument(arr).toJson(QJsonDocument::Compact)));
}

void AppController::createSourceGroup(const QString &name)
{
    const QString n = name.trimmed();
    if (n.isEmpty())
        return;
    if (sourceGroups().contains(n)) {
        setStatus(QStringLiteral("分组「%1」已存在").arg(n));
        return;
    }
    QStringList names = sourceGroupRegistry();
    names << n;
    saveSourceGroupRegistry(names);
    emit sourceGroupsChanged();
    setStatus(QStringLiteral("已新建分组「%1」").arg(n));
}

void AppController::renameSourceGroup(const QString &from, const QString &to)
{
    const QString oldName = from.trimmed();
    const QString newName = to.trimmed();
    if (oldName.isEmpty() || newName.isEmpty() || oldName == newName)
        return;

    QStringList names = sourceGroupRegistry();
    names.removeAll(oldName);
    if (!names.contains(newName))
        names << newName;
    saveSourceGroupRegistry(names);

    // 同步所有书源的 bookSourceGroup：保留同一书源的其它分组，只替换目标分组。
    QVector<BookSource> all = JsonStore::instance()->sources();
    bool touched = false;
    for (BookSource &s : all) {
        QStringList groups = splitSourceGroups(s.group());
        if (!groups.contains(oldName))
            continue;
        QStringList merged;
        for (const QString &g : groups) {
            const QString n = g == oldName ? newName : g;
            if (!merged.contains(n))
                merged << n;
        }
        s.raw.insert(QStringLiteral("bookSourceGroup"), merged.join(QLatin1Char(',')));
        touched = true;
    }
    if (touched)
        JsonStore::instance()->replaceSources(all);

    if (m_sourceGroup == oldName) {
        m_sourceGroup = newName;
        Settings::setValue(QStringLiteral("sourceGroup"), newName);
    }
    refreshSources();
    setStatus(QStringLiteral("分组「%1」已重命名为「%2」").arg(oldName, newName));
}

void AppController::removeSourceGroup(const QString &name)
{
    const QString n = name.trimmed();
    if (n.isEmpty())
        return;

    QStringList names = sourceGroupRegistry();
    names.removeAll(n);
    saveSourceGroupRegistry(names);

    QVector<BookSource> all = JsonStore::instance()->sources();
    bool touched = false;
    for (BookSource &s : all) {
        QStringList groups = splitSourceGroups(s.group());
        if (!groups.contains(n))
            continue;
        groups.removeAll(n);
        s.raw.insert(QStringLiteral("bookSourceGroup"), groups.join(QLatin1Char(',')));
        touched = true;
    }
    if (touched)
        JsonStore::instance()->replaceSources(all);

    if (m_sourceGroup == n) {
        m_sourceGroup.clear();
        Settings::setValue(QStringLiteral("sourceGroup"), QString());
    }
    refreshSources();
    setStatus(QStringLiteral("分组「%1」已删除").arg(n));
}

int AppController::fullSourceRow(int visibleRow) const
{
    const QString url = m_sources.get(visibleRow).value(QStringLiteral("url")).toString();
    if (url.isEmpty())
        return -1;
    const QVector<BookSource> &all = JsonStore::instance()->sources();
    for (int i = 0; i < all.size(); ++i) {
        if (all.at(i).url() == url)
            return i;
    }
    return -1;
}

void AppController::addBookGroup(const QString &name)
{
    const QString n = name.trimmed();
    if (n.isEmpty())
        return;
    QStringList names = bookGroups();
    if (names.contains(n))
        return;
    names << n;
    saveBookGroups(names);
    emit shelfChanged();
}

void AppController::removeBookGroup(const QString &name)
{
    QStringList names = bookGroups();
    if (!names.removeOne(name))
        return;
    saveBookGroups(names);
    if (m_shelfGroup == name)
        m_shelfGroup.clear();
    refreshShelf();
}

void AppController::setBookGroup(const QString &url, const QString &group)
{
    Book *p = JsonStore::instance()->findBook(url);
    if (!p)
        return;
    p->group = ensureGroupIndex(group);
    JsonStore::instance()->saveBooks();
    refreshShelf();
}

void AppController::moveBooksToGroup(const QStringList &urls, const QString &group)
{
    if (urls.isEmpty())
        return;
    const int idx = ensureGroupIndex(group);
    for (const QString &url : urls) {
        if (Book *p = JsonStore::instance()->findBook(url))
            p->group = idx;
    }
    JsonStore::instance()->saveBooks();
    refreshShelf();
    setStatus(QStringLiteral("已移动 %1 本书").arg(urls.size()));
}

void AppController::removeBooks(const QStringList &urls)
{
    if (urls.isEmpty())
        return;
    for (const QString &url : urls) {
        QDir(Settings::cacheDir(cacheKey(url))).removeRecursively();
        JsonStore::instance()->removeBook(url);
    }
    refreshShelf();
    setStatus(QStringLiteral("已移出 %1 本书").arg(urls.size()));
}

void AppController::setShelfSort(const QString &sort)
{
    if (m_shelfSort == sort)
        return;
    m_shelfSort = sort;
    Settings::setValue(QStringLiteral("shelfSort"), sort);
    refreshShelf();
}

void AppController::setShelfGrid(bool grid)
{
    if (m_shelfGrid == grid)
        return;
    m_shelfGrid = grid;
    Settings::setValue(QStringLiteral("shelfGrid"), grid);
    emit shelfChanged();
}

void AppController::refreshSources()
{
    m_sources.setSources(JsonStore::instance()->sources());
    // 书源导入 / 编辑后同步登录 Cookie 到网络层，确保搜索 / 正文立即带上凭据。
    syncSourceCookies();
    // 分组被删除 / 重命名后回到「全部」，避免列表空着却看不出原因。
    if (!m_sourceGroup.isEmpty() && !sourceGroups().contains(m_sourceGroup)) {
        m_sourceGroup.clear();
        Settings::setValue(QStringLiteral("sourceGroup"), QString());
        m_sources.setGroupFilter(QString());
    } else {
        // 重命名后筛选名已更新：确保模型使用当前筛选而不是旧分组。
        m_sources.setGroupFilter(m_sourceGroup);
    }
    emit sourceGroupsChanged();
    refreshExploreSources();
}

void AppController::refreshExploreSources()
{
    m_exploreSources.clear();
    for (const BookSource &s : JsonStore::instance()->sources()) {
        if (!s.enabled() || s.type() < 0 || s.type() > 2)
            continue;
        if (s.raw.value(QStringLiteral("exploreUrl")).toString().trimmed().isEmpty())
            continue;
        if (s.raw.value(QStringLiteral("enabledExplore"), true).toBool() == false)
            continue;
        QVariantMap m;
        m.insert(QStringLiteral("url"), s.url());
        m.insert(QStringLiteral("name"), s.name());
        m.insert(QStringLiteral("group"), s.group());
        m_exploreSources.append(m);
    }
    emit exploreSourcesChanged();
}

static QString localPath(const QString &path)
{
    const QString p = path.trimmed();
    return (p.startsWith(QStringLiteral("file:")) ? QUrl(p).toLocalFile() : p);
}

void AppController::importLocalBook(const QString &path)
{
    const QString file = localPath(path);
    if (file.isEmpty() || !QFile::exists(file)) {
        setStatus(QStringLiteral("文件不存在"));
        return;
    }
    const bool epub = EpubBook::isEpub(file);
    Book book = epub ? EpubBook::bookFromFile(file) : LocalBook::bookFromFile(file);
    QVector<Chapter> toc;
    if (epub) {
        toc = EpubBook::chapters(file);
    } else {
        m_localBookUrl = book.url;
        m_localText = LocalBook::readText(file, book.charset);
        toc = LocalBook::parseChapters(file, m_localText);
    }
    book.totalChapterNum = toc.size();
    book.durChapterTime = QDateTime::currentMSecsSinceEpoch();
    JsonStore::instance()->upsertBook(book);
    refreshShelf();
    setStatus(QStringLiteral("已导入：%1（%2 章）").arg(book.name).arg(toc.size()));
    openBook(book.url, book.origin);
}

QString AppController::localTocRegex() const
{
    return Settings::string(QStringLiteral("localTocRegex"), LocalBook::defaultTocRegex());
}

void AppController::setLocalTocRegex(const QString &pattern)
{
    const QString p = pattern.trimmed();
    if (p.isEmpty()) {
        Settings::setValue(QStringLiteral("localTocRegex"), QString());
        setStatus(QStringLiteral("已恢复默认 TXT 目录规则"));
        return;
    }
    const QRegularExpression re(p);
    if (!re.isValid()) {
        setStatus(QStringLiteral("正则无效：") + re.errorString());
        return;
    }
    Settings::setValue(QStringLiteral("localTocRegex"), p);
    setStatus(QStringLiteral("已保存 TXT 目录规则，重新导入后生效"));
}

QString AppController::localTocRulesJson() const
{
    const QString raw = Settings::string(QStringLiteral("localTocRules"));
    if (raw.trimmed().isEmpty())
        return QStringLiteral("[]");
    QJsonDocument doc = QJsonDocument::fromJson(raw.toUtf8());
    if (!doc.isArray())
        return QStringLiteral("[]");
    return QString::fromUtf8(doc.toJson(QJsonDocument::Indented));
}

bool AppController::setLocalTocRulesJson(const QString &json)
{
    const QJsonDocument doc = QJsonDocument::fromJson(json.trimmed().toUtf8());
    if (!doc.isArray()) {
        setStatus(QStringLiteral("TXT 目录规则库必须是 JSON 数组"));
        return false;
    }
    QJsonArray out;
    for (const QJsonValue &v : doc.array()) {
        QString pattern;
        QString name;
        if (v.isString()) {
            pattern = v.toString();
        } else if (v.isObject()) {
            const QJsonObject o = v.toObject();
            pattern = o.value(QStringLiteral("regex")).toString();
            name = o.value(QStringLiteral("name")).toString();
        } else {
            setStatus(QStringLiteral("TXT 目录规则格式无效"));
            return false;
        }
        if (pattern.trimmed().isEmpty())
            continue;
        const QRegularExpression re(pattern);
        if (!re.isValid()) {
            setStatus(QStringLiteral("目录规则“%1”正则无效：%2").arg(name, re.errorString()));
            return false;
        }
        QJsonObject item;
        item.insert(QStringLiteral("name"), name.isEmpty() ? pattern : name);
        item.insert(QStringLiteral("regex"), pattern);
        out.append(item);
    }
    Settings::setValue(QStringLiteral("localTocRules"),
                       QString::fromUtf8(QJsonDocument(out).toJson(QJsonDocument::Compact)));
    setStatus(QStringLiteral("已保存 %1 条 TXT 目录规则，重新导入后生效").arg(out.size()));
    return true;
}

QString AppController::searchKeywordConfig() const
{
    const QString raw = Settings::string(QStringLiteral("searchKeywordConfig"));
    if (raw.trimmed().isEmpty())
        return QStringLiteral("{\n  \"block\": [],\n  \"replace\": []\n}");
    QJsonDocument doc = QJsonDocument::fromJson(raw.toUtf8());
    if (!doc.isObject())
        return QStringLiteral("{\n  \"block\": [],\n  \"replace\": []\n}");
    return QString::fromUtf8(doc.toJson(QJsonDocument::Indented));
}

bool AppController::setSearchKeywordConfig(const QString &json)
{
    const QJsonDocument doc = QJsonDocument::fromJson(json.trimmed().toUtf8());
    if (!doc.isObject()) {
        setStatus(QStringLiteral("搜索关键词配置必须是 JSON 对象"));
        return false;
    }
    const QJsonObject root = doc.object();
    QJsonArray block;
    for (const QJsonValue &v : root.value(QStringLiteral("block")).toArray()) {
        const QString w = v.toString().trimmed();
        if (!w.isEmpty())
            block.append(w);
    }
    QJsonArray replace;
    for (const QJsonValue &v : root.value(QStringLiteral("replace")).toArray()) {
        if (!v.isObject())
            continue;
        const QJsonObject pair = v.toObject();
        const QString from = pair.value(QStringLiteral("from")).toString().trimmed();
        const QString to = pair.value(QStringLiteral("to")).toString().trimmed();
        if (from.isEmpty())
            continue;
        QJsonObject item;
        item.insert(QStringLiteral("from"), from);
        item.insert(QStringLiteral("to"), to);
        replace.append(item);
    }
    QJsonObject out;
    out.insert(QStringLiteral("block"), block);
    out.insert(QStringLiteral("replace"), replace);
    Settings::setValue(QStringLiteral("searchKeywordConfig"),
                       QString::fromUtf8(QJsonDocument(out).toJson(QJsonDocument::Compact)));
    setStatus(QStringLiteral("已保存搜索关键词配置：屏蔽 %1 条 / 替换 %2 条")
                  .arg(block.size()).arg(replace.size()));
    return true;
}

void AppController::importBookFromUrl(const QString &url)
{
    if (url.trimmed().isEmpty()) {
        setStatus(QStringLiteral("请输入书籍下载地址"));
        return;
    }
    const QPointer<AppController> self(this);
    setBusy(true);
    setStatus(QStringLiteral("正在下载书籍…"));
    HttpClient::instance()->requestAsync(
        HttpClient::parseSpec(url.trimmed()),
        [self, url](const QByteArray &data, const QString &error, int status) {
            if (self.isNull())
                return;
            self->setBusy(false);
            if (!error.isEmpty() || status < 200 || status >= 300) {
                self->setStatus(QStringLiteral("书籍下载失败：")
                                + (error.isEmpty() ? QString::number(status) : error));
                return;
            }
            QString name = QUrl(url.trimmed()).fileName();
            static const QRegularExpression illegal(QStringLiteral(R"([\\/:*?"<>|])"));
            name.remove(illegal);
            if (name.isEmpty())
                name = QStringLiteral("网络书籍.txt");
            if (!name.endsWith(QStringLiteral(".txt"), Qt::CaseInsensitive)
                && !name.endsWith(QStringLiteral(".epub"), Qt::CaseInsensitive))
                name += QStringLiteral(".txt");
            const QString dir = Settings::filePath(QStringLiteral("imports"));
            QDir().mkpath(dir);
            const QString path = dir + QLatin1Char('/') + name;
            QFile f(path);
            if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate) || f.write(data) < 0) {
                self->setStatus(QStringLiteral("书籍保存失败"));
                return;
            }
            f.close();
            self->importLocalBook(path);
        }, 120000);
}

void AppController::importSourcesFromFile(const QString &path)
{
    scheduleSourceImportFile(localPath(path));
}

void AppController::checkIncomingBook()
{
#ifdef Q_OS_ANDROID
    const QString marker = Settings::dataDir() + QStringLiteral("/.incoming_book");
    QFile mf(marker);
    if (!mf.exists())
        return;
    QString name;
    if (mf.open(QIODevice::ReadOnly)) {
        name = QString::fromUtf8(mf.readAll()).trimmed();
        mf.close();
    }
    QFile::remove(marker);
    QString ext = QStringLiteral(".txt");
    const int dot = name.lastIndexOf(QLatin1Char('.'));
    if (dot >= 0)
        ext = name.mid(dot).toLower();
    const QString src = Settings::dataDir() + QStringLiteral("/incoming_book") + ext;
    if (!QFile::exists(src))
        return;
    static const QRegularExpression illegal(QStringLiteral(R"([\\/:*?"<>|])"));
    name.remove(illegal);
    if (name.isEmpty())
        name = QStringLiteral("导入书籍.txt");
    if (!name.contains(QLatin1Char('.')))
        name += QStringLiteral(".txt");
    const QString dir = Settings::dataDir() + QStringLiteral("/imports");
    QDir().mkpath(dir);
    const QString dst = dir + QLatin1Char('/') + name;
    QFile::remove(dst);
    if (QFile::rename(src, dst) || (QFile::copy(src, dst) && QFile::remove(src)))
        importLocalBook(dst);
#endif
}

void AppController::importSourcesFromUrl(const QString &url)
{
    QString target = url.trimmed();
    if (target.isEmpty()) {
        setStatus(QStringLiteral("请输入书源链接"));
        return;
    }
    if (!target.contains(QStringLiteral("://")))
        target.prepend(QStringLiteral("https://"));
    const QPointer<AppController> self(this);
    beginSourceImport();
    setStatus(QStringLiteral("正在下载书源…"));
    HttpClient::instance()->requestAsync(
        HttpClient::parseSpec(target),
        [self](const QByteArray &data, const QString &error, int status) {
            if (self.isNull())
                return;
            if (!error.isEmpty() || status < 200 || status >= 300) {
                self->completeSourceImport(QStringLiteral("书源下载失败：") +
                                           (error.isEmpty() ? QString::number(status) : error));
                return;
            }
            // GitHub 仓库首页 / README 返回 HTML，解析后只会得到"未识别到书源"，
            // 用户往往不知道要粘 raw / CDN 直链。提前给出可操作提示。
            const QString head = QString::fromUtf8(data.left(2048));
            if (head.contains(QStringLiteral("<html"), Qt::CaseInsensitive)
                || head.contains(QStringLiteral("<!DOCTYPE html"), Qt::CaseInsensitive)) {
                self->completeSourceImport(
                    QStringLiteral("书源下载失败：该地址返回网页而非书源 JSON。请粘贴 raw / CDN 直链，"
                                   "例如 https://cdn.jsdelivr.net/gh/liufuyou/read@main/sources/yck-novel.json"));
                return;
            }
            self->scheduleSourceImportTextStarted(QString::fromUtf8(data));
        }, 60000);
}

void AppController::importSourcesFromText(const QString &text)
{
    scheduleSourceImportText(text);
}

namespace {
struct SourceImportResult {
    QVector<BookSource> sources;
    QString error;
    QString failureMessage;
};

SourceImportResult parseSourceImportText(const QString &text)
{
    SourceImportResult result;
    try {
        result.sources = BookSourceManager::parse(text, &result.error);
    } catch (const std::exception &e) {
        result.failureMessage = QStringLiteral("书源导入失败：")
                + QString::fromUtf8(e.what());
    } catch (...) {
        result.failureMessage = QStringLiteral("书源导入失败");
    }
    return result;
}
} // namespace

void AppController::scheduleSourceImportText(const QString &text)
{
    beginSourceImport();
    scheduleSourceImportTextStarted(text);
}

void AppController::scheduleSourceImportTextStarted(const QString &text)
{
    QFutureWatcher<SourceImportResult> *watcher = new QFutureWatcher<SourceImportResult>(this);
    connect(watcher, &QFutureWatcher<SourceImportResult>::finished, this, [this, watcher]() {
        const SourceImportResult result = watcher->result();
        watcher->deleteLater();
        finishSourceImport(result.sources, result.error, result.failureMessage);
    }, Qt::QueuedConnection);
    const QString snapshot = text;
    watcher->setFuture(QtConcurrent::run([snapshot]() { return parseSourceImportText(snapshot); }));
}

void AppController::scheduleSourceImportFile(const QString &file)
{
    beginSourceImport();
    QFutureWatcher<SourceImportResult> *watcher = new QFutureWatcher<SourceImportResult>(this);
    connect(watcher, &QFutureWatcher<SourceImportResult>::finished, this, [this, watcher]() {
        const SourceImportResult result = watcher->result();
        watcher->deleteLater();
        finishSourceImport(result.sources, result.error, result.failureMessage);
    }, Qt::QueuedConnection);
    const QString path = file;
    watcher->setFuture(QtConcurrent::run([path]() {
        SourceImportResult result;
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly)) {
            result.failureMessage = QStringLiteral("书源文件读取失败");
            return result;
        }
        const QByteArray bytes = f.readAll();
        f.close();
        return parseSourceImportText(QString::fromUtf8(bytes));
    }));
}

void AppController::beginSourceImport()
{
    if (m_sourceImportPending == 0 && !m_busy) {
        m_sourceImportOwnsBusy = true;
        setBusy(true);
    }
    ++m_sourceImportPending;
    setStatus(QStringLiteral("正在导入书源…"));
}

void AppController::finishSourceImport(const QVector<BookSource> &list, const QString &error,
                                       const QString &failureMessage)
{
    if (!failureMessage.isEmpty()) {
        completeSourceImport(failureMessage);
        return;
    }
    if (list.isEmpty()) {
        completeSourceImport(QStringLiteral("未识别到书源：") + error);
        return;
    }
    // 解析已在 worker；真正修改共享书源只在 UI 线程，通过 Qt::QueuedConnection 排队。
    JsonStore::instance()->addSources(list);
    m_sources.mergeSources(list);   // 批量更新 + 插入，不整表 reset
    emit sourceGroupsChanged();
    refreshExploreSources();
    completeSourceImport(QStringLiteral("已导入 %1 个书源").arg(list.size()));
}

void AppController::completeSourceImport(const QString &status)
{
    m_sourceImportPending = qMax(0, m_sourceImportPending - 1);
    if (m_sourceImportPending == 0 && m_sourceImportOwnsBusy) {
        m_sourceImportOwnsBusy = false;
        setBusy(false);   // 先恢复 busy，再发布最终状态
    }
    setStatus(status);
}

void AppController::exportSources(const QString &path)
{
    const QString file = localPath(path);
    QFile f(file);
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(JsonStore::instance()->sourcesJson().toUtf8());
        setStatus(QStringLiteral("书源已导出"));
    } else {
        setStatus(QStringLiteral("导出失败"));
    }
}

void AppController::setSourceEnabled(const QString &url, bool enabled)
{
    JsonStore::instance()->setSourceEnabled(url, enabled);
    refreshSources();
}

void AppController::setSourcesEnabled(const QStringList &urls, bool enabled)
{
    if (urls.isEmpty())
        return;
    JsonStore::instance()->setSourcesEnabled(urls, enabled);
    refreshSources();
    setStatus(enabled ? QStringLiteral("已启用 %1 个书源").arg(urls.size())
                      : QStringLiteral("已禁用 %1 个书源").arg(urls.size()));
}

void AppController::moveSourcesToGroup(const QStringList &urls, const QString &group)
{
    if (urls.isEmpty())
        return;
    JsonStore::instance()->setSourcesGroup(urls, group);
    refreshSources();
    emit sourceGroupsChanged();
    setStatus(group.trimmed().isEmpty()
                  ? QStringLiteral("已将 %1 个书源移出分组").arg(urls.size())
                  : QStringLiteral("已将 %1 个书源移到分组“%2”").arg(urls.size()).arg(group.trimmed()));
}

void AppController::removeSource(const QString &url)
{
    JsonStore::instance()->removeSource(url);
    refreshSources();
    setStatus(QStringLiteral("书源已删除"));
}

void AppController::removeSources(const QStringList &urls)
{
    if (urls.isEmpty())
        return;
    JsonStore::instance()->removeSources(urls);
    refreshSources();
    emit sourceGroupsChanged();
    setStatus(QStringLiteral("已删除 %1 个书源").arg(urls.size()));
}

QVariantMap AppController::sourceCheckResult(const QString &url) const
{
    return m_sourceCheckResults.value(url).toMap();
}

void AppController::checkSources(const QStringList &urls)
{
    QStringList list;
    list.reserve(urls.size());
    for (const QString &u : urls) {
        const QString t = u.trimmed();
        if (!t.isEmpty())
            list.append(t);
    }
    if (list.isEmpty())
        return;

    struct Item { QString url; QString name; QString probe; };
    QVector<Item> items;
    const QVector<BookSource> &all = JsonStore::instance()->sources();
    QHash<QString, int> idx;
    idx.reserve(all.size());
    for (int i = 0; i < all.size(); ++i)
        idx.insert(all.at(i).url(), i);
    for (const QString &u : list) {
        const auto it = idx.constFind(u);
        if (it == idx.constEnd())
            continue;
        const BookSource &s = all.at(it.value());
        Item it2;
        it2.url = s.url();
        it2.name = s.name();
        QString probe = s.url();
        if (!probe.startsWith(QStringLiteral("http://"))
            && !probe.startsWith(QStringLiteral("https://"))) {
            const QString su = s.raw.value(QStringLiteral("searchUrl")).toString();
            const QString eu = s.raw.value(QStringLiteral("exploreUrl")).toString();
            const QString cand = su.isEmpty() ? eu : su;
            const int q = cand.indexOf(QChar('?'));
            probe = q > 0 ? cand.left(q) : cand;
        }
        probe = probe.split(QLatin1Char(',')).first().trimmed();
        probe.replace(QStringLiteral("{{key}}"), QStringLiteral("test"));
        probe.replace(QStringLiteral("{{page}}"), QStringLiteral("1"));
        it2.probe = probe;
        items.append(it2);
    }
    if (items.isEmpty())
        return;

    setStatus(QStringLiteral("正在校验 %1 个书源...").arg(items.size()));
    const int total = items.size();
    QPointer<AppController> self(this);
    auto pending = std::make_shared<int>(total);
    auto okCount = std::make_shared<int>(0);

    for (const Item &it : items) {
        if (!it.probe.startsWith(QStringLiteral("http://"))
            && !it.probe.startsWith(QStringLiteral("https://"))) {
            QVariantMap m;
            m.insert(QStringLiteral("url"), it.url);
            m.insert(QStringLiteral("name"), it.name);
            m.insert(QStringLiteral("ok"), false);
            m.insert(QStringLiteral("message"), QStringLiteral("无可用网络地址"));
            m_sourceCheckResults.insert(it.url, m);
            (*pending)--;
            continue;
        }
        const QString url = it.url;
        const QString name = it.name;
        HttpClient::instance()->getAsync(it.probe, QVariantMap(),
            [self, url, name, pending, okCount, total](const QByteArray &data,
                                                       const QString &err, int status) {
                if (!self)
                    return;
                QVariantMap m;
                m.insert(QStringLiteral("url"), url);
                m.insert(QStringLiteral("name"), name);
                const bool ok = (status >= 200 && status < 400 && !data.isEmpty());
                m.insert(QStringLiteral("ok"), ok);
                if (ok) {
                    (*okCount)++;
                    m.insert(QStringLiteral("message"), QStringLiteral("可用 (HTTP %1)").arg(status));
                } else if (!err.isEmpty()) {
                    m.insert(QStringLiteral("message"), err);
                } else {
                    m.insert(QStringLiteral("message"), QStringLiteral("HTTP %1").arg(status));
                }
                self->m_sourceCheckResults.insert(url, m);
                (*pending)--;
                emit self->sourceCheckChanged();
                if (*pending <= 0) {
                    self->setStatus(QStringLiteral("校验完成：%1/%2 可用").arg(*okCount).arg(total));
                } else {
                    self->setStatus(QStringLiteral("校验中：剩余 %1/%2").arg(*pending).arg(total));
                }
            }, 8000);
    }

    // All were skipped (no network address).
    if (*pending <= 0) {
        emit sourceCheckChanged();
        setStatus(QStringLiteral("校验完成：%1/%2 可用").arg(*okCount).arg(total));
    }
}

static QVariantMap unflattenSourceFields(const QVariantMap &fields, QVariantMap base)
{
    for (QVariantMap::const_iterator it = fields.constBegin(); it != fields.constEnd(); ++it) {
        if (!it.key().startsWith(QLatin1String("rule_")))
            base.insert(it.key(), it.value());
    }
    static const QStringList groups = {QStringLiteral("Search"), QStringLiteral("Explore"),
                                       QStringLiteral("BookInfo"), QStringLiteral("Toc"),
                                       QStringLiteral("Content")};
    for (const QString &g : groups) {
        const QString prefix = QStringLiteral("rule_") + g + QLatin1Char('_');
        QVariantMap r = base.value(QStringLiteral("rule") + g).toMap();
        bool touched = false;
        for (QVariantMap::const_iterator it = fields.constBegin(); it != fields.constEnd(); ++it) {
            if (it.key().startsWith(prefix)) {
                r.insert(it.key().mid(prefix.size()), it.value());
                touched = true;
            }
        }
        if (touched)
            base.insert(QStringLiteral("rule") + g, r);
    }
    return base;
}

void AppController::syncSourceCookies()
{
    // 全量重建 jar：以最新书源 JSON 为准，避免删除 / 编辑书源后残留旧 Cookie。
    // 这里只清理已知书源的 host；保留 jar 中其它 host（如 WebView 刚写入的登录态）。
    for (const BookSource &s : JsonStore::instance()->sources()) {
        const QString cookie = s.cookie();
        if (cookie.isEmpty())
            continue;
        // 一个书源可能覆盖多个域名（源地址、登录地址、搜索地址），逐一注册父域。
        QStringList urls;
        urls << s.url() << s.loginUrl() << s.searchUrl()
             << s.raw.value(QStringLiteral("exploreUrl")).toString();
        for (const QString &u : urls) {
            const QString host = HttpClient::hostOf(u);
            if (!host.isEmpty())
                HttpClient::setCookie(host, cookie);
        }
    }
}

QString AppController::sourceCookie(int row) const
{
    row = fullSourceRow(row);
    const QVector<BookSource> &list = JsonStore::instance()->sources();
    if (row < 0 || row >= list.size())
        return QString();
    return list.at(row).cookie();
}

QString AppController::sourceLoginUrl(int row) const
{
    row = fullSourceRow(row);
    const QVector<BookSource> &list = JsonStore::instance()->sources();
    if (row < 0 || row >= list.size())
        return QString();
    return list.at(row).loginUrl();
}

bool AppController::setSourceCookie(int row, const QString &cookie)
{
    row = fullSourceRow(row);
    const QVector<BookSource> &list = JsonStore::instance()->sources();
    if (row < 0 || row >= list.size())
        return false;
    const BookSource &src = list.at(row);
    QVariantMap raw = src.raw;
    raw.insert(QStringLiteral("cookie"), cookie.trimmed());
    if (!JsonStore::instance()->updateSource(src.url(), raw))
        return false;
    syncSourceCookies();
    refreshSources();
    setStatus(cookie.trimmed().isEmpty() ? QStringLiteral("已清除登录 Cookie")
                                         : QStringLiteral("登录 Cookie 已保存，搜索 / 正文将自动携带"));
    return true;
}

bool AppController::clearSourceCookie(int row)
{
    return setSourceCookie(row, QString());
}

void AppController::testSourceLogin(int row, const QString &extraCookie)
{
    row = fullSourceRow(row);
    const QVector<BookSource> &list = JsonStore::instance()->sources();
    if (row < 0 || row >= list.size())
        return;
    const BookSource src = list.at(row);
    // 探测地址优先取登录页，其次搜索地址（去掉 {{key}} 模板）
    QString probe = src.loginUrl();
    if (probe.isEmpty())
        probe = src.searchUrl();
    probe = probe.split(QLatin1Char(',')).first().trimmed();
    probe.replace(QStringLiteral("{{key}}"), QStringLiteral("test"))
          .replace(QStringLiteral("{{page}}"), QStringLiteral("1"));
    if (!probe.startsWith(QStringLiteral("http://")) && !probe.startsWith(QStringLiteral("https://"))) {
        setStatus(QStringLiteral("书源没有可探测的 HTTP 地址"));
        emit sourceLoginTested(0);
        return;
    }
    setStatus(QStringLiteral("正在探测登录态..."));
    QVariantMap headers = HttpClient::headersFromJson(src.header());
    const QString merged = HttpClient::mergeCookies(src.cookie(), extraCookie);
    if (!merged.isEmpty())
        headers.insert(QStringLiteral("Cookie"), merged);
    const QString srcUrl = src.url();
    QPointer<AppController> self(this);
    HttpClient::instance()->requestAsync(
        HttpClient::parseSpec(probe, headers),
        [self, srcUrl, merged, extraCookie](const QByteArray &, const QString &error, int status) {
            if (!self)
                return;
            if (status >= 200 && status < 400) {
                if (!extraCookie.trimmed().isEmpty()) {
                    // 登录成功：把用户补充的 Cookie 合并写回对应书源
                    const QVector<BookSource> &all = JsonStore::instance()->sources();
                    for (int i = 0; i < all.size(); ++i) {
                        if (all.at(i).url() == srcUrl) {
                            self->setSourceCookie(i, merged);
                            break;
                        }
                    }
                }
                self->setStatus(QStringLiteral("登录态探测成功 (HTTP %1)").arg(status));
            } else {
                self->setStatus(error.isEmpty()
                                    ? QStringLiteral("登录态探测失败 (HTTP %1)").arg(status)
                                    : QStringLiteral("登录态探测失败：%1").arg(error));
            }
            emit self->sourceLoginTested(status);
        }, 8000);
}

QVariantMap AppController::sourceFields(int row) const
{
    row = fullSourceRow(row);
    const QVector<BookSource> &list = JsonStore::instance()->sources();
    if (row < 0 || row >= list.size())
        return QVariantMap();
    QVariantMap fields = list.at(row).raw;
    static const QStringList groups = {QStringLiteral("Search"), QStringLiteral("Explore"),
                                       QStringLiteral("BookInfo"), QStringLiteral("Toc"),
                                       QStringLiteral("Content")};
    for (const QString &g : groups) {
        const QVariantMap r = list.at(row).rule(g);
        for (QVariantMap::const_iterator it = r.constBegin(); it != r.constEnd(); ++it)
            fields.insert(QStringLiteral("rule_") + g + QLatin1Char('_') + it.key(), it.value());
    }
    return fields;
}

bool AppController::saveSourceFields(int row, const QVariantMap &fields)
{
    row = fullSourceRow(row);
    const QVector<BookSource> &list = JsonStore::instance()->sources();
    if (row < 0 || row >= list.size())
        return false;
    const QString url = list.at(row).url();   // URL 是唯一标识，禁止通过表单修改
    QVariantMap raw = list.at(row).raw;
    raw.insert(QStringLiteral("bookSourceUrl"), url);
    if (!JsonStore::instance()->updateSource(url, unflattenSourceFields(fields, raw)))
        return false;
    refreshSources();
    setStatus(QStringLiteral("书源已保存"));
    return true;
}

bool AppController::addSourceFromFields(const QVariantMap &fields)
{
    const QVariantMap raw = unflattenSourceFields(fields, QVariantMap());
    if (raw.value(QStringLiteral("bookSourceUrl")).toString().isEmpty()) {
        setStatus(QStringLiteral("书源 URL 不能为空"));
        return false;
    }
    const QVariantMap normalized = BookSourceManager::normalize(raw);
    JsonStore::instance()->addSources(QVector<BookSource>() << BookSource::fromMap(normalized));
    refreshSources();
    setStatus(QStringLiteral("书源已新增"));
    return true;
}

QString AppController::applyTitleRules(const QString &title, const QString &sourceUrl) const
{
    return m_readConfig->convertText(
        applyReplaceRules(title, ReplaceRuleStore::instance()->rules(), true, sourceUrl));
}

void AppController::appendSourceDebug(const QString &line)
{
    m_sourceDebugText += line + QLatin1Char('\n');
    emit sourceDebugChanged();
}

void AppController::debugSource(int row, const QString &key)
{
    row = fullSourceRow(row);
    const QVector<BookSource> &sources = JsonStore::instance()->sources();
    if (row < 0 || row >= sources.size()) {
        setStatus(QStringLiteral("书源不存在"));
        return;
    }
    const BookSource source = sources.at(row);
    const QString word = key.trimmed().isEmpty() ? QStringLiteral("测试") : key.trimmed();
    m_sourceDebugging = true;
    m_sourceDebugText = QStringLiteral("书源：%1\n").arg(source.name());
    appendSourceDebug(QStringLiteral("搜索关键字：%1").arg(word));

    RuleEngine::Context base;
    base.source = source.raw;
    base.baseUrl = source.url();
    base.vars.insert(QStringLiteral("searchKey"), word);
    base.vars.insert(QStringLiteral("page"), 1);
    QString searchUrl = RuleEngine::fillTemplate(source.searchUrl(), base).trimmed();
    if (searchUrl.isEmpty()) {
        appendSourceDebug(QStringLiteral("✗ 未配置搜索地址 searchUrl"));
        m_sourceDebugging = false;
        emit sourceDebugChanged();
        return;
    }
    if (!searchUrl.startsWith(QStringLiteral("@js"))
        && !searchUrl.startsWith(QStringLiteral("{{"))
        && !searchUrl.startsWith(QStringLiteral("data:"))
        && !searchUrl.contains(QStringLiteral("://"))) {
        searchUrl = HttpClient::absoluteUrl(source.url(), searchUrl);
    }
    appendSourceDebug(QStringLiteral("① 搜索地址：%1").arg(searchUrl));

    RequestSpec spec = HttpClient::parseSpec(searchUrl, HttpClient::headersFromJson(source.header()));
    spec.body = RuleEngine::fillTemplate(QString::fromUtf8(spec.body), base).toUtf8();
    QPointer<AppController> self(this);
    HttpClient::instance()->requestAsync(spec, [self, source, word, searchUrl](
            const QByteArray &data, const QString &error, int status) {
        if (!self)
            return;
        if (!error.isEmpty() || status < 200 || status >= 300) {
            self->appendSourceDebug(QStringLiteral("✗ 搜索请求失败：%1")
                                        .arg(error.isEmpty() ? QString::number(status) : error));
            self->m_sourceDebugging = false;
            emit self->sourceDebugChanged();
            return;
        }
        const QString html = QString::fromUtf8(data);
        self->appendSourceDebug(QStringLiteral("② 搜索页返回 %1 字节").arg(html.size()));
        const QVariantMap rules = source.rule(QStringLiteral("Search"));
        RuleEngine::Context ctx;
        ctx.content = html;
        ctx.baseUrl = searchUrl;
        ctx.source = source.raw;
        ctx.vars.insert(QStringLiteral("searchKey"), word);
        ctx.vars.insert(QStringLiteral("page"), 1);
        const QVariantList items = RuleEngine::evalElements(
            rules.value(QStringLiteral("bookList")).toString(), ctx);
        self->appendSourceDebug(QStringLiteral("   搜索结果：%1 条").arg(items.size()));
        if (items.isEmpty()) {
            self->appendSourceDebug(QStringLiteral("✗ 搜索列表规则未命中"));
            self->m_sourceDebugging = false;
            emit self->sourceDebugChanged();
            return;
        }
        const QVariant item = items.first();
        const QString name = RuleEngine::evalOn(
            rules.value(QStringLiteral("name")).toString(), item, ctx);
        const QString author = RuleEngine::evalOn(
            rules.value(QStringLiteral("author")).toString(), item, ctx);
        const QString rawUrl = RuleEngine::evalOn(
            rules.value(QStringLiteral("bookUrl")).toString(), item, ctx);
        const QString bookUrl = HttpClient::absoluteUrl(source.url(), rawUrl);
        self->appendSourceDebug(QStringLiteral("   首个结果：%1 / %2").arg(name, author));
        self->appendSourceDebug(QStringLiteral("   详情地址：%1").arg(bookUrl));
        if (bookUrl.isEmpty()) {
            self->appendSourceDebug(QStringLiteral("✗ 详情地址为空"));
            self->m_sourceDebugging = false;
            emit self->sourceDebugChanged();
            return;
        }
        Book book;
        book.url = bookUrl;
        book.tocUrl = bookUrl;
        book.name = name;
        book.author = author;
        book.origin = source.url();
        book.originName = source.name();
        RequestSpec tocSpec = HttpClient::parseSpec(
            bookUrl, HttpClient::headersFromJson(source.header()));
        HttpClient::instance()->requestAsync(tocSpec, [self, source, book](
                const QByteArray &tocData, const QString &tocError, int tocStatus) {
            if (!self)
                return;
            if (!tocError.isEmpty() || tocStatus < 200 || tocStatus >= 300) {
                self->appendSourceDebug(QStringLiteral("✗ 目录请求失败：%1")
                                            .arg(tocError.isEmpty() ? QString::number(tocStatus)
                                                                    : tocError));
                self->m_sourceDebugging = false;
                emit self->sourceDebugChanged();
                return;
            }
            self->appendSourceDebug(QStringLiteral("③ 目录页返回 %1 字节").arg(tocData.size()));
            RuleEngine::Context tc;
            tc.content = QString::fromUtf8(tocData);
            tc.baseUrl = book.tocUrl;
            tc.source = source.raw;
            tc.book = book.toMap();
            const QVariantMap tocRules = source.rule(QStringLiteral("Toc"));
            const QVariantList chapters = RuleEngine::evalElements(
                tocRules.value(QStringLiteral("chapterList")).toString(), tc);
            self->appendSourceDebug(QStringLiteral("   章节数：%1").arg(chapters.size()));
            if (chapters.isEmpty()) {
                self->appendSourceDebug(QStringLiteral("✗ 目录规则未解析出章节"));
                self->m_sourceDebugging = false;
                emit self->sourceDebugChanged();
                return;
            }
            const QVariant firstChapter = chapters.first();
            const QString chapterTitle = RuleEngine::evalOn(
                tocRules.value(QStringLiteral("chapterName")).toString(), firstChapter, tc);
            const QString rawChapterUrl = RuleEngine::evalOn(
                tocRules.value(QStringLiteral("chapterUrl")).toString(), firstChapter, tc);
            const QString chapterUrl = HttpClient::absoluteUrl(tc.baseUrl, rawChapterUrl);
            self->appendSourceDebug(QStringLiteral("   第一章：%1").arg(chapterTitle));
            self->appendSourceDebug(QStringLiteral("   地址：%1").arg(chapterUrl));
            if (chapterUrl.isEmpty()) {
                self->appendSourceDebug(QStringLiteral("✗ 章节地址为空"));
                self->m_sourceDebugging = false;
                emit self->sourceDebugChanged();
                return;
            }
            Chapter chapter;
            chapter.url = chapterUrl;
            chapter.title = chapterTitle;
            chapter.bookUrl = book.url;
            RequestSpec contentSpec = HttpClient::parseSpec(
                chapterUrl, HttpClient::headersFromJson(source.header()));
            HttpClient::instance()->requestAsync(contentSpec, [self, source, book, chapter](
                    const QByteArray &contentData, const QString &contentError, int contentStatus) {
                if (!self)
                    return;
                if (!contentError.isEmpty() || contentStatus < 200 || contentStatus >= 300) {
                    self->appendSourceDebug(QStringLiteral("✗ 正文请求失败：%1")
                                                .arg(contentError.isEmpty()
                                                         ? QString::number(contentStatus)
                                                         : contentError));
                    self->m_sourceDebugging = false;
                    emit self->sourceDebugChanged();
                    return;
                }
                self->appendSourceDebug(QStringLiteral("④ 正文页返回 %1 字节").arg(contentData.size()));
                const QString text = self->extractContent(source, book, chapter, contentData);
                self->appendSourceDebug(QStringLiteral("   正文长度：%1 字").arg(text.size()));
                self->appendSourceDebug(QStringLiteral("   预览：%1")
                                            .arg(text.left(160).simplified()));
                self->m_sourceDebugging = false;
                emit self->sourceDebugChanged();
            });
        });
    });
}

QString AppController::applyContentRules(const QString &text, const QString &sourceUrl) const
{
    return m_readConfig->convertText(
        applyReplaceRules(text, ReplaceRuleStore::instance()->rules(), false, sourceUrl));
}

void AppController::refreshReplaceRules()
{
    m_replaceRules.refresh();
    if (!m_rawContent.isEmpty()) {
        m_currentContent = m_currentBook.type == 0
                ? applyContentRules(m_rawContent, m_currentBook.origin)
                : m_rawContent;
    }
    emit readerChanged();
}

void AppController::refreshReadingContent()
{
    if (m_rawContent.isEmpty())
        return;
    m_currentContent = m_currentBook.type == 0
            ? applyContentRules(m_rawContent, m_currentBook.origin)
            : m_rawContent;
    emit readerChanged();
}

bool AppController::saveCurrentChapterContent(const QString &text)
{
    if (m_currentChapterIndex < 0 || m_currentChapterIndex >= m_chaptersList.size())
        return false;
    if (text.trimmed().isEmpty()) {
        setStatus(QStringLiteral("正文不能为空"));
        return false;
    }
    const Chapter c = m_chaptersList.at(m_currentChapterIndex);
    m_rawContent = text;
    saveCachedContent(c, text);
    m_currentContent = applyContentRules(m_rawContent, m_currentBook.origin);
    emit readerChanged();
    setStatus(QStringLiteral("正文已保存"));
    return true;
}

QVariantMap AppController::replaceRuleAt(int row) const
{
    return m_replaceRules.get(row);
}

void AppController::addReplaceRule(const QVariantMap &fields)
{
    ReplaceRule r = ReplaceRule::fromMap(fields);
    if (r.id.isEmpty())
        r.id = QString::number(QDateTime::currentMSecsSinceEpoch());
    if (r.name.isEmpty())
        r.name = QStringLiteral("未命名规则");
    if (!r.isValid()) {
        setStatus(QStringLiteral("正则表达式无效，规则未保存"));
        return;
    }
    ReplaceRuleStore::instance()->add(r);
    refreshReplaceRules();
    setStatus(QStringLiteral("替换规则已添加"));
}

void AppController::updateReplaceRule(int row, const QVariantMap &fields)
{
    ReplaceRule r = ReplaceRule::fromMap(fields);
    const QVariantMap old = m_replaceRules.get(row);
    if (r.id.isEmpty())
        r.id = old.value(QStringLiteral("id")).toString();
    if (!r.isValid()) {
        setStatus(QStringLiteral("正则表达式无效，规则未保存"));
        return;
    }
    ReplaceRuleStore::instance()->update(row, r);
    refreshReplaceRules();
    setStatus(QStringLiteral("替换规则已保存"));
}

void AppController::removeReplaceRule(int row)
{
    ReplaceRuleStore::instance()->remove(row);
    refreshReplaceRules();
    setStatus(QStringLiteral("替换规则已删除"));
}

void AppController::setReplaceRuleEnabled(int row, bool enabled)
{
    QVariantMap r = m_replaceRules.get(row);
    if (r.isEmpty())
        return;
    r.insert(QStringLiteral("isEnabled"), enabled);
    ReplaceRuleStore::instance()->update(row, ReplaceRule::fromMap(r));
    refreshReplaceRules();
}

QString AppController::previewReplace(const QString &text, const QString &pattern,
                                      const QString &replacement, bool isRegex)
{
    return previewReplaceRule(text, pattern, replacement, isRegex);
}

void AppController::importReplaceRulesFromText(const QString &text)
{
    const QJsonDocument doc = QJsonDocument::fromJson(text.trimmed().toUtf8());
    QJsonArray arr;
    if (doc.isArray())
        arr = doc.array();
    else if (doc.isObject())
        arr = doc.object().value(QStringLiteral("replaceRules")).toArray();
    if (arr.isEmpty()) {
        // JSON Lines：逐行解析
        for (const QString &line : text.split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
            const QJsonDocument one = QJsonDocument::fromJson(line.trimmed().toUtf8());
            if (one.isObject())
                arr.append(one.object());
        }
    }
    QVector<ReplaceRule> incoming;
    for (const QJsonValue &v : arr) {
        const ReplaceRule r = ReplaceRule::fromMap(v.toObject().toVariantMap());
        if (r.isValid())
            incoming << r;
    }
    if (incoming.isEmpty()) {
        setStatus(QStringLiteral("未识别到替换规则"));
        return;
    }
    QVector<ReplaceRule> all = ReplaceRuleStore::instance()->rules();
    for (const ReplaceRule &r : incoming) {
        bool found = false;
        for (ReplaceRule &old : all) {
            if (!r.id.isEmpty() && old.id == r.id) {
                old = r;
                found = true;
                break;
            }
        }
        if (!found)
            all << r;
    }
    ReplaceRuleStore::instance()->setRules(all);
    refreshReplaceRules();
    setStatus(QStringLiteral("已导入 %1 条替换规则").arg(incoming.size()));
}

QString AppController::exportReplaceRulesJson() const
{
    QJsonArray arr;
    const QVector<ReplaceRule> &rules = ReplaceRuleStore::instance()->rules();
    for (const ReplaceRule &r : rules)
        arr.append(QJsonObject::fromVariantMap(r.toMap()));
    return QString::fromUtf8(QJsonDocument(arr).toJson(QJsonDocument::Indented));
}

void AppController::clearSearch()
{
    m_searchBooks.clear();
    m_search.setBooks(m_searchBooks);
    setStatus(QString());
}

QVariantMap AppController::searchBookAt(int row) const
{
    return m_search.get(row);
}

void AppController::addSearchBookToShelf(int row)
{
    if (row < 0 || row >= m_searchBooks.size())
        return;
    Book book = m_searchBooks.at(row);
    book.inShelf = true;
    if (book.durChapterTime == 0)
        book.durChapterTime = QDateTime::currentMSecsSinceEpoch();
    JsonStore::instance()->upsertBook(book);
    m_searchBooks[row].inShelf = true;
    m_search.setInShelf(book.url, true);
    refreshShelf();
    setStatus(QStringLiteral("已加入书架：%1").arg(book.name));
}

QVariantMap AppController::shelfBookAt(int row) const
{
    return m_shelf.get(row);
}

void AppController::removeBook(const QString &url)
{
    JsonStore::instance()->removeBook(url);
    refreshShelf();
    setStatus(QStringLiteral("已从书架移除"));
}

QVariantMap AppController::bookInfo(const QString &url) const
{
    QVariantMap m;
    const Book *p = nullptr;
    for (const Book &b : JsonStore::instance()->books()) {
        if (b.url == url) { p = &b; break; }
    }
    if (!p)
        return m;
    m.insert(QStringLiteral("url"), p->url);
    m.insert(QStringLiteral("name"), p->name);
    m.insert(QStringLiteral("author"), p->author);
    m.insert(QStringLiteral("coverUrl"), p->displayCover());
    m.insert(QStringLiteral("intro"), p->displayIntro());
    m.insert(QStringLiteral("origin"), p->origin);
    m.insert(QStringLiteral("originName"), p->originName);
    m.insert(QStringLiteral("kind"), p->kind);
    m.insert(QStringLiteral("latest"), p->latestChapterTitle);
    m.insert(QStringLiteral("group"), groupName(p->group));
    m.insert(QStringLiteral("totalChapterNum"), p->totalChapterNum);
    m.insert(QStringLiteral("durChapterIndex"), p->durChapterIndex);
    return m;
}

bool AppController::saveBookInfo(const QString &url, const QVariantMap &fields)
{
    Book *p = JsonStore::instance()->findBook(url);
    if (!p)
        return false;
    const QString name = fields.value(QStringLiteral("name")).toString().trimmed();
    if (!name.isEmpty())
        p->name = name;
    if (fields.contains(QStringLiteral("author")))
        p->author = fields.value(QStringLiteral("author")).toString().trimmed();
    if (fields.contains(QStringLiteral("coverUrl")))
        p->customCoverUrl = fields.value(QStringLiteral("coverUrl")).toString().trimmed();
    if (fields.contains(QStringLiteral("intro")))
        p->customIntro = fields.value(QStringLiteral("intro")).toString().trimmed();
    if (fields.contains(QStringLiteral("group")))
        p->group = ensureGroupIndex(fields.value(QStringLiteral("group")).toString());
    JsonStore::instance()->saveBooks();
    if (m_currentBook.url == url) {
        m_currentBook.name = p->name;
        m_currentBook.author = p->author;
        m_currentBook.customCoverUrl = p->customCoverUrl;
        m_currentBook.customIntro = p->customIntro;
        emit readerChanged();
    }
    refreshShelf();
    setStatus(QStringLiteral("已保存书籍信息"));
    return true;
}

namespace {

QString coverOutputPath(const QString &bookUrl)
{
    const QString dir = Settings::filePath(QStringLiteral("covers"));
    QDir().mkpath(dir);
    const QString key = QString::fromLatin1(QCryptographicHash::hash(
        bookUrl.toUtf8(), QCryptographicHash::Md5).toHex());
    return dir + QStringLiteral("/") + key + QStringLiteral(".png");
}

QImage scaledCover(const QImage &src, const QRect &crop)
{
    QImage out = src.copy(crop).scaled(300, 400, Qt::KeepAspectRatioByExpanding,
                                       Qt::SmoothTransformation);
    if (out.width() != 300 || out.height() != 400) {
        out = out.copy(qMax(0, (out.width() - 300) / 2),
                       qMax(0, (out.height() - 400) / 2), 300, 400);
    }
    return out;
}

} // namespace

QString AppController::importCoverImage(const QString &bookUrl, const QString &sourcePath,
                                        double zoom, double offsetX, double offsetY)
{
    if (bookUrl.isEmpty() || sourcePath.isEmpty()) {
        setStatus(QStringLiteral("请先选择图片"));
        return QString();
    }
    QString path = sourcePath;
    if (path.startsWith(QStringLiteral("file://")))
        path = QUrl(path).toLocalFile();
    QImageReader reader(path);
    const QImage img = reader.read();
    if (img.isNull()) {
        setStatus(QStringLiteral("图片读取失败：") + reader.errorString());
        return QString();
    }
    // 3:4 居中裁剪：zoom 放大取景，offsetX/Y 在剩余空间里平移。
    const double targetRatio = 3.0 / 4.0;
    double cw = img.width();
    double ch = img.height();
    if (cw / ch > targetRatio)
        cw = ch * targetRatio;
    else
        ch = cw / targetRatio;
    const double factor = qBound(0.5, zoom, 4.0);
    cw /= factor;
    ch /= factor;
    const double ox = qBound(-1.0, offsetX, 1.0);
    const double oy = qBound(-1.0, offsetY, 1.0);
    int x = qRound((img.width() - cw) / 2.0 + ox * (img.width() - cw) / 2.0);
    int y = qRound((img.height() - ch) / 2.0 + oy * (img.height() - ch) / 2.0);
    const int rw = qMax(1, qRound(cw));
    const int rh = qMax(1, qRound(ch));
    x = qBound(0, x, qMax(0, img.width() - rw));
    y = qBound(0, y, qMax(0, img.height() - rh));

    const QString outPath = coverOutputPath(bookUrl);
    if (!scaledCover(img, QRect(x, y, rw, rh)).save(outPath, "PNG")) {
        setStatus(QStringLiteral("封面保存失败"));
        return QString();
    }
    setStatus(QStringLiteral("封面已更新"));
    return outPath;
}

QString AppController::createGeneratedCover(const QString &bookUrl, const QString &text,
                                            const QString &color)
{
    if (bookUrl.isEmpty()) {
        setStatus(QStringLiteral("书籍信息无效"));
        return QString();
    }
    QColor bg(color.trimmed());
    if (!bg.isValid())
        bg = QColor(QStringLiteral("#3F51B5"));
    QImage img(300, 400, QImage::Format_RGB32);
    img.fill(bg);
    const QString ch = text.trimmed().isEmpty() ? QString() : text.trimmed().left(1);
    if (!ch.isEmpty()) {
        QPainter painter(&img);
        QFont font;
        font.setPixelSize(148);
        font.setBold(true);
        const QStringList candidates = {
            QStringLiteral("Microsoft YaHei"), QStringLiteral("PingFang SC"),
            QStringLiteral("Noto Sans CJK SC"), QStringLiteral("WenQuanYi Micro Hei")
        };
        const QStringList installed = QFontDatabase::families();
        for (const QString &family : candidates) {
            if (installed.contains(family)) {
                font.setFamily(family);
                break;
            }
        }
        painter.setFont(font);
        painter.setPen(Qt::white);
        const QFontMetrics fm(font);
        const int w = fm.horizontalAdvance(ch);
        const int h = fm.height();
        painter.drawText((img.width() - w) / 2, (img.height() - h) / 2 + fm.ascent(), ch);
        painter.end();
    }
    const QString outPath = coverOutputPath(bookUrl);
    if (!img.save(outPath, "PNG")) {
        setStatus(QStringLiteral("封面保存失败"));
        return QString();
    }
    setStatus(ch.isEmpty() ? QStringLiteral("纯色封面已生成")
                           : QStringLiteral("首字封面已生成"));
    return outPath;
}

void AppController::deleteBook(const QString &url)
{
    QDir(Settings::cacheDir(cacheKey(url))).removeRecursively();
    const bool leavingCurrentBook = (m_currentBook.url == url);
    JsonStore::instance()->removeBook(url);
    if (leavingCurrentBook) {
        invalidateBookRequests();
        m_currentBook = Book();
        m_currentBookName.clear();
        m_chaptersList.clear();
        m_chapters.setChapters(m_chaptersList);
        m_currentChapterIndex = -1;
        m_currentChapterTitle.clear();
        m_currentContent.clear();
        m_rawContent.clear();
        m_progress = 0;
        // 失效的旧请求已无权收尾；离开当前书籍时由当前世代清掉 busy。
        finishBookRequest(m_bookGeneration);
        emit readerChanged();
    }
    refreshShelf();
    setStatus(QStringLiteral("已删除书籍"));
}

static QString formatBytes(qint64 bytes)
{
    if (bytes >= 1024LL * 1024LL)
        return QString::number(bytes / 1024.0 / 1024.0, 'f', 1) + QStringLiteral(" MB");
    if (bytes >= 1024)
        return QString::number(bytes / 1024.0, 'f', 1) + QStringLiteral(" KB");
    return QString::number(bytes) + QStringLiteral(" B");
}

void AppController::refreshCacheStats()
{
    m_cacheBooks.clear();
    qint64 total = 0;
    for (const Book &b : JsonStore::instance()->books()) {
        const QDir dir(Settings::cacheDir(cacheKey(b.url)));
        const QStringList files = dir.entryList({QStringLiteral("*.txt")}, QDir::Files);
        if (files.isEmpty())
            continue;
        qint64 bytes = 0;
        for (const QString &f : files)
            bytes += QFileInfo(dir.filePath(f)).size();
        total += bytes;
        QVariantMap m;
        m.insert(QStringLiteral("url"), b.url);
        m.insert(QStringLiteral("name"), b.name);
        m.insert(QStringLiteral("chapters"), files.size());
        m.insert(QStringLiteral("sizeText"), formatBytes(bytes));
        m_cacheBooks << m;
    }
    m_cacheTotalText = formatBytes(total);
    emit cacheChanged();
}

void AppController::clearBookCache(const QString &url)
{
    QDir(Settings::cacheDir(cacheKey(url))).removeRecursively();
    refreshCacheStats();
    setStatus(QStringLiteral("已清除该书缓存"));
}

void AppController::clearAllCache()
{
    for (const Book &b : JsonStore::instance()->books())
        QDir(Settings::cacheDir(cacheKey(b.url))).removeRecursively();
    refreshCacheStats();
    setStatus(QStringLiteral("已清除全部阅读缓存"));
}

QVariantList AppController::readingStats() const
{
    QVector<ReadingStat> list = JsonStore::instance()->readStats();
    std::sort(list.begin(), list.end(), [](const ReadingStat &a, const ReadingStat &b) {
        return a.lastRead > b.lastRead;
    });
    QVariantList out;
    for (const ReadingStat &s : list) {
        QVariantMap m;
        m.insert(QStringLiteral("url"), s.url);
        m.insert(QStringLiteral("name"), s.name);
        m.insert(QStringLiteral("seconds"), s.seconds);
        m.insert(QStringLiteral("lastRead"), s.lastRead);
        out << m;
    }
    return out;
}

void AppController::beginReading()
{
    endReading();
    if (m_currentBook.url.isEmpty())
        return;
    m_readingBookUrl = m_currentBook.url;
    m_readingBookName = m_currentBook.name;
    m_readingTimer.start();
}

void AppController::endReading()
{
    if (!m_readingTimer.isValid())
        return;
    const qint64 secs = m_readingTimer.elapsed() / 1000;
    m_readingTimer.invalidate();
    if (secs <= 0)
        return;
    JsonStore::instance()->addReadTime(m_readingBookUrl, m_readingBookName, secs);
    emit readingStatsChanged();
}

void AppController::clearReadingStats()
{
    JsonStore::instance()->clearReadStats();
    emit readingStatsChanged();
    setStatus(QStringLiteral("已清空阅读记录"));
}

QJsonObject AppController::buildBackupJson() const
{
    QJsonObject root;
    root.insert(QStringLiteral("version"), 1);
    root.insert(QStringLiteral("createdAt"), QDateTime::currentDateTime().toString(Qt::ISODate));

    QJsonArray books;
    for (const Book &b : JsonStore::instance()->books())
        books.append(QJsonObject::fromVariantMap(b.toMap()));
    root.insert(QStringLiteral("books"), books);

    QJsonArray sources;
    for (const BookSource &s : JsonStore::instance()->sources())
        sources.append(QJsonObject::fromVariantMap(s.raw));
    root.insert(QStringLiteral("sources"), sources);

    QJsonArray rssSources;
    for (const RssSource &s : JsonStore::instance()->rssSources())
        rssSources.append(QJsonObject::fromVariantMap(s.raw));
    root.insert(QStringLiteral("rssSources"), rssSources);

    QJsonArray rssArticles;
    for (const RssArticle &a : JsonStore::instance()->rssArticles())
        rssArticles.append(QJsonObject::fromVariantMap(a.toMap()));
    root.insert(QStringLiteral("rssArticles"), rssArticles);

    QJsonArray rules;
    for (const ReplaceRule &r : ReplaceRuleStore::instance()->rules())
        rules.append(QJsonObject::fromVariantMap(r.toMap()));
    root.insert(QStringLiteral("replaceRules"), rules);

    QJsonArray stats;
    for (const ReadingStat &s : JsonStore::instance()->readStats())
        stats.append(QJsonObject::fromVariantMap(s.toMap()));
    root.insert(QStringLiteral("readStats"), stats);

    QJsonArray history;
    for (const QString &h : JsonStore::instance()->searchHistory())
        history.append(h);
    root.insert(QStringLiteral("searchHistory"), history);

    QJsonObject settings;
    const QStringList keys = {
        QStringLiteral("fontSize"), QStringLiteral("lineHeight"),
        QStringLiteral("paragraphIndent"), QStringLiteral("brightness"),
        QStringLiteral("theme"), QStringLiteral("shelfSort"), QStringLiteral("shelfGrid"),
        QStringLiteral("bookGroups"), QStringLiteral("localTocRegex"), QStringLiteral("rssSort")
    };
    for (const QString &k : keys)
        settings.insert(k, QJsonValue::fromVariant(Settings::store()->value(k)));
    root.insert(QStringLiteral("settings"), settings);
    return root;
}

QString AppController::backupData()
{
    const QJsonObject root = buildBackupJson();
    const QString dir = Settings::filePath(QStringLiteral("backups"));
    QDir().mkpath(dir);
    const QString path = dir + QStringLiteral("/furui-backup.json");
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        setStatus(QStringLiteral("备份失败：无法写入文件"));
        return QString();
    }
    f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    f.close();
    setStatus(QStringLiteral("已备份到：") + path);
    return path;
}

bool AppController::restoreBackup()
{
    const QString path = Settings::filePath(QStringLiteral("backups"))
                         + QStringLiteral("/furui-backup.json");
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        setStatus(QStringLiteral("没有找到备份文件"));
        return false;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject()) {
        setStatus(QStringLiteral("备份文件格式无效"));
        return false;
    }
    if (!applyBackupJson(doc.object())) {
        setStatus(QStringLiteral("备份文件格式无效"));
        return false;
    }
    setStatus(QStringLiteral("已从备份恢复数据"));
    return true;
}

bool AppController::applyBackupJson(const QJsonObject &root)
{
    QVector<Book> books;
    for (const QJsonValue &v : root.value(QStringLiteral("books")).toArray())
        books << Book::fromMap(v.toObject().toVariantMap());
    QVector<BookSource> sources;
    for (const QJsonValue &v : root.value(QStringLiteral("sources")).toArray())
        sources << BookSource::fromMap(v.toObject().toVariantMap());
    QVector<RssSource> rssSources;
    for (const QJsonValue &v : root.value(QStringLiteral("rssSources")).toArray())
        rssSources << RssSource::fromMap(v.toObject().toVariantMap());
    QVector<RssArticle> rssArticles;
    for (const QJsonValue &v : root.value(QStringLiteral("rssArticles")).toArray())
        rssArticles << RssArticle::fromMap(v.toObject().toVariantMap());
    QVector<ReplaceRule> rules;
    for (const QJsonValue &v : root.value(QStringLiteral("replaceRules")).toArray())
        rules << ReplaceRule::fromMap(v.toObject().toVariantMap());
    QVector<ReadingStat> stats;
    for (const QJsonValue &v : root.value(QStringLiteral("readStats")).toArray())
        stats << ReadingStat::fromMap(v.toObject().toVariantMap());
    QStringList history;
    for (const QJsonValue &v : root.value(QStringLiteral("searchHistory")).toArray())
        history << v.toString();

    JsonStore::instance()->replaceBooks(books);
    JsonStore::instance()->replaceSources(sources);
    JsonStore::instance()->replaceRss(rssSources, rssArticles);
    JsonStore::instance()->replaceReadStats(stats);
    JsonStore::instance()->replaceSearchHistory(history);
    ReplaceRuleStore::instance()->setRules(rules);

    const QJsonObject settings = root.value(QStringLiteral("settings")).toObject();
    for (auto it = settings.begin(); it != settings.end(); ++it)
        Settings::setValue(it.key(), it.value().toVariant());

    m_fontSize = Settings::integer(QStringLiteral("fontSize"), 22);
    m_lineHeight = Settings::store()->value(QStringLiteral("lineHeight"), 1.7).toDouble();
    m_paragraphIndent = Settings::integer(QStringLiteral("paragraphIndent"), 0);
    m_brightness = Settings::integer(QStringLiteral("brightness"), 100);
    m_theme = normalizeThemeId(Settings::string(QStringLiteral("theme"), QStringLiteral("default")));
    m_shelfSort = Settings::string(QStringLiteral("shelfSort"), QStringLiteral("recent"));
    m_shelfGrid = Settings::boolean(QStringLiteral("shelfGrid"), true);
    m_rssSort = Settings::string(QStringLiteral("rssSort"), QStringLiteral("custom"));

    refreshShelf();
    refreshSources();
    refreshRssSources();
    loadRssStarred();
    refreshReplaceRules();
    refreshCacheStats();
    emit readingStatsChanged();
    emit searchHistoryChanged();
    emit bookGroupsChanged();
    emit readerChanged();
    return true;
}

QVariantMap AppController::webdavConfig() const
{
    QVariantMap m;
    m.insert(QStringLiteral("url"), Settings::string(QStringLiteral("webdavUrl")));
    m.insert(QStringLiteral("user"), Settings::string(QStringLiteral("webdavUser")));
    m.insert(QStringLiteral("password"), Settings::string(QStringLiteral("webdavPassword")));
    m.insert(QStringLiteral("path"), Settings::string(QStringLiteral("webdavPath"),
                                                      QStringLiteral("furui-backup.json")));
    return m;
}

bool AppController::setWebdavConfig(const QVariantMap &cfg)
{
    QString path = cfg.value(QStringLiteral("path")).toString().trimmed();
    if (path.isEmpty())
        path = QStringLiteral("furui-backup.json");
    Settings::setValue(QStringLiteral("webdavUrl"),
                       cfg.value(QStringLiteral("url")).toString().trimmed());
    Settings::setValue(QStringLiteral("webdavUser"),
                       cfg.value(QStringLiteral("user")).toString().trimmed());
    Settings::setValue(QStringLiteral("webdavPassword"),
                       cfg.value(QStringLiteral("password")).toString());
    Settings::setValue(QStringLiteral("webdavPath"), path);
    setStatus(QStringLiteral("WebDAV 配置已保存"));
    return true;
}

namespace {

QString webdavEndpoint()
{
    QString base = Settings::string(QStringLiteral("webdavUrl")).trimmed();
    while (base.endsWith(QLatin1Char('/')))
        base.chop(1);
    QString path = Settings::string(QStringLiteral("webdavPath"),
                                    QStringLiteral("furui-backup.json")).trimmed();
    if (path.isEmpty())
        path = QStringLiteral("furui-backup.json");
    if (path.startsWith(QLatin1Char('/')))
        return base + path;
    return base + QStringLiteral("/") + path;
}

QVariantMap webdavHeaders()
{
    QVariantMap headers;
    headers.insert(QStringLiteral("Content-Type"), QStringLiteral("application/json"));
    const QString user = Settings::string(QStringLiteral("webdavUser"));
    const QString pass = Settings::string(QStringLiteral("webdavPassword"));
    if (!user.isEmpty()) {
        const QByteArray token = (user + QStringLiteral(":") + pass).toUtf8().toBase64();
        headers.insert(QStringLiteral("Authorization"),
                       QStringLiteral("Basic ") + QString::fromLatin1(token));
    }
    return headers;
}

QString webdavError(const QString &error, int status)
{
    if (!error.isEmpty())
        return error;
    return QStringLiteral("HTTP %1").arg(status);
}

} // namespace

void AppController::webdavBackup()
{
    const QString url = webdavEndpoint();
    if (!url.startsWith(QStringLiteral("http://")) && !url.startsWith(QStringLiteral("https://"))) {
        setStatus(QStringLiteral("请先填写有效的 WebDAV 地址"));
        return;
    }
    const QByteArray data = QJsonDocument(buildBackupJson()).toJson(QJsonDocument::Indented);
    RequestSpec spec;
    spec.url = url;
    spec.method = QStringLiteral("PUT");
    spec.body = data;
    spec.headers = webdavHeaders();
    setStatus(QStringLiteral("正在上传 WebDAV 备份…"));
    QPointer<AppController> self(this);
    HttpClient::instance()->requestAsync(spec, [self](const QByteArray &, const QString &error,
                                                      int status) {
        if (!self)
            return;
        if (status >= 200 && status < 300)
            self->setStatus(QStringLiteral("WebDAV 备份成功"));
        else
            self->setStatus(QStringLiteral("WebDAV 备份失败：") + webdavError(error, status));
    }, 30000);
}

void AppController::webdavRestore()
{
    const QString url = webdavEndpoint();
    if (!url.startsWith(QStringLiteral("http://")) && !url.startsWith(QStringLiteral("https://"))) {
        setStatus(QStringLiteral("请先填写有效的 WebDAV 地址"));
        return;
    }
    RequestSpec spec;
    spec.url = url;
    spec.headers = webdavHeaders();
    setStatus(QStringLiteral("正在下载 WebDAV 备份…"));
    QPointer<AppController> self(this);
    HttpClient::instance()->requestAsync(spec, [self](const QByteArray &data,
                                                      const QString &error, int status) {
        if (!self)
            return;
        if (status < 200 || status >= 300) {
            self->setStatus(QStringLiteral("WebDAV 恢复失败：") + webdavError(error, status));
            return;
        }
        const QJsonDocument doc = QJsonDocument::fromJson(data);
        if (!doc.isObject() || !self->applyBackupJson(doc.object())) {
            self->setStatus(QStringLiteral("WebDAV 恢复失败：备份文件格式无效"));
            return;
        }
        self->setStatus(QStringLiteral("已从 WebDAV 恢复数据"));
    }, 30000);
}

void AppController::testWebdav()
{
    const QString url = webdavEndpoint();
    if (!url.startsWith(QStringLiteral("http://")) && !url.startsWith(QStringLiteral("https://"))) {
        setStatus(QStringLiteral("请先填写有效的 WebDAV 地址"));
        return;
    }
    RequestSpec spec;
    spec.url = url;
    spec.headers = webdavHeaders();
    setStatus(QStringLiteral("正在测试 WebDAV 连接…"));
    QPointer<AppController> self(this);
    HttpClient::instance()->requestAsync(spec, [self](const QByteArray &, const QString &error,
                                                      int status) {
        if (!self)
            return;
        if (status >= 200 && status < 300)
            self->setStatus(QStringLiteral("WebDAV 连接成功"));
        else if (status == 404)
            self->setStatus(QStringLiteral("WebDAV 连接成功，远程尚无备份文件"));
        else
            self->setStatus(QStringLiteral("WebDAV 连接失败：") + webdavError(error, status));
    }, 15000);
}

// ---------------------------------------------------------------------------
// RSS 订阅（对应 legado RssFragment / RssArticleList / RssRead）
// ---------------------------------------------------------------------------
void AppController::refreshRssSources()
{
    m_rssSources.clear();
    const QVector<RssArticle> &all = JsonStore::instance()->rssArticles();
    QVector<RssSource> sources = JsonStore::instance()->rssSources();
    if (m_rssSort == QStringLiteral("name")) {
        std::stable_sort(sources.begin(), sources.end(), [](const RssSource &a, const RssSource &b) {
            return a.name().localeAwareCompare(b.name()) < 0;
        });
    } else if (m_rssSort == QStringLiteral("group")) {
        std::stable_sort(sources.begin(), sources.end(), [](const RssSource &a, const RssSource &b) {
            return a.group().localeAwareCompare(b.group()) < 0;
        });
    }
    for (const RssSource &s : sources) {
        int unread = 0;
        int total = 0;
        for (const RssArticle &a : all) {
            if (a.origin != s.url())
                continue;
            ++total;
            if (!a.read)
                ++unread;
        }
        QVariantMap m;
        m.insert(QStringLiteral("url"), s.url());
        m.insert(QStringLiteral("name"), s.name());
        m.insert(QStringLiteral("group"), s.group());
        m.insert(QStringLiteral("enabled"), s.enabled());
        m.insert(QStringLiteral("unread"), unread);
        m.insert(QStringLiteral("total"), total);
        m_rssSources.append(m);
    }
    emit rssSourcesChanged();
}

void AppController::setRssSort(const QString &sort)
{
    if (m_rssSort == sort)
        return;
    m_rssSort = sort;
    refreshRssSources();
}

void AppController::loadRssStarred()
{
    m_rssStarred.clear();
    for (const RssArticle &a : JsonStore::instance()->rssArticles()) {
        if (!a.starred)
            continue;
        QVariantMap m = a.toMap();
        QString sourceName;
        for (const RssSource &s : JsonStore::instance()->rssSources()) {
            if (s.url() == a.origin) {
                sourceName = s.name();
                break;
            }
        }
        m.insert(QStringLiteral("sourceName"), sourceName);
        m_rssStarred.append(m);
    }
    emit rssStarredChanged();
}

void AppController::loadRssArticles()
{
    m_rssArticles.clear();
    QString sourceName;
    for (const RssSource &s : JsonStore::instance()->rssSources()) {
        if (s.url() == m_rssSourceUrl) {
            sourceName = s.name();
            break;
        }
    }
    for (const RssArticle &a : JsonStore::instance()->rssArticles()) {
        if (a.origin != m_rssSourceUrl)
            continue;
        QVariantMap m = a.toMap();
        m.insert(QStringLiteral("sourceName"), sourceName);
        m_rssArticles.append(m);
    }
    emit rssChanged();
}

void AppController::importRssSourcesFromText(const QString &text)
{
    QJsonParseError perr;
    const QJsonDocument doc = QJsonDocument::fromJson(text.toUtf8(), &perr);
    QJsonArray arr;
    if (doc.isArray())
        arr = doc.array();
    else if (doc.isObject())
        arr.append(doc.object());
    QVector<RssSource> list;
    for (const QJsonValue &v : arr) {
        const QVariantMap m = v.toObject().toVariantMap();
        if (!m.value(QStringLiteral("sourceUrl")).toString().isEmpty())
            list.append(RssSource::fromMap(m));
    }
    if (list.isEmpty()) {
        m_rssMessage = QStringLiteral("导入失败：不是有效的 RSS 源 JSON");
        setStatus(m_rssMessage);
        emit rssChanged();
        return;
    }
    JsonStore::instance()->addRssSources(list);
    refreshRssSources();
    m_rssMessage = QStringLiteral("已导入 %1 个订阅源").arg(list.size());
    setStatus(m_rssMessage);
    emit rssChanged();
}

void AppController::importRssSourcesFromUrl(const QString &url)
{
    if (url.trimmed().isEmpty())
        return;
    m_rssMessage = QStringLiteral("正在下载订阅源…");
    setStatus(m_rssMessage);
    emit rssChanged();
    QPointer<AppController> self(this);
    HttpClient::instance()->getAsync(url, QVariantMap(), [self](const QByteArray &data,
                                                               const QString &error, int status) {
        if (!self)
            return;
        if (!error.isEmpty() || status < 200 || status >= 300) {
            self->m_rssMessage = QStringLiteral("订阅源下载失败：")
                + (error.isEmpty() ? QString::number(status) : error);
            self->setStatus(self->m_rssMessage);
            emit self->rssChanged();
            return;
        }
        self->importRssSourcesFromText(QString::fromUtf8(data));
    }, 30000);
}

void AppController::removeRssSource(const QString &url)
{
    JsonStore::instance()->removeRssSource(url);
    if (m_rssSourceUrl == url) {
        m_rssSourceUrl.clear();
        m_rssArticles.clear();
    }
    refreshRssSources();
    emit rssChanged();
}

void AppController::setRssSourceEnabled(const QString &url, bool enabled)
{
    JsonStore::instance()->setRssSourceEnabled(url, enabled);
    refreshRssSources();
}

void AppController::openRssSource(const QString &url)
{
    m_rssSourceUrl = url;
    loadRssArticles();
}

void AppController::refreshRssSource()
{
    RssSource source;
    for (const RssSource &s : JsonStore::instance()->rssSources()) {
        if (s.url() == m_rssSourceUrl) {
            source = s;
            break;
        }
    }
    if (source.url().isEmpty()) {
        m_rssMessage = QStringLiteral("请先选择订阅源");
        emit rssChanged();
        return;
    }
    QString raw = source.sortUrl();
    if (raw.isEmpty())
        raw = source.singleUrl();
    if (raw.isEmpty())
        raw = source.url();
    RuleEngine::Context ctx;
    ctx.source = source.raw;
    ctx.baseUrl = source.url();
    const QString filled = RuleEngine::fillTemplate(raw, ctx);
    RequestSpec spec = HttpClient::parseSpec(filled, HttpClient::headersFromJson(source.header()));
    m_rssLoading = true;
    m_rssMessage = QStringLiteral("正在刷新…");
    emit rssChanged();
    QPointer<AppController> self(this);
    const RssSource src = source;
    HttpClient::instance()->requestAsync(spec, [self, src, filled](const QByteArray &data,
                                                                   const QString &error, int status) {
        if (!self)
            return;
        self->m_rssLoading = false;
        if (!error.isEmpty() || status < 200 || status >= 300) {
            self->m_rssMessage = QStringLiteral("订阅刷新失败：")
                + (error.isEmpty() ? QString::number(status) : error);
            self->setStatus(self->m_rssMessage);
            emit self->rssChanged();
            return;
        }
        self->parseRssFeed(src, QString::fromUtf8(data), filled);
    }, 30000);
}

void AppController::parseRssFeed(const RssSource &source, const QString &body,
                                 const QString &baseUrl)
{
    RuleEngine::Context ctx;
    ctx.content = body;
    ctx.baseUrl = baseUrl;
    ctx.source = source.raw;
    QString listRule = source.rule(QStringLiteral("Articles"));
    if (listRule.isEmpty()) {
        if (body.contains(QStringLiteral("<entry")) && !body.contains(QStringLiteral("<item")))
            listRule = QStringLiteral("entry");
        else
            listRule = QStringLiteral("item");
    }
    QVariantList items = RuleEngine::evalElements(listRule, ctx);
    if (items.isEmpty() && listRule == QStringLiteral("item"))
        items = RuleEngine::evalElements(QStringLiteral("entry"), ctx);

    int before = 0;
    for (const RssArticle &a : JsonStore::instance()->rssArticles()) {
        if (a.origin == source.url())
            ++before;
    }
    QString titleRule = source.rule(QStringLiteral("Title"));
    if (titleRule.isEmpty()) titleRule = QStringLiteral("title");
    QString linkRule = source.rule(QStringLiteral("Link"));
    QString dateRule = source.rule(QStringLiteral("PubDate"));
    if (dateRule.isEmpty()) dateRule = QStringLiteral("pubDate");
    QString descRule = source.rule(QStringLiteral("Description"));
    if (descRule.isEmpty()) descRule = QStringLiteral("description");
    QString imageRule = source.rule(QStringLiteral("Image"));
    const QString contentRule = source.rule(QStringLiteral("Content"));

    QVector<RssArticle> parsed;
    for (const QVariant &item : items) {
        RssArticle a;
        a.origin = source.url();
        a.sort = source.group();
        a.title = RuleEngine::evalOn(titleRule, item, ctx);
        if (a.title.isEmpty())
            continue;
        if (linkRule.isEmpty()) {
            a.link = RuleEngine::evalOn(QStringLiteral("link@href"), item, ctx);
            if (a.link.isEmpty())
                a.link = RuleEngine::evalOn(QStringLiteral("link"), item, ctx);
        } else {
            a.link = RuleEngine::evalOn(linkRule, item, ctx);
        }
        a.link = HttpClient::absoluteUrl(baseUrl, a.link);
        a.pubDate = RuleEngine::evalOn(dateRule, item, ctx);
        if (a.pubDate.isEmpty())
            a.pubDate = RuleEngine::evalOn(QStringLiteral("updated"), item, ctx);
        a.image = RuleEngine::evalOn(imageRule, item, ctx);
        a.content = RuleEngine::evalOn(descRule, item, ctx);
        // singleUrl=true 表示列表条目已含正文，直接在条目上套内容规则。
        if (!contentRule.isEmpty()
            && source.raw.value(QStringLiteral("singleUrl"), false).toBool()) {
            const QString c = RuleEngine::evalOn(contentRule, item, ctx);
            if (!c.isEmpty())
                a.content = c;
        }
        parsed.append(a);
    }
    // 列表为最新在前；逐条前插需要反转，才能保持阅读器的展示顺序。
    QVector<RssArticle> reversed;
    for (int i = parsed.size() - 1; i >= 0; --i)
        reversed.append(parsed.at(i));
    JsonStore::instance()->addRssArticles(reversed);
    refreshRssSources();
    if (m_rssSourceUrl == source.url())
        loadRssArticles();
    int after = 0;
    for (const RssArticle &a : JsonStore::instance()->rssArticles()) {
        if (a.origin == source.url())
            ++after;
    }
    m_rssMessage = QStringLiteral("新增 %1 条，共 %2 条").arg(after - before).arg(after);
    setStatus(m_rssMessage);
    emit rssChanged();
}

void AppController::markRssAllRead()
{
    if (!m_rssSourceUrl.isEmpty())
        JsonStore::instance()->markAllRssRead(m_rssSourceUrl, true);
    refreshRssSources();
    loadRssArticles();
}

QVariantMap AppController::rssArticleAt(int row) const
{
    if (row < 0 || row >= m_rssArticles.size())
        return QVariantMap();
    return m_rssArticles.at(row).toMap();
}

void AppController::openRssArticle(int row)
{
    if (row < 0 || row >= m_rssArticles.size())
        return;
    const QVariantMap m = m_rssArticles.at(row).toMap();
    openRssArticleByKey(m.value(QStringLiteral("origin")).toString(),
                        m.value(QStringLiteral("link")).toString());
}

void AppController::openRssArticleByKey(const QString &origin, const QString &link)
{
    RssArticle article;
    for (const RssArticle &a : JsonStore::instance()->rssArticles()) {
        if (a.origin == origin && a.link == link) {
            article = a;
            break;
        }
    }
    if (article.link.isEmpty()) {
        m_rssArticleContent = QStringLiteral("文章内容为空");
        emit rssArticleChanged();
        return;
    }
    JsonStore::instance()->setRssRead(origin, link, true);
    RssSource source;
    for (const RssSource &s : JsonStore::instance()->rssSources()) {
        if (s.url() == origin) {
            source = s;
            break;
        }
    }
    const QString contentRule = source.rule(QStringLiteral("Content"));
    QString shown = RuleEngine::htmlToText(article.content);
    if (!contentRule.isEmpty() && source.singleUrl().isEmpty()) {
        // 内容规则针对文章详情页；先显示摘要，抓取成功后替换。
        m_rssArticleContent = shown;
        emit rssArticleChanged();
        RuleEngine::Context ctx;
        ctx.source = source.raw;
        ctx.baseUrl = article.link;
        RequestSpec spec = HttpClient::parseSpec(
            article.link, HttpClient::headersFromJson(source.header()));
        QPointer<AppController> self(this);
        const QString originCopy = origin;
        const QString linkCopy = link;
        HttpClient::instance()->requestAsync(spec, [self, source, ctx, contentRule,
                                                     originCopy, linkCopy, shown](
                const QByteArray &data, const QString &error, int status) {
            if (!self)
                return;
            QString text;
            if (error.isEmpty() && status >= 200 && status < 300) {
                RuleEngine::Context c = ctx;
                c.content = QString::fromUtf8(data);
                QString raw = RuleEngine::evalFirst(contentRule, c);
                if (!raw.isEmpty())
                    text = RuleEngine::htmlToText(raw);
            }
            if (text.isEmpty())
                text = shown;
            JsonStore::instance()->setRssArticleContent(originCopy, linkCopy, text);
            self->m_rssArticleContent = text;
            emit self->rssArticleChanged();
        }, 30000);
    } else {
        m_rssArticleContent = shown;
        emit rssArticleChanged();
    }
    refreshRssSources();
    loadRssArticles();
    loadRssStarred();
}

void AppController::openRssStarredArticle(int row)
{
    if (row < 0 || row >= m_rssStarred.size())
        return;
    const QVariantMap m = m_rssStarred.at(row).toMap();
    openRssArticleByKey(m.value(QStringLiteral("origin")).toString(),
                        m.value(QStringLiteral("link")).toString());
}

void AppController::unstarRssArticle(int row)
{
    if (row < 0 || row >= m_rssStarred.size())
        return;
    const QVariantMap m = m_rssStarred.at(row).toMap();
    JsonStore::instance()->setRssStarred(m.value(QStringLiteral("origin")).toString(),
                                        m.value(QStringLiteral("link")).toString(), false);
    loadRssStarred();
    loadRssArticles();
    setStatus(QStringLiteral("已取消收藏"));
}

QVariantMap AppController::rssSourceFields(const QString &url) const
{
    for (const RssSource &s : JsonStore::instance()->rssSources()) {
        if (s.url() != url)
            continue;
        QVariantMap m;
        m.insert(QStringLiteral("sourceUrl"), s.url());
        m.insert(QStringLiteral("sourceName"), s.name());
        m.insert(QStringLiteral("sourceGroup"), s.group());
        m.insert(QStringLiteral("enabled"), s.enabled());
        m.insert(QStringLiteral("header"), s.header());
        m.insert(QStringLiteral("sortUrl"), s.sortUrl());
        m.insert(QStringLiteral("singleUrl"), s.raw.value(QStringLiteral("singleUrl"), false));
        m.insert(QStringLiteral("ruleArticles"), s.rule(QStringLiteral("Articles")));
        m.insert(QStringLiteral("ruleTitle"), s.rule(QStringLiteral("Title")));
        m.insert(QStringLiteral("ruleLink"), s.rule(QStringLiteral("Link")));
        m.insert(QStringLiteral("rulePubDate"), s.rule(QStringLiteral("PubDate")));
        m.insert(QStringLiteral("ruleDescription"), s.rule(QStringLiteral("Description")));
        m.insert(QStringLiteral("ruleContent"), s.rule(QStringLiteral("Content")));
        m.insert(QStringLiteral("ruleImage"), s.rule(QStringLiteral("Image")));
        return m;
    }
    return QVariantMap();
}

bool AppController::saveRssSourceFields(const QString &url, const QVariantMap &fields)
{
    RssSource source;
    bool found = false;
    for (const RssSource &s : JsonStore::instance()->rssSources()) {
        if (s.url() == url) {
            source = s;
            found = true;
            break;
        }
    }
    if (!found)
        return false;
    QVariantMap raw = source.raw;
    const QString newUrl = fields.value(QStringLiteral("sourceUrl")).toString().trimmed();
    if (!newUrl.isEmpty())
        raw.insert(QStringLiteral("sourceUrl"), newUrl);
    raw.insert(QStringLiteral("sourceName"), fields.value(QStringLiteral("sourceName")).toString().trimmed());
    raw.insert(QStringLiteral("sourceGroup"), fields.value(QStringLiteral("sourceGroup")).toString().trimmed());
    raw.insert(QStringLiteral("enabled"), fields.value(QStringLiteral("enabled"), true).toBool());
    raw.insert(QStringLiteral("header"), fields.value(QStringLiteral("header")).toString());
    raw.insert(QStringLiteral("sortUrl"), fields.value(QStringLiteral("sortUrl")).toString());
    raw.insert(QStringLiteral("singleUrl"), fields.value(QStringLiteral("singleUrl"), false).toBool());
    raw.insert(QStringLiteral("ruleArticles"), fields.value(QStringLiteral("ruleArticles")).toString());
    raw.insert(QStringLiteral("ruleTitle"), fields.value(QStringLiteral("ruleTitle")).toString());
    raw.insert(QStringLiteral("ruleLink"), fields.value(QStringLiteral("ruleLink")).toString());
    raw.insert(QStringLiteral("rulePubDate"), fields.value(QStringLiteral("rulePubDate")).toString());
    raw.insert(QStringLiteral("ruleDescription"), fields.value(QStringLiteral("ruleDescription")).toString());
    raw.insert(QStringLiteral("ruleContent"), fields.value(QStringLiteral("ruleContent")).toString());
    raw.insert(QStringLiteral("ruleImage"), fields.value(QStringLiteral("ruleImage")).toString());
    RssSource updated = RssSource::fromMap(raw);
    if (updated.url() != url)
        JsonStore::instance()->removeRssSource(url);
    QVector<RssSource> list;
    list << updated;
    JsonStore::instance()->addRssSources(list);
    refreshRssSources();
    loadRssStarred();
    if (m_rssSourceUrl == url)
        m_rssSourceUrl = updated.url();
    loadRssArticles();
    setStatus(QStringLiteral("已保存订阅源"));
    return true;
}

void AppController::toggleRssStar(int row)
{
    if (row < 0 || row >= m_rssArticles.size())
        return;
    const QVariantMap m = m_rssArticles.at(row).toMap();
    const QString origin = m.value(QStringLiteral("origin")).toString();
    const QString link = m.value(QStringLiteral("link")).toString();
    bool starred = false;
    for (const RssArticle &a : JsonStore::instance()->rssArticles()) {
        if (a.origin == origin && a.link == link) {
            starred = a.starred;
            break;
        }
    }
    JsonStore::instance()->setRssStarred(origin, link, !starred);
    loadRssArticles();
    loadRssStarred();
}

void AppController::topBook(const QString &url)
{
    JsonStore::instance()->moveBookToFront(url);
    refreshShelf();
    setStatus(QStringLiteral("已置顶"));
}

void AppController::updateBook(const QString &url)
{
    Book *p = JsonStore::instance()->findBook(url);
    if (!p)
        return;
    if (p->origin == QStringLiteral("loc_book")) {
        setStatus(QStringLiteral("本地书籍无需更新"));
        return;
    }
    m_updateQueue.clear();
    m_updateQueue << url;
    m_updateTotal = 1;
    m_updateDone = 0;
    m_updateFound = 0;
    updateNextBook();
}

void AppController::updateShelf()
{
    m_updateQueue.clear();
    for (const Book &b : JsonStore::instance()->books()) {
        if (b.origin == QStringLiteral("loc_book"))
            continue;
        m_updateQueue << b.url;
    }
    if (m_updateQueue.isEmpty()) {
        setStatus(QStringLiteral("没有可更新的在线书籍"));
        return;
    }
    m_updateTotal = m_updateQueue.size();
    m_updateDone = 0;
    m_updateFound = 0;
    setBusy(true);
    setStatus(QStringLiteral("更新书架 0/%1…").arg(m_updateTotal));
    updateNextBook();
}

// 逐本刷新目录，只更新章节数与最新章节，不打断当前阅读。
void AppController::updateNextBook()
{
    if (m_updateQueue.isEmpty()) {
        setBusy(false);
        refreshShelf();
        setStatus(m_updateTotal <= 1
                      ? QStringLiteral("更新完成")
                      : QStringLiteral("更新完成：共 %1 本，%2 本有更新")
                            .arg(m_updateTotal).arg(m_updateFound));
        return;
    }
    const QString url = m_updateQueue.takeFirst();
    Book book;
    if (Book *p = JsonStore::instance()->findBook(url))
        book = *p;
    if (!book.url.isEmpty() && ShidianClient::isShidianOrigin(book.origin)) {
        if (!m_shidian) {
            ++m_updateDone;
            updateNextBook();
            return;
        }
        QPointer<AppController> self(this);
        m_shidian->fetchBookInfo(ShidianClient::bookIdFromUrl(book.url),
            [self, book](const QJsonObject &data, const QString &error) {
            if (!self)
                return;
            ++self->m_updateDone;
            if (error.isEmpty()) {
                const QJsonObject bookInfo = data.value(QStringLiteral("bookInfo")).toObject();
                Book updated = book;
                ShidianClient::applyBookInfo(updated, bookInfo);
                const QVector<Chapter> chapters = ShidianClient::parseCatalog(bookInfo, updated);
                if (!chapters.isEmpty()) {
                    const QString lastTitle = chapters.last().title;
                    if (Book *p = JsonStore::instance()->findBook(book.url)) {
                        const bool changed = p->totalChapterNum != chapters.size()
                            || p->latestChapterTitle != lastTitle;
                        p->name = updated.name;
                        p->author = updated.author;
                        p->kind = updated.kind;
                        p->coverUrl = updated.coverUrl;
                        p->intro = updated.intro;
                        p->totalChapterNum = chapters.size();
                        p->latestChapterTitle = lastTitle;
                        p->latestChapterTime = QDateTime::currentMSecsSinceEpoch();
                        if (changed)
                            ++self->m_updateFound;
                        JsonStore::instance()->scheduleSaveBooks();
                        if (self->m_currentBook.url == book.url) {
                            self->m_currentBook.totalChapterNum = p->totalChapterNum;
                            self->m_currentBook.latestChapterTitle = p->latestChapterTitle;
                        }
                    }
                }
            }
            if (self->m_updateTotal > 1)
                self->setStatus(QStringLiteral("更新书架 %1/%2…")
                                    .arg(self->m_updateDone).arg(self->m_updateTotal));
            self->updateNextBook();
        });
        return;
    }
    BookSource source;
    for (const BookSource &s : JsonStore::instance()->sources()) {
        if (s.url() == book.origin) { source = s; break; }
    }
    if (book.url.isEmpty() || source.url().isEmpty()) {
        ++m_updateDone;
        updateNextBook();
        return;
    }
    const QString raw = book.tocUrl.isEmpty() ? book.url : book.tocUrl;
    RuleEngine::Context ctx;
    ctx.source = source.raw;
    ctx.book = book.toMap();
    ctx.baseUrl = raw;
    ctx.vars.insert(QStringLiteral("bookUrl"), book.url);
    const QString filled = RuleEngine::fillTemplate(raw, ctx);
    RequestSpec spec = HttpClient::parseSpec(filled, HttpClient::headersFromJson(source.header()));
    spec.body = RuleEngine::fillTemplate(QString::fromUtf8(spec.body), ctx).toUtf8();

    QPointer<AppController> self(this);
    const QString bookUrl = book.url;
    HttpClient::instance()->requestAsync(spec, [self, book, source, bookUrl, filled](
            const QByteArray &data, const QString &error, int status) {
        if (!self)
            return;
        ++self->m_updateDone;
        if (error.isEmpty() && status >= 200 && status < 300) {
            RuleEngine::Context c;
            c.content = QString::fromUtf8(data);
            c.baseUrl = filled;
            c.source = source.raw;
            c.book = book.toMap();
            const QVariantMap rules = source.rule(QStringLiteral("Toc"));
            const QVariantList items = RuleEngine::evalElements(
                rules.value(QStringLiteral("chapterList")).toString(), c);
            if (!items.isEmpty()) {
                QString lastTitle = RuleEngine::evalOn(
                    rules.value(QStringLiteral("chapterName")).toString(),
                    items.last(), c);
                if (lastTitle.isEmpty())
                    lastTitle = QStringLiteral("第 %1 章").arg(items.size());
                if (Book *p = JsonStore::instance()->findBook(bookUrl)) {
                    const bool changed = p->totalChapterNum != items.size()
                        || p->latestChapterTitle != lastTitle;
                    p->totalChapterNum = items.size();
                    p->latestChapterTitle = lastTitle;
                    p->latestChapterTime = QDateTime::currentMSecsSinceEpoch();
                    if (changed)
                        ++self->m_updateFound;
                    JsonStore::instance()->scheduleSaveBooks();
                    if (self->m_currentBook.url == bookUrl) {
                        self->m_currentBook.totalChapterNum = p->totalChapterNum;
                        self->m_currentBook.latestChapterTitle = p->latestChapterTitle;
                    }
                }
            }
        }
        if (self->m_updateTotal > 1)
            self->setStatus(QStringLiteral("更新书架 %1/%2…")
                                .arg(self->m_updateDone).arg(self->m_updateTotal));
        self->updateNextBook();
    }, 30000);
}

void AppController::search(const QString &key)
{
    m_changeSourceMode = false;   // 普通搜索退出换源过滤
    m_changeSourceSearchKey.clear();
    m_changeSourceSearchDone = false;
    m_changeSourceSearchActive = false;
    QString word = key.trimmed();
    const QJsonDocument doc = QJsonDocument::fromJson(
        Settings::string(QStringLiteral("searchKeywordConfig")).toUtf8());
    if (doc.isObject()) {
        const QJsonObject cfg = doc.object();
        for (const QJsonValue &v : cfg.value(QStringLiteral("replace")).toArray()) {
            const QJsonObject pair = v.toObject();
            const QString from = pair.value(QStringLiteral("from")).toString();
            if (!from.isEmpty())
                word.replace(from, pair.value(QStringLiteral("to")).toString());
        }
        for (const QJsonValue &v : cfg.value(QStringLiteral("block")).toArray()) {
            if (word.compare(v.toString(), Qt::CaseInsensitive) == 0) {
                setStatus(QStringLiteral("搜索词已被屏蔽"));
                return;
            }
        }
    }
    if (word.trimmed().isEmpty()) {
        setStatus(QStringLiteral("搜索词替换后为空"));
        return;
    }
    startSearch(word.trimmed(), true);
}

void AppController::searchForChangeSource(bool force)
{
    if (m_currentBook.name.isEmpty()) {
        setStatus(QStringLiteral("当前没有打开的书"));
        return;
    }
    // 同一本书的候选列表已经搜过：直接复用（legado 换源弹窗关闭后再次打开会读缓存搜索结果）。
    // 这样即使新源解析效果不好，也能立刻换下一个候选，不用从头扫全部书源。
    const QString key = m_currentBook.name.trimmed() + QLatin1Char('\n')
        + m_currentBook.author.trimmed() + QLatin1Char('\n')
        + QString::number(m_currentBook.type);
    if (!force && key == m_changeSourceSearchKey
        && (m_changeSourceSearchDone || m_changeSourceSearchActive)) {
        // 复用上次候选时也要保持换源过滤：搜索仍在进行的话，
        // 后续结果必须继续按当前书名筛选，不能混入普通搜索的其他书。
        m_changeSourceMode = true;
        setStatus(m_changeSourceSearchActive
                  ? QStringLiteral("换源搜索中：%1").arg(m_currentBook.name)
                  : QStringLiteral("换源候选 %1 个").arg(m_searchBooks.size()));
        return;
    }
    m_changeSourceSearchKey = key;
    m_changeSourceSearchDone = false;
    m_changeSourceSearchActive = true;
    m_changeSourceMode = true;
    m_changeSourceAuthor = m_currentBook.author.trimmed();
    startSearch(m_currentBook.name.trimmed(), false);
}

void AppController::endChangeSourceSearch()
{
    // 只退出过滤，不清空候选：下次打开同一本书直接复用，避免重复扫全部书源。
    // 搜索仍在进行时不能退出过滤，否则关闭弹窗后返回的结果会把别的书混进候选；
    // 普通搜索 search() 会显式清掉换源状态，所以这里保留到搜索结束也无副作用。
    if (m_changeSourceSearchActive)
        return;
    m_changeSourceMode = false;
}

void AppController::changeSource(int row)
{
    invalidateBookRequests();
    if (row < 0 || row >= m_searchBooks.size()) {
        setStatus(QStringLiteral("换源失败：无效的候选"));
        finishBookRequest(m_bookGeneration);
        emit changeSourceFinished(false, QStringLiteral("换源失败：无效的候选"));
        return;
    }
    Book src = m_searchBooks.at(row);
    // 继承当前书的书名/作者与阅读进度（对应 legado 换源保留进度）
    src.name = m_currentBook.name;
    src.author = m_currentBook.author;
    src.group = m_currentBook.group;
    src.durChapterIndex = m_currentBook.durChapterIndex;
    src.durChapterPos = m_currentBook.durChapterPos;
    src.durChapterTitle = m_currentBook.durChapterTitle;
    src.durChapterTime = QDateTime::currentMSecsSinceEpoch();
    src.inShelf = true;
    m_changeSourceOldUrl = m_currentBook.url;
    m_changeSourceNewWasOnShelf = JsonStore::instance()->findBook(src.url) != nullptr;
    m_changeSourcePending = true;
    m_changeSourcePendingUrl = src.url;
    // 先加入书架并重载；旧书源等正文确认可用后再移除（避免解析失败时丢书）。
    JsonStore::instance()->upsertBook(src);
    refreshShelf();
    emit changeSourcePendingChanged();
    setStatus(QStringLiteral("正在换源：%1…").arg(src.originName));
    openBookInternal(src.url, src.origin, false);
}

void AppController::finishChangeSource(bool success, const QString &message)
{
    if (!m_changeSourcePending)
        return;
    const QString newUrl = m_changeSourcePendingUrl;
    const QString oldUrl = m_changeSourceOldUrl;
    const bool newWasOnShelf = m_changeSourceNewWasOnShelf;
    m_changeSourcePending = false;
    m_changeSourcePendingUrl.clear();
    m_changeSourceOldUrl.clear();
    m_changeSourceNewWasOnShelf = false;
    emit changeSourcePendingChanged();

    if (success) {
        if (!oldUrl.isEmpty() && oldUrl != newUrl) {
            JsonStore::instance()->removeBook(oldUrl);
            m_search.setInShelf(oldUrl, false);
        }
        m_search.setInShelf(newUrl, true);
        refreshShelf();
    } else if (!newUrl.isEmpty() && !newWasOnShelf) {
        // 换源失败：撤回刚试换的书源，阅读页回到原来的书；候选列表保持不动。
        JsonStore::instance()->removeBook(newUrl);
        m_search.setInShelf(newUrl, false);
        refreshShelf();
        if (!oldUrl.isEmpty() && oldUrl != newUrl && m_currentBook.url != oldUrl) {
            if (Book *oldBook = JsonStore::instance()->findBook(oldUrl))
                openBookInternal(oldUrl, oldBook->origin, false);
        }
    }
    // 弹窗里的失败提示优先于 openBookInternal 重载旧书时的状态文字。
    setStatus(message);
    emit changeSourceFinished(success, message);
}

void AppController::maybeFinishChangeSourceSuccess()
{
    if (!m_changeSourcePending)
        return;
    if (m_currentBook.url != m_changeSourcePendingUrl)
        return;
    if (m_currentContent.trimmed().isEmpty())
        return;
    finishChangeSource(true, QStringLiteral("已换源：%1").arg(m_currentBook.originName));
}

void AppController::failChangeSourceIfPending(const QString &bookUrl, const QString &message)
{
    if (!m_changeSourcePending)
        return;
    if (!bookUrl.isEmpty() && bookUrl != m_changeSourcePendingUrl)
        return;
    finishChangeSource(false, message);
}

void AppController::startSearch(const QString &key, bool trackHistory)
{
    const QString word = key.trimmed();
    if (word.isEmpty())
        return;
    if (trackHistory) {
        JsonStore::instance()->addSearchHistory(word);
        emit searchHistoryChanged();
    }
    // 新一代搜索：上一轮仍在飞的请求回调直接丢弃，避免旧结果污染新列表。
    ++m_searchGeneration;
    m_searchQueue.clear();
    m_searchWord = word;
    m_searchBooks.clear();
    m_search.setBooks(m_searchBooks);
    setBusy(true);
    setStatus(QStringLiteral("搜索中：%1").arg(word));
    m_pendingSearches = 0;
    m_searchInFlight = 0;

    const QVector<BookSource> &all = JsonStore::instance()->sources();
    for (const BookSource &s : all) {
        // 文本 / 音频 / 图片书源都参与搜索（对应 legado 全类型搜索）
        if (!s.enabled() || s.searchUrl().isEmpty() || s.type() < 0 || s.type() > 2)
            continue;
        m_searchQueue.append(s);
    }
    if (m_searchQueue.isEmpty()) {
        setBusy(false);
        m_changeSourceSearchActive = false;
        if (m_changeSourceMode)
            m_changeSourceSearchDone = true;
        setStatus(QStringLiteral("没有可用于搜索的书源"));
        return;
    }
    // 先返回让搜索页 / 换源弹窗完成一帧渲染，再分批准备请求。
    // 原实现在这里同步遍历全部书源并执行 fillTemplate（可能创建 QJSEngine 跑 JS），
    // 书源多时点「换源」要卡好几秒弹窗才出来。
    const int gen = m_searchGeneration;
    QTimer::singleShot(0, this, [this, gen] {
        if (gen == m_searchGeneration)
            searchNextSource();
    });
}

void AppController::searchNextSource()
{
    // 每帧只占用很短一段时间：单个搜索规则可能执行 JS，连续几百个会长时间
    // 占用 GUI 线程，导致换源弹窗 / 搜索结果列表滚动明显卡顿。
    // 这里按时间预算处理，剩余的留到下一帧（16ms 后）继续。
    QElapsedTimer budget;
    budget.start();
    // 同时最多 8 个在飞请求：书源上百时避免几十个响应在同一帧内
    // 连续触发规则解析，把换源弹窗和搜索列表滚动卡住。
    while (!m_searchQueue.isEmpty() && budget.elapsed() < 8 && m_searchInFlight < 8) {
        const BookSource s = m_searchQueue.takeFirst();
        RuleEngine::Context ctx;
        ctx.vars.insert(QStringLiteral("searchKey"), m_searchWord);
        ctx.vars.insert(QStringLiteral("page"), 1);
        ctx.source = s.raw;
        ctx.baseUrl = s.url();
        const QString raw = RuleEngine::fillTemplate(s.searchUrl(), ctx);
        // legado 行为：相对 URL 基于书源 bookSourceUrl 解析；@js: / {{ }} / data: 不处理
        QString resolved = raw;
        if (!raw.startsWith(QStringLiteral("@js"))
            && !raw.startsWith(QStringLiteral("{{"))
            && !raw.startsWith(QStringLiteral("data:"))
            && !raw.contains(QStringLiteral("://"))) {
            resolved = HttpClient::absoluteUrl(s.url(), raw);
        }
        RequestSpec spec = HttpClient::parseSpec(resolved, HttpClient::headersFromJson(s.header()));
        spec.body = RuleEngine::fillTemplate(QString::fromUtf8(spec.body), ctx).toUtf8();
        ++m_pendingSearches;
        ++m_searchInFlight;
        QPointer<AppController> self(this);
        const BookSource source = s;
        const QString word = m_searchWord;
        const int gen = m_searchGeneration;
        HttpClient::instance()->requestAsync(spec, [self, word, source, gen](
                const QByteArray &data, const QString &error, int status) {
            if (!self || gen != self->m_searchGeneration)
                return;
            self->m_searchInFlight = qMax(0, self->m_searchInFlight - 1);
            if (error.isEmpty() && status >= 200 && status < 300)
                self->parseRemoteSearch(word, source, QString::fromUtf8(data));
            self->m_pendingSearches = qMax(0, self->m_pendingSearches - 1);
            if (self->m_pendingSearches == 0 && self->m_searchQueue.isEmpty()) {
                self->setBusy(false);
                self->m_changeSourceSearchActive = false;
                if (self->m_changeSourceMode)
                    self->m_changeSourceSearchDone = true;
                self->setStatus(QStringLiteral("搜索完成，找到 %1 本").arg(self->m_searchBooks.size()));
            }
        });
    }
    if (!m_searchQueue.isEmpty()) {
        const int gen = m_searchGeneration;
        QTimer::singleShot(16, this, [this, gen] {
            if (gen == m_searchGeneration)
                searchNextSource();
        });
    } else if (m_pendingSearches == 0) {
        // 极端情况：所有请求都同步失败，没有回调再触发收尾。
        setBusy(false);
        m_changeSourceSearchActive = false;
        if (m_changeSourceMode)
            m_changeSourceSearchDone = true;
        setStatus(QStringLiteral("搜索完成，找到 %1 本").arg(m_searchBooks.size()));
    }
}

void AppController::parseRemoteSearch(const QString &key, const BookSource &source,
                                      const QString &html)
{
    const QVariantMap rules = source.rule(QStringLiteral("Search"));
    RuleEngine::Context ctx;
    ctx.content = html;
    ctx.baseUrl = source.url();
    ctx.source = source.raw;
    ctx.vars.insert(QStringLiteral("searchKey"), key);
    ctx.vars.insert(QStringLiteral("page"), 1);

    const QVariantList items = RuleEngine::evalElements(
        rules.value(QStringLiteral("bookList")).toString(), ctx);
    // 新结果先收集，最后一次性插入模型，避免每解析完一个书源就 reset 整表。
    QVector<Book> added;
    for (const QVariant &item : items) {
        Book b;
        b.name = RuleEngine::evalOn(rules.value(QStringLiteral("name")).toString(), item, ctx);
        if (b.name.isEmpty())
            continue;
        if (m_changeSourceMode) {
            // 换源搜索：只保留书名相同、且类型一致的候选（文本/音频/图片不可混用）
            const QString want = m_currentBook.name.trimmed();
            if (b.name.trimmed().compare(want, Qt::CaseInsensitive) != 0)
                continue;
            if (source.type() != m_currentBook.type)
                continue;
        }
        b.author = RuleEngine::evalOn(rules.value(QStringLiteral("author")).toString(), item, ctx);
        b.intro = RuleEngine::evalOn(rules.value(QStringLiteral("intro")).toString(), item, ctx);
        b.kind = RuleEngine::evalOn(rules.value(QStringLiteral("kind")).toString(), item, ctx);
        b.latestChapterTitle = RuleEngine::evalOn(
            rules.value(QStringLiteral("lastChapter")).toString(), item, ctx);
        const QString rawUrl = RuleEngine::evalOn(
            rules.value(QStringLiteral("bookUrl")).toString(), item, ctx);
        b.url = HttpClient::absoluteUrl(source.url(), rawUrl);
        if (b.url.isEmpty())
            continue;
        b.tocUrl = b.url;
        b.coverUrl = HttpClient::absoluteUrl(
            source.url(), RuleEngine::evalOn(rules.value(QStringLiteral("coverUrl")).toString(), item, ctx));
        b.origin = source.url();
        b.originName = source.name();
        b.type = source.type();
        b.inShelf = JsonStore::instance()->findBook(b.url) != nullptr;
        bool dup = false;
        for (const Book &old : m_searchBooks) {
            if (old.url == b.url) { dup = true; break; }
        }
        if (!dup) {
            m_searchBooks.append(b);
            added.append(b);
        }
    }
    m_search.appendBooks(added);
}

// ---------------------------------------------------------------------------
// 发现（对应 legado ExploreFragment / ExploreShowActivity）
// ---------------------------------------------------------------------------
QVariantList AppController::parseExploreKinds(const BookSource &source) const
{
    QVariantList out;
    QString rule = source.raw.value(QStringLiteral("exploreUrl")).toString().trimmed();
    if (rule.isEmpty())
        return out;
    if (rule.startsWith(QStringLiteral("<js>"), Qt::CaseInsensitive)
        || rule.startsWith(QStringLiteral("@js:"), Qt::CaseInsensitive)) {
        QString code;
        if (rule.startsWith(QStringLiteral("@js:"), Qt::CaseInsensitive)) {
            code = rule.mid(4);
        } else {
            const int end = rule.lastIndexOf(QStringLiteral("</js>"), -1, Qt::CaseInsensitive);
            code = rule.mid(4, end > 4 ? end - 4 : -1);
        }
        RuleEngine::Context ctx;
        ctx.source = source.raw;
        ctx.baseUrl = source.url();
        rule = RuleEngine::runJs(code, ctx, QString()).trimmed();
        if (rule.isEmpty()) {
            QVariantMap err;
            err.insert(QStringLiteral("title"), QStringLiteral("发现规则执行失败"));
            err.insert(QStringLiteral("url"), QString());
            out.append(err);
            return out;
        }
    }
    if (rule.startsWith(QLatin1Char('['))) {
        QJsonParseError perr;
        const QJsonDocument doc = QJsonDocument::fromJson(rule.toUtf8(), &perr);
        if (doc.isArray()) {
            for (const QJsonValue &v : doc.array()) {
                const QJsonObject o = v.toObject();
                const QString title = o.value(QStringLiteral("title")).toString().trimmed();
                if (title.isEmpty())
                    continue;
                QVariantMap m;
                m.insert(QStringLiteral("title"), title);
                m.insert(QStringLiteral("url"), o.value(QStringLiteral("url")).toString());
                const QJsonObject st = o.value(QStringLiteral("style")).toObject();
                if (!st.isEmpty()) {
                    m.insert(QStringLiteral("span"),
                             st.value(QStringLiteral("layout_flexBasisPercent")).toDouble(0));
                }
                out.append(m);
            }
            return out;
        }
    }
    const QStringList lines = rule.split(QRegularExpression(QStringLiteral("(&&|\\n)+")),
                                         Qt::SkipEmptyParts);
    for (const QString &raw : lines) {
        const QString line = raw.trimmed();
        if (line.isEmpty())
            continue;
        QString title = line;
        QString url;
        const int pos = line.indexOf(QStringLiteral("::"));
        if (pos >= 0) {
            title = line.left(pos).trimmed();
            url = line.mid(pos + 2).trimmed();
        }
        if (title.isEmpty())
            continue;
        QVariantMap m;
        m.insert(QStringLiteral("title"), title);
        m.insert(QStringLiteral("url"), url);
        out.append(m);
    }
    return out;
}

QVariantList AppController::exploreCategories(const QString &sourceUrl) const
{
    for (const BookSource &s : JsonStore::instance()->sources()) {
        if (s.url() == sourceUrl)
            return parseExploreKinds(s);
    }
    return QVariantList();
}

QString AppController::resolveExploreUrl(const BookSource &source, const QString &url, int page) const
{
    QString out = url.trimmed();
    out.replace(QStringLiteral("{{source.bookSourceUrl}}"), source.url());
    out.replace(QStringLiteral("{{source.bookSourceName}}"), source.name());
    out.replace(QStringLiteral("{{source.bookSourceGroup}}"), source.group());
    out.replace(QStringLiteral("{{source.bookSourceComment}}"),
                source.raw.value(QStringLiteral("bookSourceComment")).toString());
    out.replace(QStringLiteral("{{page}}"), QString::number(page));
    out.replace(QStringLiteral("{{searchKey}}"), QString());
    if (out.startsWith(QStringLiteral("<js>"), Qt::CaseInsensitive)) {
        const int end = out.indexOf(QStringLiteral("</js>"), 4, Qt::CaseInsensitive);
        if (end > 0) {
            RuleEngine::Context ctx;
            ctx.source = source.raw;
            ctx.baseUrl = source.url();
            ctx.vars.insert(QStringLiteral("page"), page);
            out = RuleEngine::runJs(out.mid(4, end - 4), ctx, QString()).trimmed();
        }
    } else if (out.startsWith(QStringLiteral("@js:"), Qt::CaseInsensitive)) {
        RuleEngine::Context ctx;
        ctx.source = source.raw;
        ctx.baseUrl = source.url();
        ctx.vars.insert(QStringLiteral("page"), page);
        out = RuleEngine::runJs(out.mid(4), ctx, QString()).trimmed();
    }
    if (!out.isEmpty() && !out.contains(QStringLiteral("://"))
        && !out.startsWith(QStringLiteral("data:"))
        && !out.startsWith(QStringLiteral("@js"), Qt::CaseInsensitive)) {
        out = HttpClient::absoluteUrl(source.url(), out);
    }
    return out;
}

void AppController::exploreBooks(const QString &sourceUrl, const QString &categoryUrl)
{
    m_exploreSourceUrl = sourceUrl;
    m_exploreCategoryUrl = categoryUrl;
    m_explorePage = 1;
    m_exploreHasMore = true;
    m_explorePaged = categoryUrl.contains(QStringLiteral("{{page}}"));
    m_exploreBooks.clear();
    m_explore.setBooks(m_exploreBooks);
    fetchExplorePage();
}

void AppController::exploreMore()
{
    if (!m_shidianSearchKey.isEmpty()) {
        if (m_exploreLoading || !m_exploreHasMore)
            return;
        shidianSearchPage(m_shidianSearchPage + 1, m_shidianSearchGeneration);
        return;
    }
    if (m_exploreLoading || !m_exploreHasMore)
        return;
    fetchExplorePage();
}

void AppController::fetchExplorePage()
{
    BookSource source;
    for (const BookSource &s : JsonStore::instance()->sources()) {
        if (s.url() == m_exploreSourceUrl) {
            source = s;
            break;
        }
    }
    if (source.url().isEmpty()) {
        m_exploreLoading = false;
        m_exploreHasMore = false;
        setStatus(QStringLiteral("书源不存在"));
        emit exploreChanged();
        return;
    }
    if (m_exploreCategoryUrl.trimmed().isEmpty()) {
        m_exploreLoading = false;
        m_exploreHasMore = false;
        setStatus(QStringLiteral("该分类没有发现地址"));
        emit exploreChanged();
        return;
    }
    const QString resolved = resolveExploreUrl(source, m_exploreCategoryUrl, m_explorePage);
    RequestSpec spec = HttpClient::parseSpec(resolved, HttpClient::headersFromJson(source.header()));
    m_exploreLoading = true;
    emit exploreChanged();
    setStatus(QStringLiteral("发现加载中…"));
    QPointer<AppController> self(this);
    const BookSource src = source;
    const int page = m_explorePage;
    HttpClient::instance()->requestAsync(spec, [self, src, resolved, page](
            const QByteArray &data, const QString &error, int status) {
        if (!self)
            return;
        self->m_exploreLoading = false;
        if (!error.isEmpty() || status < 200 || status >= 300) {
            self->m_exploreHasMore = false;
            self->m_exploreMessage = QStringLiteral("发现加载失败：")
                + (error.isEmpty() ? QStringLiteral("HTTP ") + QString::number(status) : error);
            self->setStatus(self->m_exploreMessage);
            qWarning("[explore] request failed url=%s status=%d error=%s",
                     qPrintable(resolved), status, qPrintable(error));
            emit self->exploreChanged();
            return;
        }
        self->parseExplorePage(src, QString::fromUtf8(data), resolved, page);
    }, 30000);
}

void AppController::parseExplorePage(const BookSource &source, const QString &html,
                                     const QString &baseUrl, int page)
{
    RuleEngine::Context ctx;
    ctx.content = html;
    ctx.baseUrl = baseUrl;
    ctx.source = source.raw;
    ctx.vars.insert(QStringLiteral("page"), page);
    QVariantMap rules = source.rule(QStringLiteral("Explore"));
    if (rules.value(QStringLiteral("bookList")).toString().isEmpty())
        rules = source.rule(QStringLiteral("Search"));   // 兼容只配置搜索规则的书源

    const QVariantList items = RuleEngine::evalElements(
        rules.value(QStringLiteral("bookList")).toString(), ctx);
    int added = 0;
    for (const QVariant &item : items) {
        Book b;
        b.name = RuleEngine::evalOn(rules.value(QStringLiteral("name")).toString(), item, ctx);
        if (b.name.isEmpty())
            continue;
        b.author = RuleEngine::evalOn(rules.value(QStringLiteral("author")).toString(), item, ctx);
        b.intro = RuleEngine::evalOn(rules.value(QStringLiteral("intro")).toString(), item, ctx);
        b.kind = RuleEngine::evalOn(rules.value(QStringLiteral("kind")).toString(), item, ctx);
        b.latestChapterTitle = RuleEngine::evalOn(
            rules.value(QStringLiteral("lastChapter")).toString(), item, ctx);
        const QString rawUrl = RuleEngine::evalOn(
            rules.value(QStringLiteral("bookUrl")).toString(), item, ctx);
        b.url = HttpClient::absoluteUrl(baseUrl, rawUrl);
        if (b.url.isEmpty())
            continue;
        b.tocUrl = b.url;
        b.coverUrl = HttpClient::absoluteUrl(baseUrl, RuleEngine::evalOn(
            rules.value(QStringLiteral("coverUrl")).toString(), item, ctx));
        b.origin = source.url();
        b.originName = source.name();
        b.type = source.type();
        b.inShelf = JsonStore::instance()->findBook(b.url) != nullptr;
        bool dup = false;
        for (const Book &old : m_exploreBooks) {
            if (old.url == b.url) {
                dup = true;
                break;
            }
        }
        if (!dup) {
            m_exploreBooks.append(b);
            ++added;
        }
    }
    m_explore.setBooks(m_exploreBooks);
    if (added == 0 || !m_explorePaged)
        m_exploreHasMore = false;
    else
        ++m_explorePage;
    if (m_exploreBooks.isEmpty())
        m_exploreMessage = QStringLiteral("未解析到书籍（共匹配 %1 个节点，书源规则可能不匹配）")
                               .arg(items.size());
    else
        m_exploreMessage = QStringLiteral("发现 %1 本").arg(m_exploreBooks.size());
    setStatus(m_exploreMessage);
    emit exploreChanged();
}

QVariantMap AppController::exploreBookAt(int row) const
{
    return m_explore.get(row);
}

void AppController::addExploreBookToShelf(int row)
{
    if (row < 0 || row >= m_exploreBooks.size())
        return;
    const Book book = m_exploreBooks.at(row);
    addBookToShelf(book.url, book.origin);
}

// ---------------------------------------------------------------------------
// 识典古籍（发现页专用）
// ---------------------------------------------------------------------------
void AppController::loadShidianRecommend(bool force)
{
    if (!m_shidian)
        return;
    if (m_shidianLoading)
        return;
    if (m_shidianLoaded && !force && !m_shidianRecommend.isEmpty())
        return;
    m_shidianLoading = true;
    m_shidianMessage.clear();
    emit shidianChanged();
    QPointer<AppController> self(this);
    m_shidian->fetchRecommend([self](const QJsonObject &data, const QString &error) {
        if (!self)
            return;
        self->m_shidianLoading = false;
        if (!error.isEmpty()) {
            self->m_shidianMessage = error;
            self->setStatus(QStringLiteral("识典古籍加载失败：") + error);
            emit self->shidianChanged();
            return;
        }
        self->parseShidianRecommend(data);
    });
}

void AppController::parseShidianRecommend(const QJsonObject &data)
{
    QVariantList groups;
    const QJsonArray list = data.value(QStringLiteral("recommendList")).toArray();
    for (const QJsonValue &gv : list) {
        const QJsonObject g = gv.toObject();
        const QString theme = ChineseConverter::t2s(
            g.value(QStringLiteral("theme")).toString()).trimmed();
        QVariantList books;
        const QJsonArray bookList = g.value(QStringLiteral("bookList")).toArray();
        for (const QJsonValue &bv : bookList) {
            Book b = ShidianClient::parseRecommendBook(bv.toObject());
            if (b.name.isEmpty() || ShidianClient::bookIdFromUrl(b.url).isEmpty())
                continue;
            b.inShelf = JsonStore::instance()->findBook(b.url) != nullptr;
            m_shidianBooks.insert(b.url, b);
            QVariantMap m;
            m.insert(QStringLiteral("url"), b.url);
            m.insert(QStringLiteral("origin"), b.origin);
            m.insert(QStringLiteral("name"), b.name);
            m.insert(QStringLiteral("author"), b.author);
            m.insert(QStringLiteral("intro"), b.intro);
            m.insert(QStringLiteral("cover"), b.coverUrl);
            m.insert(QStringLiteral("coverUrl"), b.coverUrl);
            m.insert(QStringLiteral("originName"), b.originName);
            m.insert(QStringLiteral("latest"), b.latestChapterTitle);
            m.insert(QStringLiteral("kind"), b.kind);
            m.insert(QStringLiteral("type"), b.type);
            m.insert(QStringLiteral("inShelf"), b.inShelf);
            books.append(m);
        }
        if (books.isEmpty())
            continue;
        QVariantMap gm;
        gm.insert(QStringLiteral("theme"), theme.isEmpty() ? QStringLiteral("推荐") : theme);
        gm.insert(QStringLiteral("books"), books);
        groups.append(gm);
    }
    m_shidianRecommend = groups;
    m_shidianLoaded = true;
    m_shidianMessage = groups.isEmpty() ? QStringLiteral("暂无推荐书籍") : QString();
    emit shidianChanged();
}

void AppController::shidianSearch(const QString &keyword)
{
    const QString key = keyword.trimmed();
    if (key.isEmpty()) {
        setStatus(QStringLiteral("请输入搜索关键词"));
        return;
    }
    ++m_shidianSearchGeneration;
    m_shidianSearchKey = key;
    m_shidianSearchId.clear();
    m_shidianSearchPage = 0;
    m_exploreBooks.clear();
    m_explore.setBooks(m_exploreBooks);
    m_exploreLoading = true;
    m_exploreHasMore = false;
    m_exploreMessage.clear();
    emit exploreChanged();
    setStatus(QStringLiteral("正在搜索识典古籍…"));
    shidianSearchPage(1, m_shidianSearchGeneration);
}

void AppController::shidianSearchPage(int pageNum, int generation)
{
    if (!m_shidian || m_shidianSearchKey.isEmpty())
        return;
    m_exploreLoading = true;
    emit exploreChanged();
    const QString key = m_shidianSearchKey;
    const QString searchId = m_shidianSearchId;
    QPointer<AppController> self(this);
    m_shidian->fetchSearch(key, pageNum, searchId,
        [self, pageNum, generation](const QJsonObject &data, const QString &error) {
        if (!self || generation != self->m_shidianSearchGeneration)
            return;
        self->m_exploreLoading = false;
        if (!error.isEmpty()) {
            if (pageNum <= 1) {
                self->m_exploreBooks.clear();
                self->m_explore.setBooks(self->m_exploreBooks);
                self->m_exploreHasMore = false;
                self->m_exploreMessage = QStringLiteral("搜索失败：") + error;
                self->setStatus(self->m_exploreMessage);
            } else {
                self->setStatus(QStringLiteral("加载更多失败：") + error);
            }
            emit self->exploreChanged();
            return;
        }
        const QJsonArray list = data.value(QStringLiteral("searchBookList")).toArray();
        QVector<Book> added;
        for (const QJsonValue &iv : list) {
            const QJsonObject bookObj = iv.toObject().value(QStringLiteral("book")).toObject();
            Book b = ShidianClient::parseSearchBook(bookObj);
            if (b.name.isEmpty() || ShidianClient::bookIdFromUrl(b.url).isEmpty())
                continue;
            if (JsonStore::instance()->findBook(b.url) != nullptr)
                b.inShelf = true;
            self->m_shidianBooks.insert(b.url, b);
            bool dup = false;
            if (pageNum > 1) {
                for (const Book &old : self->m_exploreBooks) {
                    if (old.url == b.url) { dup = true; break; }
                }
            }
            if (!dup)
                added.append(b);
        }
        if (pageNum <= 1) {
            self->m_exploreBooks = added;
            self->m_explore.setBooks(self->m_exploreBooks);
        } else {
            self->m_exploreBooks += added;
            self->m_explore.appendBooks(added);
        }
        self->m_shidianSearchPage = data.value(QStringLiteral("pageNum")).toInt(pageNum);
        const QString newSearchId = data.value(QStringLiteral("searchId")).toString();
        if (!newSearchId.isEmpty())
            self->m_shidianSearchId = newSearchId;
        self->m_exploreHasMore = data.value(QStringLiteral("hasMore")).toBool(false)
            && !added.isEmpty();
        const int total = data.value(QStringLiteral("total")).toInt(self->m_exploreBooks.size());
        self->m_exploreMessage = pageNum <= 1
            ? (self->m_exploreBooks.isEmpty()
                   ? QStringLiteral("没有找到相关书籍")
                   : QStringLiteral("共找到 %1 本（识典古籍）").arg(total))
            : QStringLiteral("已加载 %1 本（识典古籍）").arg(self->m_exploreBooks.size());
        if (pageNum <= 1)
            self->setStatus(self->m_exploreMessage);
        emit self->exploreChanged();
    });
}

bool AppController::isBookOnShelf(const QString &url) const
{
    return JsonStore::instance()->findBook(url) != nullptr;
}

void AppController::addBookToShelf(const QString &url, const QString &origin)
{
    Book book;
    if (Book *p = JsonStore::instance()->findBook(url)) {
        book = *p;
    } else {
        for (const Book &b : m_searchBooks) {
            if (b.url == url) { book = b; break; }
        }
        if (book.url.isEmpty()) {
            for (const Book &b : m_exploreBooks) {
                if (b.url == url) { book = b; break; }
            }
        }
        if (book.url.isEmpty() && m_shidianBooks.contains(url))
            book = m_shidianBooks.value(url);
    }
    if (book.url.isEmpty()) {
        setStatus(QStringLiteral("加入书架失败：未找到书籍信息"));
        return;
    }
    book.origin = origin.isEmpty() ? book.origin : origin;
    book.inShelf = true;
    if (book.durChapterTime == 0)
        book.durChapterTime = QDateTime::currentMSecsSinceEpoch();
    JsonStore::instance()->upsertBook(book);
    m_shidianBooks.insert(book.url, book);
    for (Book &b : m_searchBooks) {
        if (b.url == book.url) b.inShelf = true;
    }
    for (Book &b : m_exploreBooks) {
        if (b.url == book.url) b.inShelf = true;
    }
    m_search.setInShelf(book.url, true);
    m_explore.setInShelf(book.url, true);
    refreshShelf();
    setStatus(QStringLiteral("已加入书架：%1").arg(book.name));
}

void AppController::openShelfBook(int row)
{
    const QVariantMap m = m_shelf.get(row);
    if (m.isEmpty())
        return;
    openBook(m.value(QStringLiteral("url")).toString(),
             m.value(QStringLiteral("origin")).toString());
}

void AppController::openBook(const QString &url, const QString &origin)
{
    openBookInternal(url, origin, true);
}

void AppController::openBookInternal(const QString &url, const QString &origin,
                                     bool invalidateRequests)
{
    if (invalidateRequests)
        invalidateBookRequests();
    const int bookGeneration = m_bookGeneration;

    Book book;
    if (Book *p = JsonStore::instance()->findBook(url)) {
        book = *p;
    } else {
        for (const Book &b : m_searchBooks) {
            if (b.url == url) { book = b; break; }
        }
        if (book.url.isEmpty()) {
            for (const Book &b : m_exploreBooks) {
                if (b.url == url) { book = b; break; }
            }
        }
        if (book.url.isEmpty() && m_shidianBooks.contains(url))
            book = m_shidianBooks.value(url);
    }
    if (book.url.isEmpty()) {
        setStatus(QStringLiteral("未找到该书籍"));
        failChangeSourceIfPending(url, QStringLiteral("换源失败：未找到该书籍"));
        finishBookRequest(bookGeneration);
        return;
    }
    if (!origin.isEmpty())
        book.origin = origin;
    // 从搜索/发现直接开始阅读时自动加入书架（legado 行为）。
    if (book.origin != QStringLiteral("loc_book")
        && JsonStore::instance()->findBook(book.url) == nullptr) {
        book.inShelf = true;
        if (book.durChapterTime == 0)
            book.durChapterTime = QDateTime::currentMSecsSinceEpoch();
        JsonStore::instance()->upsertBook(book);
        refreshShelf();
    }
    m_currentBook = book;
    m_currentBookName = book.name;
    m_currentChapterIndex = -1;
    m_currentChapterTitle.clear();
    m_currentContent.clear();
    m_rawContent.clear();
    m_currentChapterBaseUrl.clear();
    m_chaptersList.clear();
    m_chapters.setChapters(m_chaptersList);
    m_progress = 0;
    emit readerChanged();
    emit openReaderRequested();

    if (book.origin == QStringLiteral("loc_book")) {
        if (EpubBook::isEpub(book.url)) {
            m_chaptersList = EpubBook::chapters(book.url);
        } else {
            if (m_localBookUrl != book.url || m_localText.isEmpty()) {
                m_localText = LocalBook::readText(book.url, book.charset);
                m_localBookUrl = book.url;
            }
            m_chaptersList = LocalBook::parseChapters(book.url, m_localText);
        }
        m_chapters.setChapters(m_chaptersList);
        if (book.totalChapterNum != m_chaptersList.size()) {
            if (Book *p = JsonStore::instance()->findBook(book.url))
                p->totalChapterNum = m_chaptersList.size();
            JsonStore::instance()->saveBooks();
            refreshShelf();
        }
        if (m_chaptersList.isEmpty()) {
            finishBookRequest(bookGeneration);
        } else {
            loadChapter(qBound(0, book.durChapterIndex, int(m_chaptersList.size()) - 1));
        }
        return;
    }

    if (ShidianClient::isShidianOrigin(book.origin)) {
        openShidianBook(book, bookGeneration);
        return;
    }

    BookSource source;
    for (const BookSource &s : JsonStore::instance()->sources()) {
        if (s.url() == book.origin) { source = s; break; }
    }
    if (source.url().isEmpty()) {
        setStatus(QStringLiteral("找不到对应书源：%1").arg(book.origin));
        failChangeSourceIfPending(book.url, QStringLiteral("换源失败：找不到对应书源"));
        finishBookRequest(bookGeneration);
        return;
    }
    const QString raw = book.tocUrl.isEmpty() ? book.url : book.tocUrl;
    RuleEngine::Context ctx;
    ctx.vars.insert(QStringLiteral("bookUrl"), book.url);
    ctx.source = source.raw;
    ctx.book = book.toMap();
    ctx.baseUrl = raw;
    const QString filled = RuleEngine::fillTemplate(raw, ctx);
    RequestSpec spec = HttpClient::parseSpec(filled, HttpClient::headersFromJson(source.header()));
    spec.body = RuleEngine::fillTemplate(QString::fromUtf8(spec.body), ctx).toUtf8();
    // 目录优先用本地缓存秒开（legado 行为）：有缓存直接进正文，网络刷新在后台进行；
    // 没有缓存才提示「加载目录中…」。
    const QVector<Chapter> cachedToc = loadCachedToc(book);
    if (!cachedToc.isEmpty()) {
        m_chaptersList = cachedToc;
        m_chapters.setChapters(cachedToc);
        loadChapter(qBound(0, book.durChapterIndex, int(cachedToc.size()) - 1));
    } else {
        setBusy(true);
        setStatus(QStringLiteral("加载目录中…"));
    }
    QPointer<AppController> self(this);
    // 请求捕获世代 + 书籍 + 书源；任何更新 / 换源 / 离开都会让旧回调失效。
    HttpClient::instance()->requestAsync(spec, [self, book, bookGeneration](const QByteArray &data,
            const QString &error, int status) {
        if (!self)
            return;
        if (!self->isBookRequestCurrent(bookGeneration, book.url, book.origin))
            return;   // 失效请求不得写目录、正文、当前章节或 busy

        if (!error.isEmpty() || status < 200 || status >= 300) {
            self->finishBookRequest(bookGeneration);
            // 已经用缓存目录进入正文时，后台刷新失败静默处理，不打扰阅读
            if (!self->m_chaptersList.isEmpty())
                return;
            const QVector<Chapter> cached = self->loadCachedToc(book);
            if (!cached.isEmpty()) {
                self->m_chaptersList = cached;
                self->m_chapters.setChapters(cached);
                self->setStatus(QStringLiteral("目录加载失败，已使用本地缓存（%1 章）")
                                    .arg(cached.size()));
                self->loadChapter(book.durChapterIndex);
            } else {
                self->setStatus(QStringLiteral("目录加载失败：") + error);
                self->failChangeSourceIfPending(book.url,
                    QStringLiteral("换源失败：目录加载失败（%1）").arg(error));
            }
            return;
        }
        self->parseToc(book, data, bookGeneration);
    });
}

void AppController::openShidianBook(const Book &book, int bookGeneration)
{
    const QString bookId = ShidianClient::bookIdFromUrl(book.url);
    // 目录优先用本地缓存秒开（同在线书源行为），网络刷新在后台进行
    const QVector<Chapter> cachedToc = loadCachedToc(book);
    if (!cachedToc.isEmpty()) {
        m_chaptersList = cachedToc;
        m_chapters.setChapters(cachedToc);
        loadChapter(qBound(0, book.durChapterIndex, int(cachedToc.size()) - 1));
    } else {
        setBusy(true);
        setStatus(QStringLiteral("加载目录中…"));
    }
    if (bookId.isEmpty() || !m_shidian) {
        setStatus(QStringLiteral("识典古籍书籍地址无效"));
        finishBookRequest(bookGeneration);
        return;
    }
    QPointer<AppController> self(this);
    m_shidian->fetchBookInfo(bookId, [self, book, bookGeneration](
            const QJsonObject &data, const QString &error) {
        if (!self || !self->isBookRequestCurrent(bookGeneration, book.url, book.origin))
            return;
        if (!error.isEmpty()) {
            self->finishBookRequest(bookGeneration);
            if (!self->m_chaptersList.isEmpty())
                return;   // 已用缓存目录进入正文，后台刷新失败静默
            const QVector<Chapter> cached = self->loadCachedToc(book);
            if (!cached.isEmpty()) {
                self->m_chaptersList = cached;
                self->m_chapters.setChapters(cached);
                self->setStatus(QStringLiteral("目录加载失败，已使用本地缓存（%1 章）")
                                    .arg(cached.size()));
                self->loadChapter(book.durChapterIndex);
            } else {
                self->setStatus(QStringLiteral("目录加载失败：") + error);
                self->failChangeSourceIfPending(book.url,
                    QStringLiteral("换源失败：目录加载失败（%1）").arg(error));
            }
            return;
        }
        self->parseShidianToc(book, data.value(QStringLiteral("bookInfo")).toObject(),
                              bookGeneration);
    });
}

void AppController::parseShidianToc(const Book &book, const QJsonObject &bookInfo,
                                    int bookGeneration)
{
    if (!isBookRequestCurrent(bookGeneration, book.url, book.origin))
        return;
    Book updated = book;
    ShidianClient::applyBookInfo(updated, bookInfo);
    updated.origin = ShidianClient::origin();
    updated.originName = ShidianClient::originName();
    QVector<Chapter> chapters = ShidianClient::parseCatalog(bookInfo, updated);
    if (!isBookRequestCurrent(bookGeneration, book.url, book.origin))
        return;
    if (chapters.isEmpty()) {
        setStatus(QStringLiteral("目录为空或解析失败"));
        failChangeSourceIfPending(book.url, QStringLiteral("换源失败：目录为空或解析失败"));
        finishBookRequest(bookGeneration);
        return;
    }
    updated.totalChapterNum = chapters.size();
    updated.latestChapterTitle = chapters.last().title;
    const bool hadChapters = (m_currentBook.url == book.url && !m_chaptersList.isEmpty());
    m_chaptersList = chapters;
    m_chapters.setChapters(chapters);
    m_currentBook = updated;
    m_currentBookName = updated.name;
    m_shidianBooks.insert(updated.url, updated);
    saveCachedToc(updated, chapters);
    if (Book *p = JsonStore::instance()->findBook(book.url)) {
        p->name = updated.name;
        p->author = updated.author;
        p->kind = updated.kind;
        p->coverUrl = updated.coverUrl;
        p->intro = updated.intro;
        p->totalChapterNum = chapters.size();
        p->latestChapterTitle = updated.latestChapterTitle;
        JsonStore::instance()->saveBooks();
    }
    refreshShelf();
    if (!hadChapters)
        setStatus(QStringLiteral("目录共 %1 章").arg(chapters.size()));
    int keep = qBound(0, book.durChapterIndex, int(chapters.size()) - 1);
    if (m_currentBook.url == book.url && m_currentChapterIndex >= 0
        && m_currentChapterIndex < chapters.size())
        keep = m_currentChapterIndex;
    loadChapter(keep);
}

void AppController::parseToc(const Book &book, const QByteArray &data, int bookGeneration)
{
    if (!isBookRequestCurrent(bookGeneration, book.url, book.origin))
        return;   // 旧书源 / 旧书籍响应：不得覆盖当前书目录

    BookSource source;
    for (const BookSource &s : JsonStore::instance()->sources()) {
        if (s.url() == book.origin) { source = s; break; }
    }
    const QString html = QString::fromUtf8(data);
    RuleEngine::Context ctx;
    ctx.content = html;
    ctx.baseUrl = book.tocUrl.isEmpty() ? book.url : book.tocUrl;
    ctx.source = source.raw;
    ctx.book = book.toMap();
    const QVariantMap rules = source.rule(QStringLiteral("Toc"));
    const QVariantList items = RuleEngine::evalElements(
        rules.value(QStringLiteral("chapterList")).toString(), ctx);
    if (!isBookRequestCurrent(bookGeneration, book.url, book.origin))
        return;
    if (items.isEmpty()) {
        setStatus(QStringLiteral("目录规则没有解析出章节"));
        failChangeSourceIfPending(book.url, QStringLiteral("换源失败：目录规则没有解析出章节"));
        finishBookRequest(bookGeneration);
        return;
    }
    // 已有缓存目录时（后台静默刷新），不弹「目录共 N 章」打扰阅读
    const bool hadChapters = (m_currentBook.url == book.url && !m_chaptersList.isEmpty());
    QVector<Chapter> chapters;
    for (int i = 0; i < items.size(); ++i) {
        Chapter c;
        c.bookUrl = book.url;
        c.index = i;
        c.title = applyTitleRules(
            RuleEngine::evalOn(rules.value(QStringLiteral("chapterName")).toString(),
                               items.at(i), ctx), book.origin);
        if (c.title.isEmpty())
            c.title = QStringLiteral("第 %1 章").arg(i + 1);
        const QString u = RuleEngine::evalOn(rules.value(QStringLiteral("chapterUrl")).toString(),
                                             items.at(i), ctx);
        c.url = HttpClient::absoluteUrl(ctx.baseUrl, u);
        c.baseUrl = ctx.baseUrl;
        c.isVip = RuleEngine::evalOn(rules.value(QStringLiteral("isVip")).toString(),
                                     items.at(i), ctx) == QStringLiteral("true");
        chapters << c;
    }
    // 规则求值期间若已换书 / 换源 / 离开，旧结果不能再提交。
    if (!isBookRequestCurrent(bookGeneration, book.url, book.origin))
        return;
    m_chaptersList = chapters;
    m_chapters.setChapters(chapters);
    saveCachedToc(book, chapters);
    if (Book *p = JsonStore::instance()->findBook(book.url)) {
        p->totalChapterNum = chapters.size();
        JsonStore::instance()->saveBooks();
    }
    refreshShelf();
    if (!hadChapters)
        setStatus(QStringLiteral("目录共 %1 章").arg(chapters.size()));
    // 后台刷新目录时保持当前阅读位置，避免把已经翻到别处的读者拽回旧章节
    int keep = qBound(0, book.durChapterIndex, int(chapters.size()) - 1);
    if (m_currentBook.url == book.url && m_currentChapterIndex >= 0
        && m_currentChapterIndex < chapters.size())
        keep = m_currentChapterIndex;
    loadChapter(keep);
}

void AppController::loadChapter(int index)
{
    if (index < 0 || index >= m_chaptersList.size())
        return;
    const Chapter c = m_chaptersList.at(index);
    const int bookGeneration = m_bookGeneration;
    const QString bookUrl = m_currentBook.url;
    const QString origin = m_currentBook.origin;
    const QString chapterUrl = c.url;
    const int chapterIndex = index;
    m_currentChapterIndex = index;
    m_currentChapterTitle = c.title;
    m_currentChapterBaseUrl = c.url.isEmpty() ? c.baseUrl : c.url;
    m_currentContent.clear();
    m_rawContent.clear();
    m_chapters.setCurrentIndex(index);

    Book *book = JsonStore::instance()->findBook(m_currentBook.url);
    if (book) {
        book->durChapterIndex = index;
        book->durChapterTitle = c.title;
        book->durChapterTime = QDateTime::currentMSecsSinceEpoch();
        m_progress = qBound(0, book->durChapterPos, 100);
        JsonStore::instance()->scheduleSaveBooks();
    }
    emit readerChanged();

    if (m_currentBook.origin == QStringLiteral("loc_book")) {
        // 本地书优先读编辑后的缓存；没有缓存（未编辑过）再读原文件。
        m_rawContent = loadCachedContent(c);
        if (m_rawContent.isEmpty()) {
            if (EpubBook::isEpub(m_currentBook.url)) {
                m_rawContent = EpubBook::chapterText(m_currentBook.url, c);
            } else {
                // 打开书本时已整本读入并做过编码探测；这里复用缓存，
                // 避免每翻一章都重新读取+解码整个 TXT（大文件非常明显）。
                QString localText = m_localText;
                if (m_localBookUrl != m_currentBook.url || localText.isEmpty()) {
                    localText = LocalBook::readText(m_currentBook.url, m_currentBook.charset);
                    m_localText = localText;
                    m_localBookUrl = m_currentBook.url;
                }
                m_rawContent = LocalBook::chapterText(localText, c);
            }
        }
        m_currentContent = applyContentRules(m_rawContent, m_currentBook.origin);
        emit readerChanged();
        maybeFinishChangeSourceSuccess();
        finishBookRequest(bookGeneration);
        return;
    }
    m_rawContent = loadCachedContent(c);
    if (!m_rawContent.isEmpty()) {
        m_currentContent = m_currentBook.type == 0
                ? applyContentRules(m_rawContent, m_currentBook.origin)
                : m_rawContent;
        emit readerChanged();
        maybeFinishChangeSourceSuccess();
        prefetchChapters(index, 3);
        finishBookRequest(bookGeneration); // harmless no-op unless busy was left by invalidated requests
        return;
    }
    if (ShidianClient::isShidianOrigin(m_currentBook.origin)) {
        if (!m_shidian) {
            setStatus(QStringLiteral("识典古籍组件未初始化"));
            finishChapterRequest(bookGeneration, bookUrl, origin, chapterUrl, chapterIndex);
            return;
        }
        setBusy(true);
        QPointer<AppController> self(this);
        const Book bk = m_currentBook;
        m_shidian->fetchChapterText(ShidianClient::bookIdFromUrl(bk.url), c.url,
            [self, bk, c, bookGeneration, chapterIndex, chapterUrl](
                    const QString &text, const QString &error) {
            if (!self)
                return;
            if (!self->isChapterRequestCurrent(bookGeneration, bk.url, bk.origin,
                                               chapterUrl, chapterIndex))
                return;
            if (!error.isEmpty()) {
                self->setStatus(QStringLiteral("正文加载失败：") + error);
                self->failChangeSourceIfPending(bk.url,
                    QStringLiteral("换源失败：正文加载失败（%1）").arg(error));
                self->finishChapterRequest(bookGeneration, bk.url, bk.origin,
                                           chapterUrl, chapterIndex);
                return;
            }
            if (text.trimmed().isEmpty()) {
                self->setStatus(QStringLiteral("正文加载失败：本章内容为空"));
                self->finishChapterRequest(bookGeneration, bk.url, bk.origin,
                                           chapterUrl, chapterIndex);
                return;
            }
            self->m_rawContent = text;
            self->saveCachedContent(c, text);
            self->m_currentContent = self->m_currentBook.type == 0
                    ? self->applyContentRules(text, bk.origin)
                    : text;
            emit self->readerChanged();
            self->maybeFinishChangeSourceSuccess();
            self->prefetchChapters(chapterIndex, 3);
            self->finishChapterRequest(bookGeneration, bk.url, bk.origin,
                                       chapterUrl, chapterIndex);
        });
        return;
    }
    BookSource source;
    for (const BookSource &s : JsonStore::instance()->sources()) {
        if (s.url() == m_currentBook.origin) { source = s; break; }
    }
    if (source.url().isEmpty()) {
        setStatus(QStringLiteral("找不到对应书源"));
        failChangeSourceIfPending(bookUrl, QStringLiteral("换源失败：找不到对应书源"));
        finishChapterRequest(bookGeneration, bookUrl, origin, chapterUrl, chapterIndex);
        return;
    }
    const QString filled = RuleEngine::fillTemplate(c.url.isEmpty() ? c.baseUrl : c.url,
                                                    RuleEngine::Context());
    // 章节页相对 URL 兜底：基于书籍 URL 解析（legado 行为）
    QString requestUrl = filled.trimmed();
    if (!requestUrl.isEmpty()
        && !requestUrl.startsWith(QStringLiteral("@js"))
        && !requestUrl.startsWith(QStringLiteral("{{"))
        && !requestUrl.startsWith(QStringLiteral("data:"))
        && !requestUrl.contains(QStringLiteral("://"))) {
        requestUrl = HttpClient::absoluteUrl(m_currentBook.url, requestUrl);
    }
    RequestSpec spec = HttpClient::parseSpec(requestUrl, HttpClient::headersFromJson(source.header()));
    setBusy(true);
    QPointer<AppController> self(this);
    const Book bk = m_currentBook;
    HttpClient::instance()->requestAsync(spec, [self, bk, c, bookGeneration, chapterIndex,
                                               chapterUrl](const QByteArray &data,
            const QString &error, int status) {
        if (!self)
            return;
        // 正文必须仍属于同一本书 + 同一书源 + 同一章节 + 同一世代。
        if (!self->isChapterRequestCurrent(bookGeneration, bk.url, bk.origin,
                                           chapterUrl, chapterIndex))
            return;   // 失效响应不得写正文 / 章节 / busy / status
        if (!error.isEmpty() || status < 200 || status >= 300) {
            self->setStatus(QStringLiteral("正文加载失败：") + error);
            self->failChangeSourceIfPending(bk.url,
                QStringLiteral("换源失败：正文加载失败（%1）").arg(error));
            self->finishChapterRequest(bookGeneration, bk.url, bk.origin,
                                       chapterUrl, chapterIndex);
            return;
        }
        self->parseRemoteContent(bk, c, data, bookGeneration, chapterIndex);
    });
}

void AppController::parseRemoteContent(const Book &book, const Chapter &chapter,
                                       const QByteArray &data, int bookGeneration,
                                       int chapterIndex)
{
    // 目录回调只负责把当前请求送到这里；此处再次核对，防止直接 / 迟到的旧响应提交。
    if (!isChapterRequestCurrent(bookGeneration, book.url, book.origin,
                                 chapter.url, chapterIndex))
        return;

    BookSource source;
    for (const BookSource &s : JsonStore::instance()->sources()) {
        if (s.url() == book.origin) { source = s; break; }
    }
    // 提取 / 规则求值期间若已换书 / 换源 / 换章，旧正文不能写入。
    const QString rawContent = extractContent(source, book, chapter, data);
    if (!isChapterRequestCurrent(bookGeneration, book.url, book.origin,
                                 chapter.url, chapterIndex))
        return;
    // 缓存保存净化前的正文，替换规则变更后无需清缓存即可重算。
    m_rawContent = rawContent;
    saveCachedContent(chapter, m_rawContent);
    if (m_changeSourcePending && m_currentBook.url == m_changeSourcePendingUrl
        && m_rawContent.trimmed().isEmpty()) {
        setStatus(QStringLiteral("换源失败：正文规则没有解析出内容"));
        failChangeSourceIfPending(m_currentBook.url,
            QStringLiteral("换源失败：正文规则没有解析出内容"));
        finishChapterRequest(bookGeneration, book.url, book.origin, chapter.url, chapterIndex);
        return;
    }
    // 音频/图片书源的内容是播放地址或图片地址，不能套用文本净化/简繁转换。
    m_currentContent = m_currentBook.type == 0
            ? applyContentRules(m_rawContent, book.origin)
            : m_rawContent;
    emit readerChanged();
    maybeFinishChangeSourceSuccess();
    // 正文章节显示后，后台预取后续几章，翻章时可直接读缓存
    prefetchChapters(chapterIndex, 3);
    finishChapterRequest(bookGeneration, book.url, book.origin, chapter.url, chapterIndex);
}

void AppController::prefetchChapters(int fromIndex, int count)
{
    ++m_prefetchToken;
    m_prefetchQueue.clear();
    if (m_currentBook.origin == QStringLiteral("loc_book") || m_chaptersList.isEmpty())
        return;
    if (ShidianClient::isShidianOrigin(m_currentBook.origin)) {
        QVector<Chapter> todo;
        for (int i = fromIndex + 1; i < m_chaptersList.size() && todo.size() < count; ++i) {
            const Chapter &c = m_chaptersList.at(i);
            if (c.isVolume || !loadCachedContent(c).isEmpty())
                continue;
            todo.append(c);
        }
        if (todo.isEmpty())
            return;
        m_prefetchQueue = todo;
        m_prefetchBookUrl = m_currentBook.url;
        prefetchNext();
        return;
    }
    BookSource source;
    for (const BookSource &s : JsonStore::instance()->sources()) {
        if (s.url() == m_currentBook.origin) { source = s; break; }
    }
    if (source.url().isEmpty())
        return;
    QVector<Chapter> todo;
    for (int i = fromIndex + 1; i < m_chaptersList.size() && todo.size() < count; ++i) {
        const Chapter &c = m_chaptersList.at(i);
        if (c.isVolume || !loadCachedContent(c).isEmpty())
            continue;
        todo.append(c);
    }
    if (todo.isEmpty())
        return;
    m_prefetchQueue = todo;
    m_prefetchSource = source;
    m_prefetchBookUrl = m_currentBook.url;
    prefetchNext();
}

void AppController::prefetchNext()
{
    if (m_prefetchQueue.isEmpty() || m_currentBook.url != m_prefetchBookUrl)
        return;
    if (ShidianClient::isShidianOrigin(m_currentBook.origin)) {
        const Chapter c = m_prefetchQueue.takeFirst();
        if (!loadCachedContent(c).isEmpty()) {
            prefetchNext();
            return;
        }
        if (!m_shidian)
            return;
        QPointer<AppController> self(this);
        const Book bk = m_currentBook;
        const int token = m_prefetchToken;
        m_shidian->fetchChapterText(ShidianClient::bookIdFromUrl(bk.url), c.url,
            [self, bk, c, token](const QString &text, const QString &error) {
            if (!self || self->m_prefetchToken != token || self->m_currentBook.url != bk.url)
                return;
            if (error.isEmpty() && !text.trimmed().isEmpty())
                self->saveCachedContent(c, text);
            self->prefetchNext();
        });
        return;
    }
    const Chapter c = m_prefetchQueue.takeFirst();
    if (!loadCachedContent(c).isEmpty()) {
        prefetchNext();
        return;
    }
    QString chapterUrl = RuleEngine::fillTemplate(c.url.isEmpty() ? c.baseUrl : c.url,
                                                  RuleEngine::Context());
    chapterUrl = chapterUrl.trimmed();
    if (!chapterUrl.isEmpty()
        && !chapterUrl.startsWith(QStringLiteral("@js"))
        && !chapterUrl.startsWith(QStringLiteral("{{"))
        && !chapterUrl.startsWith(QStringLiteral("data:"))
        && !chapterUrl.contains(QStringLiteral("://"))) {
        chapterUrl = HttpClient::absoluteUrl(m_currentBook.url, chapterUrl);
    }
    const RequestSpec spec = HttpClient::parseSpec(
        chapterUrl, HttpClient::headersFromJson(m_prefetchSource.header()));
    QPointer<AppController> self(this);
    const Book bk = m_currentBook;
    const int token = m_prefetchToken;
    HttpClient::instance()->requestAsync(spec, [self, bk, c, token](const QByteArray &data,
            const QString &error, int status) {
        if (!self || self->m_prefetchToken != token || self->m_currentBook.url != bk.url)
            return;
        if (error.isEmpty() && status >= 200 && status < 300) {
            const QString raw = self->extractContent(self->m_prefetchSource, bk, c, data);
            if (!raw.isEmpty())
                self->saveCachedContent(c, raw);
        }
        self->prefetchNext();
    });
}

QString AppController::extractContent(const BookSource &source, const Book &book,
                                      const Chapter &chapter, const QByteArray &data) const
{
    RuleEngine::Context ctx;
    ctx.content = QString::fromUtf8(data);
    ctx.baseUrl = chapter.url.isEmpty() ? chapter.baseUrl : chapter.url;
    ctx.source = source.raw;
    ctx.book = book.toMap();
    ctx.chapter = chapter.toMap();
    const QString raw = source.rule(QStringLiteral("Content"))
                            .value(QStringLiteral("content")).toString();
    QString body = raw.isEmpty() ? ctx.content : RuleEngine::evalFirst(raw, ctx);
    if (body.isEmpty())
        body = ctx.content;
    // 音频/图片书源必须保留原始 JSON/HTML（里面是播放地址或图片链接），
    // 转成纯文本会把资源地址一起丢掉。
    if (book.type != 0)
        return body.trimmed();
    // HTML 里单个 <br> 是段内换行，只有块级标签/空行才算新段落
    return RuleEngine::mergeSoftLines(RuleEngine::htmlToText(body));
}

void AppController::downloadAllChapters()
{
    if (m_downloading)
        return;
    if (m_currentBook.origin == QStringLiteral("loc_book")) {
        setStatus(QStringLiteral("本地书无需缓存，可直接导出 TXT"));
        return;
    }
    if (m_chaptersList.isEmpty()) {
        setStatus(QStringLiteral("目录为空，无法缓存"));
        return;
    }
    m_downloading = true;
    m_downloadCancelled = false;
    m_downloadCursor = 0;
    emit downloadingChanged();
    setStatus(QStringLiteral("开始缓存全书（%1 章）").arg(m_chaptersList.size()));
    emit downloadProgress(0, m_chaptersList.size());
    downloadNext();
}

void AppController::cancelDownload()
{
    if (m_downloading) {
        m_downloadCancelled = true;
        m_downloading = false;
        emit downloadingChanged();
        setStatus(QStringLiteral("已取消缓存"));
    }
}

void AppController::downloadNext()
{
    if (m_downloadCancelled)
        return;
    const int total = m_chaptersList.size();
    int idx = m_downloadCursor;
    while (idx < total && !loadCachedContent(m_chaptersList.at(idx)).isEmpty())
        ++idx;
    if (idx >= total) {
        m_downloading = false;
        emit downloadingChanged();
        setStatus(QStringLiteral("全书缓存完成（%1 章）").arg(total));
        emit downloadProgress(total, total);
        return;
    }
    const Chapter c = m_chaptersList.at(idx);
    if (ShidianClient::isShidianOrigin(m_currentBook.origin)) {
        if (!m_shidian) {
            m_downloading = false;
            emit downloadingChanged();
            setStatus(QStringLiteral("识典古籍组件未初始化，缓存中断"));
            return;
        }
        QPointer<AppController> self(this);
        const Book bk = m_currentBook;
        m_shidian->fetchChapterText(ShidianClient::bookIdFromUrl(bk.url), c.url,
            [self, bk, c, idx, total](const QString &text, const QString &error) {
            if (!self || !self->m_downloading)
                return;
            if (!error.isEmpty() || text.trimmed().isEmpty()) {
                self->m_downloading = false;
                emit self->downloadingChanged();
                self->setStatus(QStringLiteral("缓存中断（第 %1/%2 章）：%3")
                                    .arg(idx + 1).arg(total)
                                    .arg(error.isEmpty() ? QStringLiteral("正文为空") : error));
                return;
            }
            self->saveCachedContent(c, text);
            self->m_downloadCursor = idx + 1;
            self->setStatus(QStringLiteral("缓存中：%1/%2").arg(idx + 1).arg(total));
            emit self->downloadProgress(idx + 1, total);
            QTimer::singleShot(30, self, [self]() { self->downloadNext(); });
        });
        return;
    }
    BookSource source;
    for (const BookSource &s : JsonStore::instance()->sources()) {
        if (s.url() == m_currentBook.origin) { source = s; break; }
    }
    if (source.url().isEmpty()) {
        m_downloading = false;
        setStatus(QStringLiteral("找不到对应书源，缓存中断"));
        return;
    }
    const QString filled = RuleEngine::fillTemplate(c.url.isEmpty() ? c.baseUrl : c.url,
                                                    RuleEngine::Context());
    QString chapterUrl = filled.trimmed();
    if (!chapterUrl.isEmpty()
        && !chapterUrl.startsWith(QStringLiteral("@js"))
        && !chapterUrl.startsWith(QStringLiteral("{{"))
        && !chapterUrl.startsWith(QStringLiteral("data:"))
        && !chapterUrl.contains(QStringLiteral("://"))) {
        chapterUrl = HttpClient::absoluteUrl(m_currentBook.url, chapterUrl);
    }
    RequestSpec spec = HttpClient::parseSpec(chapterUrl, HttpClient::headersFromJson(source.header()));
    QPointer<AppController> self(this);
    const Book bk = m_currentBook;
    HttpClient::instance()->requestAsync(spec, [self, bk, c, idx, total](const QByteArray &data,
            const QString &error, int status) {
        if (!self)
            return;
        if (!error.isEmpty() || status < 200 || status >= 300) {
            self->m_downloading = false;
            emit self->downloadingChanged();
            self->setStatus(QStringLiteral("缓存中断（第 %1/%2 章）：%3")
                                .arg(idx + 1).arg(total).arg(error));
            return;
        }
        BookSource source;
        for (const BookSource &s : JsonStore::instance()->sources()) {
            if (s.url() == bk.origin) { source = s; break; }
        }
        const QString raw = self->extractContent(source, bk, c, data);
        if (!raw.isEmpty())
            self->saveCachedContent(c, raw);
        self->m_downloadCursor = idx + 1;
        self->setStatus(QStringLiteral("缓存中：%1/%2").arg(idx + 1).arg(total));
        emit self->downloadProgress(idx + 1, total);
        QTimer::singleShot(30, self, [self]() { self->downloadNext(); });
    });
}

QString AppController::exportBookTxt()
{
    if (m_currentBook.name.isEmpty() || m_chaptersList.isEmpty()) {
        setStatus(QStringLiteral("没有可导出的书"));
        return QString();
    }
    const QString dir = Settings::filePath(QStringLiteral("exports"));
    QDir().mkpath(dir);
    static const QRegularExpression illegal(QStringLiteral(R"([\\/:*?"<>|])"));
    QString safe = m_currentBook.name;
    safe.remove(illegal);
    const QString path = dir + QLatin1Char('/') + safe + QStringLiteral(".txt");
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        setStatus(QStringLiteral("导出失败：无法写入文件"));
        return QString();
    }
    QString text;
    for (const Chapter &c : m_chaptersList) {
        text += c.title + QStringLiteral("\r\n\r\n");
        QString body;
        if (m_currentBook.origin == QStringLiteral("loc_book")) {
            body = loadCachedContent(c);
            if (body.isEmpty()) {
                if (EpubBook::isEpub(m_currentBook.url))
                    body = EpubBook::chapterText(m_currentBook.url, c);
                else
                    body = LocalBook::chapterText(
                        LocalBook::readText(m_currentBook.url, m_currentBook.charset), c);
            }
        } else {
            body = loadCachedContent(c);
            if (body.isEmpty())
                body = QStringLiteral("（本章未缓存）");
        }
        text += body + QStringLiteral("\r\n\r\n");
    }
    f.write(text.toUtf8());
    f.close();
    setStatus(QStringLiteral("已导出 TXT：%1").arg(path));
    return path;
}

void AppController::nextChapter()
{
    loadChapter(m_currentChapterIndex + 1);
}

void AppController::prevChapter()
{
    loadChapter(m_currentChapterIndex - 1);
}

void AppController::setProgress(int percent)
{
    const int p = qBound(0, percent, 100);
    m_progress = p;
    if (Book *b = JsonStore::instance()->findBook(m_currentBook.url)) {
        b->durChapterPos = p;
        JsonStore::instance()->scheduleSaveBooks();
    }
    emit readerChanged();
}

QString AppController::cacheKey(const QString &url) const
{
    return QString::fromLatin1(QCryptographicHash::hash(url.toUtf8(),
                                                        QCryptographicHash::Md5).toHex());
}

QVector<Chapter> AppController::loadCachedToc(const Book &book) const
{
    const QString path = Settings::cacheDir(cacheKey(book.url)) + QStringLiteral("/toc.json");
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return QVector<Chapter>();
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    QVector<Chapter> out;
    if (doc.isArray()) {
        for (const QJsonValue &v : doc.array())
            out << Chapter::fromMap(v.toObject().toVariantMap());
    }
    return out;
}

void AppController::saveCachedToc(const Book &book, const QVector<Chapter> &chapters) const
{
    QJsonArray arr;
    for (const Chapter &c : chapters)
        arr.append(QJsonObject::fromVariantMap(c.toMap()));
    QFile f(Settings::cacheDir(cacheKey(book.url)) + QStringLiteral("/toc.json"));
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        f.write(QJsonDocument(arr).toJson(QJsonDocument::Compact));
}

QString AppController::loadCachedContent(const Chapter &chapter) const
{
    // v2：正文改为「单换行合并成段」，旧缓存（每句一段）作废，重新下载
    const QString path = Settings::cacheDir(cacheKey(chapter.bookUrl))
                         + QStringLiteral("/%1.v2.txt").arg(chapter.index);
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return QString();
    return QString::fromUtf8(f.readAll());
}

void AppController::saveCachedContent(const Chapter &chapter, const QString &text) const
{
    QFile f(Settings::cacheDir(cacheKey(chapter.bookUrl))
            + QStringLiteral("/%1.v2.txt").arg(chapter.index));
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        f.write(text.toUtf8());
}


// ---------------------------------------------------------------------------
// 分页排版 / 朗读 / 书签 / 全文搜索（对应 legado ReadBook + ChapterProvider）
// ---------------------------------------------------------------------------
QJsonArray AppController::paginate(double width, double height) const
{
    QJsonArray out;
    if (!m_readConfig)
        return out;
    const TypesetParams params = m_readConfig->typeset();
    // 排版是同步计算：菜单开关 / 尺寸变化 / 进度更新都会让 QML 重新调用。
    // 同章同参数同尺寸直接复用上次结果，换章或改设置才重排。
    const QByteArray contentHash = QCryptographicHash::hash(
        m_currentContent.toUtf8(), QCryptographicHash::Md5);
    const QString key = QStringLiteral("%1|%2|%3|%4|%5|%6|%7|%8|%9|%10|%11|%12|%13|%14|%15|%16|%17")
        .arg(width, 0, 'f', 1).arg(height, 0, 'f', 1)
        .arg(m_currentChapterIndex).arg(m_currentChapterTitle)
        .arg(QString::fromLatin1(contentHash.toHex()))
        .arg(params.textSize).arg(params.titleSize).arg(params.textBold)
        .arg(params.letterSpacing).arg(params.lineSpacingExtra)
        .arg(params.paragraphSpacing).arg(params.paragraphIndent)
        .arg(params.fontPath).arg(params.paddingLeft).arg(params.paddingRight)
        .arg(params.paddingTop).arg(params.paddingBottom);
    if (!m_paginateKey.isEmpty() && key == m_paginateKey)
        return m_paginateCache;
    const QVector<ReaderPageData> pages = Paginator::paginate(
        m_currentChapterTitle, m_currentContent, params, QSizeF(width, height));
    for (const ReaderPageData &page : pages) {
        QJsonArray pageLines;
        for (const PageLine &line : page.lines) {
            QJsonObject lineObj;
            lineObj.insert(QStringLiteral("t"), line.text);
            lineObj.insert(QStringLiteral("p"), line.paragraph);
            lineObj.insert(QStringLiteral("sz"), line.pixelSize);
            lineObj.insert(QStringLiteral("h"), line.height);
            lineObj.insert(QStringLiteral("sb"), line.spaceBefore);
            lineObj.insert(QStringLiteral("title"), line.title);
            lineObj.insert(QStringLiteral("first"), line.firstOfParagraph);
            pageLines.append(lineObj);
        }
        out.append(pageLines);
    }
    m_paginateKey = key;
    m_paginateCache = out;
    return out;
}

QStringList AppController::chapterParagraphs() const
{
    QStringList out;
    const QStringList lines = m_currentContent.split(QLatin1Char('\n'));
    out << m_currentChapterTitle;
    for (const QString &line : lines) {
        const QString t = line.trimmed();
        if (!t.isEmpty())
            out << t;
    }
    return out;
}

namespace {

bool looksLikeImageUrl(const QString &s)
{
    if (s.startsWith(QLatin1String("data:image/"), Qt::CaseInsensitive))
        return true;
    if (s.contains(QLatin1Char(' ')) || s.contains(QLatin1Char('\n')))
        return false;
    static const QRegularExpression extRe(
        QStringLiteral("\\.(?:jpe?g|png|webp|gif|bmp|avif|svg)(?:[?#].*)?$"),
        QRegularExpression::CaseInsensitiveOption);
    if (extRe.match(s).hasMatch())
        return true;
    // 无扩展名的 CDN 图片：只接受明确带协议的地址，避免把标题文字当图片
    return s.startsWith(QLatin1String("http://"), Qt::CaseInsensitive)
        || s.startsWith(QLatin1String("https://"), Qt::CaseInsensitive)
        || s.startsWith(QLatin1String("//"));
}

bool looksLikeMediaUrl(const QString &s)
{
    if (s.contains(QLatin1Char(' ')) || s.contains(QLatin1Char('\n')))
        return false;
    static const QRegularExpression extRe(
        QStringLiteral("\\.(?:mp3|m4a|aac|ogg|oga|flac|wav|opus|m3u8|ts)(?:[?#].*)?$"),
        QRegularExpression::CaseInsensitiveOption);
    return extRe.match(s).hasMatch();
}

void collectJsonStrings(const QJsonValue &value, QStringList *out)
{
    if (value.isString()) {
        const QString s = value.toString().trimmed();
        if (!s.isEmpty() && !out->contains(s))
            out->append(s);
    } else if (value.isArray()) {
        const QJsonArray array = value.toArray();
        for (const QJsonValue &v : array)
            collectJsonStrings(v, out);
    } else if (value.isObject()) {
        const QJsonObject object = value.toObject();
        for (auto it = object.constBegin(); it != object.constEnd(); ++it)
            collectJsonStrings(it.value(), out);
    }
}

QStringList jsonStrings(const QString &text)
{
    QStringList out;
    const QString trimmed = text.trimmed();
    if (!(trimmed.startsWith(QLatin1Char('{')) || trimmed.startsWith(QLatin1Char('['))))
        return out;
    const QJsonDocument doc = QJsonDocument::fromJson(trimmed.toUtf8());
    if (doc.isNull())
        return out;
    collectJsonStrings(doc.isArray() ? QJsonValue(doc.array()) : QJsonValue(doc.object()), &out);
    return out;
}

} // namespace

QString AppController::currentChapterAudioUrl() const
{
    if (m_currentBook.type != 1 || m_currentContent.trimmed().isEmpty())
        return QString();
    const QString content = m_currentContent.trimmed();

    QString found;
    // 1) JSON：书源常返回 {"url": "...mp3"} 或 ["...m3u8", ...]
    const QStringList strings = jsonStrings(content);
    for (const QString &s : strings) {
        if (looksLikeMediaUrl(s)) {
            found = s;
            break;
        }
    }
    // 2) HTML：<audio src> / <source src>
    if (found.isEmpty()) {
        static const QRegularExpression tagRe(
            QStringLiteral("<(?:audio|source)\\b[^>]*\\bsrc\\s*=\\s*[\"']([^\"']+)[\"']"),
            QRegularExpression::CaseInsensitiveOption);
        const auto m = tagRe.match(content);
        if (m.hasMatch())
            found = m.captured(1).trimmed();
    }
    // 3) 正文里直接出现媒体地址
    if (found.isEmpty()) {
        static const QRegularExpression urlRe(
            QStringLiteral("(?:https?:)?//[^\\s\"'<>]+\\.(?:mp3|m4a|aac|ogg|oga|flac|wav|opus|m3u8|ts)(?:\\?[^\\s\"'<>]*)?")
                , QRegularExpression::CaseInsensitiveOption);
        const auto m = urlRe.match(content);
        if (m.hasMatch())
            found = m.captured(0);
    }
    // 4) 首行就是一个地址
    if (found.isEmpty()) {
        const QStringList lines = content.split(QLatin1Char('\n'));
        for (const QString &line : lines) {
            const QString l = line.trimmed();
            if (l.startsWith(QLatin1String("http://"), Qt::CaseInsensitive)
                || l.startsWith(QLatin1String("https://"), Qt::CaseInsensitive)) {
                found = l;
                break;
            }
        }
    }
    if (found.isEmpty())
        return QString();
    found = found.trimmed();
    if (found.startsWith(QLatin1String("//")))
        found.prepend(QStringLiteral("https:"));
    return HttpClient::absoluteUrl(m_currentChapterBaseUrl, found);
}

QStringList AppController::currentChapterImages() const
{
    QStringList out;
    if (m_currentBook.type != 2 || m_currentContent.trimmed().isEmpty())
        return out;
    const QString content = m_currentContent;

    // 1) JSON 数组 / 对象里的图片地址
    for (const QString &s : jsonStrings(content)) {
        if (looksLikeImageUrl(s) && !out.contains(s))
            out.append(s);
    }
    // 2) HTML <img>：优先懒加载属性，避免拿到占位图
    if (out.isEmpty()) {
        static const QRegularExpression imgTagRe(
            QStringLiteral("<img\\b[^>]*>"), QRegularExpression::CaseInsensitiveOption);
        static const QRegularExpression attrRe(
            QStringLiteral("(data-src|data-original|data-lazy-src|src)\\s*=\\s*[\"']([^\"']+)[\"']"),
            QRegularExpression::CaseInsensitiveOption);
        auto tags = imgTagRe.globalMatch(content);
        while (tags.hasNext()) {
            const QString tag = tags.next().captured(0);
            QString src;
            auto attrs = attrRe.globalMatch(tag);
            while (attrs.hasNext()) {
                const auto m = attrs.next();
                const QString key = m.captured(1).toLower();
                const QString value = m.captured(2).trimmed();
                if (value.isEmpty() || value.startsWith(QLatin1String("data:image/svg")))
                    continue;
                if (key == QLatin1String("src"))
                    src = src.isEmpty() ? value : src;
                else
                    src = value;   // data-* 优先
            }
            if (!src.isEmpty() && !out.contains(src))
                out.append(src);
        }
    }
    // 3) 纯文本：每行一个图片地址
    if (out.isEmpty()) {
        const QStringList lines = content.split(QRegularExpression(QStringLiteral("[\\r\\n]+")),
                                                Qt::SkipEmptyParts);
        for (const QString &line : lines) {
            const QString l = line.trimmed();
            if (looksLikeImageUrl(l) && !out.contains(l))
                out.append(l);
        }
    }

    QStringList resolved;
    for (const QString &raw : out) {
        if (raw.startsWith(QLatin1String("data:image/"), Qt::CaseInsensitive)) {
            resolved.append(raw);
            continue;
        }
        QString u = raw;
        if (u.startsWith(QLatin1String("//")))
            u.prepend(QStringLiteral("https:"));
        u = HttpClient::absoluteUrl(m_currentChapterBaseUrl, u);
        if (!u.isEmpty())
            resolved.append(u);
    }
    return resolved;
}

QVariantList AppController::searchInBook(const QString &keyword)
{
    QVariantList results;
    if (keyword.trimmed().isEmpty())
        return results;
    // 遍历当前书已缓存章节正文做全文搜索
    const QString dir = Settings::cacheDir(cacheKey(m_currentBook.url));
    for (const Chapter &c : m_chaptersList) {
        QString raw;
        QFile f(dir + QStringLiteral("/%1.v2.txt").arg(c.index));
        if (f.open(QIODevice::ReadOnly)) {
            raw = QString::fromUtf8(f.readAll());
        } else if (m_currentBook.origin == QStringLiteral("loc_book")) {
            if (EpubBook::isEpub(m_currentBook.url))
                raw = EpubBook::chapterText(m_currentBook.url, c);
            else
                raw = LocalBook::chapterText(
                    LocalBook::readText(m_currentBook.url, m_currentBook.charset), c);
        }
        if (raw.isEmpty())
            continue;
        const QString text = applyContentRules(raw, m_currentBook.origin);
        int pos = 0;
        while (true) {
            const int hit = text.indexOf(keyword, pos);
            if (hit < 0)
                break;
            const int start = qMax(0, hit - 20);
            const int len = qMin(text.size() - start, 80);
            results.append(QVariantMap{
                { QStringLiteral("chapterIndex"), int(c.index) },
                { QStringLiteral("title"), c.title },
                { QStringLiteral("excerpt"), text.mid(start, len) },
                { QStringLiteral("pos"), hit } });
            pos = hit + keyword.size();
            if (results.size() >= 200)
                return results;
        }
    }
    return results;
}

void AppController::loadBookmarks()
{
    QFile f(Settings::filePath(QStringLiteral("bookmarks.json")));
    if (!f.open(QIODevice::ReadOnly))
        return;
    m_bookmarks = QJsonDocument::fromJson(f.readAll()).array().toVariantList();
}

void AppController::addBookmark(const QString &text)
{
    QVariantMap bm;
    bm.insert(QStringLiteral("book"), m_currentBookName);
    bm.insert(QStringLiteral("bookUrl"), m_currentBook.url);
    bm.insert(QStringLiteral("chapterIndex"), m_currentChapterIndex);
    bm.insert(QStringLiteral("chapterTitle"), m_currentChapterTitle);
    bm.insert(QStringLiteral("progress"), m_progress);
    bm.insert(QStringLiteral("text"), text);
    bm.insert(QStringLiteral("time"),
              QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd hh:mm")));
    m_bookmarks.prepend(bm);
    QFile f(Settings::filePath(QStringLiteral("bookmarks.json")));
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        f.write(QJsonDocument(QJsonArray::fromVariantList(m_bookmarks)).toJson());
    emit bookmarksChanged();
    setStatus(QStringLiteral("已添加书签"));
}

void AppController::removeBookmark(int row)
{
    if (row < 0 || row >= m_bookmarks.size())
        return;
    m_bookmarks.removeAt(row);
    QFile f(Settings::filePath(QStringLiteral("bookmarks.json")));
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        f.write(QJsonDocument(QJsonArray::fromVariantList(m_bookmarks)).toJson());
    emit bookmarksChanged();
}

void AppController::gotoBookmark(int row)
{
    if (row < 0 || row >= m_bookmarks.size())
        return;
    const QVariantMap bm = m_bookmarks.at(row).toMap();
    const QString bookUrl = bm.value(QStringLiteral("bookUrl")).toString();
    if (!bookUrl.isEmpty() && bookUrl != m_currentBook.url)
        openBook(bookUrl);
    const QVariant chapterVar = bm.value(QStringLiteral("chapterIndex"));
    const int chapterIndex = chapterVar.isValid() ? chapterVar.toInt() : -1;
    if (chapterIndex >= 0) {
        loadChapter(chapterIndex);
        setProgress(bm.value(QStringLiteral("progress")).toInt());
    }
    emit openReaderRequested();
}
