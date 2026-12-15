#pragma once
// QML 门面：所有页面只依赖本类暴露的模型 / 属性 / 方法。
// 模式与 furuimusic 的 AppController 一致：同步状态 + 异步信号。
#include <QAbstractListModel>
#include <QHash>
#include <QElapsedTimer>
#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QStringList>
#include <QVector>
#include "Types.h"
#include "ReplaceRule.h"
#include "ReadConfig.h"
#include "TtsController.h"

class BookListModel : public QAbstractListModel {
    Q_OBJECT
public:
    enum Roles {
        UrlRole = Qt::UserRole + 1, NameRole, AuthorRole, CoverRole, OriginRole,
        OriginNameRole, IntroRole, LatestRole, ProgressRole, ChapterCountRole,
        ChapterIndexRole, DurChapterTitleRole, LatestTimeRole
    };
    Q_ENUM(Roles)
    explicit BookListModel(QObject *parent = nullptr);
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    Q_INVOKABLE QVariantMap get(int row) const;
    void setBooks(const QVector<Book> &books);

signals:
    void countChanged();

private:
    QVector<Book> m_books;
};

class SearchListModel : public QAbstractListModel {
    Q_OBJECT
public:
    enum Roles {
        UrlRole = Qt::UserRole + 1, NameRole, AuthorRole, CoverRole, OriginRole,
        OriginNameRole, IntroRole, LatestRole, KindRole, InShelfRole
    };
    Q_ENUM(Roles)
    explicit SearchListModel(QObject *parent = nullptr);
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    Q_INVOKABLE QVariantMap get(int row) const;
    void setBooks(const QVector<Book> &books);
    // 搜索结果逐源到达：只追加新增行，不 reset 整表，避免滚动时列表重建。
    void appendBooks(const QVector<Book> &books);
    // 加入书架后只刷新对应行的 inShelf，避免整表 reset。
    void setInShelf(const QString &url, bool inShelf);

signals:
    void countChanged();

private:
    QVector<Book> m_books;
};

class ChapterListModel : public QAbstractListModel {
    Q_OBJECT
public:
    enum Roles {
        UrlRole = Qt::UserRole + 1, TitleRole, IndexRole, CurrentRole, VolumeRole, VipRole
    };
    Q_ENUM(Roles)
    explicit ChapterListModel(QObject *parent = nullptr);
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    void setChapters(const QVector<Chapter> &chapters);
    void setCurrentIndex(int index);
    void refreshCurrent();

private:
    QVector<Chapter> m_chapters;
    int m_current = -1;
};

class SourceListModel : public QAbstractListModel {
    Q_OBJECT
    // 书源页右上角计数与空状态都绑定 app.sources.count；缺这个属性会显示
    // “undefined 个”，空列表也不会出现提示。
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
public:
    enum Roles { UrlRole = Qt::UserRole + 1, NameRole, GroupRole, TypeRole, EnabledRole };
    Q_ENUM(Roles)
    explicit SourceListModel(QObject *parent = nullptr);
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    Q_INVOKABLE QVariantMap get(int row) const;
    void setSources(const QVector<BookSource> &sources);
    // 批量导入：更新已有源 + 一次 insert 新源，不整表 reset。
    void mergeSources(const QVector<BookSource> &sources);
    // 分组筛选（对应 legado 书源分组）：空字符串 = 全部
    void setGroupFilter(const QString &group);
    QString groupFilter() const { return m_groupFilter; }
    // 关键字搜索（对应 legado 顶部搜索框）：匹配名称/分组/URL，空字符串 = 不过滤
    Q_INVOKABLE void setSearchFilter(const QString &text);
    QString searchFilter() const { return m_searchFilter; }
    QStringList groups() const;

signals:
    void countChanged();

private:
    QVector<BookSource> filteredSources() const;

    QVector<BookSource> m_allSources;   // 未经筛选的完整列表
    QVector<BookSource> m_sources;      // 当前可见（按分组 + 关键字过滤）
    QString m_groupFilter;
    QString m_searchFilter;
};

class AppController : public QObject {
    Q_OBJECT
    Q_PROPERTY(BookListModel *shelf READ shelf CONSTANT)
    Q_PROPERTY(SearchListModel *searchResults READ searchResults CONSTANT)
    Q_PROPERTY(SearchListModel *exploreResults READ exploreResults CONSTANT)
    Q_PROPERTY(ChapterListModel *chapters READ chapters CONSTANT)
    Q_PROPERTY(SourceListModel *sources READ sources CONSTANT)
    Q_PROPERTY(ReplaceRuleListModel *replaceRules READ replaceRules CONSTANT)

