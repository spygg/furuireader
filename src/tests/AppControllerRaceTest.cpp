#include "AppController.h"
#include "HttpClient.h"
#include "JsonStore.h"
#include "LocalBook.h"
#include "Paginator.h"
#include "ReadConfig.h"
#include "Settings.h"
#include "UpdateChecker.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QHostAddress>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTimer>
#include <QtTest>

class DelayedHttpServer
{
public:
    DelayedHttpServer()
    {
        QObject::connect(&m_server, &QTcpServer::newConnection, [this]() {
            QTcpSocket *socket = m_server.nextPendingConnection();
            if (!socket)
                return;
            QObject::connect(socket, &QTcpSocket::disconnected,
                             socket, &QTcpSocket::deleteLater);
            QObject::connect(socket, &QTcpSocket::readyRead, [this, socket]() {
                if (socket->property("responded").toBool())
                    return;
                QByteArray buffer = socket->property("requestBuffer").toByteArray();
                buffer += socket->readAll();
                socket->setProperty("requestBuffer", buffer);
                if (!buffer.contains("\r\n\r\n"))
                    return;

                socket->setProperty("responded", true);
                const QByteArray requestLine = buffer.left(buffer.indexOf("\r\n"));
                const QList<QByteArray> parts = requestLine.split(' ');
                QString path = parts.size() >= 2 ? QString::fromLatin1(parts.at(1)) : QString();
                const int query = path.indexOf(QLatin1Char('?'));
                if (query >= 0)
                    path.truncate(query);
                m_requestedPaths.append(path);
                m_lastMethod = QString::fromLatin1(parts.isEmpty() ? QByteArray() : parts.first());
                const int headerEnd = buffer.indexOf("\r\n\r\n");
                m_lastHeaders = headerEnd >= 0 ? buffer.left(headerEnd) : QByteArray();
                m_lastBody = headerEnd >= 0 ? buffer.mid(headerEnd + 4) : QByteArray();

                const QByteArray body = m_responses.value(path, QByteArrayLiteral("{}"));
                const int delayMs = m_delays.value(path, 0);
                const int status = m_statusCodes.value(path, 200);
                QByteArray response = QByteArrayLiteral("HTTP/1.1 ")
                        + QByteArray::number(status) + QByteArrayLiteral(" OK\r\n")
                        + QByteArrayLiteral("Content-Type: application/json\r\n")
                        + QByteArrayLiteral("Content-Length: ")
                        + QByteArray::number(body.size())
                        + QByteArrayLiteral("\r\nConnection: close\r\n\r\n") + body;
                QTimer::singleShot(delayMs, socket, [this, socket, response, path]() {
                    if (socket->state() != QTcpSocket::ConnectedState)
                        return;
                    m_sentPaths.append(path);
                    socket->write(response);
                    socket->flush();
                    socket->disconnectFromHost();
                });
            });
        });
    }

    bool listen()
    {
        return m_server.listen(QHostAddress::LocalHost, 0);
    }

    QString baseUrl() const
    {
        return QStringLiteral("http://127.0.0.1:%1").arg(m_server.serverPort());
    }

    void route(const QString &path, const QByteArray &body, int delayMs = 0)
    {
        m_responses.insert(path, body);
        m_delays.insert(path, delayMs);
    }

    void routeStatus(const QString &path, int status)
    {
        m_statusCodes.insert(path, status);
    }

    QStringList requestedPaths() const { return m_requestedPaths; }
    QStringList sentPaths() const { return m_sentPaths; }
    QString lastMethod() const { return m_lastMethod; }
    QByteArray lastBody() const { return m_lastBody; }
    QByteArray lastHeaders() const { return m_lastHeaders; }

private:
    QTcpServer m_server;
    QHash<QString, QByteArray> m_responses;
    QHash<QString, int> m_delays;
    QHash<QString, int> m_statusCodes;
    QString m_lastMethod;
    QByteArray m_lastBody;
    QByteArray m_lastHeaders;
    QStringList m_requestedPaths;
    QStringList m_sentPaths;
};

static QByteArray jsonBody(const QVariantMap &map)
{
    return QJsonDocument(QJsonObject::fromVariantMap(map)).toJson(QJsonDocument::Compact);
}

class AppControllerRaceTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setOrganizationName(QStringLiteral("FuruiReaderTests"));
        QCoreApplication::setApplicationName(QStringLiteral("AppControllerRaceTest"));
        const QString dir = Settings::dataDir();
        QDir(dir).removeRecursively();
        QDir().mkpath(dir);
    }

    void searchResultsAppendWithoutResettingModel()
    {
        // 换源弹窗打开后会逐源返回结果；每次 reset 都会重建整张列表，
        // 用户此时上下滚动就会卡顿。追加必须只插入新增行。
        SearchListModel model;
        Book first;
        first.url = QStringLiteral("https://example.com/a");
        first.name = QStringLiteral("A");
        model.setBooks({first});

        QSignalSpy resetSpy(&model, &QAbstractItemModel::modelReset);
        QSignalSpy insertSpy(&model, &QAbstractItemModel::rowsInserted);

        Book second = first;
        second.url = QStringLiteral("https://example.com/b");
        second.name = QStringLiteral("B");
        model.appendBooks({second});

        QCOMPARE(resetSpy.count(), 0);
        QCOMPARE(insertSpy.count(), 1);
        QCOMPARE(model.rowCount(), 2);

        QSignalSpy changedSpy(&model, &QAbstractItemModel::dataChanged);
        model.setInShelf(first.url, true);
        QCOMPARE(changedSpy.count(), 1);
        QCOMPARE(model.get(0).value(QStringLiteral("inShelf")).toBool(), true);
        QCOMPARE(model.get(1).value(QStringLiteral("inShelf")).toBool(), false);
    }

    void largeSourceImportKeepsEventLoopResponsive()
    {
        JsonStore::instance()->replaceSources(QVector<BookSource>());
        AppController app;

        QJsonArray array;
        for (int i = 0; i < 4000; ++i) {
            QJsonObject source;
            source.insert(QStringLiteral("bookSourceUrl"),
                          QStringLiteral("https://example.com/source%1").arg(i));
            source.insert(QStringLiteral("bookSourceName"), QStringLiteral("SOURCE %1").arg(i));
            source.insert(QStringLiteral("bookSourceType"), 0);
            source.insert(QStringLiteral("enabled"), true);
            array.append(source);
        }
        const QString text = QString::fromUtf8(QJsonDocument(array).toJson(QJsonDocument::Compact));

        QElapsedTimer timer;
        timer.start();
        qint64 lastTick = 0;
        qint64 maxGapMs = 0;
        QTimer heartbeat;
        heartbeat.setInterval(10);
        QObject::connect(&heartbeat, &QTimer::timeout, [&]() {
            const qint64 now = timer.elapsed();
            maxGapMs = qMax(maxGapMs, now - lastTick);
            lastTick = now;
        });
        heartbeat.start();

        const qint64 beforeSchedule = timer.elapsed();
        app.importSourcesFromText(text);
        const qint64 schedulingBlockedMs = timer.elapsed() - beforeSchedule;
        lastTick = timer.elapsed();

        QTRY_VERIFY_WITH_TIMEOUT(app.statusMessage().startsWith(QStringLiteral("已导入 4000")), 30000);
        heartbeat.stop();

        QCOMPARE(JsonStore::instance()->sources().size(), 4000);
        QCOMPARE(app.sources()->rowCount(), 4000);
        QVERIFY2(schedulingBlockedMs < 250,
                 qPrintable(QStringLiteral("scheduling blocked %1 ms").arg(schedulingBlockedMs)));
        QVERIFY2(maxGapMs < 500,
                 qPrintable(QStringLiteral("event loop blocked %1 ms").arg(maxGapMs)));
    }

    void sourceImportFromUrlUsesAsyncWorkerAndQueuedCommit()
    {
        DelayedHttpServer server;
        QVERIFY(server.listen());
        QJsonArray array;
        QJsonObject source;
        source.insert(QStringLiteral("bookSourceUrl"), QStringLiteral("https://example.com/from-url"));
        source.insert(QStringLiteral("bookSourceName"), QStringLiteral("URL SOURCE"));
        array.append(source);
        server.route(QStringLiteral("/sources.json"),
                     QJsonDocument(array).toJson(QJsonDocument::Compact));

        JsonStore::instance()->replaceSources(QVector<BookSource>());
        AppController app;
        app.importSourcesFromUrl(server.baseUrl() + QStringLiteral("/sources.json"));
        QTRY_VERIFY_WITH_TIMEOUT(app.statusMessage().startsWith(QStringLiteral("已导入 1")), 5000);
        QCOMPARE(JsonStore::instance()->sources().size(), 1);
        QCOMPARE(app.sources()->rowCount(), 1);
        QVERIFY(!app.busy());
    }

    void slowOldSourceCannotOverwriteFastNewSource()
    {
        DelayedHttpServer server;
        QVERIFY(server.listen());
        const QString base = server.baseUrl();

        // 每个源都返回一本同名书。A（source/0）的目录延迟，B（source/1）快速返回。
        for (int i = 0; i < 2; ++i) {
            const QString root = base + QStringLiteral("/source/%1").arg(i);
            const QString chapterUrl = root + QStringLiteral("/chapter1");
            const QString chapterTitle = QStringLiteral("SOURCE %1 CHAPTER").arg(i);
            const QString chapterContent = QStringLiteral("SOURCE %1 CONTENT").arg(i);

            server.route(QStringLiteral("/source/%1/search").arg(i), jsonBody(QVariantMap{
                { QStringLiteral("books"), QVariantList{ QVariantMap{
                    { QStringLiteral("name"), QStringLiteral("Same Book") },
                    { QStringLiteral("url"), root + QStringLiteral("/book") }
                } } }
            }));
            server.route(QStringLiteral("/source/%1/book").arg(i), jsonBody(QVariantMap{
                { QStringLiteral("chapters"), QVariantList{ QVariantMap{
                    { QStringLiteral("name"), chapterTitle },
                    { QStringLiteral("url"), chapterUrl }
                } } }
            }), i == 0 ? 300 : 0);
            server.route(QStringLiteral("/source/%1/chapter1").arg(i), jsonBody(QVariantMap{
                { QStringLiteral("content"), chapterContent }
            }));
        }

        QVector<BookSource> sources;
        for (int i = 0; i < 2; ++i) {
            const QString root = base + QStringLiteral("/source/%1").arg(i);
            BookSource source;
            source.raw.insert(QStringLiteral("bookSourceUrl"), root);
            source.raw.insert(QStringLiteral("bookSourceName"), QStringLiteral("SOURCE %1").arg(i));
            source.raw.insert(QStringLiteral("bookSourceType"), 0);
            source.raw.insert(QStringLiteral("enabled"), true);
            source.raw.insert(QStringLiteral("searchUrl"), root + QStringLiteral("/search"));
            source.raw.insert(QStringLiteral("ruleSearch"), QVariantMap{
                { QStringLiteral("bookList"), QStringLiteral("$.books") },
                { QStringLiteral("name"), QStringLiteral("name") },
                { QStringLiteral("bookUrl"), QStringLiteral("url") }
            });
            source.raw.insert(QStringLiteral("ruleToc"), QVariantMap{
                { QStringLiteral("chapterList"), QStringLiteral("$.chapters") },
                { QStringLiteral("chapterName"), QStringLiteral("name") },
                { QStringLiteral("chapterUrl"), QStringLiteral("url") }
            });
            source.raw.insert(QStringLiteral("ruleContent"), QVariantMap{
                { QStringLiteral("content"), QStringLiteral("content") }
            });
            sources.append(source);
        }
        JsonStore::instance()->replaceSources(sources);

        AppController app;
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const QString localBookPath = temp.path() + QStringLiteral("/Same Book.txt");
        QFile localBook(localBookPath);
        QVERIFY(localBook.open(QIODevice::WriteOnly));
        localBook.write("local content");
        localBook.close();
        app.importLocalBook(localBookPath);

        app.searchForChangeSource();
        QTRY_COMPARE_WITH_TIMEOUT(app.searchResults()->rowCount(), 2, 5000);
        QTRY_VERIFY_WITH_TIMEOUT(!app.busy(), 5000);

        const QString source0Root = base + QStringLiteral("/source/0");
        const QString source1Root = base + QStringLiteral("/source/1");
        int source0Row = -1;
        int source1Row = -1;
        for (int i = 0; i < app.searchResults()->rowCount(); ++i) {
            const QVariantMap candidate = app.searchResults()->get(i);
            const QString origin = candidate.value(QStringLiteral("origin")).toString();
            if (origin == source0Root)
                source0Row = i;
            else if (origin == source1Root)
                source1Row = i;
        }
        QVERIFY(source0Row >= 0);
        QVERIFY(source1Row >= 0);

        // 两次切换不等待第一次加载；A（source/0）最后返回，最终必须属于 B（source/1）。
        // 当 source0Row == 0 / source1Row == 1 时即 changeSource(0); changeSource(1);。
        app.changeSource(source0Row);
        app.changeSource(source1Row);

        // B 已返回并显示后，等 A 最后到达；再把已发出的响应交给事件循环处理。
        QTRY_COMPARE_WITH_TIMEOUT(app.currentContent(), QStringLiteral("SOURCE 1 CONTENT"), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(server.sentPaths().contains(QStringLiteral("/source/1/chapter1")), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(server.sentPaths().contains(QStringLiteral("/source/0/book")), 5000);
        QVERIFY(server.sentPaths().indexOf(QStringLiteral("/source/0/book"))
                > server.sentPaths().indexOf(QStringLiteral("/source/1/chapter1")));   // A 最后到达
        QTest::qWait(100);

        QVERIFY(!app.busy());
        QCOMPARE(app.currentBookName(), QStringLiteral("Same Book"));
        QCOMPARE(app.chapterCount(), 1);
        QCOMPARE(app.currentChapterIndex(), 0);
        QCOMPARE(app.currentChapterTitle(), QStringLiteral("SOURCE 1 CHAPTER"));
        QCOMPARE(app.currentContent(), QStringLiteral("SOURCE 1 CONTENT"));

        ChapterListModel *chapters = app.chapters();
        const QModelIndex first = chapters->index(0, 0);
        QCOMPARE(chapters->data(first, ChapterListModel::TitleRole).toString(),
                 QStringLiteral("SOURCE 1 CHAPTER"));
        QCOMPARE(chapters->data(first, ChapterListModel::UrlRole).toString(),
                 base + QStringLiteral("/source/1/chapter1"));

        // 净化前正文也必须仍属于 B：重新应用替换规则后不能变回 A。
        QVERIFY(QMetaObject::invokeMethod(&app, "refreshReadingContent", Qt::DirectConnection));
        QCOMPARE(app.currentContent(), QStringLiteral("SOURCE 1 CONTENT"));

        QVERIFY(server.requestedPaths().contains(QStringLiteral("/source/0/book")));
        QVERIFY(server.requestedPaths().contains(QStringLiteral("/source/1/book")));
    }

    void editedChapterContentOverridesLocalFile()
    {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const QString path = temp.path() + QStringLiteral("/edited.txt");
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(QStringLiteral("第一章 开始\n原始正文第一段\n第二章 继续\n正文里有特殊标记甲乙丙\n")
                       .toUtf8());
        file.close();

        AppController app;
        app.importLocalBook(path);
        QTRY_COMPARE_WITH_TIMEOUT(app.currentChapterIndex(), 0, 5000);
        QVERIFY(app.currentContent().contains(QStringLiteral("原始正文第一段")));

        // 未缓存章节也能被全文搜索命中（EPUB/本地书不再依赖手动缓存）
        const QVariantList hits = app.searchInBook(QStringLiteral("特殊标记甲乙丙"));
        QCOMPARE(hits.size(), 1);

        QVERIFY(app.saveCurrentChapterContent(QStringLiteral("修改后的正文")));
        QVERIFY(app.currentContent().contains(QStringLiteral("修改后的正文")));
        QVERIFY(!app.saveCurrentChapterContent(QStringLiteral("   ")));

        // 重新打开同一本书：编辑缓存必须优先于原始 TXT
        AppController reopened;
        reopened.openBook(path, QStringLiteral("loc_book"));
        QTRY_COMPARE_WITH_TIMEOUT(reopened.currentChapterIndex(), 0, 5000);
        QVERIFY2(reopened.currentContent().contains(QStringLiteral("修改后的正文")),
                 qPrintable(reopened.currentContent()));
    }

    void audioAndImageSourcesExposeMediaUrls()
    {
        DelayedHttpServer server;
        QVERIFY(server.listen());
        const QString base = server.baseUrl();

        BookSource audio;
        audio.raw.insert(QStringLiteral("bookSourceUrl"), base + QStringLiteral("/audio"));
        audio.raw.insert(QStringLiteral("bookSourceName"), QStringLiteral("AUDIO"));
        audio.raw.insert(QStringLiteral("bookSourceType"), 1);
        audio.raw.insert(QStringLiteral("enabled"), true);
        audio.raw.insert(QStringLiteral("ruleToc"), QVariantMap{
            { QStringLiteral("chapterList"), QStringLiteral("$.chapters") },
            { QStringLiteral("chapterName"), QStringLiteral("name") },
            { QStringLiteral("chapterUrl"), QStringLiteral("url") } });
        audio.raw.insert(QStringLiteral("ruleContent"), QVariantMap{
            { QStringLiteral("content"), QStringLiteral("content") } });

        BookSource image = audio;
        image.raw.insert(QStringLiteral("bookSourceUrl"), base + QStringLiteral("/image"));
        image.raw.insert(QStringLiteral("bookSourceName"), QStringLiteral("IMAGE"));
        image.raw.insert(QStringLiteral("bookSourceType"), 2);
        JsonStore::instance()->replaceSources({ audio, image });

        server.route(QStringLiteral("/audio-book"), jsonBody(QVariantMap{
            { QStringLiteral("chapters"), QVariantList{ QVariantMap{
                { QStringLiteral("name"), QStringLiteral("第一话") },
                { QStringLiteral("url"), QStringLiteral("/audio-ch1") } } } }
        }));
        server.route(QStringLiteral("/audio-ch1"), jsonBody(QVariantMap{
            { QStringLiteral("content"), QStringLiteral("{\"url\": \"/media/ch1.mp3\"}") }
        }));
        server.route(QStringLiteral("/image-book"), jsonBody(QVariantMap{
            { QStringLiteral("chapters"), QVariantList{ QVariantMap{
                { QStringLiteral("name"), QStringLiteral("第一话") },
                { QStringLiteral("url"), QStringLiteral("/image-ch1") } } } }
        }));
        server.route(QStringLiteral("/image-ch1"), jsonBody(QVariantMap{
            { QStringLiteral("content"),
              QStringLiteral("<div><img data-src=\"/img/1.jpg\"><img src=\"img2.png\"></div>") }
        }));

        auto makeBook = [&](const QString &path, const QString &origin, int type) {
            Book b;
            b.url = base + path;
            b.tocUrl = b.url;
            b.origin = base + origin;
            b.originName = origin;
            b.name = QStringLiteral("Media %1").arg(type);
            b.type = type;
            b.inShelf = true;
            JsonStore::instance()->upsertBook(b);
            return b;
        };

        AppController app;
        const Book audioBook = makeBook(QStringLiteral("/audio-book"), QStringLiteral("/audio"), 1);
        app.openBook(audioBook.url, audioBook.origin);
        QTRY_COMPARE_WITH_TIMEOUT(app.currentChapterAudioUrl(),
                                  base + QStringLiteral("/media/ch1.mp3"), 5000);
        QVERIFY(app.currentChapterImages().isEmpty());

        const Book imageBook = makeBook(QStringLiteral("/image-book"), QStringLiteral("/image"), 2);
        app.openBook(imageBook.url, imageBook.origin);
        QTRY_COMPARE_WITH_TIMEOUT(app.currentChapterImages().size(), 2, 5000);
        const QStringList images = app.currentChapterImages();
        QCOMPARE(images.at(0), base + QStringLiteral("/img/1.jpg"));
        QCOMPARE(images.at(1), base + QStringLiteral("/img2.png"));
        QVERIFY(app.currentChapterAudioUrl().isEmpty());
    }

    void sourceGroupFilterNarrowsModel()
    {
        auto makeSource = [](const QString &url, const QString &group) {
            BookSource s;
            s.raw.insert(QStringLiteral("bookSourceUrl"), url);
            s.raw.insert(QStringLiteral("bookSourceName"), url);
            s.raw.insert(QStringLiteral("bookSourceGroup"), group);
            return s;
        };
        JsonStore::instance()->replaceSources({
            makeSource(QStringLiteral("https://example.com/a"), QStringLiteral("玄幻")),
            makeSource(QStringLiteral("https://example.com/b"), QStringLiteral("都市,玄幻")),
            makeSource(QStringLiteral("https://example.com/c"), QString())
        });

        AppController app;
        QCOMPARE(app.sources()->rowCount(), 3);
        QVERIFY(app.sourceGroups().contains(QStringLiteral("玄幻")));
        QVERIFY(app.sourceGroups().contains(QStringLiteral("都市")));

        app.setSourceGroup(QStringLiteral("玄幻"));
        QCOMPARE(app.sources()->rowCount(), 2);

        app.setSourceGroup(QStringLiteral("都市"));
        QCOMPARE(app.sources()->rowCount(), 1);
        QCOMPARE(app.sources()->get(0).value(QStringLiteral("url")).toString(),
                 QStringLiteral("https://example.com/b"));

        app.setSourceGroup(QString());
        QCOMPARE(app.sources()->rowCount(), 3);

        const QVariantList counts = app.sourceGroupCounts();
        QCOMPARE(counts.first().toMap().value(QStringLiteral("count")).toInt(), 3);
        bool foundFantasy = false;
        for (const QVariant &v : counts) {
            const QVariantMap m = v.toMap();
            if (m.value(QStringLiteral("name")).toString() == QStringLiteral("玄幻")) {
                QCOMPARE(m.value(QStringLiteral("count")).toInt(), 2);
                foundFantasy = true;
            }
        }
        QVERIFY(foundFantasy);
    }

    void sourceGroupManagementSyncsSources()
    {
        auto makeSource = [](const QString &url, const QString &group) {
            BookSource s;
            s.raw.insert(QStringLiteral("bookSourceUrl"), url);
            s.raw.insert(QStringLiteral("bookSourceName"), url);
            s.raw.insert(QStringLiteral("bookSourceGroup"), group);
            return s;
        };
        const QString urlA = QStringLiteral("https://example.com/a");
        const QString urlB = QStringLiteral("https://example.com/b");
        const QString urlC = QStringLiteral("https://example.com/c");
        JsonStore::instance()->replaceSources({
            makeSource(urlA, QStringLiteral("玄幻")),
            makeSource(urlB, QStringLiteral("都市,玄幻")),
            makeSource(urlC, QString())
        });

        AppController app;
        QCOMPARE(app.sources()->rowCount(), 3);

        // 新建空分组：没有书源也要出现在列表和计数里。
        app.createSourceGroup(QStringLiteral("空分组"));
        QVERIFY(app.sourceGroups().contains(QStringLiteral("空分组")));
        bool foundEmpty = false;
        for (const QVariant &v : app.sourceGroupCounts()) {
            const QVariantMap m = v.toMap();
            if (m.value(QStringLiteral("name")).toString() == QStringLiteral("空分组")) {
                QCOMPARE(m.value(QStringLiteral("count")).toInt(), 0);
                foundEmpty = true;
            }
        }
        QVERIFY(foundEmpty);

        // 筛选后可见行 0 对应完整列表第 2 行（b）：按行号编辑必须命中可见书源。
        app.setSourceGroup(QStringLiteral("都市"));
        QCOMPARE(app.sources()->rowCount(), 1);
        QCOMPARE(app.sources()->get(0).value(QStringLiteral("url")).toString(), urlB);
        QCOMPARE(app.sourceFields(0).value(QStringLiteral("bookSourceUrl")).toString(), urlB);
        QVERIFY(app.saveSourceFields(0, QVariantMap{
            { QStringLiteral("bookSourceName"), QStringLiteral("RENAMED") } }));
        for (const BookSource &s : JsonStore::instance()->sources()) {
            if (s.url() == urlB)
                QCOMPARE(s.name(), QStringLiteral("RENAMED"));
            else
                QVERIFY(s.name() != QStringLiteral("RENAMED"));
        }

        // 重命名：所有书源里的旧组名都替换，同源的其它分组保留。
        app.renameSourceGroup(QStringLiteral("玄幻"), QStringLiteral("仙侠"));
        QVERIFY(app.sourceGroups().contains(QStringLiteral("仙侠")));
        QVERIFY(!app.sourceGroups().contains(QStringLiteral("玄幻")));
        for (const BookSource &s : JsonStore::instance()->sources()) {
            if (s.url() == urlB)
                QCOMPARE(s.group(), QStringLiteral("都市,仙侠"));
        }
        QCOMPARE(app.sourceGroup(), QStringLiteral("都市"));
        QCOMPARE(app.sources()->rowCount(), 1);

        // 重命名当前筛选的分组：筛选名跟随，列表保持。
        app.setSourceGroup(QStringLiteral("仙侠"));
        QCOMPARE(app.sources()->rowCount(), 2);
        app.renameSourceGroup(QStringLiteral("仙侠"), QStringLiteral("奇幻"));
        QCOMPARE(app.sourceGroup(), QStringLiteral("奇幻"));
        QCOMPARE(app.sources()->rowCount(), 2);

        // 删除：从所有书源移除并清空当前筛选。
        app.removeSourceGroup(QStringLiteral("奇幻"));
        QVERIFY(!app.sourceGroups().contains(QStringLiteral("奇幻")));
        QCOMPARE(app.sourceGroup(), QString());
        QCOMPARE(app.sources()->rowCount(), 3);
        for (const BookSource &s : JsonStore::instance()->sources())
            QVERIFY(!s.group().contains(QStringLiteral("奇幻")));

        app.removeSourceGroup(QStringLiteral("都市"));
        app.removeSourceGroup(QStringLiteral("空分组"));
    }

    void readConfigPersistsScreenAndTypesetSettings()
    {
        {
            ReadConfig rc;
            rc.setKeepLight(4);
            rc.setScreenOrientation(2);
            rc.setTextSize(30);
            rc.setLineSpacingExtra(20);
            rc.save();
        }
        {
            ReadConfig rc;
            QCOMPARE(rc.keepLight(), 4);
            QCOMPARE(rc.screenOrientation(), 2);
            QCOMPARE(rc.textSize(), 30);
            QCOMPARE(rc.lineSpacingExtra(), 20);
        }
    }

    void readConfigThemeRoundTrip()
    {
        ReadConfig src;
        src.setTextSize(34);
        src.setLineSpacingExtra(9);
        src.setParagraphIndent(3);
        const QString json = src.exportTheme();
        QVERIFY(json.contains(QStringLiteral("FuruiReaderTheme")));

        ReadConfig dst;
        QVERIFY(dst.importTheme(json));
        QCOMPARE(dst.textSize(), 34);
        QCOMPARE(dst.lineSpacingExtra(), 9);
        QCOMPARE(dst.paragraphIndent(), 3);

        // 非主题 JSON / 缺配色：拒绝导入且不破坏现有配置。
        const int before = dst.textSize();
        QVERIFY(!dst.importTheme(QStringLiteral("{\"textSize\": 50}")));
        QCOMPARE(dst.textSize(), before);
        QVERIFY(!dst.importTheme(QStringLiteral("not json")));
        QCOMPARE(dst.textSize(), before);
    }

    void paginateLongChapterStaysWithinFrameBudget()
    {
        // 换源/翻页会同步触发整章排版。测宽按字符缓存 + 字体只注册一次后，
        // 长章首排也应远低于肉眼可感知的卡顿阈值。
        QString content;
        const QString para = QStringLiteral(
            "这是用于验证长章排版性能的中文段落，包含标点符号，用来覆盖避头点处理逻辑。");
        for (int i = 0; i < 260; ++i)
            content += para + QStringLiteral("第%1段。").arg(i) + QChar(0x000A);

        TypesetParams params;
        QElapsedTimer timer;
        timer.start();
        const QVector<ReaderPageData> pages = Paginator::paginate(
            QStringLiteral("性能测试章节"), content, params, QSizeF(420, 760));
        const qint64 firstMs = timer.elapsed();
        QVERIFY(pages.size() > 1);
        QVERIFY2(firstMs < 400,
                 qPrintable(QStringLiteral("first pagination blocked %1 ms").arg(firstMs)));

        timer.restart();
        Paginator::paginate(QStringLiteral("性能测试章节"), content, params, QSizeF(420, 760));
        const qint64 cachedMs = timer.elapsed();
        QVERIFY2(cachedMs <= firstMs + 50,
                 qPrintable(QStringLiteral("cached pagination %1 ms vs first %2 ms")
                                .arg(cachedMs).arg(firstMs)));
    }

    void searchKeywordBlockAndReplace()
    {
        DelayedHttpServer server;
        QVERIFY(server.listen());
        QJsonArray array;
        QJsonObject source;
        source.insert(QStringLiteral("bookSourceUrl"), server.baseUrl());
        source.insert(QStringLiteral("bookSourceName"), QStringLiteral("KEYWORD SOURCE"));
        source.insert(QStringLiteral("bookSourceType"), 0);
        source.insert(QStringLiteral("enabled"), true);
        source.insert(QStringLiteral("searchUrl"),
                      server.baseUrl() + QStringLiteral("/search?key={{key}}"));
        array.append(source);
        JsonStore::instance()->replaceSources(QVector<BookSource>());
        QVector<BookSource> sources;
        for (const QJsonValue &v : array)
            sources.append(BookSource::fromMap(v.toObject().toVariantMap()));
        JsonStore::instance()->addSources(sources);
        AppController app;

        const QString cfg = QStringLiteral(
            "{\"block\":[\"禁书\"],\"replace\":[{\"from\":\"缩写\",\"to\":\"完整书名\"}]}");
        QVERIFY(app.setSearchKeywordConfig(cfg));
        QVERIFY(app.searchKeywordConfig().contains(QStringLiteral("完整书名")));

        app.search(QStringLiteral("禁书"));
        QCOMPARE(app.statusMessage(), QStringLiteral("搜索词已被屏蔽"));
        QVERIFY(server.requestedPaths().isEmpty());

        app.search(QStringLiteral("缩写"));
        QCOMPARE(app.statusMessage(), QStringLiteral("搜索中：完整书名"));
        QTRY_VERIFY_WITH_TIMEOUT(!server.requestedPaths().isEmpty(), 3000);

        Settings::setValue(QStringLiteral("searchKeywordConfig"), QString());
    }

    void localTocRulesLibraryPicksFirstMultiChapterRule()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.path() + QStringLiteral("/book.txt");
        const QString text = QStringLiteral(
            "开头文字\n卷一 风云\n第一章 起点\n正文一\n第二章 转折\n正文二\n第三章 终点\n正文三");
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(text.toUtf8());
        f.close();

        Settings::setValue(QStringLiteral("localTocRules"), QString());
        const QVector<Chapter> before = LocalBook::parseChapters(path, text);
        QVERIFY(before.size() >= 1);

        // 第一条规则不命中 → 自动尝试下一条，按「第X章」切出开头+3 章。
        const QString rules = QStringLiteral(
            "[{\"name\":\"无匹配\",\"regex\":\"^ZZZ$\"},{\"name\":\"章\",\"regex\":\"^第.{1,20}$\"}]");
        Settings::setValue(QStringLiteral("localTocRules"), rules);
        const QVector<Chapter> after = LocalBook::parseChapters(path, text);
        QVERIFY(after.size() >= 4);
        QCOMPARE(after.at(0).title, QStringLiteral("开头"));
        QVERIFY(after.at(1).title.startsWith(QStringLiteral("第一章")));

        // 换成能切出多章的「卷」规则，应优先采用规则库而不是单条 localTocRegex。
        Settings::setValue(QStringLiteral("localTocRules"),
                           QStringLiteral("[{\"name\":\"卷\",\"regex\":\"^卷.\"}]"));
        const QVector<Chapter> byVolume = LocalBook::parseChapters(path, text);
        QCOMPARE(byVolume.size(), 2);
        QVERIFY(byVolume.at(1).title.startsWith(QStringLiteral("卷一")));
        Settings::setValue(QStringLiteral("localTocRules"), QString());
    }

    void coverGenerationAndImport()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        AppController app;
        const QString bookUrl = QStringLiteral("https://example.com/cover-book");

        const QString generated = app.createGeneratedCover(bookUrl, QStringLiteral("测"),
                                                            QStringLiteral("#336699"));
        QVERIFY(!generated.isEmpty());
        QVERIFY(QFile::exists(generated));
        const QImage solid(generated);
        QCOMPARE(solid.size(), QSize(300, 400));
        QCOMPARE(solid.pixelColor(0, 0), QColor(QStringLiteral("#336699")));

        const QString source = dir.path() + QStringLiteral("/source.png");
        QImage raw(600, 400, QImage::Format_RGB32);
        raw.fill(Qt::red);
        QVERIFY(raw.save(source, "PNG"));
        const QString cropped = app.importCoverImage(bookUrl, source, 1.0, 0.0, 0.0);
        QVERIFY(!cropped.isEmpty());
        const QImage out(cropped);
        QCOMPARE(out.size(), QSize(300, 400));
        QCOMPARE(out.pixelColor(150, 200), QColor(Qt::red));
    }

    void webdavBackupAndRestore()
    {
        DelayedHttpServer server;
        QVERIFY(server.listen());
        const QString path = QStringLiteral("/dav/furui-backup.json");
        server.route(path, QByteArrayLiteral("{}"));

        JsonStore::instance()->replaceSources(QVector<BookSource>());
        AppController app;
        const QVariantMap cfg = {
            {QStringLiteral("url"), server.baseUrl() + QStringLiteral("/dav")},
            {QStringLiteral("user"), QStringLiteral("tester")},
            {QStringLiteral("password"), QStringLiteral("secret")},
            {QStringLiteral("path"), QStringLiteral("furui-backup.json")}
        };
        QVERIFY(app.setWebdavConfig(cfg));
        QCOMPARE(app.webdavConfig().value(QStringLiteral("user")).toString(),
                 QStringLiteral("tester"));

        Book book;
        book.url = QStringLiteral("https://example.com/webdav-book");
        book.name = QStringLiteral("WebDAV 测试书");
        JsonStore::instance()->replaceBooks({book});

        app.webdavBackup();
        QTRY_VERIFY_WITH_TIMEOUT(app.statusMessage().startsWith(QStringLiteral("WebDAV 备份成功")),
                                 5000);
        QCOMPARE(server.lastMethod(), QStringLiteral("PUT"));
        const QJsonDocument uploaded = QJsonDocument::fromJson(server.lastBody());
        QVERIFY(uploaded.isObject());
        QVERIFY(uploaded.object().contains(QStringLiteral("books")));

        server.route(path, server.lastBody());
        JsonStore::instance()->replaceBooks(QVector<Book>());
        QVERIFY(JsonStore::instance()->books().isEmpty());

        app.webdavRestore();
        QTRY_VERIFY_WITH_TIMEOUT(app.statusMessage().startsWith(QStringLiteral("已从 WebDAV 恢复")),
                                 5000);
        QVERIFY(JsonStore::instance()->findBook(book.url) != nullptr);

        server.routeStatus(path, 404);
        app.testWebdav();
        QTRY_VERIFY_WITH_TIMEOUT(app.statusMessage().contains(QStringLiteral("连接成功")), 5000);
        QVERIFY(app.statusMessage().contains(QStringLiteral("尚无备份")));
    }

    void cookieJarHostMatching()
    {
        HttpClient::setCookie(QStringLiteral("example.com"), QStringLiteral("a=1; b=2"));
        QCOMPARE(HttpClient::cookieForUrl(QStringLiteral("https://example.com/search")),
                 QStringLiteral("a=1; b=2"));
        QCOMPARE(HttpClient::cookieForUrl(QStringLiteral("https://www.example.com/x")),
                 QStringLiteral("a=1; b=2"));
        QCOMPARE(HttpClient::cookieForUrl(QStringLiteral("https://a.b.example.com/x")),
                 QStringLiteral("a=1; b=2"));
        // 子域精确值优先于父域
        HttpClient::setCookie(QStringLiteral("m.example.com"), QStringLiteral("c=3"));
        QCOMPARE(HttpClient::cookieForUrl(QStringLiteral("https://m.example.com/x")),
                 QStringLiteral("c=3"));
        QCOMPARE(HttpClient::cookieForUrl(QStringLiteral("https://other.example.com/x")),
                 QStringLiteral("a=1; b=2"));
        // 不同主域不串味
        QVERIFY(HttpClient::cookieForUrl(QStringLiteral("https://evil-example.com/x")).isEmpty());
        HttpClient::removeCookie(QStringLiteral("example.com"));
        HttpClient::removeCookie(QStringLiteral("m.example.com"));
    }

    void cookieMergeAndSetCookieParse()
    {
        const QString merged = HttpClient::mergeCookies(
            QStringLiteral("a=1; b=2"), QStringLiteral("b=9; c=3"));
        QVERIFY(merged.contains(QStringLiteral("a=1")));
        QVERIFY(merged.contains(QStringLiteral("b=9")));   // extra 覆盖 base
        QVERIFY(!merged.contains(QStringLiteral("b=2")));
        QVERIFY(merged.contains(QStringLiteral("c=3")));

        const QString parsed = HttpClient::cookieFromSetCookie(
            {QByteArrayLiteral("sid=abc; Path=/; HttpOnly"),
             QByteArrayLiteral("token=xyz; Path=/"),
             QByteArrayLiteral("gone=; Max-Age=0")},
            QStringLiteral("https://example.com/"));
        QVERIFY(parsed.contains(QStringLiteral("sid=abc")));
        QVERIFY(parsed.contains(QStringLiteral("token=xyz")));
        QVERIFY(!parsed.contains(QStringLiteral("gone")));
    }

    void sourceCookieInjectedIntoRequests()
    {
        DelayedHttpServer server;
        QVERIFY(server.listen());
        server.route(QStringLiteral("/search"), QByteArrayLiteral("[]"));

        QVariantMap raw;
        raw.insert(QStringLiteral("bookSourceUrl"), server.baseUrl());
        raw.insert(QStringLiteral("bookSourceName"), QStringLiteral("登录源"));
        raw.insert(QStringLiteral("searchUrl"),
                   server.baseUrl() + QStringLiteral("/search?key={{key}}"));
        raw.insert(QStringLiteral("cookie"), QStringLiteral("session=logged-in; uid=7"));
        JsonStore::instance()->replaceSources({BookSource::fromMap(raw)});

        AppController app;
        QCOMPARE(app.sourceCookie(0), QStringLiteral("session=logged-in; uid=7"));
        QCOMPARE(app.sourceLoginUrl(0), QString());

        app.search(QStringLiteral("测试"));
        QTRY_VERIFY_WITH_TIMEOUT(!server.requestedPaths().isEmpty(), 3000);
        const QByteArray headers = server.lastHeaders().toLower();
        QVERIFY(headers.contains("cookie:"));
        QVERIFY(headers.contains("session=logged-in"));

        // 编辑 Cookie 后立即生效（下次请求带上新值）
        QVERIFY(app.setSourceCookie(0, QStringLiteral("session=refreshed")));
        QCOMPARE(app.sourceCookie(0), QStringLiteral("session=refreshed"));
        app.search(QStringLiteral("测试2"));
        QTRY_VERIFY_WITH_TIMEOUT(
            server.lastHeaders().toLower().contains("session=refreshed"), 3000);

        QVERIFY(app.clearSourceCookie(0));
        QVERIFY(app.sourceCookie(0).isEmpty());
    }

    void testSourceLoginAsync()
    {
        DelayedHttpServer server;
        QVERIFY(server.listen());
        server.route(QStringLiteral("/login"), QByteArrayLiteral("<html>ok</html>"));

        QVariantMap raw;
        raw.insert(QStringLiteral("bookSourceUrl"), server.baseUrl());
        raw.insert(QStringLiteral("bookSourceName"), QStringLiteral("登录源"));
        raw.insert(QStringLiteral("loginUrl"), server.baseUrl() + QStringLiteral("/login"));
        JsonStore::instance()->replaceSources({BookSource::fromMap(raw)});

        AppController app;
        QCOMPARE(app.sourceLoginUrl(0), server.baseUrl() + QStringLiteral("/login"));
        QSignalSpy spy(&app, &AppController::sourceLoginTested);
        app.testSourceLogin(0, QStringLiteral("vc=1234"));
        QTRY_VERIFY_WITH_TIMEOUT(!spy.isEmpty(), 3000);
        QCOMPARE(spy.first().at(0).toInt(), 200);
        // 成功探测后 extraCookie 自动合并写回书源
        QVERIFY(app.sourceCookie(0).contains(QStringLiteral("vc=1234")));
        QVERIFY(server.lastHeaders().toLower().contains("vc=1234"));
    }

    void releaseNotesAreCleanedForDialog()
    {
        // GitHub 自动生成的正文只有一行「**Full Changelog**: 链接」，直接显示在弹窗里
        // 就是一堆星号加长链接（用户反馈「更新描述太傻了」）。清洗后要变成可读文案。
        const QString autoGenerated = QStringLiteral(
            "**Full Changelog**: https://github.com/spygg/furuireader/compare/v0.2.6...v0.2.7");
        const QString cleaned = cleanReleaseNotes(autoGenerated);
        QVERIFY(!cleaned.contains(QStringLiteral("**")));
        QVERIFY(!cleaned.contains(QStringLiteral("Full Changelog")));
        QVERIFY(!cleaned.contains(QStringLiteral("https://")));
        QVERIFY(!cleaned.isEmpty());

        const QString md = QStringLiteral(
            "## 更新内容\n"
            "**书源登录**：支持 WebView 抓 Cookie\n"
            "- 可视化换封面\n"
            "- 修复 [闪退](https://example.com/issue/1)\n"
            "\n\n\n"
            "**Full Changelog**: https://example.com/compare");
        const QString text = cleanReleaseNotes(md);
        QVERIFY(text.startsWith(QStringLiteral("更新内容")));
        QVERIFY(text.contains(QStringLiteral("· 可视化换封面")));
        // 链接只留文字，不留 URL 与 Markdown 记号
        QVERIFY(text.contains(QStringLiteral("· 修复 闪退")));
        QVERIFY(!text.contains(QStringLiteral("https://")));
        QVERIFY(!text.contains(QStringLiteral("#")));
        // 连续空行压成一个
        QVERIFY(!text.contains(QStringLiteral("\n\n\n")));

        // CI 自动生成的正文里还带 Markdown 表格和「完整比对：链接」，
        // 表格在手机弹窗里就是一堆竖线，链接行没有信息量，两者都要被清掉
        const QString autoGeneratedV2 = QStringLiteral(
            "## 本次更新\n\n"
            "- 修复升级弹窗没有下载按钮\n\n"
            "## 安装包\n\n"
            "| 平台 | 文件 |\n"
            "| --- | --- |\n"
            "| Windows | FuruiReader-windows-x64.zip |\n"
            "| Android | FuruiReader-android-arm64-v8a.apk |\n\n"
            "完整比对：https://github.com/spygg/furuireader/compare/v0.2.7...v0.2.8\n");
        const QString v2 = cleanReleaseNotes(autoGeneratedV2);
        QVERIFY(!v2.contains(QStringLiteral("|")));
        QVERIFY(!v2.contains(QStringLiteral("compare")));
        QVERIFY(!v2.contains(QStringLiteral("http")));
        QVERIFY(v2.contains(QStringLiteral("· 修复升级弹窗没有下载按钮")));
        QVERIFY(v2.contains(QStringLiteral("安装包")));

        // 全空正文给兜底文案，弹窗不会出现空荡荡一块
        QVERIFY(!cleanReleaseNotes(QString()).isEmpty());
    }
};

QTEST_MAIN(AppControllerRaceTest)
#include "AppControllerRaceTest.moc"
