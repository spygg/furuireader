#include "LocalBook.h"
#include "Settings.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStringList>
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
#include <QStringConverter>
#else
#include <QTextCodec>
#endif

QString LocalBook::detectCharset(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return QStringLiteral("UTF-8");
    const QByteArray head = f.read(4096);
    if (head.startsWith("\xEF\xBB\xBF"))
        return QStringLiteral("UTF-8");
    const QString utf8 = QString::fromUtf8(head);
    if (!utf8.contains(QChar::ReplacementCharacter))
        return QStringLiteral("UTF-8");
    return QStringLiteral("GB18030");
}

QString LocalBook::readText(const QString &path, const QString &charset)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return QString();
    QByteArray bytes = f.readAll();
    if (bytes.startsWith("\xEF\xBB\xBF"))
        bytes.remove(0, 3);
    QString name = charset.isEmpty() ? detectCharset(path) : charset;
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    const auto enc = QStringDecoder::encodingForName(name.toUtf8());
    QStringDecoder decoder = enc ? QStringDecoder(*enc)
                                 : QStringDecoder(QStringDecoder::Utf8);
    return decoder(bytes);
#else
    QTextCodec *codec = QTextCodec::codecForName(name.toUtf8());
    if (!codec)
        codec = QTextCodec::codecForName("UTF-8");
    return codec->toUnicode(bytes);
#endif
}

QString LocalBook::defaultTocRegex()
{
    return QStringLiteral("^[ \\t\\u3000]{0,4}(?:"
                          "序章|楔子|前言|后记|尾声|终章|番外|"
                          "第\\s{0,4}[\\d\\u3007\\u96f6\\u4e00\\u4e8c\\u4e09\\u56db\\u4e94\\u516d\\u4e03\\u516b\\u4e5d\\u5341\\u767e\\u5343\\u4e07\\u4e24\\u58ec\\u8d30\\u8d40\\u4f0d]+"
                          "\\s{0,4}[\\u7ae0\\u8282\\u56de\\u5377\\u96c6\\u90e8\\u7bc7]"
                          ")[^\\n]{0,40}$");
}

QVector<Chapter> LocalBook::parseChapters(const QString &filePath, const QString &text)
{
    QVector<Chapter> chapters;
    const QString pattern = Settings::string(QStringLiteral("localTocRegex"),
                                             defaultTocRegex());
    QRegularExpression re(pattern);
    if (!re.isValid())
        re.setPattern(QStringLiteral("^第.{1,40}$"));

    int lineStart = 0;
    while (lineStart < text.size()) {
        int lineEnd = text.indexOf(QLatin1Char('\n'), lineStart);
        if (lineEnd < 0)
            lineEnd = text.size();
        const QString line = text.mid(lineStart, lineEnd - lineStart).trimmed();
        if (line.size() <= 40 && re.match(line).hasMatch()) {
            if (chapters.isEmpty() && lineStart > 0) {
                Chapter intro;
                intro.bookUrl = filePath;
                intro.index = 0;
                intro.title = QStringLiteral("开头");
                intro.start = 0;
                intro.end = lineStart;
                intro.url = QStringLiteral("local://0");
                chapters << intro;
            } else if (!chapters.isEmpty()) {
                chapters.last().end = lineStart;
            }
            Chapter c;
            c.bookUrl = filePath;
            c.index = chapters.size();
            c.title = line;
            c.start = lineEnd + 1;
            c.end = text.size();
            c.url = QStringLiteral("local://%1").arg(c.index);
            chapters << c;
        }
        lineStart = lineEnd + 1;
    }
    if (chapters.isEmpty()) {
        Chapter c;
        c.bookUrl = filePath;
        c.index = 0;
        c.title = QFileInfo(filePath).completeBaseName();
        c.start = 0;
        c.end = text.size();
        c.url = QStringLiteral("local://0");
        chapters << c;
    } else {
        chapters.last().end = text.size();
    }
    return chapters;
}

QString LocalBook::chapterText(const QString &text, const Chapter &chapter)
{
    if (chapter.start < 0 || chapter.end > text.size() || chapter.start >= chapter.end)
        return QString();
    return text.mid(static_cast<int>(chapter.start),
                    static_cast<int>(chapter.end - chapter.start)).trimmed();
}

Book LocalBook::bookFromFile(const QString &path)
{
    Book b;
    const QFileInfo fi(path);
    b.url = fi.absoluteFilePath();
    b.origin = QStringLiteral("loc_book");
    b.originName = QStringLiteral("本地");
    b.name = fi.completeBaseName();
    b.author = QStringLiteral("本地导入");
    b.charset = detectCharset(path);
    b.type = 0;
    b.inShelf = true;
    return b;
}