    // 发现页：有发现地址的启用书源；分类与分页状态
    Q_PROPERTY(QVariantList exploreSources READ exploreSources NOTIFY exploreSourcesChanged)
    Q_PROPERTY(bool exploreLoading READ exploreLoading NOTIFY exploreChanged)
    Q_PROPERTY(bool exploreHasMore READ exploreHasMore NOTIFY exploreChanged)
    Q_PROPERTY(QString exploreMessage READ exploreMessage NOTIFY exploreChanged)
    // 发现页（识典古籍）：推荐主题书单
    Q_PROPERTY(QVariantList shidianRecommend READ shidianRecommend NOTIFY shidianChanged)
    Q_PROPERTY(bool shidianLoading READ shidianLoading NOTIFY shidianChanged)
    Q_PROPERTY(QString shidianMessage READ shidianMessage NOTIFY shidianChanged)
    // 书架视图与排序（对应 legado 书架布局/排序设置）
    Q_PROPERTY(QString shelfSort READ shelfSort WRITE setShelfSort NOTIFY shelfChanged)
    Q_PROPERTY(bool shelfGrid READ shelfGrid WRITE setShelfGrid NOTIFY shelfChanged)
    // 书架分组（对应 legado BookGroup）：当前筛选分组 / 分组列表 / 各分组书籍数
    Q_PROPERTY(QString shelfGroup READ shelfGroup WRITE setShelfGroup NOTIFY shelfChanged)
    Q_PROPERTY(QStringList bookGroups READ bookGroups NOTIFY bookGroupsChanged)
    Q_PROPERTY(QVariantList shelfGroupCounts READ shelfGroupCounts NOTIFY shelfChanged)
    // 书源分组筛选（对应 legado 书源分组）
    Q_PROPERTY(QString sourceGroup READ sourceGroup WRITE setSourceGroup NOTIFY sourceGroupsChanged)
    Q_PROPERTY(QStringList sourceGroups READ sourceGroups NOTIFY sourceGroupsChanged)
    Q_PROPERTY(QVariantList sourceGroupCounts READ sourceGroupCounts NOTIFY sourceGroupsChanged)
    // 缓存管理（对应 legado 缓存书籍列表）
    Q_PROPERTY(QVariantList cacheBooks READ cacheBooks NOTIFY cacheChanged)
    Q_PROPERTY(QString cacheTotalText READ cacheTotalText NOTIFY cacheChanged)
    // 阅读记录与统计（对应 legado ReadRecord）
    Q_PROPERTY(QVariantList readingStats READ readingStats NOTIFY readingStatsChanged)

    // RSS 订阅
    Q_PROPERTY(QVariantList rssSources READ rssSourcesList NOTIFY rssSourcesChanged)
    Q_PROPERTY(QVariantList rssArticles READ rssArticlesList NOTIFY rssChanged)
    Q_PROPERTY(QVariantList rssStarred READ rssStarredList NOTIFY rssStarredChanged)
    Q_PROPERTY(QString rssSort READ rssSort WRITE setRssSort NOTIFY rssSourcesChanged)
    Q_PROPERTY(bool rssLoading READ rssLoading NOTIFY rssChanged)
    Q_PROPERTY(QString rssMessage READ rssMessage NOTIFY rssChanged)
    Q_PROPERTY(QString rssCurrentSource READ rssCurrentSource NOTIFY rssChanged)
    Q_PROPERTY(QString rssArticleContent READ rssArticleContent NOTIFY rssArticleChanged)

    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    // 换源进行中：等待新书源目录/正文加载，弹窗保持打开并显示等待状态。
    Q_PROPERTY(bool changeSourcePending READ changeSourcePending NOTIFY changeSourcePendingChanged)
    // 书源规则调试输出（搜索 / 目录 / 正文逐项预览）
    Q_PROPERTY(QString sourceDebugText READ sourceDebugText NOTIFY sourceDebugChanged)
    Q_PROPERTY(bool sourceDebugging READ sourceDebugging NOTIFY sourceDebugChanged)
    Q_PROPERTY(QString currentBookName READ currentBookName NOTIFY readerChanged)
    // 当前书源对应的书籍地址：换源弹窗用它标记「当前」源。
    Q_PROPERTY(QString currentBookUrl READ currentBookUrl NOTIFY readerChanged)
    Q_PROPERTY(QString currentChapterTitle READ currentChapterTitle NOTIFY readerChanged)
    Q_PROPERTY(QString currentContent READ currentContent NOTIFY readerChanged)
    Q_PROPERTY(int currentChapterIndex READ currentChapterIndex NOTIFY readerChanged)
    // 当前书类型：0 文本 / 1 音频 / 2 图片（对应 legado Book.type）
    Q_PROPERTY(int currentBookType READ currentBookType NOTIFY readerChanged)
    Q_PROPERTY(int chapterCount READ chapterCount NOTIFY readerChanged)
    Q_PROPERTY(int progress READ progress NOTIFY readerChanged)
    Q_PROPERTY(int fontSize READ fontSize WRITE setFontSize NOTIFY readerChanged)
    Q_PROPERTY(QString theme READ theme WRITE setTheme NOTIFY readerChanged)
    Q_PROPERTY(QStringList themes READ themes CONSTANT)
    Q_PROPERTY(QStringList themeLabels READ themeLabels CONSTANT)
    Q_PROPERTY(QStringList searchHistory READ searchHistory NOTIFY searchHistoryChanged)
    Q_PROPERTY(QString dataDir READ dataDir CONSTANT)
    Q_PROPERTY(double lineHeight READ lineHeight WRITE setLineHeight NOTIFY readerChanged)
    Q_PROPERTY(int paragraphIndent READ paragraphIndent WRITE setParagraphIndent NOTIFY readerChanged)
    Q_PROPERTY(int brightness READ brightness WRITE setBrightness NOTIFY readerChanged)
    Q_PROPERTY(ReadConfig *readConfig READ readConfig CONSTANT)
    Q_PROPERTY(TtsController *tts READ tts CONSTANT)
    Q_PROPERTY(QVariantList bookmarks READ bookmarks NOTIFY bookmarksChanged)
    Q_PROPERTY(bool downloading READ downloading NOTIFY downloadingChanged)

public:
    explicit AppController(QObject *parent = nullptr);

