#include "AppController.h"
#include "JsonStore.h"
#include "Settings.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QHostAddress>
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

                const QByteArray body = m_responses.value(path, QByteArrayLiteral("{}"));
                const int delayMs = m_delays.value(path, 0);
                QByteArray response = QByteArrayLiteral("HTTP/1.1 200 OK\r\n")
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

    QStringList requestedPaths() const { return m_requestedPaths; }
    QStringList sentPaths() const { return m_sentPaths; }

private:
    QTcpServer m_server;
    QHash<QString, QByteArray> m_responses;
    QHash<QString, int> m_delays;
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
};

QTEST_MAIN(AppControllerRaceTest)
#include "AppControllerRaceTest.moc"
