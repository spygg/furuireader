#include "ReadConfig.h"
#include "ChineseConverter.h"
#include "Settings.h"
#ifdef Q_OS_ANDROID
#include <QJniObject>
#endif
#include <QColor>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFontDatabase>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QVector>

namespace {
struct Preset {
    const char *name;
    const char *bg;
    const char *text;
    const char *nightBg;
    const char *nightText;
    // 排版参数：legado 每个主题 Config 都带独立排版，切换预设时一并生效。
    // 微信读书取 readConfig.json 原值；预设1-5 在 JSON 里只写了配色，其余沿用
    // legado Config 默认值（textSize 20 / letterSpacing 0.1 / line 12 / 段距 2 /
    // 边距 16-6-6 / 页脚线开）。
    int textSize;
    double letterSpacing;
    int lineSpacingExtra;
    int paragraphSpacing;
    int paragraphIndent;
    int paddingH;
    int paddingT;
    int paddingB;
    bool showHeaderLine;
    bool showFooterLine;
};
// 与 legado app/src/main/assets/defaultData/readConfig.json 完全一致：
// 微信读书（默认浅绿）+ 预设1-5，每个预设都带自己的夜间底色/文字色与排版。
const Preset kPresets[] = {
    { "微信读书", "#C0EDC6", "#0B0B0B", "#000000", "#ADADAD",
      24, 0.0, 10, 6, 2, 22, 5, 4, true, true },
    { "预设1",   "#FFFFFF", "#000000", "#000000", "#FFFFFF",
      20, 0.1, 12, 2, 2, 16, 6, 6, false, true },
    { "预设2",   "#DDC090", "#3E3422", "#3C3F43", "#DCDFE1",
      20, 0.1, 12, 2, 2, 16, 6, 6, false, true },
    { "预设3",   "#C2D8AA", "#596C44", "#3C3F43", "#88C16F",
      20, 0.1, 12, 2, 2, 16, 6, 6, false, true },
    { "预设4",   "#DBB8E2", "#68516C", "#3C3F43", "#F6AEAE",
      20, 0.1, 12, 2, 2, 16, 6, 6, false, true },
    { "预设5",   "#ABCEE0", "#3D4C54", "#3C3F43", "#90BFF5",
      20, 0.1, 12, 2, 2, 16, 6, 6, false, true },
};
const int kPresetCount = int(sizeof(kPresets) / sizeof(kPresets[0]));

// 九宫格默认布局（legado 默认）：
// 上: 上一页 | 上一页 | 下一页    中: 上一页 | 菜单 | 下一页    下: 上一页 | 下一页 | 下一页
QVariantList defaultClickActions()
{
    return QVariantList{ 2, 2, 1, 2, 0, 1, 2, 1, 1 };
}
} // namespace

ReadConfig::ReadConfig(QObject *parent)
    : QObject(parent)
{
    // 全新安装（还没有 readConfig.json）时 load() 会直接返回，九宫格必须在此
    // 先拿到 legado 默认动作，否则 guide/设置面板读到空数组。
    m_clickActions = defaultClickActions();
    load();
    refreshFonts();
    // 字号/行距等滑条在拖动过程中会连续 set，直接落盘既卡又费写；
    // 统一在 changed 后延迟保存，保证退出应用不丢排版设置。
    m_saveTimer.setSingleShot(true);
    m_saveTimer.setInterval(500);
    connect(&m_saveTimer, &QTimer::timeout, this, &ReadConfig::save);
    connect(this, &ReadConfig::changed, this, [this] { m_saveTimer.start(); });
}

TypesetParams ReadConfig::typeset() const
{
    TypesetParams p;
    p.textSize = m_textSize;
    p.titleSize = m_titleSize > 0 ? m_titleSize : m_textSize + 4;
    p.textBold = m_textBold;
    p.letterSpacing = m_letterSpacing;
    p.lineSpacingExtra = m_lineSpacingExtra;
    p.paragraphSpacing = m_paragraphSpacing;
    p.paragraphIndent = m_paragraphIndent;
    p.fontPath = m_fontPath;
    p.paddingLeft = m_paddingH;
    p.paddingRight = m_paddingH;
    p.paddingTop = qMax(m_paddingT, m_showHeaderLine ? 18 : m_paddingT);
    p.paddingBottom = m_paddingB;
    return p;
}

