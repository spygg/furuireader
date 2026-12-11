#include "Paginator.h"
#include <QFile>
#include <QFontDatabase>
#include <QFontInfo>
#include <QFontMetricsF>
#include <QTextLayout>
#include <QTextOption>

QFont Paginator::buildFont(const TypesetParams &p)
{
    QFont font;
    if (!p.fontPath.isEmpty() && QFile::exists(p.fontPath)) {
        const int id = QFontDatabase::addApplicationFont(p.fontPath);
        if (id >= 0) {
            const QStringList fams = QFontDatabase::applicationFontFamilies(id);
            if (!fams.isEmpty())
                font.setFamily(fams.first());
        }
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
    double spacing = 0;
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
    QTextLayout layout(text, font);
    QTextOption opt;
    // 与 QML Text 默认换行策略保持一致：优先按词/标点边界折行，避免标点被单独挤到下一行
    opt.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    layout.setTextOption(opt);
    layout.beginLayout();
    forever {
        QTextLine line = layout.createLine();
        if (!line.isValid())
            break;
        line.setLineWidth(textWidth);
    }
    layout.endLayout();
    for (int i = 0; i < layout.lineCount(); ++i) {
        const QTextLine line = layout.lineAt(i);
        const int start = int(line.textStart());
        const int len = int(line.textLength());
        if (len <= 0)
            continue;
        lines.append(qMakePair(text.mid(start, len), lineHeight));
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
            auto lines = wrapParagraph(text, bodyFont, bodyLineHeight, textWidth);
            // 孤字回缩：段落末行只剩 1~2 个字时，轻微压缩本段字距把它并回上一行，
            // 避免「品。」这类占一行的孤字（压缩量有上限，压不下就保持原样）。
            double spacingAdjust = 0.0;
            if (lines.size() >= 2) {
                const int tailChars = lines.last().first.trimmed().size();
                if (tailChars > 0 && tailChars <= 2) {
                    // 压缩上限约 16% 字宽；压不下（末行 3 字以上）就保持原样
                    const double maxShrink = qMin(3.5, p.textSize * 0.16);
                    for (double d = 0.6; d <= maxShrink + 0.001; d += 0.4) {
                        QFont tight = bodyFont;
                        tight.setLetterSpacing(QFont::AbsoluteSpacing, p.letterSpacing - d);
                        const auto tried = wrapParagraph(text, tight, bodyLineHeight, textWidth);
                        if (tried.size() == lines.size() - 1) {
                            lines = tried;
                            spacingAdjust = -d;
                            break;
                        }
                    }
                }
            }
            for (int li = 0; li < lines.size(); ++li) {
                LaidLine l;
                l.text = lines.at(li).first;
                l.paragraph = pi;
                l.pixelSize = p.textSize;
                l.height = lines.at(li).second;
                l.spacing = spacingAdjust;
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
        l.spacing = src.spacing;
        cur.lines.append(l);
        y += slot;
        lastParagraph = l.paragraph;
    }
    pages.append(cur);
    return pages;
}
