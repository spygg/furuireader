#include "RuleEngine.h"
#include "HttpClient.h"

#include <QJSEngine>
#include <QJSValue>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QRegularExpression>
#include <QSet>
#include <QStack>
#include <QUrl>

// ---------------------------------------------------------------------------
// JS 桥：覆盖社区书源常用的 java.get/put/connect 与 {{js}} 模板
// ---------------------------------------------------------------------------
RuleJsBridge::RuleJsBridge(QVariantMap *vars, QObject *parent)
    : QObject(parent), m_vars(vars)
{
}

QString RuleJsBridge::get(const QString &key) const
{
    return m_vars->value(key).toString();
}

void RuleJsBridge::put(const QString &key, const QString &value)
{
    m_vars->insert(key, value);
}

void RuleJsBridge::log(const QString &msg)
{
    fprintf(stderr, "[rule-js] %s\n", qPrintable(msg));
}

QString RuleJsBridge::connect(const QString &url, const QString &header)
{
    return QString::fromUtf8(HttpClient::instance()->getSync(
        url, HttpClient::headersFromJson(header), 15000, nullptr, nullptr));
}

// 对应 legado 的 java.ajax：同步取回响应文本，供 <js> 规则拼接/加密地址使用。
QString RuleJsBridge::ajax(const QString &url, const QString &header)
{
    RequestSpec spec = HttpClient::parseSpec(url, HttpClient::headersFromJson(header));
    QString error;
    int status = 0;
    const QByteArray data = HttpClient::instance()->requestSync(spec, 30000, &error, &status);
    return QString::fromUtf8(data);
}