void ReadConfig::setFontPath(const QString &v)
{
    if (v == m_fontPath)
        return;
    m_fontPath = v;
    m_fontName.clear();
    if (!v.isEmpty()) {
        const int id = QFontDatabase::addApplicationFont(v);
        const QStringList fams = QFontDatabase::applicationFontFamilies(id);
        if (!fams.isEmpty())
            m_fontName = fams.first();
    }
    emit changed();
}

void ReadConfig::setThemeName(const QString &v)
{
    if (v == m_themeName)
        return;
    for (int i = 0; i < kPresetCount; ++i) {
        if (v == QLatin1String(kPresets[i].name)) {
            applyPreset(i);
            return;
        }
    }
    m_themeName = v;
    emit changed();
}

void ReadConfig::setNightMode(bool v)
{
    if (v == m_nightMode)
        return;
    m_nightMode = v;
    save();
    emit changed();
}

void ReadConfig::setPageAnim(const QString &v)
{
    if (v == m_pageAnim)
        return;
    m_pageAnim = v;
    emit changed();
}

QVariantList ReadConfig::presets() const
{
    QVariantList list;
    for (int i = 0; i < kPresetCount; ++i)
        list.append(QVariantMap{
            { QStringLiteral("name"), QString::fromUtf8(kPresets[i].name) },
            { QStringLiteral("bg"), QString::fromUtf8(kPresets[i].bg) },
            { QStringLiteral("text"), QString::fromUtf8(kPresets[i].text) },
            { QStringLiteral("nightBg"), QString::fromUtf8(kPresets[i].nightBg) },
            { QStringLiteral("nightText"), QString::fromUtf8(kPresets[i].nightText) },
            { QStringLiteral("textSize"), kPresets[i].textSize } });
    return list;
}

QString ReadConfig::presetBg(int index) const
{
    if (index < 0 || index >= kPresetCount)
        return QStringLiteral("#C0EDC6");
    return QString::fromUtf8(kPresets[index].bg);
}

void ReadConfig::applyPreset(int index)
{
    if (index < 0 || index >= kPresetCount)
        return;
    m_presetIndex = index;
    m_themeName = QString::fromUtf8(kPresets[index].name);
    m_bg = QString::fromUtf8(kPresets[index].bg);
    m_text = QString::fromUtf8(kPresets[index].text);
    m_nightBg = QString::fromUtf8(kPresets[index].nightBg);
    m_nightText = QString::fromUtf8(kPresets[index].nightText);
    // legado 切换样式会连带切到该样式的排版配置
    m_textSize = kPresets[index].textSize;
    m_letterSpacing = kPresets[index].letterSpacing;
    m_lineSpacingExtra = kPresets[index].lineSpacingExtra;
    m_paragraphSpacing = kPresets[index].paragraphSpacing;
    m_paragraphIndent = kPresets[index].paragraphIndent;
    m_paddingH = kPresets[index].paddingH;
    m_paddingT = kPresets[index].paddingT;
    m_paddingB = kPresets[index].paddingB;
    m_showHeaderLine = kPresets[index].showHeaderLine;
    m_showFooterLine = kPresets[index].showFooterLine;
    emit changed();
}

void ReadConfig::setPresetIndex(int v)
{
    applyPreset(v);
    save();
}

int ReadConfig::clickAction(int zone) const
{
    if (zone < 0 || zone >= m_clickActions.size())
        return 0;
    return m_clickActions.at(zone).toInt();
}

void ReadConfig::setClickAction(int zone, int action)
{
    if (zone < 0 || zone >= m_clickActions.size())
        return;
    m_clickActions[zone] = action;
    save();
    emit changed();
}

