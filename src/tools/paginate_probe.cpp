// 分页排版自检：paginate_probe [正文txt] [宽] [高] [字号] [all]
#include "Paginator.h"
#include <QFile>
#include <QGuiApplication>
#include <QSizeF>
#include <QTextStream>
#include <cstdio>

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    TypesetParams p;
    p.textSize = 22;
    p.titleSize = 26;
    p.paragraphIndent = 2;
    double w = 1080, h = 1780;
    if (argc > 2)
        w = QString::fromLocal8Bit(argv[2]).toDouble();
    if (argc > 3)
        h = QString::fromLocal8Bit(argv[3]).toDouble();
    if (argc > 4)
        p.textSize = QString::fromLocal8Bit(argv[4]).toInt();
    const bool dumpAll = argc > 5;

    QString title = QStringLiteral("第1章 测试章节标题");
    QString body;
    if (argc > 1) {
        QFile f(QString::fromLocal8Bit(argv[1]));
        if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
            printf("open failed\n");
            return 2;
        }
        QTextStream in(&f);
        in.setEncoding(QStringConverter::Utf8);
        body = in.readAll();
        title = body.section(QLatin1Char('\n'), 0, 0).trimmed();
    } else {
        for (int i = 0; i < 30; ++i)
            body += QStringLiteral("这是第1章的正文内容。这是第1章的正文内容。\n");
    }

    const auto pages = Paginator::paginate(title, body, p, QSizeF(w, h));
    printf("pages=%d textWidth=%.0f\n", int(pages.size()), w - p.paddingLeft - p.paddingRight);
    for (int i = 0; i < pages.size(); ++i) {
        printf("page %d lines=%d\n", i, int(pages[i].lines.size()));
        for (const PageLine &l : pages[i].lines) {
            if (dumpAll)
                printf("  len=%2d | %ls\n", int(l.text.size()),
                       reinterpret_cast<const wchar_t *>(l.text.utf16()));
        }
    }
    return pages.isEmpty() ? 1 : 0;
}