namespace RuleEngine {

QString runJs(const QString &code, const Context &ctx, const QString &result)
{
    if (code.trimmed().isEmpty())
        return result;
    QJSEngine engine;
    RuleJsBridge bridge(const_cast<QVariantMap *>(&ctx.vars));
    QJSValue javaObj = engine.newQObject(&bridge);
    engine.globalObject().setProperty(QStringLiteral("java"), javaObj);
    engine.globalObject().setProperty(QStringLiteral("result"), result);
    engine.globalObject().setProperty(QStringLiteral("baseUrl"), ctx.baseUrl);
    engine.globalObject().setProperty(QStringLiteral("searchKey"),
                                      ctx.vars.value(QStringLiteral("searchKey")).toString());
    engine.globalObject().setProperty(QStringLiteral("page"),
                                      ctx.vars.value(QStringLiteral("page")).toInt());
    for (auto it = ctx.vars.constBegin(); it != ctx.vars.constEnd(); ++it)
        engine.globalObject().setProperty(it.key(), it.value().toString());
    if (!ctx.source.isEmpty())
        engine.globalObject().setProperty(QStringLiteral("source"),
                                          QJSValue(engine.toScriptValue(ctx.source)));
    if (!ctx.book.isEmpty())
        engine.globalObject().setProperty(QStringLiteral("book"),
                                          QJSValue(engine.toScriptValue(ctx.book)));
    if (!ctx.chapter.isEmpty())
        engine.globalObject().setProperty(QStringLiteral("chapter"),
                                          QJSValue(engine.toScriptValue(ctx.chapter)));

    // 社区书源常用 ES2017 的 Object.entries，QJSEngine 未内置时补一个等价实现。
    engine.evaluate(QStringLiteral(
        "if (typeof Object.entries !== 'function') {"
        "Object.entries = function(o) { var r = [];"
        "for (var k in o) if (Object.prototype.hasOwnProperty.call(o, k)) r.push([k, o[k]]);"
        "return r; }; }"));
    const QJSValue ret = engine.evaluate(code);
    if (ret.isError())
        return QString();
    if (ret.isString())
        return ret.toString();
    if (ret.isNumber())
        return QString::number(ret.toNumber(), 'g', 15);
    const QVariant v = ret.toVariant();
    if (v.canConvert<QString>()) {
        const QString s = v.toString();
        if (!s.isEmpty())
            return s;
    }
    if (v.canConvert<QVariantList>()) {
        QStringList parts;
        for (const QVariant &item : v.toList())
            parts << item.toString();
        return parts.join(QLatin1Char('\n'));
    }
    return QString();
}

// ---------------------------------------------------------------------------
// JSONPath 子集：$ / .key / ..key / [n] / [*] / ['key']
// ---------------------------------------------------------------------------
static QStringList jsonPathTokens(const QString &path)
{
    QString p = path.trimmed();
    if (p.startsWith(QLatin1Char('$')))
        p.remove(0, 1);
    QStringList tokens;
    for (int i = 0; i < p.size();) {
        const QChar ch = p.at(i);
        if (ch == QLatin1Char('.')) {
            if (i + 1 < p.size() && p.at(i + 1) == QLatin1Char('.')) {
                tokens << QStringLiteral("..");
                i += 2;
            } else {
                ++i;
            }
            int j = i;
            while (j < p.size() && p.at(j) != QLatin1Char('.') && p.at(j) != QLatin1Char('['))
                ++j;
            if (j > i)
                tokens << p.mid(i, j - i);
            i = j;
        } else if (ch == QLatin1Char('[')) {
            const int j = p.indexOf(QLatin1Char(']'), i);
            if (j < 0)
                break;
            const QString inside = p.mid(i + 1, j - i - 1).trimmed();
            if (!inside.isEmpty())
                tokens << inside;
            i = j + 1;
        } else {
            int j = i;
            while (j < p.size() && p.at(j) != QLatin1Char('.') && p.at(j) != QLatin1Char('['))
                ++j;
            tokens << p.mid(i, j - i);
            i = j;
        }
    }
    return tokens;
}

static QVariantList jsonDescendants(const QVariant &v)
{
    QVariantList out;
    out << v;
    if (v.canConvert<QVariantMap>()) {
        const QVariantMap m = v.toMap();
        for (auto it = m.constBegin(); it != m.constEnd(); ++it)
            out << jsonDescendants(it.value());
    } else if (v.canConvert<QVariantList>()) {
        for (const QVariant &child : v.toList())
            out << jsonDescendants(child);
    }
    return out;
}

static void jsonPathRec(const QVariant &value, const QStringList &tokens, int pos,
                        QVariantList &out)
{
    if (pos >= tokens.size()) {
        out << value;
        return;
    }
    const QString token = tokens.at(pos);
    if (token == QStringLiteral("..")) {
        if (pos + 1 >= tokens.size())
            return;
        const QVariantList all = jsonDescendants(value);
        for (const QVariant &v : all)
            jsonPathRec(v, tokens, pos + 1, out);
        return;
    }
    bool isIndex = false;
    const int index = token.toInt(&isIndex);
    if (token == QStringLiteral("*") || (isIndex && value.canConvert<QVariantList>())) {
        for (const QVariant &child : value.toList())
            jsonPathRec(child, tokens, pos + 1, out);
        return;
    }
    QString key = token;
    if ((key.startsWith(QLatin1Char('\'')) && key.endsWith(QLatin1Char('\'')))
        || (key.startsWith('"') && key.endsWith('"')))
        key = key.mid(1, key.size() - 2);
    if (value.canConvert<QVariantMap>()) {
        const QVariantMap m = value.toMap();
        if (m.contains(key))
            jsonPathRec(m.value(key), tokens, pos + 1, out);
    } else if (value.canConvert<QVariantList>()) {
        for (const QVariant &child : value.toList())
            jsonPathRec(child, tokens, pos, out); // 数组自动下推，兼容 $.list.title
    }
}

static QVariantList evalJsonPath(const QString &rule, const QString &content)
{
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(content.trimmed().toUtf8(), &err);
    QVariant root;
    if (err.error == QJsonParseError::NoError)
        root = doc.isObject() ? QVariant(doc.object().toVariantMap())
                              : QVariant(doc.array().toVariantList());
    else {
        // JSONP / 前置垃圾：截取第一个 { 或 [ 到最后一个 } 或 ]
        const int s = content.indexOf(QLatin1Char('{'));
        const int e = content.lastIndexOf(QLatin1Char('}'));
        if (s >= 0 && e > s) {
            const QJsonDocument d2 = QJsonDocument::fromJson(content.mid(s, e - s + 1).toUtf8());
            if (d2.isObject())
                root = d2.object().toVariantMap();
        }
    }
    QVariantList out;
    if (root.isValid())
        jsonPathRec(root, jsonPathTokens(rule), 0, out);
    return out;
}

// ---------------------------------------------------------------------------
// 轻量 HTML 解析 + CSS 选择器（tag / .class / #id / [attr=value]，空格后代）
// ---------------------------------------------------------------------------
struct HtmlNode {
    QString tag;
    QHash<QString, QString> attrs;
    QString text;
    int start = -1;
    int end = -1;
    int parent = -1;
    QVector<int> children;
};

static bool isVoidTag(const QString &tag)
{
    static const QSet<QString> voids = {
        QStringLiteral("br"), QStringLiteral("img"), QStringLiteral("hr"),
        QStringLiteral("input"), QStringLiteral("meta"), QStringLiteral("link"),
        QStringLiteral("source"), QStringLiteral("wbr")
    };
    return voids.contains(tag);
}

// 去掉 XML 命名空间前缀：atom:entry / dc:creator → entry / creator
static QString localTagName(const QString &tag)
{
    const int colon = tag.indexOf(QLatin1Char(':'));
    return colon >= 0 ? tag.mid(colon + 1) : tag;
}

static QVector<HtmlNode> parseHtml(const QString &html)
{
    QVector<HtmlNode> nodes;
    HtmlNode root;
    root.tag = QStringLiteral("#root");
    root.start = 0;
    root.end = html.size();
    nodes << root;
    QStack<int> stack;
    stack.push(0);
    const QRegularExpression attrRe(
        QStringLiteral("([:A-Za-z_][\\w:.-]*)\\s*=\\s*(?:\"([^\"]*)\"|'([^']*)'|([^\\s>]+))"));

    for (int i = 0; i < html.size();) {
        if (html.at(i) != QLatin1Char('<')) {
            const int next = html.indexOf(QLatin1Char('<'), i);
            const int stop = next < 0 ? html.size() : next;
            nodes[stack.top()].text += html.mid(i, stop - i);
            i = stop;
            continue;
        }
        const int gt = html.indexOf(QLatin1Char('>'), i);
        if (gt < 0)
            break;
        QString inner = html.mid(i + 1, gt - i - 1).trimmed();
        const int close = i + gt - i + 1;
        if (inner.startsWith(QLatin1Char('!'))) {
            i = close;
            continue;
        }
        if (inner.startsWith(QLatin1Char('/'))) {
            const QString tag = localTagName(inner.mid(1).trimmed().toLower());
            for (int depth = stack.size() - 1; depth > 0; --depth) {
                if (nodes.at(stack.at(depth)).tag == tag) {
                    nodes[stack.at(depth)].end = close;
                    stack.resize(depth);
                    break;
                }
            }
            i = close;
            continue;
        }
        int nameEnd = 0;
        while (nameEnd < inner.size()
               && !inner.at(nameEnd).isSpace()
               && inner.at(nameEnd) != QLatin1Char('/'))
            ++nameEnd;
        HtmlNode node;
        node.tag = localTagName(inner.left(nameEnd).toLower());
        node.start = i;
        // 自闭合或 HTML 空元素 → 不压栈；但 XML 中 `<link>url</link>` 有显式闭合标签时按普通元素处理。
        const bool selfClosing = inner.endsWith(QLatin1Char('/'));
        bool treatAsVoid = isVoidTag(node.tag);
        if (treatAsVoid
            && html.indexOf(QStringLiteral("</") + node.tag, close, Qt::CaseInsensitive) >= 0)
            treatAsVoid = false;
        node.end = treatAsVoid ? close : html.size();
        QRegularExpressionMatchIterator it = attrRe.globalMatch(inner.mid(nameEnd));
        while (it.hasNext()) {
            const QRegularExpressionMatch m = it.next();
            node.attrs.insert(m.captured(1),
                              m.captured(2).isEmpty()
                                  ? (m.captured(3).isEmpty() ? m.captured(4) : m.captured(3))
                                  : m.captured(2));
        }
        const int parent = stack.top();
        node.parent = parent;
        const int idx = nodes.size();
        nodes << node;
        nodes[parent].children << idx;
        if (!treatAsVoid && !selfClosing)
            stack.push(idx);
        i = close;
    }
    return nodes;
}

static QString nodeText(const QVector<HtmlNode> &nodes, int idx)
{
    if (idx < 0 || idx >= nodes.size())
        return QString();
    QString s = nodes.at(idx).text;
    for (int child : nodes.at(idx).children)
        s += nodeText(nodes, child);
    return s;
}

struct SelectorToken {
    QString tag;
    QString id;
    QStringList classes;
    QHash<QString, QString> attrs; // 空值表示只判断存在
    QStringList attrNames;
    bool directChild = false;
    int index = -1; // legado `.class.1` 数字后缀：取第 N 个匹配
};

static QList<SelectorToken> parseSelector(QString sel)
{
    sel = sel.trimmed();
    // legado / XPath 常见写法的归一化
    if (sel.startsWith(QStringLiteral("//")))
        sel.remove(0, 2);
    sel.replace(QRegularExpression(QStringLiteral("(^|[\\s>#])id\\.")), QStringLiteral("\\1#"));
    sel.replace(QLatin1String("/text()"), QString());
    sel.replace(QLatin1String("@text"), QString());
    sel.replace(QLatin1String("[@class="), QLatin1String("[class="));
    sel.replace(QLatin1String("[@id="), QLatin1String("[id="));
    sel.replace(QLatin1Char('\''), QLatin1Char('"'));

    QList<SelectorToken> tokens;
    QStringList raw;
    QString buf;
    bool pendingDirect = false;
    for (int i = 0; i < sel.size(); ++i) {
        const QChar c = sel.at(i);
        if (c.isSpace() || c == QLatin1Char('>')) {
            if (!buf.isEmpty()) { raw << buf; buf.clear(); }
            if (c == QLatin1Char('>')) {
                raw << QStringLiteral(">");
                pendingDirect = true;
            }
        } else {
            buf += c;
        }
    }
    if (!buf.isEmpty())
        raw << buf;

    for (const QString &r : raw) {
        if (r == QStringLiteral(">"))
            continue;
        SelectorToken t;
        t.directChild = pendingDirect;
        pendingDirect = false;
        int i = 0;
        while (i < r.size() && r.at(i) != QLatin1Char('.') && r.at(i) != QLatin1Char('#')
               && r.at(i) != QLatin1Char('['))
            ++i;
        t.tag = r.left(i).toLower();
        while (i < r.size()) {
            if (r.at(i) == QLatin1Char('.')) {
                ++i;
                int j = i;
                while (j < r.size() && r.at(j) != QLatin1Char('.') && r.at(j) != QLatin1Char('#')
                       && r.at(j) != QLatin1Char('['))
                    ++j;
                const QString part = r.mid(i, j - i);
                bool numeric = false;
                const int n = part.toInt(&numeric);
                if (numeric && t.classes.isEmpty() && t.id.isEmpty()) {
                    t.index = n; // `.N` 数字索引
                } else if (numeric && !t.classes.isEmpty()) {
                    t.index = n; // `.class.N`：类名 + 索引
                } else {
                    t.classes << part;
                }
                i = j;
            } else if (r.at(i) == QLatin1Char('#')) {
                ++i;
                int j = i;
                while (j < r.size() && r.at(j) != QLatin1Char('.') && r.at(j) != QLatin1Char('#')
                       && r.at(j) != QLatin1Char('['))
                    ++j;
                t.id = r.mid(i, j - i);
                i = j;
            } else if (r.at(i) == QLatin1Char('[')) {
                const int j = r.indexOf(QLatin1Char(']'), i);
                if (j < 0)
                    break;
                const QString inside = r.mid(i + 1, j - i - 1);
                const int eq = inside.indexOf(QLatin1Char('='));
                if (eq > 0) {
                    QString val = inside.mid(eq + 1).trimmed();
                    if (val.startsWith('"') && val.endsWith('"'))
                        val = val.mid(1, val.size() - 2);
                    t.attrs.insert(inside.left(eq).trimmed(), val);
                } else {
                    t.attrNames << inside.trimmed();
                }
                i = j + 1;
            } else {
                ++i;
            }
        }
        tokens << t;
    }
    return tokens;
}

static bool nodeMatches(const HtmlNode &node, const SelectorToken &t)
{
    if (!t.tag.isEmpty() && t.tag != QStringLiteral("*") && node.tag != t.tag)
        return false;
    if (!t.id.isEmpty() && node.attrs.value(QStringLiteral("id")) != t.id)
        return false;
    const QString cls = node.attrs.value(QStringLiteral("class"));
    const QStringList cl = cls.split(QRegularExpression(QStringLiteral("\\s+")),
                                     Qt::SkipEmptyParts);
    for (const QString &c : t.classes) {
        if (!cl.contains(c))
            return false;
    }
    for (auto it = t.attrs.constBegin(); it != t.attrs.constEnd(); ++it) {
        if (!node.attrs.contains(it.key()) || node.attrs.value(it.key()) != it.value())
            return false;
    }
    for (const QString &name : t.attrNames) {
        if (!node.attrs.contains(name))
            return false;
    }
    return true;
}

static bool selectorMatches(const QVector<HtmlNode> &nodes, int idx,
                            const QList<SelectorToken> &tokens, int pos)
{
    if (pos < 0)
        return true;
    if (!nodeMatches(nodes.at(idx), tokens.at(pos)))
        return false;
    if (pos == 0)
        return true;
    const int parent = nodes.at(idx).parent;
    if (parent < 0)
        return false;
    if (tokens.at(pos).directChild)
        return selectorMatches(nodes, parent, tokens, pos - 1);
    int p = parent;
    while (p >= 0) {
        if (selectorMatches(nodes, p, tokens, pos - 1))
            return true;
        p = nodes.at(p).parent;
    }
    return false;
}

static QVector<int> selectNodes(const QVector<HtmlNode> &nodes, const QString &selector)
{
    QVector<int> out;
    const QList<SelectorToken> tokens = parseSelector(selector);
    if (tokens.isEmpty())
        return out;
    for (int i = 1; i < nodes.size(); ++i) {
        if (selectorMatches(nodes, i, tokens, tokens.size() - 1))
            out << i;
    }
    const int index = tokens.last().index;
    if (index >= 0)
        out = (index < out.size()) ? QVector<int>{ out.at(index) } : QVector<int>();
    return out;
}

static bool hasAncestor(const QVector<HtmlNode> &nodes, int idx, int ancestor)
{
    int p = nodes.at(idx).parent;
    while (p >= 0) {
        if (p == ancestor)
            return true;
        p = nodes.at(p).parent;
    }
    return false;
}

// 在指定节点集合的子树内做后代选择（legado 多段规则 `selA@selB` 的第二段起）
static QVector<int> selectWithin(const QVector<HtmlNode> &nodes, const QVector<int> &roots,
                                 const QString &selector)
{
    QVector<int> out;
    const QList<SelectorToken> tokens = parseSelector(selector);
    if (tokens.isEmpty())
        return out;
    QStack<int> stack;
    for (int rootIdx : roots)
        stack.push(rootIdx);
    while (!stack.isEmpty()) {
        const int i = stack.pop();
        for (int c : nodes.at(i).children) {
            if (selectorMatches(nodes, c, tokens, tokens.size() - 1))
                out << c;
            stack.push(c);
        }
    }
    const int index = tokens.last().index;
    if (index >= 0)
        out = (index < out.size()) ? QVector<int>{ out.at(index) } : QVector<int>();
    return out;
}

static QString extractNode(const QVector<HtmlNode> &nodes, int idx, const QString &html,
                           const QString &mod)
{
    if (idx < 0 || idx >= nodes.size())
        return QString();
    const HtmlNode &node = nodes.at(idx);
    if (mod.isEmpty() || mod == QStringLiteral("text") || mod == QStringLiteral("text()"))
        return nodeText(nodes, idx).trimmed();
    if (mod == QStringLiteral("textNodes") || mod == QStringLiteral("ownText"))
        return node.text.trimmed();
    if (mod == QStringLiteral("html") || mod == QStringLiteral("innerHTML"))
        return node.end > node.start ? html.mid(node.start, node.end - node.start) : QString();
    if (mod == QStringLiteral("outerHtml")) {
        const int lt = html.lastIndexOf(QLatin1Char('<'), node.start);
        return lt >= 0 && node.end > lt ? html.mid(lt, node.end - lt) : QString();
    }
    const int dot = mod.indexOf(QLatin1Char('.'));
    if (dot > 0) {
        const QString childTag = mod.left(dot);
        const QString attr = mod.mid(dot + 1);
        for (int c : node.children) {
            if (nodes.at(c).tag == childTag)
                return nodes.at(c).attrs.value(attr);
        }
        const QString sel = childTag;
        const QVector<int> found = selectNodes(nodes, sel);
        for (int f : found) {
            int p = nodes.at(f).parent;
            while (p >= 0) {
                if (p == idx)
                    return nodes.at(f).attrs.value(attr);
                p = nodes.at(p).parent;
            }
        }
        return QString();
    }
    return node.attrs.value(mod);
}

// 注意：QString 也能 canConvert<QVariantList>()（会被拆成字符列表），
// 这里必须按实际类型判断，否则字段值会被截成首字符。
static bool isActualList(const QVariant &v)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    return v.typeId() == QMetaType::QVariantList;
#else
    return v.userType() == QMetaType::QVariantList;
#endif
}