    BookListModel *shelf() { return &m_shelf; }
    SearchListModel *searchResults() { return &m_search; }
    SearchListModel *exploreResults() { return &m_explore; }
    ChapterListModel *chapters() { return &m_chapters; }
    SourceListModel *sources() { return &m_sources; }
    ReplaceRuleListModel *replaceRules() { return &m_replaceRules; }
    ReadConfig *readConfig() const { return m_readConfig; }
    TtsController *tts() const { return m_tts; }
    QVariantList bookmarks() const { return m_bookmarks; }

    QVariantList exploreSources() const { return m_exploreSources; }
    bool exploreLoading() const { return m_exploreLoading; }
    bool exploreHasMore() const { return m_exploreHasMore; }
    QString exploreMessage() const { return m_exploreMessage; }
    QVariantList shidianRecommend() const { return m_shidianRecommend; }
    bool shidianLoading() const { return m_shidianLoading; }
    QString shidianMessage() const { return m_shidianMessage; }
    QString shelfSort() const { return m_shelfSort; }
    void setShelfSort(const QString &sort);
    bool shelfGrid() const { return m_shelfGrid; }
    void setShelfGrid(bool grid);
    QString shelfGroup() const { return m_shelfGroup; }
    void setShelfGroup(const QString &group);
    QStringList bookGroups() const;
    QVariantList shelfGroupCounts() const;
    // 书源分组筛选与管理（新建 / 重命名 / 删除）
    QString sourceGroup() const { return m_sourceGroup; }
    void setSourceGroup(const QString &group);
    QStringList sourceGroups() const;
    QVariantList sourceGroupCounts() const;
    QVariantList cacheBooks() const { return m_cacheBooks; }
    QString cacheTotalText() const { return m_cacheTotalText; }
    QVariantList readingStats() const;

    QVariantList rssSourcesList() const { return m_rssSources; }
    QVariantList rssArticlesList() const { return m_rssArticles; }
    QVariantList rssStarredList() const { return m_rssStarred; }
    QString rssSort() const { return m_rssSort; }
    void setRssSort(const QString &sort);
    bool rssLoading() const { return m_rssLoading; }
    QString rssMessage() const { return m_rssMessage; }
    QString rssCurrentSource() const { return m_rssSourceUrl; }
    QString rssArticleContent() const { return m_rssArticleContent; }

