// 本地 EPUB 解析探针：打印元数据、目录与正文预览。
// 用法：EpubProbe <book.epub>
#include "EpubBook.h"

#include <QCoreApplication>
#include <QVector>
#include <cstdio>

static void say(const QString &line)
{
    fprintf(stdout, "%s\n", qPrintable(line));
    fflush(stdout);
}

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    if (argc < 2) {
        say(QStringLiteral("用法: EpubProbe <book.epub>"));
        return 2;
    }
    const QString path = QString::fromLocal8Bit(argv[1]);
    if (!EpubBook::isEpub(path)) {
        say(QStringLiteral("不是 EPUB 文件"));
        return 3;
    }
    const Book book = EpubBook::bookFromFile(path);
    say(QStringLiteral("书名: %1").arg(book.name));
    say(QStringLiteral("作者: %1").arg(book.author));
    say(QStringLiteral("封面: %1").arg(book.coverUrl));
    say(QStringLiteral("简介: %1").arg(book.intro.left(120)));

    const QVector<Chapter> chapters = EpubBook::chapters(path);
    say(QStringLiteral("目录: %1 章").arg(chapters.size()));
    for (int i = 0; i < qMin(5, chapters.size()); ++i) {
        const Chapter &c = chapters.at(i);
        const QString text = EpubBook::chapterText(path, c);
        say(QStringLiteral("  [%1] %2 | %3 字 | %4")
                .arg(c.index)
                .arg(c.title)
                .arg(text.size())
                .arg(text.left(60).simplified()));
    }
    return 0;
}
