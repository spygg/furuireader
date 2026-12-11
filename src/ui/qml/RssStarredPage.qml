import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

// 订阅收藏（星标文章）列表，对应 legado 的收藏页面。
Page {
    id: page
    property var nav: null
    readonly property string pageName: "rssStarred"
    title: "订阅收藏"
    background: Rectangle { color: uiPalette.bg }

    readonly property color barText: platform.isMobile ? "#FFFFFF" : uiPalette.text
    readonly property color barBg: platform.isMobile ? uiPalette.primary : uiPalette.surface
    property int menuRow: -1

    Component.onCompleted: app.loadRssStarred()

    Rectangle {
        id: bar
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: 52
        color: barBg
        Rectangle {
            anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
            height: 1
            color: platform.isMobile ? uiPalette.primaryDark : uiPalette.border
        }
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 4
            anchors.rightMargin: 8
            spacing: 4
            Item {
                Layout.preferredWidth: 40
                Layout.fillHeight: true
                GlyphIcon { anchors.centerIn: parent; name: "back"; size: 20; color: page.barText }
                MouseArea { anchors.fill: parent; onClicked: nav.back() }
            }
            Label {
                Layout.fillWidth: true
                text: "订阅收藏"
                color: page.barText
                font.pixelSize: 16
                font.bold: true
            }
            Text {
                text: app.rssStarred.length + " 条"
                color: page.barText
                font.pixelSize: 12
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
        model: app.rssStarred
        delegate: Rectangle {
            width: list.width - 4
            height: 82
            radius: 8
            color: uiPalette.surface
            border.color: uiPalette.border
            border.width: 1

            RowLayout {
                anchors.fill: parent
                anchors.margins: 12
                spacing: 10
                GlyphIcon { name: "star"; size: 18; color: "#F5A623" }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4
                    Label {
                        text: modelData.title || "无标题"
                        color: uiPalette.text
                        font.pixelSize: 14
                        font.bold: true
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                    Label {
                        text: (modelData.sourceName || "订阅") + "  ·  " + (modelData.pubDate || "")
                        color: uiPalette.subText
                        font.pixelSize: 11
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                }
                GlyphIcon { name: "chevron"; size: 18; color: uiPalette.borderStrong }
            }

            MouseArea {
                anchors.fill: parent
                onClicked: {
                    app.openRssStarredArticle(index)
                    nav.openRssArticle(modelData.title, modelData.sourceName, modelData.pubDate)
                }
                onPressAndHold: {
                    page.menuRow = index
                    starMenu.popup()
                }
            }
        }
    }

    Item {
        anchors.centerIn: parent
        visible: app.rssStarred.length === 0
        width: 260
        height: 100
        ColumnLayout {
            anchors.centerIn: parent
            spacing: 8
            GlyphIcon {
                Layout.alignment: Qt.AlignHCenter
                name: "star"; size: 44; color: uiPalette.borderStrong
            }
            Text {
                text: "还没有收藏文章"
                color: uiPalette.text
                font.pixelSize: 15
                font.bold: true
            }
            Text {
                text: "在文章阅读页点击星标即可收藏"
                color: uiPalette.subText
                font.pixelSize: 12
            }
        }
    }

    Menu {
        id: starMenu
        MenuItem {
            text: "取消收藏"
            onTriggered: if (page.menuRow >= 0) app.unstarRssArticle(page.menuRow)
        }
    }
}
