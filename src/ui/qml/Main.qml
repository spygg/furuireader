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
    color: uiPalette.bg

    // 桌面端去系统边框；Android 保留系统窗口与状态栏。
    flags: platform.framelessSupported ? (Qt.Window | Qt.FramelessWindowHint) : Qt.Window
    property var uiPalette: Theme {}

    // 阅读页全面屏：隐藏自带标题栏 / 侧栏；Android 由 PlatformAdapter 隐藏系统栏。
    readonly property bool readerMode: stack.currentItem && stack.currentItem.pageName === "reader"
    readonly property bool readerFullScreen: readerMode && app.readConfig.fullScreen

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
            sourceName: sourceName || "",
            sourceUrl: sourceUrl || "",
            categoryTitle: categoryTitle || "",
            categoryUrl: categoryUrl || ""
        })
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

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        TitleBar {
            id: titleBar
            visible: platform.framelessSupported && !shell.readerFullScreen
            Layout.fillWidth: true
            viewStack: stack
            onThemeToggleRequested: app.theme = (app.theme === "dark" ? "paper" : "dark")
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            // 宽屏：legado 风格侧栏；窄屏：底部四宫格 Tab。
            Rectangle {
                visible: shell.width >= 800 && !shell.readerFullScreen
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
                            width: 28; height: 28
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
                    visible: shell.width < 800
                             && !(stack.currentItem && stack.currentItem.pageName === "reader")
                    Layout.fillWidth: true
                    height: 56
                    color: uiPalette.surface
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

    Component.onCompleted: {
        if (stack.depth === 0)
            stack.push(shelfComp)
        app.checkIncomingBook()
    }
}