static bool isActualMap(const QVariant &v)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    return v.typeId() == QMetaType::QVariantMap;
#else
    return v.userType() == QMetaType::QVariantMap;
#endif
}

// ---------------------------------------------------------------------------
// 规则求值
// ---------------------------------------------------------------------------
static QStringList splitAlternatives(const QString &rule)
{
    QStringList parts;
    QString buf;
    int brace = 0;
    for (int i = 0; i < rule.size(); ++i) {
        const QChar c = rule.at(i);
        if (c == QLatin1Char('{') && i + 1 < rule.size() && rule.at(i + 1) == QLatin1Char('{'))
            ++brace;
        if (c == QLatin1Char('}') && i > 0 && rule.at(i - 1) == QLatin1Char('}'))
            --brace;
        if (brace == 0 && c == QLatin1Char('|') && i + 1 < rule.size()
            && rule.at(i + 1) == QLatin1Char('|')) {
            parts << buf.trimmed();
            buf.clear();
            ++i;
        } else {
            buf += c;
        }
    }
    parts << buf.trimmed();
    return parts;
}

// legado 的 `&&` 连接符：多个取值规则的结果依次拼接。JS 规则里的 `&&`
// 属于脚本语法，不参与拆分。
static QStringList splitAnd(const QString &rule)
{
    if (rule.contains(QStringLiteral("@js:"))
        || rule.contains(QStringLiteral("<js>"), Qt::CaseInsensitive))
        return QStringList() << rule;
    QStringList parts;
    QString buf;
    int brace = 0;
    for (int i = 0; i < rule.size(); ++i) {
        const QChar c = rule.at(i);
        if (c == QLatin1Char('{') && i + 1 < rule.size() && rule.at(i + 1) == QLatin1Char('{'))
            ++brace;
        if (c == QLatin1Char('}') && i > 0 && rule.at(i - 1) == QLatin1Char('}'))
            --brace;
        if (brace == 0 && c == QLatin1Char('&') && i + 1 < rule.size()
            && rule.at(i + 1) == QLatin1Char('&')) {
            parts << buf.trimmed();
            buf.clear();
            ++i;
        } else {
            buf += c;
        }
    }
    parts << buf.trimmed();
    return parts;
}

