// 规则引擎 / 本地书自检：cmake -DFURUI_BUILD_PROBE=ON 后构建 RuleProbe
#include "BookSourceManager.h"
#include "LocalBook.h"
#include "ReplaceRule.h"
#include "RuleEngine.h"

#include <QCoreApplication>
#include <QDebug>
#include <QFile>
#include <cstdio>

static void say(const QString &line)
{
    fprintf(stdout, "%s\n", qPrintable(line));
    fflush(stdout);
}

static void check(const QString &label, const QString &actual, const QString &expected)
{
    const bool ok = actual == expected;
    say(QStringLiteral("%1 %2 => %3%4").arg(ok ? QStringLiteral("[ OK ]") : QStringLiteral("[FAIL]"),
                                           label, actual,
                                           ok ? QString() : QStringLiteral(" (expected: ") + expected + QStringLiteral(")")));
}

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    RuleEngine::Context json;
    json.content = QStringLiteral("{\"data\":{\"books\":[{\"title\":\"测试书名\",\"author\":\"作者甲\"}]}}");
    const QVariantList books = RuleEngine::evalList(QStringLiteral("$.data.books"), json);
    say(QStringLiteral("%1 JSONPath 列表 => %2").arg(books.size() == 1 ? QStringLiteral("[ OK ]") : QStringLiteral("[FAIL]")).arg(books.size()));
    check("JSONPath 字段", RuleEngine::evalOn(QStringLiteral("title"), books.value(0), json),
          QStringLiteral("测试书名"));

    RuleEngine::Context html;
    html.content = QStringLiteral("<div class='item'><h3><a href='/book/1'>书名</a></h3></div>");
    check("CSS 后代选择器", RuleEngine::evalFirst(QStringLiteral(".item h3 a@text"), html),
          QStringLiteral("书名"));
    check("CSS 属性", RuleEngine::evalFirst(QStringLiteral(".item a@href"), html),
          QStringLiteral("/book/1"));
    RuleEngine::Context atom;
    atom.content = QStringLiteral("<feed><entry><title>A</title>"
                                  "<link rel=\"alternate\" href=\"http://x/1.html\" />"
                                  "<published>2026-12-10</published>"
                                  "<summary>S</summary></entry></feed>");
    const QVariantList atomItems = RuleEngine::evalElements(QStringLiteral("entry"), atom);
    check("Atom 条目数", QString::number(atomItems.size()), QStringLiteral("1"));
    if (!atomItems.isEmpty()) {
        check("Atom 标题", RuleEngine::evalOn(QStringLiteral("title"), atomItems.first(), atom),
              QStringLiteral("A"));
        check("Atom 链接", RuleEngine::evalOn(QStringLiteral("link@href"), atomItems.first(), atom),
              QStringLiteral("http://x/1.html"));
    }

    RuleEngine::Context multiline;
    multiline.content = QStringLiteral("<div class=\"bookbox\">\n<div class=\"bookinfo\">\n"
                                       "<h4 class=\"bookname\"><a\n href=\"x\">书名</a></h4>\n"
                                       "</div></div>");
    check("换行属性选择器", RuleEngine::evalFirst(QStringLiteral(".bookname a@text"), multiline),
          QStringLiteral("书名"));
    check("HTML 转正文", RuleEngine::htmlToText(QStringLiteral("<p>第一段</p><br><p>第二段</p>")),
          QStringLiteral("第一段\n\n第二段"));

    // legado 规则前缀与模板（从 reference/legado 迁移）
    RuleEngine::Context prefixed = html;
    prefixed.content = QStringLiteral("<div class='item'><a href='/p/7'>标记</a></div>");
    check("@@ 默认规则前缀", RuleEngine::evalFirst(QStringLiteral("@@.item a@text"), prefixed),
          QStringLiteral("标记"));
    check("@CSS: 前缀", RuleEngine::evalFirst(QStringLiteral("@CSS:.item a@href"), prefixed),
          QStringLiteral("/p/7"));
    check("@Json: 前缀", RuleEngine::evalFirst(QStringLiteral("@Json:data.title"),
          RuleEngine::Context{QStringLiteral("{\"data\":{\"title\":\"标题\"}}"), QString(), {}, {}, {}, {}}),
          QStringLiteral("标题"));
    check("@XPath: 属性", RuleEngine::evalFirst(
          QStringLiteral("@XPath://div[@class='item']/a/@href"), prefixed), QStringLiteral("/p/7"));
    check("XPath 简写 text()", RuleEngine::evalFirst(
          QStringLiteral("//div[@class='item']/a/text()"), prefixed), QStringLiteral("标记"));
    RuleEngine::Context tplCtx;
    tplCtx.content = QStringLiteral("{}");
    tplCtx.vars.insert(QStringLiteral("key"), QStringLiteral("小说"));
    check("@get: 模板变量", RuleEngine::evalFirst(
          QStringLiteral("{{@get:key}}"), tplCtx), QStringLiteral("小说"));
    check("JS 模板", RuleEngine::evalFirst(
          QStringLiteral("{{\"A\"+\"B\"}}"), tplCtx), QStringLiteral("AB"));

    check("相对 URL", RuleEngine::absoluteUrl(QStringLiteral("https://x.com/a/b"),
                                              QStringLiteral("../c")),
          QStringLiteral("https://x.com/c"));

    const QString txt = QStringLiteral("开头几句\n第一章 初见\n正文内容\n第二章 再见\n更多内容");
    const QVector<Chapter> toc = LocalBook::parseChapters(QStringLiteral("C:/tmp/a.txt"), txt);
    say(QStringLiteral("%1 本地目录切章 => %2").arg(toc.size() == 3 ? QStringLiteral("[ OK ]") : QStringLiteral("[FAIL]")).arg(toc.size()));
    if (toc.size() == 3)
        check("首章正文", LocalBook::chapterText(txt, toc.at(1)), QStringLiteral("正文内容"));

    // 替换净化规则：正则、捕获组、作用域、顺序
    QVector<ReplaceRule> rules;
    ReplaceRule ad;
    ad.name = QStringLiteral("去广告");
    ad.pattern = QStringLiteral("【广告】.*?【/广告】");
    ad.replacement.clear();
    ad.isRegex = true;
    ad.scopeContent = true;
    ad.scopeTitle = false;
    rules << ad;

    ReplaceRule chapter;
    chapter.pattern = QStringLiteral("第(\\d+)章");
    chapter.replacement = QStringLiteral("第 $1 回");
    chapter.isRegex = true;
    chapter.scopeTitle = true;
    chapter.scopeContent = false;
    rules << chapter;

    check(QStringLiteral("正文正则替换"),
          applyReplaceRules(QStringLiteral("正文【广告】请购买【/广告】结束"), rules, false, QString()),
          QStringLiteral("正文结束"));
    check(QStringLiteral("标题捕获组"),
          applyReplaceRules(QStringLiteral("第12章 风云"), rules, true, QString()),
          QStringLiteral("第 12 回 风云"));

    ReplaceRule scoped;
    scoped.pattern = QStringLiteral("A");
    scoped.replacement = QStringLiteral("B");
    scoped.isRegex = false;
    scoped.scope = QStringLiteral("source-1");
    QVector<ReplaceRule> scopedRules;
    scopedRules << scoped;
    check(QStringLiteral("限定书源生效"),
          applyReplaceRules(QStringLiteral("A"), scopedRules, false, QStringLiteral("source-1")),
          QStringLiteral("B"));
    check(QStringLiteral("限定书源不生效"),
          applyReplaceRules(QStringLiteral("A"), scopedRules, false, QStringLiteral("source-2")),
          QStringLiteral("A"));

    ReplaceRule first;
    first.pattern = QStringLiteral("a");
    first.replacement = QStringLiteral("b");
    first.order = 1;
    ReplaceRule second;
    second.pattern = QStringLiteral("b");
    second.replacement = QStringLiteral("c");
    second.order = 2;
    QVector<ReplaceRule> ordered;
    ordered << second << first;
    check(QStringLiteral("规则按 order 执行"),
          applyReplaceRules(QStringLiteral("a"), ordered, false, QString()),
          QStringLiteral("c"));

    QString previewError;
    check(QStringLiteral("替换预览"),
          previewReplaceRule(QStringLiteral("a1b2"), QStringLiteral("(\\d)"),
                             QStringLiteral("X"), true, &previewError),
          QStringLiteral("aXbX"));

    if (argc > 1) {
        QFile f(QString::fromLocal8Bit(argv[1]));
        if (f.open(QIODevice::ReadOnly)) {
            QString err;
            const QVector<BookSource> src = BookSourceManager::parse(QString::fromUtf8(f.readAll()), &err);
            say(QStringLiteral("%1 书源 JSON 导入 => %2 个").arg(src.isEmpty() ? QStringLiteral("[FAIL]") : QStringLiteral("[ OK ]")).arg(src.size()));
            if (!src.isEmpty())
                say(QStringLiteral("  首个书源：%1 (%2)").arg(src.first().name(), src.first().url()));
            if (!err.isEmpty())
                say(QStringLiteral("  解析信息：") + err);
        }
    }

    return 0;
}