    QString statusMessage() const { return m_status; }
    bool busy() const { return m_busy; }
    bool changeSourcePending() const { return m_changeSourcePending; }
    QString sourceDebugText() const { return m_sourceDebugText; }
    bool sourceDebugging() const { return m_sourceDebugging; }
    bool downloading() const { return m_downloading; }
    QString currentBookName() const { return m_currentBookName; }
    QString currentBookUrl() const { return m_currentBook.url; }
    QString currentChapterTitle() const { return m_currentChapterTitle; }
    QString currentContent() const { return m_currentContent; }
    Q_INVOKABLE QString currentRawContent() const { return m_rawContent; }
    int currentChapterIndex() const { return m_currentChapterIndex; }
    int currentBookType() const { return m_currentBook.type; }
    // 音频书源：从当前章正文规则结果里提取可播放地址
    Q_INVOKABLE QString currentChapterAudioUrl() const;
    // 图片书源：从当前章正文规则结果里提取图片地址（已补全为绝对 URL）
    Q_INVOKABLE QStringList currentChapterImages() const;
    int chapterCount() const { return m_chaptersList.size(); }
    int progress() const { return m_progress; }
    int fontSize() const { return m_fontSize; }
    void setFontSize(int size);
    QString theme() const { return m_theme; }
    void setTheme(const QString &theme);
    double lineHeight() const { return m_lineHeight; }
    void setLineHeight(double value);
    int paragraphIndent() const { return m_paragraphIndent; }
    void setParagraphIndent(int value);
    int brightness() const { return m_brightness; }
    void setBrightness(int value);
    // legado defaultData/themeConfig.json 四套主题：默认 / 典雅蓝 / 黑白 / A屏黑
    QStringList themes() const { return {QStringLiteral("default"), QStringLiteral("blue"),
                                         QStringLiteral("black"), QStringLiteral("amoled")}; }
    QStringList themeLabels() const { return {QStringLiteral("默认"), QStringLiteral("典雅蓝"),
                                              QStringLiteral("黑白"), QStringLiteral("A屏黑")}; }
    QStringList searchHistory() const;
    QString dataDir() const;

    Q_INVOKABLE void importLocalBook(const QString &path);
    Q_INVOKABLE void importBookFromUrl(const QString &url);
    // Android 文件关联：处理外部「用 FuruiReader 打开 TXT」的待导入文件
    Q_INVOKABLE void checkIncomingBook();
    // TXT 目录规则（legado txtTocRule）：单条正则 + 多条规则库
    Q_INVOKABLE QString localTocRegex() const;
    Q_INVOKABLE void setLocalTocRegex(const QString &pattern);
    Q_INVOKABLE QString localTocRulesJson() const;
    Q_INVOKABLE bool setLocalTocRulesJson(const QString &json);
    // 搜索关键词管理（legado SearchKeywordDao）：屏蔽词 + 替换词
    Q_INVOKABLE QString searchKeywordConfig() const;
    Q_INVOKABLE bool setSearchKeywordConfig(const QString &json);
    Q_INVOKABLE void importSourcesFromFile(const QString &path);
    Q_INVOKABLE void importSourcesFromUrl(const QString &url);
    Q_INVOKABLE void importSourcesFromText(const QString &text);
    Q_INVOKABLE void exportSources(const QString &path);
    Q_INVOKABLE void setSourceEnabled(const QString &url, bool enabled);
    Q_INVOKABLE void setSourcesEnabled(const QStringList &urls, bool enabled);
    Q_INVOKABLE void moveSourcesToGroup(const QStringList &urls, const QString &group);
    Q_INVOKABLE void removeSource(const QString &url);
    Q_INVOKABLE void removeSources(const QStringList &urls);
    Q_INVOKABLE void checkSources(const QStringList &urls);
    Q_INVOKABLE QVariantMap sourceCheckResult(const QString &url) const;
    // 书源分组管理：空分组也能存在（组名登记在 Settings），改名 / 删除会同步所有书源
    Q_INVOKABLE void createSourceGroup(const QString &name);
    Q_INVOKABLE void renameSourceGroup(const QString &from, const QString &to);
    Q_INVOKABLE void removeSourceGroup(const QString &name);

    // 书源可视化编辑（字段与 legado 书源 JSON 同构）
    Q_INVOKABLE QVariantMap sourceFields(int row) const;
    Q_INVOKABLE bool saveSourceFields(int row, const QVariantMap &fields);
    Q_INVOKABLE bool addSourceFromFields(const QVariantMap &fields);
    // 书源登录（legado CookieDao 等价物）：Cookie 持久化进书源 JSON，并注入域名 jar。
    Q_INVOKABLE QString sourceCookie(int row) const;
    Q_INVOKABLE QString sourceLoginUrl(int row) const;
    Q_INVOKABLE bool setSourceCookie(int row, const QString &cookie);
    Q_INVOKABLE bool clearSourceCookie(int row);
    Q_INVOKABLE void syncSourceCookies();
    // QML 侧提示（走 statusMessage / Toast）
    Q_INVOKABLE void notify(const QString &text) { setStatus(text); }
    // 异步探测书源登录态，结果走 statusMessage + sourceLoginTested 信号。
    Q_INVOKABLE void testSourceLogin(int row, const QString &extraCookie = QString());
    // 书源规则调试：按搜索 → 目录 → 正文链路逐项输出
    Q_INVOKABLE void debugSource(int row, const QString &key);

