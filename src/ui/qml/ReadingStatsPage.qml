import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

// 阅读记录与统计（对应 legado ReadRecord）：按书累计阅读时长与最后阅读时间。
Page {
    id: page
    property var nav: null
    readonly property string pageName: "readingStats"
    title: "阅读记录"
    background: Rectangle { color: uiPalette.bg }

    readonly property color barText: platform.isMobile ? "#FFFFFF" : uiPalette.text
    readonly property color barBg: platform.isMobile ? uiPalette.primary : uiPalette.surface

    function formatDuration(seconds) {
        var s = Math.max(0, Math.round(seconds))
        if (s >= 3600)
            return Math.floor(s / 3600) + " 小时 " + Math.floor((s % 3600) / 60) + " 分"
        if (s >= 60)
            return Math.floor(s / 60) + " 分钟"
        return s + " 秒"
    }

    function totalSeconds() {
        var sum = 0
        for (var i = 0; i < app.readingStats.length; ++i)
            sum += app.readingStats[i].seconds || 0
        return sum
    }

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
                text: "阅读记录"
                color: page.barText
                font.pixelSize: 16
                font.bold: true
            }
            Text {
                text: "累计 " + page.formatDuration(page.totalSeconds())
                color: page.barText
                font.pixelSize: 12
            }
            Button {
                text: "清空"
                flat: true
                enabled: app.readingStats.length > 0
                onClicked: confirmClear.open()
                contentItem: Text {
                    text: "清空"
                    color: page.barText
                    font.pixelSize: 13
                    opacity: app.readingStats.length > 0 ? 1 : 0.4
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
        model: app.readingStats
        delegate: Rectangle {
            width: list.width - 4
            height: 66
            radius: 8
            color: uiPalette.surface
            border.color: uiPalette.border
            border.width: 1

            RowLayout {
                anchors.fill: parent
                anchors.margins: 12
                spacing: 12
                GlyphIcon { name: "clock"; size: 20; color: uiPalette.primary }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 3
                    Label {
                        text: modelData.name || "未知书籍"
                        color: uiPalette.text
                        font.pixelSize: 15
                        font.bold: true
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                    Label {
                        text: "最后阅读 " + (modelData.lastRead > 0
                                            ? Qt.formatDateTime(new Date(modelData.lastRead), "yyyy-MM-dd HH:mm")
                                            : "未知")
                        color: uiPalette.subText
                        font.pixelSize: 11
                    }
                }
                Text {
                    text: page.formatDuration(modelData.seconds)
                    color: uiPalette.primary
                    font.pixelSize: 13
                }
            }
        }
    }

    Item {
        anchors.centerIn: parent
        visible: app.readingStats.length === 0
        width: 260
        height: 100
        ColumnLayout {
            anchors.centerIn: parent
            spacing: 8
            GlyphIcon {
                Layout.alignment: Qt.AlignHCenter
                name: "clock"; size: 44; color: uiPalette.borderStrong
            }
            Text {
                text: "还没有阅读记录"
                color: uiPalette.text
                font.pixelSize: 15
                font.bold: true
            }
            Text {
                text: "阅读时长会自动统计并保存在本地"
                color: uiPalette.subText
                font.pixelSize: 12
            }
        }
    }

    Dialog {
        id: confirmClear
        anchors.centerIn: parent
        modal: true
        title: "清空阅读记录"
        standardButtons: Dialog.Ok | Dialog.Cancel
        Label { text: "确定清空全部阅读时长记录？"; color: uiPalette.text }
        onAccepted: app.clearReadingStats()
    }
}
