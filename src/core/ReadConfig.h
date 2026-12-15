#pragma once
// 阅读排版/主题配置 —— 对应 legado ReadBookConfig。
// · 多套预设（微信读书浅绿 / 预设1-5，各自含日间与夜间配色），圆块一键切换
// · 字号/字距/行距/段距/缩进/字重/字体/边距
// · 九宫格点击区域、音量键翻页、自动翻页速度
// 持久化为 dataDir/readConfig.json。
#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>
#include "Paginator.h"

class QSettings;

class ReadConfig : public QObject {
    Q_OBJECT
    // 当前生效排版参数（QML 直接绑定）
    Q_PROPERTY(int textSize READ textSize WRITE setTextSize NOTIFY changed)
    Q_PROPERTY(int titleSize READ titleSize WRITE setTitleSize NOTIFY changed)
    Q_PROPERTY(int textBold READ textBold WRITE setTextBold NOTIFY changed)   // 0中 1粗 2细
    Q_PROPERTY(double letterSpacing READ letterSpacing WRITE setLetterSpacing NOTIFY changed)
    Q_PROPERTY(int lineSpacingExtra READ lineSpacingExtra WRITE setLineSpacingExtra NOTIFY changed)
    Q_PROPERTY(int paragraphSpacing READ paragraphSpacing WRITE setParagraphSpacing NOTIFY changed)
    Q_PROPERTY(int paragraphIndent READ paragraphIndent WRITE setParagraphIndent NOTIFY changed)
    Q_PROPERTY(QString fontPath READ fontPath WRITE setFontPath NOTIFY changed)
    Q_PROPERTY(QString fontName READ fontName NOTIFY changed)
    Q_PROPERTY(QString bgColor READ bgColor NOTIFY changed)
    Q_PROPERTY(QString textColor READ textColor NOTIFY changed)
    Q_PROPERTY(QString bgImage READ bgImage WRITE setBgImage NOTIFY changed)
    Q_PROPERTY(QString themeName READ themeName WRITE setThemeName NOTIFY changed)
    Q_PROPERTY(bool nightMode READ nightMode WRITE setNightMode NOTIFY changed)
    Q_PROPERTY(QString pageAnim READ pageAnim WRITE setPageAnim NOTIFY changed) // cover/slide/simulate/scroll/none
    Q_PROPERTY(int paddingH READ paddingH WRITE setPaddingH NOTIFY changed)
    Q_PROPERTY(int paddingB READ paddingB WRITE setPaddingB NOTIFY changed)
    Q_PROPERTY(int paddingT READ paddingT WRITE setPaddingT NOTIFY changed)
    Q_PROPERTY(bool showHeaderLine READ showHeaderLine WRITE setShowHeaderLine NOTIFY changed)
    Q_PROPERTY(bool showFooterLine READ showFooterLine WRITE setShowFooterLine NOTIFY changed)
    Q_PROPERTY(bool showFooterTime READ showFooterTime WRITE setShowFooterTime NOTIFY changed)
    Q_PROPERTY(bool showFooterBattery READ showFooterBattery WRITE setShowFooterBattery NOTIFY changed)
    Q_PROPERTY(bool showFooterChapterName READ showFooterChapterName WRITE setShowFooterChapterName NOTIFY changed)
    Q_PROPERTY(bool showFooterProgress READ showFooterProgress WRITE setShowFooterProgress NOTIFY changed)
    Q_PROPERTY(bool volumeKeyPage READ volumeKeyPage WRITE setVolumeKeyPage NOTIFY changed)
    Q_PROPERTY(bool clickTurnPage READ clickTurnPage WRITE setClickTurnPage NOTIFY changed)
    Q_PROPERTY(int autoReadSpeed READ autoReadSpeed WRITE setAutoReadSpeed NOTIFY changed)
    Q_PROPERTY(int convertMode READ convertMode WRITE setConvertMode NOTIFY changed) // 0关 1繁->简 2简->繁
    Q_PROPERTY(QVariantList clickActions READ clickActions WRITE setClickActions NOTIFY changed)
    Q_PROPERTY(QVariantList presets READ presets NOTIFY changed)
    Q_PROPERTY(int presetIndex READ presetIndex WRITE setPresetIndex NOTIFY changed)
    Q_PROPERTY(QVariantList fontList READ fontList NOTIFY changed)
    Q_PROPERTY(bool guideShown READ guideShown WRITE setGuideShown NOTIFY changed)
    Q_PROPERTY(bool fullScreen READ fullScreen WRITE setFullScreen NOTIFY changed)
    Q_PROPERTY(bool immersive READ immersive WRITE setImmersive NOTIFY changed)
    // 阅读时保持亮屏：0 默认 / 1 分钟 / 2 分钟 / 3 分钟 / 4 常亮（对应 legado keep_light）
    Q_PROPERTY(int keepLight READ keepLight WRITE setKeepLight NOTIFY changed)
    // 阅读时屏幕方向：0 跟随系统 / 1 竖屏 / 2 横屏 / 3 自动旋转 / 4 反向竖屏
    Q_PROPERTY(int screenOrientation READ screenOrientation WRITE setScreenOrientation NOTIFY changed)

public:
    explicit ReadConfig(QObject *parent = nullptr);