// legado 的 XPath 子集：`//div[@class='x']/a/@href` → CSS 选择器 + 属性修饰符。
// 只覆盖社区书源常用的路径、属性相等、text()，不引入完整 XPath 解析器。
static QVariantList evalXPathRule(const QString &rawRule, const Context &ctx, bool asElements)
{
    QString rule = rawRule.trimmed();
    if (rule.isEmpty() || !ctx.content.contains(QLatin1Char('<')))
        return QVariantList();
    QString mod;
    static const QRegularExpression attrTail(
        QStringLiteral("(?:/|@)([A-Za-z_][A-Za-z0-9_:.-]*)$"));
    const QRegularExpressionMatch tail = attrTail.match(rule);
    if (tail.hasMatch() && !tail.captured(1).contains(QLatin1Char('('))) {
        mod = tail.captured(1);
        rule.truncate(tail.capturedStart());
    }
    rule.replace(QStringLiteral("/text()"), QString());
    // 路径分隔符统一成 CSS 后代选择器；parseSelector 会再归一化 [@attr=...] / id. 等写法。
    rule.replace(QLatin1Char('/'), QLatin1Char(' '));
    rule = rule.trimmed();
    if (rule.isEmpty())
        return QVariantList();
    const QVector<HtmlNode> nodes = parseHtml(ctx.content);
    QVariantList values;
    for (int idx : selectNodes(nodes, rule)) {
        values << extractNode(nodes, idx, ctx.content,
                              asElements && mod.isEmpty() ? QStringLiteral("outerHtml") : mod);
    }
    return values;
}