QVariantList ReadConfig::actionNames() const
{
    return QVariantList{
        QStringLiteral("无动作"), QStringLiteral("菜单"), QStringLiteral("下一页"),
        QStringLiteral("上一页"), QStringLiteral("下一章"), QStringLiteral("上一章"),
        QStringLiteral("朗读上一段"), QStringLiteral("朗读下一段"), QStringLiteral("添加书签"),
        QStringLiteral("编辑正文"), QStringLiteral("替换净化开关"), QStringLiteral("目录"),
        QStringLiteral("全文搜索"), QStringLiteral("自动翻页")
    };
}

void ReadConfig::importFont(const QString &filePath)
{
    const QFileInfo info(filePath);
    if (!info.exists())
        return;
    const QString suffix = info.suffix().toLower();
    if (suffix != QLatin1String("ttf") && suffix != QLatin1String("otf")
        && suffix != QLatin1String("ttc"))
        return;
    QDir().mkpath(Settings::filePath("fonts"));
    const QString dest = Settings::filePath("fonts/") + info.fileName();
    if (QFile::exists(dest) && dest != filePath)
        QFile::remove(dest);
    if (!QFile::copy(filePath, dest))
        return;
    refreshFonts();
    // 立即启用新字体
    for (const QVariant &item : m_fontList) {
        const QVariantMap m = item.toMap();
        if (m.value(QStringLiteral("path")).toString() == dest)
            setFontPath(dest);
    }
    save();
}

void ReadConfig::removeFont(const QString &path)
{
    QFile::remove(path);
    if (m_fontPath == path)
        setFontPath(QString());
    refreshFonts();
    save();
}

QString ReadConfig::convertText(const QString &text) const
{
    switch (m_convertMode) {
    case 1: return ChineseConverter::t2s(text);
    case 2: return ChineseConverter::s2t(text);
    default: return text;
    }
}

void ReadConfig::syncVolumeKeyToJava()
{
#ifdef Q_OS_ANDROID
    // 同步到 FuruiActivity.sVolumeKeyPage（Java 层拦截音量键转发翻页）
    QJniObject::setStaticField(QStringLiteral("cn/furui/reader/FuruiActivity").toUtf8().constData(),
                               QStringLiteral("sVolumeKeyPage").toUtf8().constData(),
                               jboolean(m_volumeKeyPage));
#endif
}

QString ReadConfig::exportTheme() const
{
    QJsonObject root;
    root.insert(QStringLiteral("format"), QStringLiteral("FuruiReaderTheme"));
    root.insert(QStringLiteral("version"), 1);
    root.insert(QStringLiteral("name"), m_themeName);
    root.insert(QStringLiteral("bg"), m_bg);
    root.insert(QStringLiteral("text"), m_text);
    root.insert(QStringLiteral("nightBg"), m_nightBg);
    root.insert(QStringLiteral("nightText"), m_nightText);
    root.insert(QStringLiteral("textSize"), m_textSize);
    root.insert(QStringLiteral("titleSize"), m_titleSize);
    root.insert(QStringLiteral("textBold"), m_textBold);
    root.insert(QStringLiteral("letterSpacing"), m_letterSpacing);
    root.insert(QStringLiteral("lineSpacingExtra"), m_lineSpacingExtra);
    root.insert(QStringLiteral("paragraphSpacing"), m_paragraphSpacing);
    root.insert(QStringLiteral("paragraphIndent"), m_paragraphIndent);
    root.insert(QStringLiteral("paddingH"), m_paddingH);
    root.insert(QStringLiteral("paddingB"), m_paddingB);
    root.insert(QStringLiteral("paddingT"), m_paddingT);
    return QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Indented));
}

