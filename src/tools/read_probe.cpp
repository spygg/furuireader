// 端到端在线阅读探针：导入真实书源集合 → 分批启用 → 搜索小说 →
// 打开详情加载目录 → 拉取正文，验证 AppController 全链路真实可用。
// 用法：ReadProbe <bookSources.json> [搜索关键词]
#include "AppController.h"
#include "BookSourceManager.h"
#include "HttpClient.h"
#include "JsonStore.h"
#include "RuleEngine.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QSet>
#include <cstdio>

static void say(const QString &line)
{
    fprintf(stdout, "%s\n", qPrintable(line));
    fflush(stdout);
}

static bool waitFor(const std::function<bool()> &cond, int timeoutMs)
{
    QElapsedTimer t;
    t.start();
    while (t.elapsed() < timeoutMs) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 40);
        if (cond())
            return true;
    }
    return false;
}

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    if (argc < 2) {
        say(QStringLiteral("用法: ReadProbe <bookSources.json> [keyword]"));
        return 2;
    }
    const QString keyword = argc > 2 ? QString::fromLocal8Bit(argv[2])
                                     : QStringLiteral("斗破苍穹");

    AppController ctl;

    // 1) 导入书源集合
    ctl.importSourcesFromFile(argv[1]);
    const int total = ctl.sources()->rowCount();
    say(QStringLiteral("[1] 导入书源 => %1 个").arg(total));
    if (total == 0)
        return 3;

    // 1.4) RSS 订阅链路（可选，FURUI_RSS_TEST=1）
    if (qEnvironmentVariableIsSet("FURUI_RSS_TEST")) {
        const QString rssJson = QStringLiteral(R"([{
  "sourceUrl": "https://www.ruanyifeng.com/blog/atom.xml",
  "sourceName": "阮一峰的网络日志",
  "sourceGroup": "博客",
  "enabled": true,
  "ruleArticles": "entry",
  "ruleTitle": "title",
  "rulePubDate": "published",
  "ruleLink": "link@href",
  "ruleDescription": "summary",
  "ruleContent": "content"
}])");
        ctl.importRssSourcesFromText(rssJson);
        ctl.openRssSource(QStringLiteral("https://www.ruanyifeng.com/blog/atom.xml"));
        ctl.refreshRssSource();
        waitFor([&ctl]() { return !ctl.rssLoading(); }, 40000);
        say(QStringLiteral("[1.4] RSS => %1 条（%2）")
                .arg(ctl.rssArticlesList().size()).arg(ctl.rssMessage()));
        if (!ctl.rssArticlesList().isEmpty()) {
            const QVariantMap art = ctl.rssArticleAt(0);
            say(QStringLiteral("    文章：%1 | %2")
                    .arg(art.value(QStringLiteral("title")).toString(),
                         art.value(QStringLiteral("pubDate")).toString()));
            ctl.openRssArticle(0);
            waitFor([&ctl]() { return !ctl.rssArticleContent().isEmpty(); }, 30000);
            say(QStringLiteral("    正文 %1 字：%2")
                    .arg(ctl.rssArticleContent().size())
                    .arg(ctl.rssArticleContent().left(80)));
        }
    }

    // 1.5) 发现页链路：分类解析 → 抓取分类书单
    QVector<BookSource> exploreSources;
    for (const BookSource &s : JsonStore::instance()->sources()) {
        if (s.raw.value(QStringLiteral("exploreUrl")).toString().trimmed().isEmpty())
            continue;
        if (s.url().contains(QStringLiteral("deqixs.co")))
            exploreSources.prepend(s);
        else
            exploreSources.append(s);
    }
    for (const BookSource &s : exploreSources) {
        const QVariantList cats = ctl.exploreCategories(s.url());
        say(QStringLiteral("[1.5] 发现分类《%1》=> %2 个").arg(s.name()).arg(cats.size()));
        if (cats.isEmpty())
            continue;
        QString catTitle, catUrl;
        for (const QVariant &v : cats) {
            const QVariantMap m = v.toMap();
            const QString t = m.value(QStringLiteral("title")).toString();
            const QString u = m.value(QStringLiteral("url")).toString();
            if (!u.isEmpty() && (catTitle.isEmpty() || t.contains(QStringLiteral("玄幻")))) {
                catTitle = t;
                catUrl = u;
            }
            if (t.contains(QStringLiteral("玄幻")) && !u.isEmpty())
                break;
        }
        if (catUrl.isEmpty())
            continue;
        ctl.exploreBooks(s.url(), catUrl);
        waitFor([&ctl]() { return !ctl.exploreLoading(); }, 30000);
        waitFor([&ctl]() { return !ctl.exploreLoading(); }, 20000);
        say(QStringLiteral("    分类《%1》=> %2 本（%3）")
                .arg(catTitle).arg(ctl.exploreResults()->rowCount()).arg(ctl.exploreMessage()));
        for (int r = 0; r < qMin(2, ctl.exploreResults()->rowCount()); ++r) {
            const QVariantMap b = ctl.exploreBookAt(r);
            say(QStringLiteral("    %1 / %2").arg(b.value(QStringLiteral("name")).toString(),
                                                   b.value(QStringLiteral("author")).toString()));
        }
        if (ctl.exploreResults()->rowCount() > 0) {
            const QVariantMap b = ctl.exploreBookAt(0);
            say(QStringLiteral("    首书地址 => %1").arg(b.value(QStringLiteral("url")).toString()));
            ctl.openBook(b.value(QStringLiteral("url")).toString(),
                         b.value(QStringLiteral("origin")).toString());
            waitFor([&ctl]() { return !ctl.busy(); }, 60000);
            say(QStringLiteral("    目录 => %1 章").arg(ctl.chapterCount()));
            if (ctl.chapterCount() > 0) {
                ctl.loadChapter(0);
                waitFor([&ctl]() { return !ctl.busy(); }, 40000);
                waitFor([&ctl]() { return !ctl.currentContent().isEmpty(); }, 20000);
                const QString content = ctl.currentContent();
                say(QStringLiteral("    正文 => %1 字：%2")
                        .arg(content.length()).arg(content.left(100)));
            }
        }
        break;
    }

    // 2) 分批启用搜索（每批 8 个），收集候选结果
    const bool verbose = qEnvironmentVariableIsEmpty("FURUI_PROBE_VERBOSE") == false;
    const int batch = 8;
    const int maxCandidates = []() {
        bool ok = false;
        const int v = qEnvironmentVariableIntValue("FURUI_PROBE_MAX_CAND", &ok);
        return (ok && v > 0) ? v : 6;
    }();
    QSet<QPair<QString, QString>> seenUrls;
    QVector<QPair<int, bool>> candidates;
    for (int start = 0; start < total && candidates.size() < maxCandidates; start += batch) {
        const int end = qMin(total, start + batch);
        for (int i = 0; i < total; ++i)
            ctl.setSourceEnabled(ctl.sourceFields(i).value(QStringLiteral("url")).toString(),
                                 i >= start && i < end);
        if (verbose) {
            say(QStringLiteral("---- 诊断批 %1..%2 ----").arg(start).arg(end - 1));
            const QVector<BookSource> all = JsonStore::instance()->sources();
            for (const BookSource &s : all) {
                if (!s.enabled())
                    continue;
                RuleEngine::Context ctx;
                ctx.vars.insert(QStringLiteral("searchKey"), keyword);
                ctx.vars.insert(QStringLiteral("page"), 1);
                ctx.source = s.raw;
                ctx.baseUrl = s.url();
                const QString raw = RuleEngine::fillTemplate(s.searchUrl(), ctx);
                QString resolved = raw;
                if (!raw.startsWith(QStringLiteral("@js"))
                    && !raw.startsWith(QStringLiteral("{{"))
                    && !raw.startsWith(QStringLiteral("data:"))
                    && !raw.contains(QStringLiteral("://"))) {
                    resolved = HttpClient::absoluteUrl(s.url(), raw);
                }
                RequestSpec spec = HttpClient::parseSpec(resolved, HttpClient::headersFromJson(s.header()));
                spec.body = RuleEngine::fillTemplate(QString::fromUtf8(spec.body), ctx).toUtf8();
                QString error;
                int status = 0;
                const QByteArray data = HttpClient::instance()->requestSync(
                    spec, 20000, &error, &status);
                RuleEngine::Context rctx;
                rctx.content = QString::fromUtf8(data);
                rctx.baseUrl = s.url();
                rctx.source = s.raw;
                const QVariantList items = RuleEngine::evalList(
                    s.rule(QStringLiteral("Search")).value(QStringLiteral("bookList")).toString(), rctx);
                say(QStringLiteral("  [%1] code=%2 err=%3 bytes=%4 list=%5 url=%6")
                        .arg(s.name(), QString::number(status), error,
                             QString::number(data.size()), QString::number(items.size()),
                             spec.url.left(110)));
            }
        }
        say(QStringLiteral("[2] 启用书源 %1..%2，搜索 \"%3\" ...").arg(start).arg(end - 1).arg(keyword));
        ctl.search(keyword);
        waitFor([&ctl]() { return !ctl.busy(); }, 90000);
        waitFor([&ctl]() { return !ctl.busy(); }, 60000);
        for (int r = 0; r < ctl.searchResults()->rowCount(); ++r) {
            const QVariantMap b = ctl.searchBookAt(r);
            say(QStringLiteral("    命中: %1 / %2 (%3)")
                    .arg(b.value(QStringLiteral("name")).toString(),
                         b.value(QStringLiteral("author")).toString(),
                         b.value(QStringLiteral("originName")).toString()));
            const QString n = b.value(QStringLiteral("name")).toString();
            const QPair<QString, QString> key(b.value(QStringLiteral("url")).toString(),
                                              b.value(QStringLiteral("origin")).toString());
            if (n.isEmpty() || n.contains(QLatin1Char('@')) || seenUrls.contains(key))
                continue;
            seenUrls.insert(key);
            candidates << qMakePair(r, n.contains(keyword));
        }
        if (candidates.isEmpty())
            say(QStringLiteral("    本批无结果，换下一批"));
    }
    if (candidates.isEmpty()) {
        say(QStringLiteral("[FAIL] 所有书源均未命中"));
        return 4;
    }

    // 3) 逐个候选：加入书架 → 目录 → 正文，全部成功即通过
    std::stable_sort(candidates.begin(), candidates.end(),
                     [](const QPair<int, bool> &a, const QPair<int, bool> &b) {
                         return a.second > b.second;
                     });
    for (const auto &cand : candidates) {
        const QVariantMap b = ctl.searchBookAt(cand.first);
        const QString url = b.value(QStringLiteral("url")).toString();
        const QString origin = b.value(QStringLiteral("origin")).toString();
        say(QStringLiteral("[3] 尝试《%1》(%2) tocUrl=%3")
                .arg(b.value(QStringLiteral("name")).toString(),
                     b.value(QStringLiteral("originName")).toString(),
                     b.value(QStringLiteral("tocUrl")).toString().left(100)));
        ctl.addSearchBookToShelf(cand.first);
        ctl.openBook(url, origin);
        waitFor([&ctl]() { return !ctl.busy(); }, 30000);
        const int chapters = ctl.chapterCount();
        say(QStringLiteral("    目录 => %1 章（%2）")
                .arg(chapters)
                .arg(ctl.statusMessage().isEmpty() ? QStringLiteral("ok") : ctl.statusMessage()));
        if (chapters <= 0)
            continue;
        ctl.loadChapter(0);
        waitFor([&ctl]() { return !ctl.busy(); }, 30000);
        waitFor([&ctl]() { return !ctl.currentContent().isEmpty(); }, 15000);
        const QString content = ctl.currentContent();
        say(QStringLiteral("    正文 => %1 字，标题: %2")
                .arg(content.length()).arg(ctl.currentChapterTitle()));
        if (content.length() > 100) {
            say(QStringLiteral("---- 正文预览 ----"));
            say(content.left(600));
            say(QStringLiteral("[ OK ] 在线阅读链路全通：导入书源 → 搜索 → 目录 → 正文"));
            return 0;
        }
        say(QStringLiteral("    正文过短，换下一个候选"));
    }
    say(QStringLiteral("[FAIL] 候选书均无法完成目录/正文加载"));
    return 6;
}