// 展开模板片段：{{$.path}} / {$.path} / {{JS表达式}} / {{@get:变量}}，
// 支持 `##正则##替换`。与 legado 一致：没有 `$` 标志的表达式按 JS 执行。
static QString expandTemplate(const QString &rule, const QString &content,
                              const Context &ctx, bool *replaced)
{
    QString out;
    int i = 0;
    while (i < rule.size()) {
        if (rule.at(i) != QLatin1Char('{')) {
            out += rule.at(i);
            ++i;
            continue;
        }
        int exprStart = i + 1;
        const bool doubled = exprStart < rule.size() && rule.at(exprStart) == QLatin1Char('{');
        if (doubled)
            ++exprStart;
        int close = -1;
        int endLen = 1;
        if (doubled) {
            close = rule.indexOf(QStringLiteral("}}"), exprStart);
            endLen = 2;
        } else {
            close = rule.indexOf(QLatin1Char('}'), exprStart);
        }
        if (close < 0) {
            out += rule.mid(i);
            break;
        }
        const int tokenEnd = close + endLen;
        const QString expr = rule.mid(exprStart, close - exprStart).trimmed();
        if (!expr.startsWith(QLatin1Char('$'))) {
            // legado：`{{...}}` 内没有规则标志时按 JS 执行；`@get:x` 读取 java.put 变量。
            QString value;
            if (expr.startsWith(QStringLiteral("@get:"), Qt::CaseInsensitive))
                value = ctx.vars.value(expr.mid(5).trimmed()).toString();
            else
                value = runJs(expr, ctx, content);
            out += value;
            *replaced = true;
            i = tokenEnd;
            continue;
        }
        const QStringList segs = expr.split(QStringLiteral("##"));
        const QVariantList found = evalJsonPath(segs.first().trimmed(), content);
        if (found.isEmpty()) {
            out += rule.mid(i, tokenEnd - i);
        } else {
            QString val = found.first().toString();
            for (int s = 1; s < segs.size(); ++s) {
                const QString pattern = segs.at(s);
                QString replacement;
                if (s + 1 < segs.size() && !segs.at(s + 1).isEmpty()) {
                    replacement = segs.at(++s);
                }
                if (replacement == QStringLiteral("#"))
                    replacement.clear();
                QRegularExpression re(pattern);
                if (!pattern.isEmpty()) {
                    if (re.isValid())
                        val.replace(re, replacement);
                    else
                        val.replace(pattern, replacement);
                }
            }
            out += val;
            *replaced = true;
        }
        i = tokenEnd;
    }
    return out;
}

static QVariantList applyReplace(QVariantList values, const QString &rule)
{
    const int first = rule.indexOf(QStringLiteral("##"));
    if (first < 0)
        return values;
    const int second = rule.indexOf(QStringLiteral("##"), first + 2);
    if (second < 0)
        return values;
    const QString pattern = rule.mid(first + 2, second - first - 2);
    const QString replacement = rule.mid(second + 2);
    QRegularExpression re(pattern);
    for (QVariant &v : values) {
        if (re.isValid())
            v = v.toString().replace(re, replacement);
        else
            v = v.toString().replace(pattern, replacement);
    }
    return values;
}

