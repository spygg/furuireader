#include "Paginator.h"
#include <QFile>
#include <QFontDatabase>
#include <QFontInfo>
#include <QFontMetricsF>
#include <QTextLayout>
#include <QDebug>
#include <QTextOption>
#include <QHash>

namespace {

// 自定义字体只需向 QFontDatabase 注册一次。此前每次分页都会
// addApplicationFont（重复读文件 + 注册，且字体 id 无法回收），
// 换源/翻页时是明显的同步卡顿点。
QString cachedFontFamily(const QString &path)
{
    static QHash<QString, QString> familyByPath;
    auto it = familyByPath.constFind(path);
    if (it != familyByPath.constEnd())
        return it.value();
    QString family;
    if (!path.isEmpty() && QFile::exists(path)) {
        const int id = QFontDatabase::addApplicationFont(path);
        if (id >= 0) {
            const QStringList fams = QFontDatabase::applicationFontFamilies(id);
            if (!fams.isEmpty())
                family = fams.first();
        }
    }
    familyByPath.insert(path, family);
    return family;
}

// 按字符缓存字体测宽结果。原实现对每个字都调用一次
// QFontMetricsF::horizontalAdvance(QString(ch))，一章几千字就是几千次；
// 表按字体签名复用，只有新出现的字符才真正测宽。
struct AdvanceEntry {
    QHash<uint, double> widths;   // key: Unicode 码点（代理对合并成一个）
    double em = 0.0;              // 一个汉字（全角）的宽度
};

// 中文标点/全角符号：C++ 的字体回退经常把它们量成半角（弯引号约 0.5em），
// 而 QML 实际按整角渲染，导致行末多塞字、最后一个字被屏幕边缘裁掉一半。
// 统一按至少 1em 计宽（对照 legado ZhLayout 对中文标点的处理）。
bool isWidePunctuation(uint u)
{
    return (u >= 0x2010 && u <= 0x201F) || u == 0x2026 || u == 0x2030
        || (u >= 0x3000 && u <= 0x303F) || (u >= 0xFF00 && u <= 0xFFEF);
}

// 从 pos 开始的字符占几个 UTF-16 单元（代理对算一个字符）。
int charLength(const QString &text, int pos)
{
    if (text.at(pos).isHighSurrogate() && pos + 1 < text.size()
        && text.at(pos + 1).isLowSurrogate())
        return 2;
    return 1;
}

uint codePointAt(const QString &text, int pos, int len)
{
    uint u = text.at(pos).unicode();
    if (len == 2)
        u = 0x10000 + ((u - 0xD800) << 10) + (text.at(pos + 1).unicode() - 0xDC00);
    return u;
}

// end 之前一个完整字符的起点（不会把代理对劈开）。
int prevCharStart(const QString &text, int end, int start)
{
    int prev = end - 1;
    if (prev > start && text.at(prev).isLowSurrogate() && text.at(prev - 1).isHighSurrogate())
        --prev;
    return prev;
}

QString fontSignature(const QFont &font)
{
    return QStringLiteral("%1|%2|%3|%4|%5|%6")
        .arg(font.family()).arg(font.pixelSize()).arg(font.weight())
        .arg(font.bold()).arg(font.italic()).arg(font.letterSpacing());
}

AdvanceEntry &advanceEntry(const QFont &font)
{
    static QHash<QString, AdvanceEntry> tables;
    const QString key = fontSignature(font);
    auto it = tables.find(key);
    if (it == tables.end()) {
        // 自定义字体数量有限，避免异常情况下无限增长。
        if (tables.size() >= 16)
            tables.clear();
        it = tables.insert(key, AdvanceEntry());
    }
    return it.value();
}

} // namespace

QFont Paginator::buildFont(const TypesetParams &p)
{
    QFont font;
    if (!p.fontPath.isEmpty() && QFile::exists(p.fontPath)) {
        const QString family = cachedFontFamily(p.fontPath);
        if (!family.isEmpty())
            font.setFamily(family);
    }
    font.setPixelSize(p.textSize);
    if (p.textBold == 1)
        font.setBold(true);
    else if (p.textBold == 2)
        font.setWeight(QFont::Light);
    if (p.letterSpacing != 0.0)
        font.setLetterSpacing(QFont::AbsoluteSpacing, p.letterSpacing);
    return font;
}