    // 正文替换净化规则
    Q_INVOKABLE QVariantMap replaceRuleAt(int row) const;
    Q_INVOKABLE void addReplaceRule(const QVariantMap &fields);
    Q_INVOKABLE void updateReplaceRule(int row, const QVariantMap &fields);
    Q_INVOKABLE void removeReplaceRule(int row);
    Q_INVOKABLE void setReplaceRuleEnabled(int row, bool enabled);
    Q_INVOKABLE QString previewReplace(const QString &text, const QString &pattern,
                                       const QString &replacement, bool isRegex);
    Q_INVOKABLE void importReplaceRulesFromText(const QString &text);
    Q_INVOKABLE QString exportReplaceRulesJson() const;

    Q_INVOKABLE void search(const QString &key);
    Q_INVOKABLE void clearSearch();
    Q_INVOKABLE QVariantMap searchBookAt(int row) const;
    Q_INVOKABLE void addSearchBookToShelf(int row);
    // 发现（对应 legado 发现页 / ExploreShowActivity）
    Q_INVOKABLE QVariantList exploreCategories(const QString &sourceUrl) const;
    Q_INVOKABLE void exploreBooks(const QString &sourceUrl, const QString &categoryUrl);
    Q_INVOKABLE void exploreMore();
    Q_INVOKABLE QVariantMap exploreBookAt(int row) const;
    Q_INVOKABLE void addExploreBookToShelf(int row);
    // 识典古籍（发现页专用）：推荐书单 / 搜索 / 是否已在书架
    Q_INVOKABLE void loadShidianRecommend(bool force = false);
    Q_INVOKABLE void shidianSearch(const QString &keyword);
    Q_INVOKABLE bool isBookOnShelf(const QString &url) const;
    // 搜索结果 / 发现结果统一的加入书架入口
    Q_INVOKABLE void addBookToShelf(const QString &url, const QString &origin);
    Q_INVOKABLE void openBook(const QString &url, const QString &origin = QString());
    Q_INVOKABLE void openShelfBook(int row);
    Q_INVOKABLE QVariantMap shelfBookAt(int row) const;
    Q_INVOKABLE void removeBook(const QString &url);
    // 书架：置顶、单本更新、更新全部
    Q_INVOKABLE void topBook(const QString &url);
    Q_INVOKABLE void updateBook(const QString &url);
    Q_INVOKABLE void updateShelf();
    // 书籍信息编辑（对应 legado BookInfoEditDialog）+ 删除（含缓存）
    Q_INVOKABLE QVariantMap bookInfo(const QString &url) const;
    Q_INVOKABLE bool saveBookInfo(const QString &url, const QVariantMap &fields);
    Q_INVOKABLE void deleteBook(const QString &url);
    // 可视化换封面（对应 legado changecover）：本地图片裁剪 / 纯色 / 首字生成
    Q_INVOKABLE QString importCoverImage(const QString &bookUrl, const QString &sourcePath,
                                         double zoom = 1.0, double offsetX = 0.0,
                                         double offsetY = 0.0);
    Q_INVOKABLE QString createGeneratedCover(const QString &bookUrl, const QString &text,
                                             const QString &color);
    // 书架批量管理：分组、批量移动、批量删除
    Q_INVOKABLE void addBookGroup(const QString &name);
    Q_INVOKABLE void removeBookGroup(const QString &name);
    Q_INVOKABLE void setBookGroup(const QString &url, const QString &group);
    Q_INVOKABLE void moveBooksToGroup(const QStringList &urls, const QString &group);
    Q_INVOKABLE void removeBooks(const QStringList &urls);
    // 阅读缓存管理
    Q_INVOKABLE void refreshCacheStats();
    Q_INVOKABLE void clearBookCache(const QString &url);
    Q_INVOKABLE void clearAllCache();
    // 阅读时长统计：进入/离开阅读页时调用
    Q_INVOKABLE void beginReading();
    Q_INVOKABLE void endReading();
    Q_INVOKABLE void clearReadingStats();
    // 数据备份 / 恢复（JSON 单文件，覆盖书籍、书源、订阅、净化规则与阅读设置）
    Q_INVOKABLE QString backupData();
    Q_INVOKABLE bool restoreBackup();
    // WebDAV 备份 / 恢复（配置保存在 Settings，网络操作异步，结果走 statusMessage）
    Q_INVOKABLE QVariantMap webdavConfig() const;
    Q_INVOKABLE bool setWebdavConfig(const QVariantMap &cfg);
    Q_INVOKABLE void webdavBackup();
    Q_INVOKABLE void webdavRestore();
    Q_INVOKABLE void testWebdav();
    // RSS 订阅
    Q_INVOKABLE void importRssSourcesFromText(const QString &text);
    Q_INVOKABLE void importRssSourcesFromUrl(const QString &url);
    Q_INVOKABLE void removeRssSource(const QString &url);
    Q_INVOKABLE void setRssSourceEnabled(const QString &url, bool enabled);
    Q_INVOKABLE void openRssSource(const QString &url);
    Q_INVOKABLE void refreshRssSource();
    Q_INVOKABLE void markRssAllRead();
    Q_INVOKABLE QVariantMap rssArticleAt(int row) const;
    Q_INVOKABLE void openRssArticle(int row);
    Q_INVOKABLE void toggleRssStar(int row);
    // 订阅：收藏（星标）列表与来源编辑
    Q_INVOKABLE void loadRssStarred();
    Q_INVOKABLE void openRssStarredArticle(int row);
    Q_INVOKABLE void unstarRssArticle(int row);
    Q_INVOKABLE QVariantMap rssSourceFields(const QString &url) const;
    Q_INVOKABLE bool saveRssSourceFields(const QString &url, const QVariantMap &fields);