    TypesetParams typeset() const;

    int textSize() const { return m_textSize; }
    void setTextSize(int v) { if (v != m_textSize) { m_textSize = v; emit changed(); } }
    int titleSize() const { return m_titleSize; }
    void setTitleSize(int v) { if (v != m_titleSize) { m_titleSize = v; emit changed(); } }
    int textBold() const { return m_textBold; }
    void setTextBold(int v) { if (v != m_textBold) { m_textBold = v; emit changed(); } }
    double letterSpacing() const { return m_letterSpacing; }
    void setLetterSpacing(double v) { if (v != m_letterSpacing) { m_letterSpacing = v; emit changed(); } }
    int lineSpacingExtra() const { return m_lineSpacingExtra; }
    void setLineSpacingExtra(int v) { if (v != m_lineSpacingExtra) { m_lineSpacingExtra = v; emit changed(); } }
    int paragraphSpacing() const { return m_paragraphSpacing; }
    void setParagraphSpacing(int v) { if (v != m_paragraphSpacing) { m_paragraphSpacing = v; emit changed(); } }
    int paragraphIndent() const { return m_paragraphIndent; }
    void setParagraphIndent(int v) { if (v != m_paragraphIndent) { m_paragraphIndent = v; emit changed(); } }
    QString fontPath() const { return m_fontPath; }
    void setFontPath(const QString &v);
    QString fontName() const { return m_fontName; }
    QString bgColor() const { return m_nightMode ? m_nightBg : m_bg; }
    QString textColor() const { return m_nightMode ? m_nightText : m_text; }
    QString bgImage() const { return m_bgImage; }
    void setBgImage(const QString &v) { if (v != m_bgImage) { m_bgImage = v; save(); emit changed(); } }
    QString themeName() const { return m_themeName; }
    void setThemeName(const QString &v);
    bool nightMode() const { return m_nightMode; }
    void setNightMode(bool v);
    QString pageAnim() const { return m_pageAnim; }
    void setPageAnim(const QString &v);
    int paddingH() const { return m_paddingH; }
    void setPaddingH(int v) { if (v != m_paddingH) { m_paddingH = v; emit changed(); } }
    int paddingB() const { return m_paddingB; }
    void setPaddingB(int v) { if (v != m_paddingB) { m_paddingB = v; emit changed(); } }
    int paddingT() const { return m_paddingT; }
    void setPaddingT(int v) { if (v != m_paddingT) { m_paddingT = v; emit changed(); } }
    bool showHeaderLine() const { return m_showHeaderLine; }
    void setShowHeaderLine(bool v) { if (v != m_showHeaderLine) { m_showHeaderLine = v; emit changed(); } }
    bool showFooterLine() const { return m_showFooterLine; }
    void setShowFooterLine(bool v) { if (v != m_showFooterLine) { m_showFooterLine = v; emit changed(); } }
    bool showFooterTime() const { return m_showFooterTime; }
    void setShowFooterTime(bool v) { if (v != m_showFooterTime) { m_showFooterTime = v; emit changed(); } }
    bool showFooterBattery() const { return m_showFooterBattery; }
    void setShowFooterBattery(bool v) { if (v != m_showFooterBattery) { m_showFooterBattery = v; emit changed(); } }
    bool showFooterChapterName() const { return m_showFooterChapterName; }
    void setShowFooterChapterName(bool v) { if (v != m_showFooterChapterName) { m_showFooterChapterName = v; emit changed(); } }
    bool showFooterProgress() const { return m_showFooterProgress; }
    void setShowFooterProgress(bool v) { if (v != m_showFooterProgress) { m_showFooterProgress = v; emit changed(); } }
    bool volumeKeyPage() const { return m_volumeKeyPage; }
    void setVolumeKeyPage(bool v) { if (v != m_volumeKeyPage) { m_volumeKeyPage = v; save(); syncVolumeKeyToJava(); } }
    bool clickTurnPage() const { return m_clickTurnPage; }
    void setClickTurnPage(bool v) { if (v != m_clickTurnPage) { m_clickTurnPage = v; save(); } }
    int autoReadSpeed() const { return m_autoReadSpeed; }
    void setAutoReadSpeed(int v) { if (v != m_autoReadSpeed) { m_autoReadSpeed = v; save(); } }
    int convertMode() const { return m_convertMode; }
    void setConvertMode(int v) { if (v != m_convertMode) { m_convertMode = v; save(); emit changed(); } }
    // 简繁转换（0 关 / 1 繁->简 / 2 简->繁）
    Q_INVOKABLE QString convertText(const QString &text) const;
    QVariantList clickActions() const { return m_clickActions; }
    void setClickActions(const QVariantList &v) { m_clickActions = v; save(); }
    QVariantList presets() const;
    int presetIndex() const { return m_presetIndex; }
    void setPresetIndex(int v);
    QVariantList fontList() const { return m_fontList; }
    bool guideShown() const { return m_guideShown; }
    void setGuideShown(bool v) { if (v != m_guideShown) { m_guideShown = v; save(); emit changed(); } }
    bool fullScreen() const { return m_fullScreen; }
    void setFullScreen(bool v) { if (v != m_fullScreen) { m_fullScreen = v; save(); emit changed(); } }
    bool immersive() const { return m_immersive; }
    void setImmersive(bool v) { if (v != m_immersive) { m_immersive = v; save(); emit changed(); } }
    int keepLight() const { return m_keepLight; }
    void setKeepLight(int v) { if (v != m_keepLight) { m_keepLight = v; save(); emit changed(); } }
    int screenOrientation() const { return m_screenOrientation; }
    void setScreenOrientation(int v) { if (v != m_screenOrientation) { m_screenOrientation = v; save(); emit changed(); } }
    Q_INVOKABLE void showGuideAgain() { setGuideShown(false); }