static QVariantList evalOne(const QString &rawRule, const Context &ctx, bool asElements = false)
{
    QString rule = rawRule.trimmed();
    if (rule.isEmpty())
        return QVariantList();

    // legado 规则标志：@@ 默认规则、@CSS: 选择器、@Json: JSONPath、@XPath: XPath。
    // `/...` 在 legado 里也是 XPath 特征（`/regex/` 仍是本引擎的正则写法）。
    bool jsonRule = false;
    bool xpathRule = false;
    if (rule.startsWith(QStringLiteral("@@"))) {
        rule = rule.mid(2).trimmed();
    } else if (rule.startsWith(QStringLiteral("@CSS:"), Qt::CaseInsensitive)) {
        rule = rule.mid(5).trimmed();
    } else if (rule.startsWith(QStringLiteral("@Json:"), Qt::CaseInsensitive)) {
        jsonRule = true;
        rule = rule.mid(6).trimmed();
    } else if (rule.startsWith(QStringLiteral("@XPath:"), Qt::CaseInsensitive)) {
        xpathRule = true;
        rule = rule.mid(7).trimmed();
    } else if (rule.startsWith(QLatin1Char('/')) && !rule.endsWith(QLatin1Char('/'))) {
        xpathRule = true;
    }
    if (jsonRule && !rule.startsWith(QLatin1Char('$')))
        rule = QStringLiteral("$.") + rule;

    // `<js>...</js>` 前缀：以当前内容为 result 执行脚本，脚本输出作为新的解析对象。
    // 典型：内容规则 `<js>java.ajax(...)</js>$..content||$.message`
    QString content = ctx.content;
    while (rule.startsWith(QStringLiteral("<js>"), Qt::CaseInsensitive)) {
        const int end = rule.indexOf(QStringLiteral("</js>"), 4, Qt::CaseInsensitive);
        if (end < 0)
            break;
        const QString code = rule.mid(4, end - 4);
        content = runJs(code, ctx, content);
        rule = rule.mid(end + 5).trimmed();
        if (content.isEmpty())
            return QVariantList();
        if (rule.isEmpty())
            return QVariantList() << content;
    }

    // @js: 后置 JS 处理
    const int jsPos = rule.indexOf(QStringLiteral("@js:"));
    QString jsCode;
    if (jsPos >= 0) {
        jsCode = rule.mid(jsPos + 4);
        rule = rule.left(jsPos).trimmed();
    }

    QVariantList values;
    // JSON 内容里可能带 HTML 片段（例如图片书源返回 {"content":"<img ...>"}），
    // 不能因为看到 '<' 就整段当 HTML 解析，否则裸字段规则取不到 JSON 字段。
    const QString trimmedContent = content.trimmed();
    const bool jsonContent = trimmedContent.startsWith(QLatin1Char('{'))
        || trimmedContent.startsWith(QLatin1Char('['));
    if (xpathRule) {
        values = evalXPathRule(rule, ctx, asElements);
    } else if (rule.startsWith(QLatin1Char('$'))) {
        values = evalJsonPath(rule, content);
    } else if (!jsonContent && content.contains(QLatin1Char('<'))) {
        const QVector<HtmlNode> nodes = parseHtml(content);
        // legado jsoup 规则：`selA@selB@get` 多段选择；末段为取值修饰符（文本模式）。
        static const QStringList knownMods = {
            QStringLiteral("text"), QStringLiteral("text()"), QStringLiteral("textNodes"),
            QStringLiteral("ownText"), QStringLiteral("html"), QStringLiteral("innerHTML"),
            QStringLiteral("outerHtml"), QStringLiteral("all"), QStringLiteral("href"),
            QStringLiteral("src"), QStringLiteral("content"), QStringLiteral("value"),
            QStringLiteral("alt"), QStringLiteral("title"), QStringLiteral("rel"),
            QStringLiteral("data-src"), QStringLiteral("data-original")
        };
        static const QStringList knownTags = {
            QStringLiteral("a"), QStringLiteral("p"), QStringLiteral("div"),
            QStringLiteral("span"), QStringLiteral("li"), QStringLiteral("ul"),
            QStringLiteral("ol"), QStringLiteral("dl"), QStringLiteral("dt"),
            QStringLiteral("dd"), QStringLiteral("tr"), QStringLiteral("td"),
            QStringLiteral("th"), QStringLiteral("table"), QStringLiteral("thead"),
            QStringLiteral("tbody"), QStringLiteral("h1"), QStringLiteral("h2"),
            QStringLiteral("h3"), QStringLiteral("h4"), QStringLiteral("h5"),
            QStringLiteral("h6"), QStringLiteral("img"), QStringLiteral("strong"),
            QStringLiteral("em"), QStringLiteral("b"), QStringLiteral("i"),
            QStringLiteral("section"), QStringLiteral("article"), QStringLiteral("header"),
            QStringLiteral("footer"), QStringLiteral("nav"), QStringLiteral("button"),
            QStringLiteral("input"), QStringLiteral("form"), QStringLiteral("label"),
            QStringLiteral("select"), QStringLiteral("option"), QStringLiteral("iframe"),
            QStringLiteral("video"), QStringLiteral("audio"), QStringLiteral("script"),
            QStringLiteral("style"), QStringLiteral("meta"), QStringLiteral("link"),
            QStringLiteral("title"), QStringLiteral("head"), QStringLiteral("body"),
            QStringLiteral("html"), QStringLiteral("pre"), QStringLiteral("code"),
            QStringLiteral("blockquote"), QStringLiteral("figure"), QStringLiteral("figcaption"),
            QStringLiteral("aside"), QStringLiteral("main")
        };
        static const QRegularExpression bareWordRe(QStringLiteral("^[a-zA-Z][a-zA-Z0-9_-]*$"));
        static const QRegularExpression idPrefixRe(QStringLiteral("^id\\."));
        static const QRegularExpression modPrefixRe(
            QStringLiteral("^(textNodes|ownText|text|html|outerHtml|href|src|content|value)##"));

        // 元素自身求值：根下第一个元素节点（`text##过滤` / 裸属性词 `href`）
        auto selfIdx = [&nodes]() -> int {
            return nodes.at(0).children.isEmpty() ? -1 : nodes.at(0).children.first();
        };

        QString mod;
        QRegularExpressionMatch mp = modPrefixRe.match(rule);
        if (mp.hasMatch()) {
            // `text##...` / `href##...`：元素自身 + 修饰符，## 段交给 applyReplace
            const int si = selfIdx();
            if (si >= 0)
                values << extractNode(nodes, si, content, mp.captured(1));
        } else {
            QStringList parts = rule.split(QLatin1Char('@'));
            if (!asElements && parts.size() > 1
                && (knownMods.contains(parts.last(), Qt::CaseInsensitive)
                    || (parts.last().contains(QLatin1Char('.')) == false
                        && parts.last().contains(QLatin1Char('#')) == false
                        && parts.last().contains(QLatin1Char('[')) == false
                        && parts.last().isEmpty() == false))) {
                mod = parts.takeLast();
            }
            // 尾部 `@attr=xxx` 归并为属性选择器
            if (!mod.isEmpty() && mod.contains(QLatin1Char('='))) {
                parts.last() += QStringLiteral("[") + mod + QStringLiteral("]");
                mod.clear();
            }
            // `id.xxx` → `#xxx`
            for (QString &st : parts)
                st.remove(idPrefixRe);

            // 单段裸词：已知修饰符 → 元素自身取值；属性名 → 取属性
            if (parts.size() == 1 && bareWordRe.match(parts.first()).hasMatch()
                && !knownTags.contains(parts.first(), Qt::CaseInsensitive)) {
                const int si = selfIdx();
                const QString word = parts.first();
                if (si >= 0) {
                    if (knownMods.contains(word, Qt::CaseInsensitive)) {
                        values << extractNode(nodes, si, content, word);
                    } else if (nodes.at(si).attrs.contains(word)) {
                        values << nodes.at(si).attrs.value(word);
                    } else if (nodes.at(si).tag == word.toLower()) {
                        values << extractNode(nodes, si, content,
                                              mod.isEmpty() ? QStringLiteral("text") : mod);
                    }
                }
                // 非 HTML 已知标签（Atom 的 entry、RSS 的 item/channel 等）按普通标签选择器处理
                if (values.isEmpty()) {
                    const QVector<int> found = selectNodes(nodes, word);
                    if (asElements && mod.isEmpty()) {
                        for (int idx : found)
                            values << extractNode(nodes, idx, content,
                                                  QStringLiteral("outerHtml"));
                    } else {
                        for (int idx : found)
                            values << extractNode(nodes, idx, content, mod);
                    }
                }
            } else if (parts.size() == 1) {
                const QVector<int> found = selectNodes(nodes, parts.first());
                if (asElements && mod.isEmpty()) {
                    for (int idx : found)
                        values << extractNode(nodes, idx, content, QStringLiteral("outerHtml"));
                } else {
                    for (int idx : found)
                        values << extractNode(nodes, idx, content, mod);
                }
            } else {
                QVector<int> cur = selectNodes(nodes, parts.first());
                for (int s = 1; s < parts.size() && !cur.isEmpty(); ++s)
                    cur = selectWithin(nodes, cur, parts.at(s));
                if (asElements && mod.isEmpty()) {
                    for (int idx : cur)
                        values << extractNode(nodes, idx, content, QStringLiteral("outerHtml"));
                } else {
                    for (int idx : cur)
                        values << extractNode(nodes, idx, content, mod);
                }
            }
        }
    }
    if (values.isEmpty() && rule.startsWith(QLatin1Char('/')) && rule.endsWith(QLatin1Char('/'))
        && rule.size() > 2) {
        const QString pattern = rule.mid(1, rule.size() - 2);
        QRegularExpression re(pattern);
        if (re.isValid()) {
            QRegularExpressionMatchIterator it = re.globalMatch(content);
            while (it.hasNext()) {
                const QRegularExpressionMatch m = it.next();
                values << (m.capturedTexts().size() > 1 ? m.captured(1) : m.captured(0));
            }
        }
    }
    if (values.isEmpty() && !rule.isEmpty() && (!content.contains(QLatin1Char('<')) || jsonContent)
        && !rule.startsWith(QLatin1Char('$'))) {
        // 纯文本 / JSON 字段简写：在 JSON 对象上尝试 $.rule
        const QVariantList alt = evalJsonPath(QStringLiteral("$.") + rule, content);
        if (!alt.isEmpty())
            values = alt;
        else if (!rule.contains(QLatin1Char('{')) && !rule.contains(QLatin1Char('}'))
                 && !rule.contains(QLatin1Char('@')) && !rule.contains(QLatin1Char('.'))
                 && !rule.contains(QLatin1Char('#')) && !rule.contains(QLatin1Char('['))
                 && !rule.contains(QLatin1Char('/')) && !rule.contains(QLatin1Char('<'))) {
            values << rule; // 真正的固定文案规则才允许字面量兜底
        }
    }

    // 字面量模板插值：{{$.path}} 或 {$.path}（legado bookUrl 常见写法）
    if (values.isEmpty() && rule.contains(QLatin1Char('{'))
        && (rule.contains(QLatin1String("{{")) || QRegularExpression(
                QStringLiteral("\\{\\$\\.[^}]*\\}")).match(rule).hasMatch())) {
        bool replaced = false;
        const QString result = expandTemplate(rule, content, ctx, &replaced);
        if (replaced)
            values << result;
    }

    values = applyReplace(values, rawRule);

    if (!jsCode.isEmpty()) {
        QVariantList jsValues;
        for (const QVariant &v : values)
            jsValues << runJs(jsCode, ctx, v.toString());
        if (values.isEmpty())
            jsValues << runJs(jsCode, ctx, content);
        values = jsValues;
    }
    return values;
}