    Q_INVOKABLE void loadChapter(int index);
    Q_INVOKABLE void nextChapter();
    Q_INVOKABLE void prevChapter();
    Q_INVOKABLE void setProgress(int percent);
    Q_INVOKABLE void clearStatus();

    // 分页排版（对应 legado ChapterProvider）：QML 传页面可用尺寸，返回分页行数据
    Q_INVOKABLE QJsonArray paginate(double width, double height) const;
    // 章节段落列表（供朗读；与分页段落号一致）
    Q_INVOKABLE QStringList chapterParagraphs() const;
    // 全文搜索：扫描当前书缓存正文
    Q_INVOKABLE QVariantList searchInBook(const QString &keyword);
    // 编辑当前章正文：保存到缓存并重新应用替换规则
    Q_INVOKABLE bool saveCurrentChapterContent(const QString &text);

    // 书签（对应 legado Bookmark）
    Q_INVOKABLE void addBookmark(const QString &text);
    Q_INVOKABLE void removeBookmark(int row);
    Q_INVOKABLE void gotoBookmark(int row);

    // 换源（对应 legado ChangeBookSourceDialog）：按当前书名多源搜索同名书。
    // force=false 时若同一本书的搜索结果还在，直接复用，避免关闭弹窗后重新搜索。
    Q_INVOKABLE void searchForChangeSource(bool force = false);
    // 用搜索结果 row 对应的源替换当前书，保留阅读进度并重载。
    // 加载目录 / 正文期间换源弹窗保持打开；成功或失败通过 changeSourceFinished 通知。
    Q_INVOKABLE void changeSource(int row);
    // 关闭换源弹窗：退出换源过滤（搜索结果仍保留，下次打开直接复用）。
    Q_INVOKABLE void endChangeSourceSearch();

    // 全书缓存（对应 legado 下载）：逐章抓取未缓存正文
    Q_INVOKABLE void downloadAllChapters();
    Q_INVOKABLE void cancelDownload();
    // 导出当前书为 TXT（缓存正文 + 本地书直读），返回文件路径（失败返回空）
    Q_INVOKABLE QString exportBookTxt();

signals:
    void statusChanged();
    void busyChanged();
    void changeSourcePendingChanged();
    void readerChanged();
    void searchHistoryChanged();
    void openReaderRequested();
    void bookmarksChanged();
    void downloadProgress(int done, int total);
    void downloadingChanged();
    void exploreChanged();
    void exploreSourcesChanged();
    void shidianChanged();
    void shelfChanged();
    void bookGroupsChanged();
    void sourceGroupsChanged();
    void sourceCheckChanged();
    void cacheChanged();
    void readingStatsChanged();
    void rssSourcesChanged();
    void rssChanged();
    void rssArticleChanged();
    void rssStarredChanged();
    void sourceDebugChanged();
    void sourceLoginTested(int status);
    // 换源结果：无论成功失败弹窗都保留候选列表，用户可以立刻换下一个源，
    // 不需要重新搜索；message 用于弹窗内的结果提示。
    void changeSourceFinished(bool success, const QString &message);

private:
    void setStatus(const QString &text);
    void setBusy(bool busy);
    void openBookInternal(const QString &url, const QString &origin, bool invalidateRequests);
    void refreshShelf();
    void refreshSources();
    void refreshExploreSources();
    void fetchExplorePage();
    void parseExplorePage(const BookSource &source, const QString &html,
                          const QString &baseUrl, int page);
    // 解析书源 exploreUrl（文本 `标题::地址` 或 JSON 数组）为分类列表
    QVariantList parseExploreKinds(const BookSource &source) const;
    // 识典古籍（发现页）：推荐解析 / 搜索分页 / 目录加载
    void parseShidianRecommend(const QJsonObject &data);
    void shidianSearchPage(int pageNum, int generation);
    void openShidianBook(const Book &book, int bookGeneration);
    void parseShidianToc(const Book &book, const QJsonObject &bookInfo, int bookGeneration);
    // 发现地址里的变量替换（page / source.*），不做百分号编码
    QString resolveExploreUrl(const BookSource &source, const QString &url, int page) const;
    void updateNextBook();
    void refreshRssSources();
    void loadRssArticles();
    void openRssArticleByKey(const QString &origin, const QString &link);
    void parseRssFeed(const RssSource &source, const QString &body, const QString &baseUrl);
    void startSearch(const QString &key, bool trackHistory);
    // 分批准备搜索请求（fillTemplate 可能跑 JS），避免一次性卡住 UI 线程
    void searchNextSource();
    void parseRemoteSearch(const QString &key, const BookSource &source, const QString &html);
    void parseToc(const Book &book, const QByteArray &data, int bookGeneration);
    void parseRemoteContent(const Book &book, const Chapter &chapter, const QByteArray &data,
                            int bookGeneration, int chapterIndex);

