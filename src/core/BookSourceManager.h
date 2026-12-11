#pragma once
#include "Types.h"

// 兼容 legado 书源 JSON（数组 / 单对象 / JSON Lines / {"bookSources":[...]}）
class BookSourceManager {
public:
    static QVector<BookSource> parse(const QString &text, QString *error = nullptr);
    static QVariantMap normalize(const QVariantMap &in);
};