namespace {

struct LaidLine {
    QString text;
    int paragraph = -1;
    int pixelSize = 0;
    double height = 0;
    bool title = false;
    bool firstOfParagraph = false;
};

// 把一个段落按给定字体折行（无缩进时由调用方前置空格）
QVector<QPair<QString, double>> wrapParagraph(const QString &text, const QFont &font,
                                              double lineHeight, double textWidth)
{
    QVector<QPair<QString, double>> lines;
    if (text.isEmpty())
        return lines;

    // 按字符贪心折行，逐字宽度有缓存；最后再用整行宽度校验一次：
    // 整行 shaping（字距/连字/回退字体）可能与逐字累加略有差异，
    // 校验后保证每一行都不超过正文宽度，行末不会溢出到页面外。
    QFontMetricsF fm(font);
    AdvanceEntry &entry = advanceEntry(font);
    if (entry.em <= 0.0)
        entry.em = qMax(fm.horizontalAdvance(QChar(0x5BBE)), double(font.pixelSize()));
    const double em = entry.em;
    auto advanceOf = [&](int pos, int len) {
        const uint u = codePointAt(text, pos, len);
        auto it = entry.widths.constFind(u);
        if (it != entry.widths.constEnd())
            return it.value();
        double w = fm.horizontalAdvance(text.mid(pos, len));
        // 代理对（emoji / 扩展区汉字）按至少 1em 计：C++ 回退字体经常量得偏窄，
        // QML 实际会画成整角，行末就会溢出半个字。
        if (len == 2 || isWidePunctuation(u))
            w = qMax(w, em);
        entry.widths.insert(u, w);
        return w;
    };
    // 避头 / 避尾标点（对照 legado ZhLayout）：
    //   noLineStart：收尾标点不能出现在行首，必须跟着上一行的字一起下来；
    //   noLineEnd  ：起首标点（左引号、左括号）不能留在行尾，要挪到下一行。
    static const QString noLineStart = QStringLiteral("，。、；：？！）】｝”’》」』…,.;:?!)]}%");
    static const QString noLineEnd = QStringLiteral("“‘（【｛《「『([{");
    const int total = text.size();
    int start = 0;
    while (start < total) {
        double used = 0;
        int end = start;
        while (end < total) {
            const int len = charLength(text, end);
            const double cw = advanceOf(end, len);
            if (used + cw > textWidth + 0.01)
                break;
            used += cw;
            end += len;
        }
        if (end == start)          // 单个字就超宽：至少放一个，避免死循环
            end = start + charLength(text, start);
        // 整行宽度校验：逐字累加与实际 shaping 有差异时向内收字，
        // 避免行末字符超出正文宽度被页面边缘裁掉。
        while (end > start
               && fm.horizontalAdvance(text.mid(start, end - start)) > textWidth + 0.01)
            end = prevCharStart(text, end, start);
        if (end == start)
            end = start + charLength(text, start);
        if (end < total) {
            // 组合标点（如 “。”、！」）会连续触发两条规则，循环回退直到断点合法。
            for (int guard = 0; guard < 8 && end > start; ++guard) {
                const bool endsWithOpen = noLineEnd.contains(text.at(end - 1));
                const bool startsWithClose = noLineStart.contains(text.at(end));
                if (!endsWithOpen && !startsWithClose)
                    break;
                end = prevCharStart(text, end, start);
            }
            if (end <= start)
                end = start + charLength(text, start);
        }
        lines.append(qMakePair(text.mid(start, end - start), lineHeight));
        start = end;
    }
    return lines;
}

} // namespace