    // 打开书籍 / 换源世代：旧书目录与正文回调不得覆盖当前书。
    // 书源导入：文件读取 / JSON 解析放到 worker；结果只在 UI 线程排队提交。
    void scheduleSourceImportText(const QString &text);
    void scheduleSourceImportTextStarted(const QString &text);
    void scheduleSourceImportFile(const QString &file);
    void beginSourceImport();
    void finishSourceImport(const QVector<BookSource> &list, const QString &error,
                            const QString &failureMessage = QString());
    void completeSourceImport(const QString &status);

    void invalidateBookRequests();
    bool isBookRequestCurrent(int bookGeneration, const QString &bookUrl,
                              const QString &origin) const;
    // 换源异步收尾：正文就绪才成功；失败保留候选并通知弹窗。
    void finishChangeSource(bool success, const QString &message);
    void maybeFinishChangeSourceSuccess();
    void failChangeSourceIfPending(const QString &bookUrl, const QString &message);
    bool isChapterRequestCurrent(int bookGeneration, const QString &bookUrl,
                                 const QString &origin, const QString &chapterUrl,
                                 int chapterIndex) const;
    void finishBookRequest(int bookGeneration);
    void finishChapterRequest(int bookGeneration, const QString &bookUrl,
                              const QString &origin, const QString &chapterUrl,
                              int chapterIndex);
    // Content 规则 → 纯文本（换源/缓存共用）
    QString extractContent(const BookSource &source, const Book &book,
                           const Chapter &chapter, const QByteArray &data) const;
    void downloadNext();
    // 阅读时预取后续章节正文，加快翻到下一章的速度
    void prefetchChapters(int fromIndex, int count);
    void prefetchNext();
    QVector<Chapter> loadCachedToc(const Book &book) const;
    void saveCachedToc(const Book &book, const QVector<Chapter> &chapters) const;
    QString loadCachedContent(const Chapter &chapter) const;
    void saveCachedContent(const Chapter &chapter, const QString &text) const;
    QString cacheKey(const QString &url) const;
    // 备份 JSON 的构造 / 应用，本地与 WebDAV 共用
    QJsonObject buildBackupJson() const;
    bool applyBackupJson(const QJsonObject &root);
    void applyProgressToBook();
    QString applyTitleRules(const QString &title, const QString &sourceUrl) const;
    QString applyContentRules(const QString &text, const QString &sourceUrl) const;
    Q_INVOKABLE void refreshReplaceRules();
    // 简繁转换等全局正文设置变更后重载当前章节正文
    Q_INVOKABLE void refreshReadingContent();
    void loadBookmarks();

