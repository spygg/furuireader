#pragma once
#include "Types.h"

// 本地 EPUB：解析 container.xml → OPF → spine，按 spine 生成目录；
// 正文按需从 zip 读取 XHTML 并转为纯文本。对应 legado EpubFile。
class EpubBook {
public:
    static bool isEpub(const QString &path);

    // 读取 OPF 元数据（书名/作者/简介/封面）并生成目录。
    static Book bookFromFile(const QString &path);
    static QVector<Chapter> chapters(const QString &path);

    // chapter.url 形如 "epub:OEBPS/Text/chapter1.xhtml"
    static QString chapterText(const QString &path, const Chapter &chapter);
};