    // 九宫格动作 id：-1 无 0 菜单 1 下一页 2 上一页 3 下一章 4 上一章
    // 5 朗读上段 6 朗读下段 7 添加书签 8 编辑内容 9 替换开关 10 目录 11 全文搜索 12 自动翻页
    Q_INVOKABLE int clickAction(int zone) const;
    Q_INVOKABLE void setClickAction(int zone, int action);
    Q_INVOKABLE QVariantList actionNames() const;

    // 自定义字体管理
    Q_INVOKABLE void importFont(const QString &filePath);
    Q_INVOKABLE void removeFont(const QString &path);
    // 主题导入导出：JSON 单文件，包含当前日/夜间配色与排版参数
    Q_INVOKABLE QString exportTheme() const;
    Q_INVOKABLE bool importTheme(const QString &json);
    Q_INVOKABLE bool importThemeFile(const QString &path);
    // 背景图 URL 归一化：Android content:// 由 Java 层复制到应用目录，桌面剥 file:/// 前缀
    Q_INVOKABLE QString normalizeBackgroundImage(const QString &url);

    void save();
    void load();

signals:
    void changed();

private:
    void applyPreset(int index);
    void refreshFonts();
    QString presetBg(int index) const;
    void syncVolumeKeyToJava();   // Android: 同步音量键开关到 FuruiActivity

    int m_textSize = 24;   // legado 微信读书预设：24 号
    int m_titleSize = 0;
    int m_textBold = 0;
    double m_letterSpacing = 0.0;  // legado 微信读书预设：字距 0
    int m_lineSpacingExtra = 10;   // legado 微信读书预设：行距 10
    int m_paragraphSpacing = 6;
    int m_paragraphIndent = 2;
    QString m_fontPath;
    QString m_fontName;
    QString m_bg = QStringLiteral("#C0EDC6");
    QString m_text = QStringLiteral("#0B0B0B");
    QString m_nightBg = QStringLiteral("#000000");
    QString m_nightText = QStringLiteral("#ADADAD");
    QString m_themeName = QStringLiteral("微信读书");
    bool m_nightMode = false;
    QString m_pageAnim = QStringLiteral("cover");
    int m_paddingH = 22;   // legado 微信读书预设：左右 22dp
    int m_paddingB = 4;    // legado 微信读书预设：下 4dp
    int m_paddingT = 5;    // legado 微信读书预设：上 5dp
    bool m_showHeaderLine = true;
    bool m_showFooterLine = true;
    bool m_showFooterTime = true;
    bool m_showFooterBattery = false;
    bool m_showFooterChapterName = true;
    bool m_showFooterProgress = true;
    bool m_volumeKeyPage = true;
    bool m_clickTurnPage = true;
    int m_autoReadSpeed = 10;
    int m_convertMode = 0;
    QString m_bgImage;             // 自定义背景图（空 = 纯色）
    int m_presetIndex = 0;
    bool m_guideShown = false;     // 首次进入阅读页的点击区域引导
    bool m_fullScreen = true;      // 阅读时隐藏导航栏 / 应用外框（桌面为窗口全屏）
    bool m_immersive = false;      // 阅读时隐藏顶部状态栏（Android）
    int m_keepLight = 0;           // 0 默认 / 1-3 分钟 / 4 常亮
    int m_screenOrientation = 0;   // 0 跟随系统 / 1 竖屏 / 2 横屏 / 3 自动 / 4 反向竖屏
    QTimer m_saveTimer;            // 排版参数改动后延迟落盘，避免拖动滑条时频繁写文件
    QVariantList m_clickActions;   // 9 个 int
    QVariantList m_fontList;       // [{name, path}]
};