    BookListModel m_shelf;
    SearchListModel m_search;
    SearchListModel m_explore;
    QVariantList m_exploreSources;
    QVector<Book> m_exploreBooks;
    QString m_exploreSourceUrl;
    QString m_exploreCategoryUrl;
    int m_explorePage = 1;
    bool m_exploreLoading = false;
    bool m_exploreHasMore = true;
    bool m_explorePaged = false;    // 分类地址带 {{page}} 时才允许加载更多
    QString m_exploreMessage;
    QString m_shelfSort = QStringLiteral("recent");
    bool m_shelfGrid = true;
    QString m_shelfGroup;                 // 空 = 全部分组
    QString m_sourceGroup;                // 空 = 全部书源分组
    QVariantMap m_sourceCheckResults;     // url -> { ok:bool, message:QString }
    QVariantList m_cacheBooks;
    QString m_cacheTotalText;
    QElapsedTimer m_readingTimer;         // 本次阅读计时
    QString m_readingBookUrl;
    QString m_readingBookName;
    // 分组名 ↔ 持久化的整型 group（0 = 未分组，与 legado Book.group 对齐）
    int ensureGroupIndex(const QString &name);
    QString groupName(int group) const;
    void saveBookGroups(const QStringList &names);
    // 书源分组：显式登记的空分组 + 从书源 bookSourceGroup 字段派生的分组
    QStringList sourceGroupRegistry() const;
    void saveSourceGroupRegistry(const QStringList &names);
    // QML 行号来自可能被分组筛选的 SourceListModel，写操作要按 URL 映射回完整列表
    int fullSourceRow(int visibleRow) const;
    QVariantList m_rssSources;
    QVariantList m_rssArticles;
    QVariantList m_rssStarred;
    QString m_rssSort = QStringLiteral("custom");
    QString m_rssSourceUrl;
    bool m_rssLoading = false;
    QString m_rssMessage;
    QString m_rssArticleContent;
    QStringList m_updateQueue;      // 待更新的在线书 url
    int m_updateTotal = 0;
    int m_updateDone = 0;
    int m_updateFound = 0;
    ChapterListModel m_chapters;
    SourceListModel m_sources;
    ReplaceRuleListModel m_replaceRules;
    ReadConfig *m_readConfig = nullptr;
    TtsController *m_tts = nullptr;
    QVariantList m_bookmarks;

    QVector<Book> m_searchBooks;
    QVector<Chapter> m_chaptersList;
    class ShidianClient *m_shidian = nullptr;
    QVariantList m_shidianRecommend;
    bool m_shidianLoading = false;
    bool m_shidianLoaded = false;
    QString m_shidianMessage;
    QHash<QString, Book> m_shidianBooks;
    QString m_shidianSearchKey;
    QString m_shidianSearchId;
    int m_shidianSearchPage = 0;
    int m_shidianSearchGeneration = 0;
    Book m_currentBook;
    QString m_currentBookName;
    QString m_currentChapterTitle;
    QString m_currentContent;
    QString m_rawContent;          // 净化前正文，规则变更后可即时重算
    QString m_currentChapterBaseUrl;   // 当前章 URL，图片/音频相对地址按它补全
    int m_currentChapterIndex = -1;
    // 每次打开 / 换源 / 离开当前书籍递增；异步回调只认最新世代。
    int m_bookGeneration = 0;
    int m_progress = 0;
    int m_fontSize = 22;
    double m_lineHeight = 1.7;
    int m_paragraphIndent = 0;
    int m_brightness = 100;
    QString m_theme = QStringLiteral("default");
    QString m_status;
    bool m_busy = false;
    QString m_sourceDebugText;
    bool m_sourceDebugging = false;
    void appendSourceDebug(const QString &line);
    int m_pendingSearches = 0;
    int m_searchInFlight = 0;          // 限制同时发出的搜索请求，避免书源多时回调集中砸到 UI 线程
    int m_sourceImportPending = 0;
    bool m_sourceImportOwnsBusy = false;
    // 待准备请求的书源队列；分帧处理，防止换源/搜索时 UI 卡顿
    QVector<BookSource> m_searchQueue;
    QString m_searchWord;
    int m_searchGeneration = 0;        // 新搜索会让上一轮的回调/定时器失效
    bool m_changeSourceMode = false;   // 换源搜索：仅保留与当前书同名的结果
    QString m_changeSourceAuthor;      // 换源：当前书作者（同名优先）
    // 换源搜索结果记忆：关闭弹窗后重新打开同一本书时直接复用，不再重新扫全部书源。
    QString m_changeSourceSearchKey;
    bool m_changeSourceSearchDone = false;
    bool m_changeSourceSearchActive = false;
    // 换源进行中：等待目录/正文加载，成功后才关闭弹窗；失败保留候选列表。
    bool m_changeSourcePending = false;
    QString m_changeSourcePendingUrl;
    QString m_changeSourceOldUrl;
    bool m_changeSourceNewWasOnShelf = false;   // 换源失败回滚时用：新书原本是否已在书架
    bool m_downloading = false;        // 全书缓存进行中
    bool m_downloadCancelled = false;
    int m_downloadCursor = 0;          // 下一章待抓取下标
    QVector<Chapter> m_prefetchQueue;
    BookSource m_prefetchSource;
    QString m_prefetchBookUrl;
    int m_prefetchToken = 0;
    QString m_localBookUrl;
    QString m_localText;
    // 排版结果缓存：同一章同一套参数/尺寸重复 paginate 时直接复用，
    // 避免菜单开关、窗口缩放、进度更新时重排整章。
    mutable QString m_paginateKey;
    mutable QJsonArray m_paginateCache;
};
