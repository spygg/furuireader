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
    // 统一 UTF-8 输出：Windows 控制台默认代码页会把中文行打乱，
    // 外部脚本就无法用输出去做 QML 渲染宽度的交叉验证。
    QTextStream out(stdout);
    out.setEncoding(QStringConverter::Utf8);
    out << QStringLiteral("pages=%1 textWidth=%2\n")
               .arg(pages.size()).arg(w - p.paddingLeft - p.paddingRight);
    for (int i = 0; i < pages.size(); ++i) {
        out << QStringLiteral("page %1 lines=%2\n")
                   .arg(i).arg(pages[i].lines.size());
        for (const PageLine &l : pages[i].lines) {
            if (dumpAll)
                out << QStringLiteral("  len=%1 | %2\n")
                           .arg(l.text.size(), 2).arg(l.text);
        }
    }
    out.flush();
    return pages.isEmpty() ? 1 : 0;
}
