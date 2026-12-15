#pragma once
// 简繁转换 —— 对应 legado ContentProcessor 的 ChineseUtils.t2s/s2t。
// 基于 OpenCC STCharacters 字级映射（3881 对），繁->简用反向二分查找。
#include <QString>
#include <QVector>
#include <algorithm>
#include "ChineseTable.h"

namespace ChineseConverter {

inline int findStIndex(quint32 code)
{
    int lo = 0, hi = ChineseTable::stCount - 1;
    while (lo <= hi) {
        const int mid = (lo + hi) / 2;
        const quint32 s = ChineseTable::stPairs[mid].s;
        if (s == code)
            return mid;
        if (s < code)
            lo = mid + 1;
        else
            hi = mid - 1;
    }
    return -1;
}

// 简 -> 繁
inline QString s2t(const QString &text)
{
    QString out;
    out.reserve(text.size());
    for (const QChar &ch : text) {
        const int idx = findStIndex(ch.unicode());
        out.append(idx >= 0 ? QChar(ChineseTable::stPairs[idx].t) : ch);
    }
    return out;
}

// 繁 -> 简（对 stPairs 的 t 字段排序视图做二分：表按 s 升序，t 无序，
// 因此直接线性构建时同时维护一个按 t 排序的镜像表成本高；改用哈希思路——
// 3881 项线性扫描太慢，这里用简单静态哈希表）
namespace detail {
struct TEntry { quint32 t; quint32 s; };
// 首次调用时构建（qFatal-free，线程安全由 Q_GLOBAL_STATIC 保证可接受：
// 阅读器仅在 UI 线程调用）
inline const QVector<TEntry> &tSorted()
{
    static QVector<TEntry> table = [] {
        QVector<TEntry> v;
        v.reserve(ChineseTable::stCount);
        for (int i = 0; i < ChineseTable::stCount; ++i)
            v.append({ ChineseTable::stPairs[i].t, ChineseTable::stPairs[i].s });
        std::sort(v.begin(), v.end(), [](const TEntry &a, const TEntry &b) {
            return a.t < b.t;
        });
        return v;
    }();
    return table;
}
} // namespace detail

inline quint32 t2sVariantFallback(quint32 code)
{
    switch (code) {
    case 0x70BA: return 0x4E3A; // 為 -> 为
    case 0x8AAC: return 0x8BF4; // 説 -> 说
    case 0x807C: return 0x542C; // 聼 -> 听
    case 0x9332: return 0x5F55; // 録 -> 录
    case 0x9304: return 0x5F55; // 錄 -> 录
    case 0x88FD: return 0x5236; // 製 -> 制
    case 0x9ED2: return 0x9ED1; // 黒 -> 黑
    case 0x5FB3: return 0x5FB7; // 徳 -> 德
    case 0x8535: return 0x85CF; // 蔵 -> 藏
    case 0x9854: return 0x989C; // 顔 -> 颜
    default: return 0;
    }
}

inline QString t2s(const QString &text)
{
    const auto &table = detail::tSorted();
    QString out;
    out.reserve(text.size());
    for (const QChar &ch : text) {
        const quint32 code = ch.unicode();
        int lo = 0, hi = table.size() - 1, found = -1;
        while (lo <= hi) {
            const int mid = (lo + hi) / 2;
            if (table[mid].t == code) { found = mid; break; }
            if (table[mid].t < code)
                lo = mid + 1;
            else
                hi = mid - 1;
        }
        if (found >= 0) {
            out.append(QChar(table[found].s));
        } else {
            const quint32 fb = t2sVariantFallback(code);
            out.append(fb ? QChar(fb) : ch);
        }
    }
    return out;
}

} // namespace ChineseConverter
