#pragma once
#include "Types.h"

// 本地 TXT：编码探测 + 目录正则切章（规则沿用 legado 的 txtTocRule 思路）
class LocalBook {
public:
    static QString detectCharset(const QString &path);
    static QString readText(const QString &path, const QString &charset);
    static QVector<Chapter> parseChapters(const QString &filePath, const QString &text);
    // 默认 TXT 目录正则（可在设置中覆盖 localTocRegex）
    static QString defaultTocRegex();
    static QString chapterText(const QString &text, const Chapter &chapter);
    static Book bookFromFile(const QString &path);
};
