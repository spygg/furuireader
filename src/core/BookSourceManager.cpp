#include "BookSourceManager.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

QVariantMap BookSourceManager::normalize(const QVariantMap &in)
{
    QVariantMap m = in;
    const QString url = m.value(QStringLiteral("bookSourceUrl")).toString();
    if (url.isEmpty())
        return QVariantMap();
    if (m.value(QStringLiteral("bookSourceName")).toString().isEmpty())
        m.insert(QStringLiteral("bookSourceName"), url);
    if (!m.contains(QStringLiteral("enabled")))
        m.insert(QStringLiteral("enabled"), true);
    if (!m.contains(QStringLiteral("bookSourceType")))
        m.insert(QStringLiteral("bookSourceType"), 0);
    return m;
}

QVector<BookSource> BookSourceManager::parse(const QString &text, QString *error)
{
    QVector<BookSource> out;
    const QByteArray ba = text.trimmed().toUtf8();
    QJsonParseError err;
    QJsonDocument doc = QJsonDocument::fromJson(ba, &err);

    QJsonArray arr;
    if (err.error == QJsonParseError::NoError) {
        if (doc.isArray())
            arr = doc.array();
        else if (doc.isObject()) {
            const QJsonObject obj = doc.object();
            if (obj.contains(QStringLiteral("bookSources")) && obj.value(QStringLiteral("bookSources")).isArray())
                arr = obj.value(QStringLiteral("bookSources")).toArray();
            else
                arr.append(obj);
        }
    } else {
        // JSON Lines：逐行解析
        for (const QString &line : text.split(QLatin1Char('\n'))) {
            if (line.trimmed().isEmpty())
                continue;
            const QJsonDocument d = QJsonDocument::fromJson(line.trimmed().toUtf8());
            if (d.isObject())
                arr.append(d.object());
        }
        if (arr.isEmpty() && error)
            *error = err.errorString();
    }

    for (const QJsonValue &v : arr) {
        if (!v.isObject())
            continue;
        const QVariantMap m = normalize(v.toObject().toVariantMap());
        if (!m.isEmpty())
            out.append(BookSource::fromMap(m));
    }
    return out;
}

