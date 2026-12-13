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
    QHash<ushort, double> widths;
    double em = 0.0;
};

bool isWidePunctuation(ushort u)
{
    return (u >= 0x2018 && u <= 0x201F) || u == 0x2026
        || (u >= 0x3000 && u <= 0x303F) || (u >= 0xFF00 && u <= 0xFFEF);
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

    // 自己按字宽贪心折行，不用 QTextLayout：
    // C++ 的字体回退会把弯引号 “”（以及部分标点）测成半角（约 7.9px），
    // 而 QML Text 渲染时是整角（1em），用 QTextLayout 会在行末多塞一两个字，
    // 结果最后一个字被挤出正文区、只显示半个。这里统一按「中文标点 = 1em」计算。
    QFontMetricsF fm(font);
    AdvanceEntry &entry = advanceEntry(font);
    if (entry.em <= 0.0)
        entry.em = qMax(fm.horizontalAdvance(QChar(0x5BBE)), double(font.pixelSize()));
    const double em = entry.em;
    auto advanceOf = [&](QChar ch) {
        const ushort u = ch.unicode();
        auto it = entry.widths.constFind(u);
        if (it != entry.widths.constEnd())
            return it.value();
        double w = fm.horizontalAdvance(QString(ch));
        if (isWidePunctuation(u))
            w = qMax(w, em);
        entry.widths.insert(u, w);
        return w;
    };
    // 避头点：这些标点不能出现在行首
    static const QString noLineStart = QStringLiteral("，。、；：？！）】｝”’》」』…,.;:?!)]}%");
    const int total = text.size();
    int start = 0;
    while (start < total) {
        double used = 0;
        int end = start;
        while (end < total) {
            const double cw = advanceOf(text.at(end));
            if (used + cw > textWidth + 0.01)
                break;
            used += cw;
            ++end;
        }
        if (end == start)          // 单个字就超宽：至少放一个，避免死循环
            end = start + 1;
        // 若断点落在「不能行首」的标点上，把前一个字一起挪到下一行
        while (end < total && end > start && noLineStart.contains(text.at(end)))
            --end;
        if (end == start)
            end = qMin(total, start + 1);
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
