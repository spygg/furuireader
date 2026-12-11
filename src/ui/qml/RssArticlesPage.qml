import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

// 订阅文章列表（对应 legado RssArticleList）。
Page {
    id: page
    property var nav: null
    readonly property string pageName: "rssArticles"
    property string sourceUrl: ""
    property string sourceName: ""
    title: sourceName || "订阅文章"
    background: Rectangle { color: uiPalette.bg }

    readonly property color barText: platform.isMobile ? "#FFFFFF" : uiPalette.text
    readonly property color barBg: platform.isMobile ? uiPalette.primary : uiPalette.surface

    Component.onCompleted: app.openRssSource(sourceUrl)

    Rectangle {
        id: bar
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: 52
        color: barBg
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 4
            anchors.rightMargin: 6
            spacing: 4

            Item {
                Layout.preferredWidth: 40
                Layout.fillHeight: true
                GlyphIcon { anchors.centerIn: parent; name: "back"; size: 20; color: barText }
                MouseArea { anchors.fill: parent; onClicked: nav.back() }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0
                Label {
                    text: page.sourceName
                    color: barText
                    font.pixelSize: 15
                    font.bold: true
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
                Label {
                    text: app.rssArticles.length + " 条"
                          + (app.rssMessage.length > 0 ? "  ·  " + app.rssMessage : "")
                    color: platform.isMobile ? Qt.rgba(1, 1, 1, 0.75) : uiPalette.subText
                    font.pixelSize: 10
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
            }

            BusyIndicator {
                visible: app.rssLoading
                running: app.rssLoading
                Layout.preferredWidth: 28
                Layout.preferredHeight: 28
            }

            Button {
                flat: true
                implicitWidth: 38
                padding: 0
                onClicked: app.refreshRssSource()
                contentItem: GlyphIcon { name: "refresh"; size: 19; color: barText }
                background: Rectangle { color: "transparent" }
            }
            Button {
                flat: true
                implicitWidth: 38
                padding: 0
                onClicked: app.markRssAllRead()
                contentItem: GlyphIcon { name: "check"; size: 19; color: barText }
                background: Rectangle { color: "transparent" }
            }
        }
    }

    ListView {
        id: list
        anchors.top: bar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 10
        clip: true
        spacing: 8
        model: app.rssArticles
        delegate: Rectangle {
            width: list.width - 4
            height: 82
            radius: 8
            color: uiPalette.surface
            border.color: uiPalette.border
            border.width: 1

            Rectangle {
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                anchors.leftMargin: 10
                width: 6; height: 6; radius: 3
                color: modelData.read ? "transparent" : uiPalette.primary
            }

            ColumnLayout {
                anchors.fill: parent
                anchors.leftMargin: 22
                anchors.rightMargin: 44
                anchors.topMargin: 10
                anchors.bottomMargin: 10
                spacing: 4
                Label {
                    text: modelData.title || "(无标题)"
                    color: modelData.read ? uiPalette.subText : uiPalette.text
                    font.pixelSize: 14
                    font.bold: !modelData.read
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
                Label {
                    text: (modelData.sourceName || "") + (modelData.pubDate ? "  ·  " + modelData.pubDate : "")
                    color: uiPalette.subText
                    font.pixelSize: 11
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
                Label {
                    text: modelData.link || ""
                    color: uiPalette.borderStrong
                    font.pixelSize: 10
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
            }

            Item {
                anchors.right: parent.right
                anchors.rightMargin: 8
                anchors.verticalCenter: parent.verticalCenter
                width: 30; height: 30
                GlyphIcon {
                    anchors.centerIn: parent
                    name: "star"
                    size: 18
                    color: modelData.starred ? "#F5A623" : uiPalette.borderStrong
                }
                MouseArea {
                    anchors.fill: parent
                    onClicked: app.toggleRssStar(index)
                }
            }

            MouseArea {
                anchors.fill: parent
                anchors.rightMargin: 38
                onClicked: {
                    // 先取出导航与字段：openRssArticle 会重载模型并销毁当前 delegate。
                    var n = page.nav
                    var t = modelData.title
                    var s = modelData.sourceName
                    var d = modelData.pubDate
                    app.openRssArticle(index)
                    if (n)
                        n.openRssArticle(t, s, d)
                }
            }
        }
    }

    Item {
        anchors.centerIn: parent
        visible: !app.rssLoading && app.rssArticles.length === 0
        width: 300; height: 170
        GlyphIcon {
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.top: parent.top
            name: "rss"; size: 52; color: uiPalette.borderStrong
        }
        Text {
            anchors.top: parent.top; anchors.topMargin: 66
            anchors.horizontalCenter: parent.horizontalCenter
            text: "暂无订阅文章"
            color: uiPalette.text; font.pixelSize: 16; font.bold: true
        }
        Text {
            anchors.top: parent.top; anchors.topMargin: 96
            anchors.horizontalCenter: parent.horizontalCenter
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            text: "点击右上角刷新按钮拉取文章"
            color: uiPalette.subText; font.pixelSize: 12
        }
    }
}