QVector<ReaderPageData> Paginator::paginate(const QString &title, const QString &content,
                                            const TypesetParams &params, const QSizeF &pageSize)
{
    QVector<ReaderPageData> pages;
    const double textWidth = pageSize.width() - params.paddingLeft - params.paddingRight;
    const double bodyTop = params.paddingTop;
    const double bodyBottom = pageSize.height() - params.paddingBottom;
    if (textWidth <= 10 || bodyBottom - bodyTop <= 10)
        return pages;

    TypesetParams p = params;
    if (p.titleSize <= 0)
        p.titleSize = p.textSize + 4;

    // 正文行高：基线行距 + 行距附加
    QFont bodyFont = buildFont(p);
    QFontMetricsF bodyFm(bodyFont);
    const double bodyLineHeight = bodyFm.lineSpacing() + p.lineSpacingExtra;

    // 标题字体（加粗、独立字号，字间距跟随正文）
    QFont titleFont = bodyFont;
    titleFont.setPixelSize(p.titleSize);
    titleFont.setBold(true);
    QFontMetricsF titleFm(titleFont);
    const double titleLineHeight = titleFm.lineSpacing() + p.lineSpacingExtra;

    // 段落准备：标题 + 正文段落
    QString indent;
    for (int i = 0; i < p.paragraphIndent; ++i)
        indent += QStringLiteral("\u3000");

    struct Paragraph {
        QStringList textLines;   // 原始段落文本（单段）
        bool isTitle = false;
    };
    QVector<Paragraph> paragraphs;
    Paragraph t;
    t.isTitle = true;
    if (!title.isEmpty())
        t.textLines << title;
    if (!t.textLines.isEmpty())
        paragraphs << t;

    const QStringList bodyLines = content.split(QLatin1Char('\n'));
    for (const QString &raw : bodyLines) {
        Paragraph para;
        para.isTitle = false;
        para.textLines << raw.trimmed();
        if (!para.textLines.first().isEmpty())
            paragraphs << para;
    }

    // 折行
    QVector<LaidLine> laid;
    laid.reserve(512);
    for (int pi = 0; pi < paragraphs.size(); ++pi) {
        const Paragraph &para = paragraphs.at(pi);
        if (para.isTitle) {
            // 标题独立成段；超出页宽时同样折行
            const auto lines = wrapParagraph(para.textLines.first(), titleFont,
                                             titleLineHeight, textWidth);
            for (int li = 0; li < lines.size(); ++li) {
                LaidLine l;
                l.text = lines.at(li).first;
                l.paragraph = 0;
                l.pixelSize = p.titleSize;
                l.height = lines.at(li).second;
                l.title = true;
                l.firstOfParagraph = (li == 0);
                laid.append(l);
            }
            if (lines.isEmpty()) {
                LaidLine l;
                l.paragraph = 0;
                l.pixelSize = p.titleSize;
                l.height = titleLineHeight;
                l.title = true;
                laid.append(l);
            }
        } else {
            const QString text = indent + para.textLines.first();
            const auto lines = wrapParagraph(text, bodyFont, bodyLineHeight, textWidth);
            for (int li = 0; li < lines.size(); ++li) {
                LaidLine l;
                l.text = lines.at(li).first;
                l.paragraph = pi;
                l.pixelSize = p.textSize;
                l.height = lines.at(li).second;
                l.firstOfParagraph = (li == 0);
                laid.append(l);
            }
            // 段间距：附加到段落最后一行之后（由排版填充阶段处理）
        }
    }

    // 填页：贪心填充，段落间距占位为 paragraphSpacing（页首不占）
    ReaderPageData cur;
    double y = bodyTop;
    int lastParagraph = -1;
    for (int i = 0; i < laid.size(); ++i) {
        const LaidLine &src = laid.at(i);
        PageLine l;
        l.text = src.text;
        l.paragraph = src.paragraph;
        l.pixelSize = src.pixelSize;
        l.height = src.height;
        l.title = src.title;
        l.firstOfParagraph = src.firstOfParagraph;
        const bool newParagraph = (l.paragraph != lastParagraph);
        // 段间距：只在段落首行上方留白（页首不留），并且必须由渲染端一并绘制，
        // 否则分页器认为行已占位、画面上却空出一大块（底部凭空少一到两行）。
        const bool hasGap = newParagraph && !cur.lines.isEmpty() && lastParagraph >= 0
            && !laid.at(i - 1).title && !l.title;
        double gap = hasGap ? p.paragraphSpacing : 0.0;
        double slot = l.height + gap;
        if (y + slot > bodyBottom && !cur.lines.isEmpty()) {
            if (y + l.height <= bodyBottom) {
                // 差在段间距上：舍掉这点留白把行留在本页，避免页底空出一整行
                gap = 0;
                slot = l.height;
            } else {
                pages.append(cur);
                cur = ReaderPageData();
                y = bodyTop;
                gap = 0;   // 新页首行不占段间距
                slot = l.height;
            }
        }
        l.spaceBefore = gap;
        cur.lines.append(l);
        y += slot;
        lastParagraph = l.paragraph;
    }
    pages.append(cur);
    return pages;
}