bool ReadConfig::importTheme(const QString &json)
{
    const QJsonDocument doc = QJsonDocument::fromJson(json.trimmed().toUtf8());
    if (!doc.isObject())
        return false;
    const QJsonObject root = doc.object();
    auto colorAt = [&root](const char *key) {
        const QString c = root.value(QLatin1String(key)).toString().trimmed();
        return QColor(c).isValid() ? c : QString();
    };
    const QString bg = colorAt("bg");
    const QString fg = colorAt("text");
    // 至少要有完整的日间配色，避免导入半截 JSON 后正文变透明/不可读。
    if (bg.isEmpty() || fg.isEmpty())
        return false;
    m_bg = bg;
    m_text = fg;
    const QString nightBg = colorAt("nightBg");
    const QString nightText = colorAt("nightText");
    if (!nightBg.isEmpty())
        m_nightBg = nightBg;
    if (!nightText.isEmpty())
        m_nightText = nightText;
    const QString name = root.value(QStringLiteral("name")).toString().trimmed();
    if (!name.isEmpty())
        m_themeName = name;

    auto intAt = [&root](const char *key, int current, int lo, int hi) {
        const QJsonValue v = root.value(QLatin1String(key));
        return v.isDouble() ? qBound(lo, v.toInt(), hi) : current;
    };
    m_textSize = intAt("textSize", m_textSize, 12, 60);
    m_titleSize = intAt("titleSize", m_titleSize, 0, 80);
    m_textBold = intAt("textBold", m_textBold, 0, 2);
    if (root.value(QStringLiteral("letterSpacing")).isDouble())
        m_letterSpacing = qBound(0.0, root.value(QStringLiteral("letterSpacing")).toDouble(), 10.0);
    m_lineSpacingExtra = intAt("lineSpacingExtra", m_lineSpacingExtra, 0, 100);
    m_paragraphSpacing = intAt("paragraphSpacing", m_paragraphSpacing, 0, 100);
    m_paragraphIndent = intAt("paragraphIndent", m_paragraphIndent, 0, 4);
    m_paddingH = intAt("paddingH", m_paddingH, 0, 120);
    m_paddingB = intAt("paddingB", m_paddingB, 0, 120);
    m_paddingT = intAt("paddingT", m_paddingT, 0, 120);

    save();
    emit changed();
    return true;
}

bool ReadConfig::importThemeFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return false;
    return importTheme(QString::fromUtf8(file.readAll()));
}

QString ReadConfig::normalizeBackgroundImage(const QString &url)
{
    if (url.isEmpty())
        return QString();
    if (url.startsWith(QStringLiteral("content://"))) {
        // Android SAF 选择器返回 content://，QML Image 读不了 —— Java 层复制到应用 files 目录
#ifdef Q_OS_ANDROID
        QJniObject jurl = QJniObject::fromString(url);
        QJniObject res = QJniObject::callStaticObjectMethod(
            QStringLiteral("cn/furui/reader/FuruiActivity").toUtf8().constData(),
            "copyUriToApp",
            "(Ljava/lang/String;)Ljava/lang/String;",
            jurl.object<jstring>());
        return res.isValid() ? res.toString() : QString();
#else
        return QString();
#endif
    }
    QString u = url;
    u.remove(QStringLiteral("file:///"));
    u.remove(QStringLiteral("file://"));
    return u;
}

void ReadConfig::refreshFonts()
{
    QVariantList list;
    QDir dir(Settings::filePath("fonts"));
    const auto entries = dir.entryInfoList({ "*.ttf", "*.otf", "*.ttc" }, QDir::Files);
    for (const QFileInfo &fi : entries) {
        const int id = QFontDatabase::addApplicationFont(fi.absoluteFilePath());
        const QStringList fams = QFontDatabase::applicationFontFamilies(id);
        list.append(QVariantMap{
            { QStringLiteral("name"), fams.isEmpty() ? fi.baseName() : fams.first() },
            { QStringLiteral("path"), fi.absoluteFilePath() } });
    }
    m_fontList = list;
    emit changed();
}

