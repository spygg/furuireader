#include "EpubBook.h"
#include "RuleEngine.h"
#include "Settings.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QRegularExpression>
#include <QUrl>
#include <QXmlStreamReader>
#include <QtGlobal>

#include <private/qzipreader_p.h>

namespace {

struct ManifestItem {
    QString href;
    QString mediaType;
    QString properties;
};

struct Package {
    QString opfPath;
    QString opfDir;
    QString title;
    QString author;
    QString intro;
    QString coverHref;
    QString navHref;
    QString ncxHref;
    QHash<QString, ManifestItem> manifest;   // id -> item
    QVector<QString> spine;                  // manifest id，按阅读顺序
};

QString normalizeZipPath(const QString &baseDir, const QString &href)
{
    QString h = href.trimmed();
    const int hash = h.indexOf(QLatin1Char('#'));
    if (hash >= 0)
        h.truncate(hash);
    const int query = h.indexOf(QLatin1Char('?'));
    if (query >= 0)
        h.truncate(query);
    h = QUrl::fromPercentEncoding(h.toUtf8());
    QString path = baseDir.isEmpty() ? h : baseDir + QLatin1Char('/') + h;
    QStringList out;
    const QStringList parts = path.split(QLatin1Char('/'));
    for (const QString &part : parts) {
        if (part.isEmpty() || part == QLatin1String("."))
            continue;
        if (part == QLatin1String("..")) {
            if (!out.isEmpty())
                out.removeLast();
            continue;
        }
        out.append(part);
    }
    return out.join(QLatin1Char('/'));
}

QString dirOf(const QString &path)
{
    const int slash = path.lastIndexOf(QLatin1Char('/'));
    return slash >= 0 ? path.left(slash) : QString();
}

QString fileStem(const QString &path)
{
    QString name = path.section(QLatin1Char('/'), -1);
    const int dot = name.lastIndexOf(QLatin1Char('.'));
    if (dot > 0)
        name.truncate(dot);
    return name;
}

void parseNcx(const QString &xml, const QString &baseDir, QHash<QString, QString> *titles)
{
    QXmlStreamReader r(xml);
    bool inNavPoint = false;
    bool inLabel = false;
    int depth = 0;
    QString label;
    QString src;
    while (!r.atEnd()) {
        r.readNext();
        if (r.isStartElement()) {
            const auto name = r.name();
            if (name == QLatin1String("navPoint")) {
                ++depth;
                if (depth == 1) {
                    label.clear();
                    src.clear();
                }
                inNavPoint = true;
            } else if (name == QLatin1String("navLabel")) {
                inLabel = true;
            } else if (name == QLatin1String("content") && inNavPoint) {
                src = r.attributes().value(QLatin1String("src")).toString();
            }
        } else if (r.isEndElement()) {
            const auto name = r.name();
            if (name == QLatin1String("navLabel")) {
                inLabel = false;
            } else if (name == QLatin1String("navPoint") && inNavPoint && depth > 0) {
                if (!src.isEmpty()) {
                    const QString path = normalizeZipPath(baseDir, src);
                    const QString t = label.simplified();
                    if (!path.isEmpty() && !t.isEmpty() && !titles->contains(path))
                        titles->insert(path, t);
                }
                --depth;
                if (depth == 0)
                    inNavPoint = false;
            }
        } else if (r.isCharacters() && inLabel) {
            label += r.text().toString();
        }
    }
}

void parseNavDocument(const QString &xml, const QString &baseDir,
                      QHash<QString, QString> *titles)
{
    QXmlStreamReader r(xml);
    bool inAnchor = false;
    QString href;
    QString text;
    while (!r.atEnd()) {
        r.readNext();
        if (r.isStartElement()) {
            if (r.name() == QLatin1String("a")) {
                href = r.attributes().value(QLatin1String("href")).toString();
                text.clear();
                inAnchor = true;
            }
        } else if (r.isEndElement()) {
            if (r.name() == QLatin1String("a") && inAnchor) {
                const QString path = normalizeZipPath(baseDir, href);
                const QString t = text.simplified();
                if (!path.isEmpty() && !t.isEmpty() && !titles->contains(path))
                    titles->insert(path, t);
                inAnchor = false;
            }
        } else if (r.isCharacters() && inAnchor) {
            text += r.text().toString();
        }
    }
}

Package readPackage(const QString &path)
{
    Package pkg;
    QZipReader zip(path);
    if (!zip.isReadable())
        return pkg;

    // 1) META-INF/container.xml 指向 OPF
    const QByteArray container = zip.fileData(QStringLiteral("META-INF/container.xml"));
    if (!container.isEmpty()) {
        QXmlStreamReader r(container);
        while (!r.atEnd()) {
            r.readNext();
            if (r.isStartElement() && r.name() == QLatin1String("rootfile")) {
                pkg.opfPath = r.attributes().value(QLatin1String("full-path")).toString();
                if (!pkg.opfPath.isEmpty())
                    break;
            }
        }
    }
    if (pkg.opfPath.isEmpty()) {
        // 容错：极少数 epub 的 container 路径大小写不一致，退化为扫描第一个 .opf
        const auto files = zip.fileInfoList();
        for (const QZipReader::FileInfo &fi : files) {
            if (fi.isFile && fi.filePath.endsWith(QLatin1String(".opf"), Qt::CaseInsensitive)) {
                pkg.opfPath = fi.filePath;
                break;
            }
        }
    }
    if (pkg.opfPath.isEmpty())
        return pkg;
    pkg.opfDir = dirOf(pkg.opfPath);

    pkg.manifest.clear();
    pkg.spine.clear();
    QString coverId;
    QString spineTocId;
    const QByteArray opf = zip.fileData(pkg.opfPath);
    if (opf.isEmpty())
        return pkg;

    QXmlStreamReader r(opf);
    while (!r.atEnd()) {
        r.readNext();
        if (!r.isStartElement())
            continue;
        const auto name = r.name();
        const QXmlStreamAttributes attrs = r.attributes();
        if (name == QLatin1String("item")) {
            const QString id = attrs.value(QLatin1String("id")).toString();
            ManifestItem item;
            item.href = attrs.value(QLatin1String("href")).toString();
            item.mediaType = attrs.value(QLatin1String("media-type")).toString();
            item.properties = attrs.value(QLatin1String("properties")).toString();
            if (!id.isEmpty())
                pkg.manifest.insert(id, item);
            if (item.properties.contains(QLatin1String("cover-image")))
                pkg.coverHref = item.href;
            if (item.properties.contains(QLatin1String("nav")))
                pkg.navHref = item.href;
            if (item.mediaType == QLatin1String("application/x-dtbncx+xml"))
                pkg.ncxHref = item.href;
        } else if (name == QLatin1String("itemref")) {
            const QString idref = attrs.value(QLatin1String("idref")).toString();
            if (!idref.isEmpty())
                pkg.spine.append(idref);
        } else if (name == QLatin1String("spine")) {
            const QString toc = attrs.value(QLatin1String("toc")).toString();
            if (!toc.isEmpty())
                spineTocId = toc;
        } else if (name == QLatin1String("meta")) {
            if (attrs.value(QLatin1String("name")) == QLatin1String("cover"))
                coverId = attrs.value(QLatin1String("content")).toString();
        } else if (name == QLatin1String("title")) {
            if (pkg.title.isEmpty())
                pkg.title = r.readElementText().simplified();
        } else if (name == QLatin1String("creator")) {
            if (pkg.author.isEmpty())
                pkg.author = r.readElementText().simplified();
        } else if (name == QLatin1String("description")) {
            if (pkg.intro.isEmpty())
                pkg.intro = r.readElementText().simplified();
        }
    }
    if (pkg.ncxHref.isEmpty() && !spineTocId.isEmpty()) {
        const auto it = pkg.manifest.constFind(spineTocId);
        if (it != pkg.manifest.constEnd())
            pkg.ncxHref = it->href;
    }
    if (pkg.coverHref.isEmpty() && !coverId.isEmpty()) {
        const auto it = pkg.manifest.constFind(coverId);
        if (it != pkg.manifest.constEnd())
            pkg.coverHref = it->href;
    }
    if (pkg.coverHref.isEmpty()) {
        // 兜底：manifest 里第一个名为 cover 的图片
        for (auto it = pkg.manifest.constBegin(); it != pkg.manifest.constEnd(); ++it) {
            if (it->mediaType.startsWith(QLatin1String("image/"))
                && (it.key().contains(QLatin1String("cover"), Qt::CaseInsensitive)
                    || it->href.contains(QLatin1String("cover"), Qt::CaseInsensitive))) {
                pkg.coverHref = it->href;
                break;
            }
        }
    }
    return pkg;
}

QHash<QString, QString> readTitles(QZipReader *zip, const Package &pkg)
{
    QHash<QString, QString> titles;
    if (!pkg.ncxHref.isEmpty()) {
        const QString path = normalizeZipPath(pkg.opfDir, pkg.ncxHref);
        const QByteArray data = zip->fileData(path);
        if (!data.isEmpty())
            parseNcx(QString::fromUtf8(data), dirOf(path), &titles);
    }
    if (!pkg.navHref.isEmpty()) {
        const QString path = normalizeZipPath(pkg.opfDir, pkg.navHref);
        const QByteArray data = zip->fileData(path);
        if (!data.isEmpty())
            parseNavDocument(QString::fromUtf8(data), dirOf(path), &titles);
    }
    return titles;
}

QString extractCover(QZipReader *zip, const Package &pkg, const QString &bookPath)
{
    if (pkg.coverHref.isEmpty())
        return QString();
    const QString entry = normalizeZipPath(pkg.opfDir, pkg.coverHref);
    const QByteArray data = zip->fileData(entry);
    if (data.isEmpty())
        return QString();

    QString suffix = QFileInfo(entry).suffix().toLower();
    if (suffix.isEmpty())
        suffix = QStringLiteral("jpg");
    const QString dir = Settings::filePath(QStringLiteral("covers"));
    QDir().mkpath(dir);
    const QString dest = dir + QLatin1Char('/')
        + QString::number(qHash(bookPath), 16) + QLatin1Char('.') + suffix;
    QFile f(dest);
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate) && f.write(data) == data.size())
        return dest;
    return QString();
}