QVariantList evalList(const QString &rule, const Context &ctx)
{
    for (const QString &alt : splitAlternatives(rule)) {
        QVariantList values = evalOne(alt, ctx);
        if (values.size() == 1 && isActualList(values.first()))
            values = values.first().toList();
        if (!values.isEmpty())
            return values;
    }
    return QVariantList();
}

// 元素模式：bookList / chapterList 等列表规则返回匹配节点的 outerHtml，
// 供字段规则在元素片段上继续求值（与 legado getElements 语义一致）。
QVariantList evalElements(const QString &rule, const Context &ctx)
{
    for (const QString &alt : splitAlternatives(rule)) {
        QVariantList values = evalOne(alt, ctx, true);
        if (values.size() == 1 && isActualList(values.first()))
            values = values.first().toList();
        if (!values.isEmpty())
            return values;
    }
    return QVariantList();
}

QString evalFirst(const QString &rule, const Context &ctx)
{
    // `规则A&&规则B` 拼接：例如 `{$.score}•&&$.category&&$.tags`
    const QStringList parts = splitAnd(rule);
    if (parts.size() > 1) {
        QString out;
        for (const QString &p : parts) {
            if (p.isEmpty())
                continue;
            out += evalFirst(p, ctx);
        }
        return out.trimmed();
    }
    const QVariantList values = evalList(rule, ctx);
    return values.isEmpty() ? QString() : values.first().toString().trimmed();
}

QString evalOn(const QString &rule, const QVariant &item, const Context &ctx)
{
    if (rule.trimmed().isEmpty())
        return QString();
    Context c = ctx;
    if (isActualMap(item) || isActualList(item)) {
        c.content = QString::fromUtf8(QJsonDocument::fromVariant(item).toJson(QJsonDocument::Compact));
    } else {
        c.content = item.toString();
    }
    QString r = rule.trimmed();
    // 只有 `title` 这种裸字段名才补 `$.`；模板 / 选择器 / 拼接规则不能加前缀，
    // 否则 `{$.score}&&...` 会变成非法的 `$.{$.score}...`。
    static const QRegularExpression bareKeyRe(
        QStringLiteral("^[A-Za-z_][A-Za-z0-9_-]*$"));
    if (!r.startsWith(QLatin1Char('$')) && c.content.startsWith(QLatin1Char('{'))
        && bareKeyRe.match(r).hasMatch())
        r = QStringLiteral("$.") + r;
    return evalFirst(r, c);
}

