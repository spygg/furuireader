import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

// 订阅文章阅读页（对应 legado RssRead）。
Page {
    id: page
    property var nav: null
    readonly property string pageName: "rssArticle"
    property string articleTitle: ""
    property string sourceName: ""
    property string pubDate: ""
    title: articleTitle || "订阅文章"
    background: Rectangle { color: uiPalette.bg }

    readonly property color barText: platform.isMobile ? "#FFFFFF" : uiPalette.text
    readonly property color barBg: platform.isMobile ? uiPalette.primary : uiPalette.surface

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
            anchors.rightMargin: 12
            spacing: 4
            Item {
                Layout.preferredWidth: 40
                Layout.fillHeight: true
                GlyphIcon { anchors.centerIn: parent; name: "back"; size: 20; color: barText }
                MouseArea { anchors.fill: parent; onClicked: nav.back() }
            }
            Label {
                Layout.fillWidth: true
                text: page.articleTitle
                color: barText
                font.pixelSize: 15
                font.bold: true
                elide: Text.ElideRight
            }
        }
    }

    Flickable {
        anchors.top: bar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        contentWidth: width
        contentHeight: articleColumn.implicitHeight + 40
        clip: true
        boundsBehavior: Flickable.DragAndOvershootBounds

        ColumnLayout {
            id: articleColumn
            x: 16
            width: page.width - 32
            y: 16
            spacing: 10

            Label {
                Layout.fillWidth: true
                text: page.articleTitle
                color: uiPalette.text
                font.pixelSize: 20
                font.bold: true
                wrapMode: Text.Wrap
            }
            Label {
                Layout.fillWidth: true
                text: page.sourceName + (page.pubDate.length > 0 ? "  ·  " + page.pubDate : "")
                color: uiPalette.subText
                font.pixelSize: 11
                elide: Text.ElideRight
            }
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 1
                color: uiPalette.border
            }
            Text {
                Layout.fillWidth: true
                text: app.rssArticleContent
                color: uiPalette.text
                font.pixelSize: 16
                lineHeight: 1.6
                wrapMode: Text.Wrap
                textFormat: Text.PlainText
            }
        }
    }
}