QString decodeEntities(QString s)
{
    static const QRegularExpression hexRe(QStringLiteral("&#x([0-9a-fA-F]+);"));
    QString out;
    int last = 0;
    auto it = hexRe.globalMatch(s);
    while (it.hasNext()) {
        const auto m = it.next();
        out += s.mid(last, m.capturedStart() - last);
        bool ok = false;
        const uint code = m.captured(1).toUInt(&ok, 16);
        if (ok && code > 0 && code < 0x110000) {
            const char32_t cp = char32_t(code);
            out += QString::fromUcs4(&cp, 1);
        } else {
            out += m.captured(0);
        }
        last = m.capturedEnd();
    }
    out += s.mid(last);
    out.replace(QLatin1String("&apos;"), QStringLiteral("'"));
    out.replace(QLatin1String("&mdash;"), QStringLiteral("—"));
    out.replace(QLatin1String("&ndash;"), QStringLiteral("–"));
    out.replace(QLatin1String("&hellip;"), QStringLiteral("…"));
    out.replace(QLatin1String("&ldquo;"), QStringLiteral("“"));
    out.replace(QLatin1String("&rdquo;"), QStringLiteral("”"));
    out.replace(QLatin1String("&lsquo;"), QStringLiteral("‘"));
    out.replace(QLatin1String("&rsquo;"), QStringLiteral("’"));
    return out;
}

} // namespace

