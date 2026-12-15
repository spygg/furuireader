import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Controls.Material 2.15
import QtQuick.Layouts 1.15
import QtQuick.Window 2.15

ApplicationWindow {
    id: shell
    visible: true
    width: 1120
    height: 740
    minimumWidth: 360
    minimumHeight: 520
    title: "福瑞阅读 FuruiReader"
    // 窗口底色：只剩底部手势条 / 横屏挖孔侧条会透出这一层
    // （顶部状态栏与挖孔条由下面的 topSafeBand 自绘）。
    // 阅读页跟随阅读主题；移动端普通页对齐底部 Tab 栏的 surface，避免手势条处
    // 出现一条灰边；桌面端仍是页面底色。
    color: shell.readerMode
           ? app.readConfig.bgColor
           : (platform.isMobile ? uiPalette.bottom : uiPalette.bg)

    // 桌面端去系统边框；Android 保留系统窗口与状态栏。
    flags: platform.framelessSupported ? (Qt.Window | Qt.FramelessWindowHint) : Qt.Window
    property var uiPalette: Theme {}

    // 阅读页全面屏：隐藏自带标题栏 / 侧栏；Android 由 PlatformAdapter 隐藏系统栏。
    readonly property bool readerMode: stack.currentItem && stack.currentItem.pageName === "reader"
    readonly property bool readerFullScreen: readerMode && app.readConfig.fullScreen

    // 底部 Tab 是否出现（一级页面），Toast 据此再抬高一个 Tab 高度。
    readonly property var tabPages: ["shelf", "explore", "rss", "source",
                                     "replaceRules", "settings"]
    readonly property bool bottomTabVisible: (platform.isMobile || shell.width < 800)
                                             && tabPages.indexOf(stack.currentItem ? stack.currentItem.pageName : "") >= 0

    // 桌面原生全屏（F11 / 阅读页 ⛶ 按钮）；Android 窗口本身已全屏。
    property int _prevVisibility: -1
    function setWindowFullScreen(on) {
        if (platform.isMobile)
            return
        if (on) {
            if (visibility !== Window.FullScreen) {
                _prevVisibility = visibility
                showFullScreen()
            }
        } else if (visibility === Window.FullScreen) {
            if (_prevVisibility === Window.Maximized)
                showMaximized()
            else
                showNormal()
            _prevVisibility = -1
        }
    }
    function toggleWindowFullScreen() {
        if (platform.isMobile)
            return
        setWindowFullScreen(visibility !== Window.FullScreen)
    }

    // legado 使用 Material Design；控件统一取蓝白配色，避免默认 Basic 灰按钮。
    Material.theme: uiPalette.dark ? Material.Dark : Material.Light
    Material.primary: uiPalette.primary
    Material.accent: uiPalette.primary

    function home() { stack.clear(); stack.push(shelfComp) }
    function openSearch(keyword) {
        stack.push(searchComp, { searchForKeyword: keyword || "" })
    }
    function openExplore() { stack.push(exploreComp) }
    function openExploreBooks(sourceName, sourceUrl, categoryTitle, categoryUrl) {
        stack.push(exploreBooksComp, {
            searchKeyword: categoryTitle ? String(categoryTitle) : ""
        })
    }
    function openShidianSearch(keyword) {
        stack.push(exploreBooksComp, { searchKeyword: keyword || "" })
    }
    function openSources() { stack.push(sourceComp) }
    function openRss() { stack.push(rssComp) }
    function openRssStarred() { stack.push(rssStarredComp) }
    function openRssArticles(sourceUrl, sourceName) {
        stack.push(rssArticlesComp, { sourceUrl: sourceUrl || "", sourceName: sourceName || "" })
    }
    function openRssArticle(title, sourceName, pubDate) {
        stack.push(rssArticleComp, {
            articleTitle: title || "",
            sourceName: sourceName || "",
            pubDate: pubDate || ""
        })
    }
    function openSettings() { stack.push(settingsComp) }
    function openSupportMe() { stack.push(supportMeComp) }
    function openFeedback() { stack.push(feedbackComp) }
    function openCache() { stack.push(cacheComp) }
    function openReadingStats() { stack.push(readingStatsComp) }
    function openReplaceRules() { stack.push(replaceRulesComp) }
    function openDetail(book) { stack.push(detailComp, { book: book }) }
    function openReader() { stack.push(readerComp) }
    function openToc() { stack.push(tocComp) }
    function back() { if (stack.depth > 1) stack.pop(); else home() }

    // Qt 6.9+ ApplicationWindow 会把系统安全区自动折进 topPadding；本应用全程
    // 手工管理（topSafeBand + shellRoot.topMargin），持续清零避免双倍留白。
    function resetQtSafePadding() {
        if (shell.topPadding !== undefined) {
            shell.topPadding = 0
            shell.bottomPadding = 0
            shell.leftPadding = 0
            shell.rightPadding = 0
        }
    }
    Connections {
        target: platform
        function onInsetsChanged() { shell.resetQtSafePadding() }
    }

    // Android 返回键（含全面屏手势的左/右滑返回）：阅读页直接回书架，
    // 其他页面逐级出栈；已在根页面返回 false，交回系统默认关闭流程。
    // 之前没有拦截，阅读中左滑会被系统当成返回 → 直接退出应用。
    property double androidBackAt: 0
    property bool androidBackHandled: false

    function handleAndroidBack() {
        // Android 同一次返回会同时触发 Keys.onReleased 与 onClosing；
        // 150ms 内复用第一次结果，不能让同一次按键退两级 / 关两个弹窗。
        const now = Date.now()
        if (now - androidBackAt < 150)
            return androidBackHandled
        androidBackAt = now

        const item = stack.currentItem
        // 页面自己先处理（关闭菜单/弹窗/引导等）。
        if (item && item.handleBack && item.handleBack()) {
            androidBackHandled = true
            return true
        }
        if (item && item.pageName === "reader") {
            home()
            androidBackHandled = true
            return true
        }
        if (stack.depth > 1) {
            stack.pop()
            androidBackHandled = true
            return true
        }
        androidBackHandled = false
        return false
    }

    // Android 返回键兜底拦截点（不依赖焦点链；与 Keys 通道去重）。
    onClosing: function(close) {
        if (Qt.platform.os !== "android")
            return
        if (handleAndroidBack())
            close.accepted = false
    }

    Component { id: shelfComp; BookshelfPage { nav: shell } }
    Component { id: exploreComp; ExplorePage { nav: shell } }
    Component { id: exploreBooksComp; ExploreBooksPage { nav: shell } }
    Component { id: searchComp; SearchPage { nav: shell } }
    Component { id: sourceComp; SourcePage { nav: shell } }
    Component { id: rssComp; RssPage { nav: shell } }
    Component { id: rssStarredComp; RssStarredPage { nav: shell } }
    Component { id: rssArticlesComp; RssArticlesPage { nav: shell } }
    Component { id: rssArticleComp; RssArticlePage { nav: shell } }
    Component { id: replaceRulesComp; ReplaceRulePage { nav: shell } }
    Component { id: settingsComp; SettingsPage { nav: shell } }
    Component { id: supportMeComp; SupportMePage { nav: shell } }
    Component { id: feedbackComp; FeedbackPage { nav: shell } }
    Component { id: cacheComp; CachePage { nav: shell } }
    Component { id: readingStatsComp; ReadingStatsPage { nav: shell } }
    Component { id: detailComp; BookDetailPage { nav: shell } }
    Component { id: tocComp; TocPage { nav: shell } }
    Component { id: readerComp; ReaderPage { nav: shell } }

    // 顶部状态栏 / 挖孔条的底色：Android 状态栏已设为透明，窗口铺到状态栏下方，
    // 这里直接在 0..osSafeTop 画一条与页面顶栏同色的底；页面内容整体下移
    // osSafeTop，避免压到状态栏。
    Rectangle {
        id: topSafeBand
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: platform.osSafeTop
        visible: height > 0.5
        color: shell.readerMode
               ? app.readConfig.bgColor
               : (platform.isMobile ? uiPalette.primary : uiPalette.bg)
    }

    ColumnLayout {
        id: shellRoot
        anchors.fill: parent
        anchors.topMargin: platform.osSafeTop
        // 三键导航机型底部留白：沉浸阅读时 Java 侧返回 0，窗口底色与页面一致不会露灰边。
        anchors.bottomMargin: platform.osSafeBottom
        spacing: 0
        // 返回键兜底：焦点在页面子控件时事件沿父链冒泡到这里（onClosing 之外的
        // 第二道保险，部分 ROM 上返回键不会走窗口关闭流程）。
        Keys.onReleased: function(event) {
            if (Qt.platform.os === "android"
                && (event.key === Qt.Key_Back || event.key === Qt.Key_Escape)) {
                if (shell.handleAndroidBack())
                    event.accepted = true
            }
        }

        TitleBar {
            id: titleBar
            visible: platform.framelessSupported && !shell.readerFullScreen
            Layout.fillWidth: true
            viewStack: stack
            onThemeToggleRequested: app.theme = (uiPalette.dark ? "default" : "black")
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            // 宽屏：legado 风格侧栏；窄屏：底部四宫格 Tab。
            Rectangle {
                // 移动端恒用底部 Tab： ApplicationWindow 初始 width=1120，
                // 系统 resize 到屏幕宽的时机不定；用 width>=800 判定会在冷启动
                // 偶发显示桌面侧栏（用户看到的"布局错乱"）。platform.isMobile
                // 由编译平台决定，Android 恒为 true，不与窗口尺寸互相影响。
                visible: !platform.isMobile && shell.width >= 800 && !shell.readerFullScreen
                Layout.preferredWidth: 158
                Layout.fillHeight: true
                color: uiPalette.surface

                Rectangle {
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    width: 1
                    color: uiPalette.border
                }

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 10
                    spacing: 4

                    RowLayout {
                        Layout.fillWidth: true
                        Layout.bottomMargin: 12
                        spacing: 8
                        Image {
                            source: "qrc:/icons/app.png"
                            // 同上：RowLayout 里 width/height 不生效，原图 256x256
                            // 会把侧栏头部撑爆、导航项被挤到下面。
                            Layout.preferredWidth: 28
                            Layout.preferredHeight: 28
                            fillMode: Image.PreserveAspectFit
                            mipmap: true
                        }
                        Text {
                            text: "福瑞阅读"
                            color: uiPalette.text
                            font.pixelSize: 16
                            font.bold: true
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                        }
                    }

                    NavButton {
                        Layout.fillWidth: true
                        text: "书架"; icon: "books"
                        active: stack.currentItem && stack.currentItem.pageName === "shelf"
                        onClicked: shell.home()
                    }
                    NavButton {
                        Layout.fillWidth: true
                        text: "发现"; icon: "compass"
                        active: stack.currentItem
                                && (stack.currentItem.pageName === "explore"
                                    || stack.currentItem.pageName === "exploreBooks")
                        onClicked: shell.openExplore()
                    }
                    NavButton {
                        Layout.fillWidth: true
                        text: "订阅"; icon: "rss"
                        active: stack.currentItem
                                && (stack.currentItem.pageName === "rss"
                                    || stack.currentItem.pageName === "rssArticles"
                                    || stack.currentItem.pageName === "rssArticle")
                        onClicked: shell.openRss()
                    }
                    NavButton {
                        Layout.fillWidth: true
                        text: "书源"; icon: "source"
                        active: stack.currentItem && stack.currentItem.pageName === "source"
                        onClicked: shell.openSources()
                    }
                    NavButton {
                        Layout.fillWidth: true
                        text: "净化"; icon: "filter"
                        active: stack.currentItem && stack.currentItem.pageName === "replaceRules"
                        onClicked: shell.openReplaceRules()
                    }
                    NavButton {
                        Layout.fillWidth: true
                        text: "设置"; icon: "settings"
                        active: stack.currentItem && stack.currentItem.pageName === "settings"
                        onClicked: shell.openSettings()
                    }
                    NavButton {
                        Layout.fillWidth: true
                        text: "支持作者"; icon: "coffee"
                        active: stack.currentItem && stack.currentItem.pageName === "supportme"
                        onClicked: shell.openSupportMe()
                    }
                    NavButton {
                        Layout.fillWidth: true
                        text: "意见反馈"; icon: "edit"
                        active: stack.currentItem && stack.currentItem.pageName === "feedback"
                        onClicked: shell.openFeedback()
                    }
                    Item { Layout.fillHeight: true }
                    Text {
                        text: "v" + Qt.application.version + "  ·  C++ / QML"
                        color: uiPalette.subText
                        font.pixelSize: 10
                        Layout.leftMargin: 8
                        Layout.bottomMargin: 4
                    }
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 0

                StackView {
                    id: stack
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                }

                Rectangle {
                    // 只在「书架/发现/订阅/书源/替换规则/设置」这些一级页面显示底部 Tab；
                    // 详情、目录、搜索、阅读等二级页面隐藏，把纵向空间留给内容。
                    // 判定统一走 shell.bottomTabVisible（Toast 也要用同一份）。
                    visible: shell.bottomTabVisible
                    Layout.fillWidth: true
                    height: 56
                    color: uiPalette.bottom
                    RowLayout {
                        anchors.fill: parent
                        spacing: 0
                        NavButton {
                            Layout.fillWidth: true; Layout.fillHeight: true
                            vertical: true; text: "书架"; icon: "books"
                            active: stack.currentItem && stack.currentItem.pageName === "shelf"
                            onClicked: shell.home()
                        }
                        NavButton {
                            Layout.fillWidth: true; Layout.fillHeight: true
                            vertical: true; text: "发现"; icon: "compass"
                            active: stack.currentItem
                                    && (stack.currentItem.pageName === "explore"
                                        || stack.currentItem.pageName === "exploreBooks")
                            onClicked: shell.openExplore()
                        }
                        NavButton {
                            Layout.fillWidth: true; Layout.fillHeight: true
                            vertical: true; text: "订阅"; icon: "rss"
                            active: stack.currentItem
                                    && (stack.currentItem.pageName === "rss"
                                        || stack.currentItem.pageName === "rssArticles"
                                        || stack.currentItem.pageName === "rssArticle")
                            onClicked: shell.openRss()
                        }
                        NavButton {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            vertical: true
                            text: "书源"; icon: "source"
                            active: stack.currentItem && stack.currentItem.pageName === "source"
                            onClicked: shell.openSources()
                        }
                        NavButton {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            vertical: true
                            text: "设置"; icon: "settings"
                            active: stack.currentItem && stack.currentItem.pageName === "settings"
                            onClicked: shell.openSettings()
                        }
                    }
                    Rectangle {
                        anchors.top: parent.top
                        anchors.left: parent.left
                        anchors.right: parent.right
                        height: 1
                        color: uiPalette.border
                    }
                }
            }
        }
    }

    Toast {
        message: app.statusMessage
        paletteBg: uiPalette.surface2
        paletteText: uiPalette.text
        bottomInset: shell.bottomTabVisible ? 56 : 0
    }

    // 边缘拉伸：顺序放置，四角覆盖在边条之上。
    ResizeHandle { win: shell; edges: 1; anchors.left: parent.left; anchors.top: parent.top; anchors.bottom: parent.bottom; width: 5; z: 5 }
    ResizeHandle { win: shell; edges: 4; anchors.right: parent.right; anchors.top: parent.top; anchors.bottom: parent.bottom; width: 5; z: 5 }
    ResizeHandle { win: shell; edges: 2; anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; height: 4; z: 5 }
    ResizeHandle { win: shell; edges: 8; anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom; height: 5; z: 5 }
    ResizeHandle { win: shell; edges: 3; anchors.left: parent.left; anchors.top: parent.top; width: 10; height: 10; z: 6 }
    ResizeHandle { win: shell; edges: 6; anchors.right: parent.right; anchors.top: parent.top; width: 10; height: 10; z: 6 }
    ResizeHandle { win: shell; edges: 9; anchors.left: parent.left; anchors.bottom: parent.bottom; width: 10; height: 10; z: 6 }
    ResizeHandle { win: shell; edges: 12; anchors.right: parent.right; anchors.bottom: parent.bottom; width: 10; height: 10; z: 6 }

    // 窗口安全区随尺寸/旋转/系统栏变化重算；启动时系统上报可能稍晚，补一次延时刷新。
    // 主题切换时（app.theme 经 readerChanged 通知）同步底部系统导航栏底色。
    Connections {
        target: app
        function onReaderChanged() {
            if (platform.isMobile && !shell.readerMode) {
                platform.setStatusBarColor(uiPalette.primary)
                platform.setNavigationBarColor(uiPalette.bottom)
            }
        }
    }

    onWidthChanged: { platform.refreshInsets(shell); resetQtSafePadding() }
    onHeightChanged: { platform.refreshInsets(shell); resetQtSafePadding() }
    Timer {
        interval: 800
        running: platform.isMobile
        repeat: false
        onTriggered: {
            platform.refreshInsets(shell)
            shell.resetQtSafePadding()
        }
    }

    Component.onCompleted: {
        // 关闭 Qt 6.9+ 自动安全区 padding：本机冷启动首帧 inset 上报为 160px
        // （真实状态栏 48px），会把整个界面往下顶 56dp，旋转后才恢复。
        // 现在改由 platform.osSafeTop（系统资源 status_bar_height）自行留白。
        // 运行时赋值：Qt5 的 ApplicationWindow 没有这些属性，避免加载报错。
        resetQtSafePadding()
        if (stack.depth === 0)
            stack.push(shelfComp)
        // 非阅读页状态栏统一用主色，和顶部工具栏连成一片（冷启动首屏）。
        if (platform.isMobile) {
            platform.setStatusBarColor(uiPalette.primary)
            platform.setNavigationBarColor(uiPalette.bottom)
        }
        app.checkIncomingBook()
        platform.refreshInsets(shell)
    }
}