QString htmlToText(const QString &html)
{
    QString s = html;
    static const QRegularExpression scriptRe(
        QStringLiteral("<(script|style)\\b[^>]*>.*?</\\1>"),
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
    s.remove(scriptRe);
    // HTML 源码里的换行/缩进不是正文：先折叠成空格，否则 <br> 后面紧跟的源码换行
    // 会再生成一个空行，把同一段落拆成好几段（正文出现大量多余回车）。
    s.replace(QRegularExpression(QStringLiteral("[ \\t]*\\r?\\n[ \\t]*")),
              QStringLiteral(" "));
    s.replace(QRegularExpression(QStringLiteral("<br\\s*/?>"), QRegularExpression::CaseInsensitiveOption),
              QStringLiteral("\n"));
    // 块级结束标签 = 真正的段落分隔（空行）；<br> 只是段内软换行
    s.replace(QRegularExpression(QStringLiteral("</(p|div|h[1-6]|li|tr)>"),
                                 QRegularExpression::CaseInsensitiveOption),
              QStringLiteral("\n\n"));
    s.replace(QRegularExpression(QStringLiteral("<[^>]+>")), QString());
    s.replace(QStringLiteral("&nbsp;"), QStringLiteral(" "));
    s.replace(QStringLiteral("&amp;"), QStringLiteral("&"));
    s.replace(QStringLiteral("&lt;"), QStringLiteral("<"));
    s.replace(QStringLiteral("&gt;"), QStringLiteral(">"));
    s.replace(QStringLiteral("&quot;"), QStringLiteral("\""));
    QRegularExpression numRe(QStringLiteral("&#(\\d+);"));
    QString decoded;
    int last = 0;
    QRegularExpressionMatchIterator numIt = numRe.globalMatch(s);
    while (numIt.hasNext()) {
        const QRegularExpressionMatch m = numIt.next();
        decoded += s.mid(last, m.capturedStart() - last);
        bool ok = false;
        const int code = m.captured(1).toInt(&ok);
        decoded += (ok && code > 0 && code < 0x110000) ? QString(QChar(code)) : m.captured(0);
        last = m.capturedEnd();
    }
    decoded += s.mid(last);
    s = decoded.trimmed();
    s.replace(QRegularExpression(QStringLiteral("\\n{3,}")), QStringLiteral("\n\n"));
    return s;
}

QString mergeSoftLines(const QString &text)
{
    QStringList paragraphs;
    QString block;
    const QStringList lines = text.split(QLatin1Char('\n'));
    for (const QString &raw : lines) {
        const QString t = raw.trimmed();
        if (t.isEmpty()) {
            if (!block.isEmpty()) {
                paragraphs << block;
                block.clear();
            }
            continue;
        }
        block += t;
    }
    if (!block.isEmpty())
        paragraphs << block;

    // 有的站点把一句话拆成一个 <p>（整章都是十几字的短段）。这种章节按段排版会
    // 变成「一句一段 + 每段缩进」，读起来全是多余的回车；此时把短段接成正文，
    // 只有明显较长的段落才另起一段。
    // 另外 HTML 源码里的换行会被折成空格（英文需要），中文之间要把这些空格去掉，
    // 否则正文里出现莫名其妙的空格，行宽也会被撑开导致行末字被挤出边界。
    static const QRegularExpression cjkSpace(QStringLiteral(
        "(?<=[\\x{2018}-\\x{201f}\\x{2026}\\x{3000}-\\x{303f}\\x{4e00}-\\x{9fff}\\x{ff00}-\\x{ffef}])"
        " +(?=[\\x{2018}-\\x{201f}\\x{2026}\\x{3000}-\\x{303f}\\x{4e00}-\\x{9fff}\\x{ff00}-\\x{ffef}])"));
    for (QString &p : paragraphs)
        p.replace(cjkSpace, QString());
    int shortCount = 0;
    for (const QString &p : paragraphs) {
        if (p.size() <= 30)
            ++shortCount;
    }
    const bool sentencePerParagraph = paragraphs.size() >= 5
        && shortCount * 100 >= paragraphs.size() * 70;
    if (!sentencePerParagraph)
        return paragraphs.join(QLatin1Char('\n'));

    QStringList merged;
    QString current;
    for (const QString &p : paragraphs) {
        if (!current.isEmpty() && p.size() > 30) {
            merged << current;
            current.clear();
        }
        current += p;
    }
    if (!current.isEmpty())
        merged << current;
    return merged.join(QLatin1Char('\n'));
}

QString absoluteUrl(const QString &base, const QString &relative)
{
    return HttpClient::absoluteUrl(base, relative);
}

QString fillTemplate(const QString &tpl, const Context &ctx)
{
    QString out = tpl;
    // 以 `<js>...</js>` 开头的地址规则：先执行脚本得到地址；尾部可用 @result 引用结果。
    if (out.trimmed().startsWith(QStringLiteral("<js>"), Qt::CaseInsensitive)) {
        const int end = out.indexOf(QStringLiteral("</js>"), 4, Qt::CaseInsensitive);
        if (end > 0) {
            const QString code = out.mid(4, end - 4);
            const QString jsOut = runJs(code, ctx, QString());
            QString tail = out.mid(end + 5).trimmed();
            if (tail.isEmpty())
                return jsOut;
            tail.replace(QStringLiteral("@result"), jsOut);
            out = tail;
        }
    }
    // {{js 代码块}}
    QRegularExpression blockRe(QStringLiteral("\\{\\{([^{}]*)\\}\\}"));
    QRegularExpressionMatchIterator it = blockRe.globalMatch(tpl);
    QString result = tpl;
    QVector<QPair<int, int>> spans; // (start, length)，倒序替换避免偏移
    QVector<QString> values;
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        const QString expr = m.captured(1).trimmed();
        QString value;
        if (expr == QStringLiteral("searchKey") || expr == QStringLiteral("key"))
            value = QUrl::toPercentEncoding(ctx.vars.value(QStringLiteral("searchKey")).toString());
        else if (expr == QStringLiteral("page") || expr == QStringLiteral("searchPage"))
            value = QString::number(ctx.vars.value(QStringLiteral("page"), 1).toInt());
        else
            value = QUrl::toPercentEncoding(runJs(expr, ctx, QString()));
        spans << qMakePair(m.capturedStart(), m.capturedLength());
        values << value;
    }
    for (int i = spans.size() - 1; i >= 0; --i)
        result.replace(spans.at(i).first, spans.at(i).second, values.at(i));
    out = result;
    out.replace(QStringLiteral("{{searchKey}}"),
                QUrl::toPercentEncoding(ctx.vars.value(QStringLiteral("searchKey")).toString()));
    out.replace(QStringLiteral("searchKey"),
                QUrl::toPercentEncoding(ctx.vars.value(QStringLiteral("searchKey")).toString()));
    out.replace(QStringLiteral("{{page}}"), QString::number(ctx.vars.value(QStringLiteral("page"), 1).toInt()));
    out.replace(QStringLiteral("{{searchPage}}"), QString::number(ctx.vars.value(QStringLiteral("page"), 1).toInt()));
    return out;
}

} // namespace RuleEngine