void ReadConfig::save()
{
    QJsonObject root;
    root.insert("textSize", m_textSize);
    root.insert("titleSize", m_titleSize);
    root.insert("textBold", m_textBold);
    root.insert("letterSpacing", m_letterSpacing);
    root.insert("lineSpacingExtra", m_lineSpacingExtra);
    root.insert("paragraphSpacing", m_paragraphSpacing);
    root.insert("paragraphIndent", m_paragraphIndent);
    root.insert("fontPath", m_fontPath);
    root.insert("bg", m_bg);
    root.insert("text", m_text);
    root.insert("themeName", m_themeName);
    root.insert("pageAnim", m_pageAnim);
    root.insert("paddingH", m_paddingH);
    root.insert("paddingB", m_paddingB);
    root.insert("paddingT", m_paddingT);
    root.insert("showHeaderLine", m_showHeaderLine);
    root.insert("showFooterLine", m_showFooterLine);
    root.insert("showFooterTime", m_showFooterTime);
    root.insert("showFooterBattery", m_showFooterBattery);
    root.insert("showFooterChapterName", m_showFooterChapterName);
    root.insert("showFooterProgress", m_showFooterProgress);
    root.insert("volumeKeyPage", m_volumeKeyPage);
    root.insert("clickTurnPage", m_clickTurnPage);
    root.insert("autoReadSpeed", m_autoReadSpeed);
    root.insert("convertMode", m_convertMode);
    root.insert("bgImage", m_bgImage);
    root.insert("presetIndex", m_presetIndex);
    root.insert("nightBg", m_nightBg);
    root.insert("nightText", m_nightText);
    root.insert("guideShown", m_guideShown);
    root.insert("fullScreen", m_fullScreen);
    root.insert("immersive", m_immersive);
    root.insert("keepLight", m_keepLight);
    root.insert("screenOrientation", m_screenOrientation);
    root.insert("nightMode", m_nightMode);
    root.insert("readConfigVersion", 6);
    QJsonArray actions;
    for (const QVariant &v : m_clickActions)
        actions.append(v.toInt());
    root.insert("clickActions", actions);
    QFile file(Settings::filePath("readConfig.json"));
    if (file.open(QIODevice::WriteOnly))
        file.write(QJsonDocument(root).toJson());
}