bool EpubBook::isEpub(const QString &path)
{
    return QFileInfo(path).suffix().compare(QLatin1String("epub"), Qt::CaseInsensitive) == 0;
}

Book EpubBook::bookFromFile(const QString &path)
{
    Book book;
    book.url = path;
    book.origin = QStringLiteral("loc_book");
    book.originName = QStringLiteral("本地导入");
    book.charset = QStringLiteral("utf-8");
    book.kind = QStringLiteral("epub");
    book.canUpdate = false;
    book.type = 0;
    book.name = QFileInfo(path).completeBaseName();
    book.intro = QStringLiteral("本地 EPUB");

    QZipReader zip(path);
    if (!zip.isReadable())
        return book;
    const Package pkg = readPackage(path);
    if (!pkg.title.isEmpty())
        book.name = pkg.title;
    book.author = pkg.author;
    if (!pkg.intro.isEmpty())
        book.intro = pkg.intro;
    book.coverUrl = extractCover(&zip, pkg, path);
    book.totalChapterNum = chapters(path).size();
    return book;
}

QVector<Chapter> EpubBook::chapters(const QString &path)
{
    QVector<Chapter> out;
    QZipReader zip(path);
    if (!zip.isReadable())
        return out;
    const Package pkg = readPackage(path);
    if (pkg.spine.isEmpty())
        return out;
    const QHash<QString, QString> titles = readTitles(&zip, pkg);

    int index = 0;
    for (const QString &id : pkg.spine) {
        const auto it = pkg.manifest.constFind(id);
        if (it == pkg.manifest.constEnd())
            continue;
        const QString href = normalizeZipPath(pkg.opfDir, it->href);
        if (href.isEmpty())
            continue;
        Chapter c;
        c.bookUrl = path;
        c.index = index++;
        c.url = QStringLiteral("epub:") + href;
        c.baseUrl = href;
        c.title = titles.value(href);
        if (c.title.isEmpty())
            c.title = fileStem(href);
        if (c.title.isEmpty())
            c.title = QStringLiteral("第 %1 章").arg(c.index + 1);
        out.append(c);
    }
    return out;
}

QString EpubBook::chapterText(const QString &path, const Chapter &chapter)
{
    QString entry = chapter.url;
    if (entry.startsWith(QLatin1String("epub:")))
        entry = entry.mid(5);
    if (entry.isEmpty())
        entry = chapter.baseUrl;
    if (entry.isEmpty())
        return QString();

    QZipReader zip(path);
    if (!zip.isReadable())
        return QString();
    const QByteArray data = zip.fileData(entry);
    if (data.isEmpty())
        return QString();

    QString html = QString::fromUtf8(data);
    // head 里还有 <title>，留着会被 htmlToText 当成正文首段。
    static const QRegularExpression headRe(
        QStringLiteral("<head\\b[^>]*>.*?</head>"),
        QRegularExpression::CaseInsensitiveOption
            | QRegularExpression::DotMatchesEverythingOption);
    html.remove(headRe);
    QString text = RuleEngine::htmlToText(html);
    text = decodeEntities(text);
    text = RuleEngine::mergeSoftLines(text);
    return text.trimmed();
}
