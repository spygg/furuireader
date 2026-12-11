// 分页排版自检：用固定文本分页并输出行数 / 页数 / 首尾行预览
#include "Paginator.h"
#include <QGuiApplication>
#include <QSizeF>
#include <cstdio>

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    TypesetParams p;
    p.textSize = 22;
    p.titleSize = 26;
    p.paragraphIndent = 2;
    QString title = QStringLiteral("第1章 测试章节标题");
    QString body;
    for (int i = 0; i < 30; ++i)
        body += QStringLiteral("这是第1章的正文内容。这是第1章的正文内容。\n");
    const auto pages = Paginator::paginate(title, body, p, QSizeF(1080, 1780));
    printf("pages=%d\n", int(pages.size()));
    for (int i = 0; i < pages.size() && i < 2; ++i) {
        printf("page %d lines=%d\n", i, int(pages[i].lines.size()));
        for (int j = 0; j < pages[i].lines.size() && j < 3; ++j)
            printf("  [%d] sz=%d h=%.1f  %ls\n", j, pages[i].lines[j].pixelSize,
                   pages[i].lines[j].height,
                   reinterpret_cast<const wchar_t*>(pages[i].lines[j].text.utf16()));
    }
    return pages.empty() ? 1 : 0;
}