void ReadConfig::load()
{
    QFile file(Settings::filePath("readConfig.json"));
    if (!file.open(QIODevice::ReadOnly))
        return;
    const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
    m_textSize = root.value("textSize").toInt(24);
    m_titleSize = root.value("titleSize").toInt(0);
    m_textBold = root.value("textBold").toInt(0);
    m_letterSpacing = root.value("letterSpacing").toDouble(0.0);
    m_lineSpacingExtra = root.value("lineSpacingExtra").toInt(10);
    m_paragraphSpacing = root.value("paragraphSpacing").toInt(6);
    m_paragraphIndent = root.value("paragraphIndent").toInt(2);
    m_fontPath = root.value("fontPath").toString();
    m_bg = root.value("bg").toString("#C0EDC6");
    m_text = root.value("text").toString("#0B0B0B");
    m_nightBg = root.value("nightBg").toString("#000000");
    m_nightText = root.value("nightText").toString("#ADADAD");
    m_themeName = root.value("themeName").toString("微信读书");
    // v1 的默认主题叫「微信读书白」，对应白底；迁移到新色板时落到「预设1」。
    const int configVersion = root.value("readConfigVersion").toInt(1);
    if (configVersion < 2) {
        if (m_themeName == QStringLiteral("微信读书白")) {
            m_themeName = QStringLiteral("预设1");
            m_bg = QStringLiteral("#FFFFFF");
            m_text = QStringLiteral("#000000");
            m_nightBg = QStringLiteral("#000000");
            m_nightText = QStringLiteral("#FFFFFF");
        } else if (m_themeName == QStringLiteral("微信读书")) {
            m_bg = QStringLiteral("#C0EDC6");
            m_text = QStringLiteral("#0B0B0B");
            m_nightBg = QStringLiteral("#000000");
            m_nightText = QStringLiteral("#ADADAD");
        }
    }
    m_pageAnim = root.value("pageAnim").toString("cover");
    m_paddingH = root.value("paddingH").toInt(22);
    m_paddingB = root.value("paddingB").toInt(4);
    m_paddingT = root.value("paddingT").toInt(5);
    // v1/v2 的旧默认上下边距为 32；旧配置中仍为 32 的值收窄到 24。
    if (configVersion < 3) {
        if (m_paddingT == 32)
            m_paddingT = 24;
        if (m_paddingB == 32)
            m_paddingB = 24;
    }
    // v4：收窄默认上下边距（上 24→12，下 24→16），仅迁移仍是旧默认值的配置。
    if (configVersion < 4) {
        if (m_paddingT == 24)
            m_paddingT = 12;
        if (m_paddingB == 24)
            m_paddingB = 16;
    }
    // v5：顶部默认留白再收窄到 0（有页眉时仍由页眉高度保底）。
    if (configVersion < 5 && m_paddingT == 12)
        m_paddingT = 0;
    m_showHeaderLine = root.value("showHeaderLine").toBool(true);
    m_showFooterLine = root.value("showFooterLine").toBool(true);
    // v6：默认排版对齐 legado 微信读书预设（24 号 / 字距 0 / 行距 10 / 边距 22-5-4 /
    // 页眉页脚线开）。只迁移仍然停留在旧默认组合的配置，用户自定义过的保持不动；
    // 之后点击主题预设圆块也会按 legado 各样式的排版值切换。
    if (configVersion < 6
        && m_textSize == 20 && qAbs(m_letterSpacing - 0.1) < 1e-6
        && m_lineSpacingExtra == 12 && m_paragraphSpacing == 6 && m_paragraphIndent == 2
        && m_paddingH == 16 && m_paddingT == 0 && m_paddingB == 6
        && !m_showHeaderLine && !m_showFooterLine) {
        m_textSize = kPresets[0].textSize;
        m_letterSpacing = kPresets[0].letterSpacing;
        m_lineSpacingExtra = kPresets[0].lineSpacingExtra;
        m_paragraphSpacing = kPresets[0].paragraphSpacing;
        m_paragraphIndent = kPresets[0].paragraphIndent;
        m_paddingH = kPresets[0].paddingH;
        m_paddingT = kPresets[0].paddingT;
        m_paddingB = kPresets[0].paddingB;
        m_showHeaderLine = kPresets[0].showHeaderLine;
        m_showFooterLine = kPresets[0].showFooterLine;
    }
    m_showFooterTime = root.value("showFooterTime").toBool(true);
    m_showFooterBattery = root.value("showFooterBattery").toBool(false);
    m_showFooterChapterName = root.value("showFooterChapterName").toBool(true);
    m_showFooterProgress = root.value("showFooterProgress").toBool(true);
    m_volumeKeyPage = root.value("volumeKeyPage").toBool(true);
    m_clickTurnPage = root.value("clickTurnPage").toBool(true);
    m_autoReadSpeed = root.value("autoReadSpeed").toInt(10);
    m_convertMode = root.value("convertMode").toInt(0);
    m_bgImage = root.value("bgImage").toString();
    if (m_bgImage.startsWith(QStringLiteral("content://")))
        m_bgImage.clear();   // 旧版本误存的 content URI 无法被 Image 加载，直接清除
    m_presetIndex = root.value("presetIndex").toInt(0);
    if (configVersion < 2 && m_themeName == QStringLiteral("预设1"))
        m_presetIndex = 1;
    m_guideShown = root.value("guideShown").toBool(false);
    m_fullScreen = root.value("fullScreen").toBool(true);
    m_immersive = root.value("immersive").toBool(false);
    m_keepLight = qBound(0, root.value("keepLight").toInt(0), 4);
    m_screenOrientation = qBound(0, root.value("screenOrientation").toInt(0), 4);
    m_nightMode = root.value("nightMode").toBool(false);
    m_clickActions = defaultClickActions();
    if (root.contains("clickActions")) {
        const QJsonArray arr = root.value("clickActions").toArray();
        if (arr.size() == 9) {
            QVariantList actions;
            for (const QJsonValue &v : arr)
                actions.append(v.toInt());
            m_clickActions = actions;
        }
    }
    if (!m_fontPath.isEmpty()) {
        const int id = QFontDatabase::addApplicationFont(m_fontPath);
        const QStringList fams = QFontDatabase::applicationFontFamilies(id);
        if (!fams.isEmpty())
            m_fontName = fams.first();
    }
    syncVolumeKeyToJava();
}
