import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

// 阅读缓存管理（对应 legado 缓存书籍列表）：按书统计已缓存章节与占用空间，支持单本/全部清理。
Page {
    id: page
    property var nav: null
    readonly property string pageName: "cache"
    title: "阅读缓存"
    background: Rectangle { color: uiPalette.bg }

    readonly property color barText: platform.isMobile ? "#FFFFFF" : uiPalette.text
    readonly property color barBg: platform.isMobile ? uiPalette.primary : uiPalette.surface

    Component.onCompleted: app.refreshCacheStats()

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
                text: "阅读缓存"
                color: page.barText
                font.pixelSize: 16
                font.bold: true
            }
            Text {
                text: "共 " + app.cacheTotalText
                color: page.barText
                font.pixelSize: 12
            }
            Button {
                text: "全部清空"
                flat: true
                enabled: app.cacheBooks.length > 0
                onClicked: confirmAll.open()
                contentItem: Text {
                    text: "全部清空"
                    color: page.barText
                    font.pixelSize: 13
                    opacity: app.cacheBooks.length > 0 ? 1 : 0.4
                }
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
        anchors.margins: 12
        clip: true
        spacing: 8
        model: app.cacheBooks
        delegate: Rectangle {
            width: list.width - 4
            height: 70
            radius: 8
            color: uiPalette.surface
            border.color: uiPalette.border
            border.width: 1

            RowLayout {
                anchors.fill: parent
                anchors.margins: 12
                spacing: 12
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 3
                    Label {
                        text: modelData.name
                        color: uiPalette.text
                        font.pixelSize: 15
                        font.bold: true
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                    Label {
                        text: "已缓存 " + modelData.chapters + " 章 · " + modelData.sizeText
                        color: uiPalette.subText
                        font.pixelSize: 11
                    }
                }
                Button {
                    text: "清除"
                    onClicked: app.clearBookCache(modelData.url)
                }
            }
        }
    }

    Item {
        anchors.centerIn: parent
        visible: app.cacheBooks.length === 0
        width: 260
        height: 120
        ColumnLayout {
            anchors.centerIn: parent
            spacing: 8
            GlyphIcon {
                Layout.alignment: Qt.AlignHCenter
                name: "storage"; size: 44; color: uiPalette.borderStrong
            }
            Text {
                text: "还没有缓存内容"
                color: uiPalette.text
                font.pixelSize: 15
                font.bold: true
            }
            Text {
                text: "在阅读页菜单中缓存全书后会显示在这里"
                color: uiPalette.subText
                font.pixelSize: 12
            }
        }
    }

    Dialog {
        id: confirmAll
        anchors.centerIn: parent
        modal: true
        title: "清空缓存"
        standardButtons: Dialog.Ok | Dialog.Cancel
        Label { text: "确定清除所有书籍的阅读缓存？"; color: uiPalette.text }
        onAccepted: app.clearAllCache()
    }
}
