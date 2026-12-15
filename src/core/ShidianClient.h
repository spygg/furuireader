#pragma once
// 识典古籍（shidianguji.com）客户端：推荐 / 搜索 / 目录 / 章节正文。
// Android 上经隐藏 WebView（ShidianBridge.java）在站点页面上下文内 fetch，
// 绕过站点安全 SDK 对直接 HTTP 请求的校验；桌面端退化为直连请求。
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QSharedPointer>
#include <QString>
#include <QStringList>
#include <QVector>
#include <functional>
#include "Types.h"

class QTimer;

class ShidianClient : public QObject {
    Q_OBJECT
public:
    using ApiCallback = std::function<void(const QJsonObject &data, const QString &error)>;
    using TextCallback = std::function<void(const QString &text, const QString &error)>;

    explicit ShidianClient(QObject *parent = nullptr);
    ~ShidianClient() override;

    static QString origin();
    static QString originName();
    static bool isShidianOrigin(const QString &origin);
    static QString bookUrl(const QString &bookId);
    static QString bookIdFromUrl(const QString &url);

    // 预创建隐藏 WebView（Android），提前加载站点与安全 SDK
    void prewarm();

    void fetchRecommend(ApiCallback cb);
    void fetchSearch(const QString &query, int pageNum, const QString &searchId, ApiCallback cb);
    // data 为接口返回的整个 data 对象（bookInfo 在 data["bookInfo"]）
    void fetchBookInfo(const QString &bookId, ApiCallback cb);
    // 自动按 pageSize=100 翻页拼接整章正文；cb 返回纯文本
    void fetchChapterText(const QString &bookId, const QString &chapterId, TextCallback cb);

    // 解析工具（供 AppController 复用）
    static Book parseRecommendBook(const QJsonObject &obj);
    static Book parseSearchBook(const QJsonObject &obj);
    static void applyBookInfo(Book &book, const QJsonObject &bookInfo);
    static QVector<Chapter> parseCatalog(const QJsonObject &bookInfo, const Book &book);
    static QString extractParagraphText(const QJsonObject &data);

private:
    struct Pending {
        ApiCallback cb;
        QString method;
        QString path;
        QJsonObject body;
        qint64 createdAt = 0;
        int retry = 0;
    };

    void requestApi(const QString &method, const QString &path, const QJsonObject &body,
                    ApiCallback cb, int retry);
    void pollPending();
    void resolvePending(int id, const QString &payload);
    void fetchParagraphPage(const QString &bookId, const QString &chapterId, int page,
                            QSharedPointer<QStringList> parts, QSharedPointer<int> count,
                            TextCallback cb);

    int m_nextId = 0;
    QHash<int, Pending> m_pending;
    QTimer *m_pollTimer = nullptr;
};
