#pragma once
// 分页排版引擎 —— 对应 legado 的 ChapterProvider + TextPageFactory。
// 输入章节正文与排版参数，输出固定分页的行列表；QML 按行渲染即可与
// C++ 计算的分页结果像素级一致（同一字体度量）。
#include <QFont>
#include <QRectF>
#include <QSizeF>
#include <QVariantList>
#include <QVector>

// 单行排版结果：文本 + 字号 + 是否章节标题 + 行高 + 所属段落号（供朗读同步）
struct PageLine {
    QString text;
    int paragraph = -1;   // 全章段落序号，标题为 0
    int pixelSize = 0;
    double height = 0;    // 行盒高度（含行间距）
    double spaceBefore = 0; // 本行上方的段间距（页首为 0），渲染时必须一并计入
    double spacing = 0;     // 行内字距微调（孤字回缩时为负），渲染端需叠加到字间距上
    bool title = false;
    bool firstOfParagraph = false;
};

struct ReaderPageData {
    QVector<PageLine> lines;
};

// 排版参数（对应 legado ReadBookConfig.Config 的排版子集）
struct TypesetParams {
    int textSize = 22;
    int titleSize = 26;              // 0 = 跟随正文放大 2 号
    int textBold = 0;                // 0 正常 / 1 粗体 / 2 细体
    double letterSpacing = 0.0;      // 字间距(px)
    int lineSpacingExtra = 12;       // 行间距(px)，legado 默认 12
    int paragraphSpacing = 6;        // 段间距(px)
    int paragraphIndent = 2;         // 首行缩进（字符数）
    QString fontPath;                // 自定义字体文件路径，空 = 默认
    int paddingLeft = 24;
    int paddingRight = 24;
    int paddingTop = 24;
    int paddingBottom = 24;
};

class Paginator {
public:
    // 用当前 QFontDatabase 字体重建排版字体
    static QFont buildFont(const TypesetParams &p);

    // 对一章正文分页。title 为章节标题（独立段落、标题字号）。
    // 返回分页结果；每页为行列表。排版失败（字体不可用等）返回单页兜底。
    static QVector<ReaderPageData> paginate(const QString &title,
                                            const QString &content,
                                            const TypesetParams &params,
                                            const QSizeF &pageSize);

    // 纯文本近似分页（滚动模式下估算总页数不需要；进度按页面计算）
};
