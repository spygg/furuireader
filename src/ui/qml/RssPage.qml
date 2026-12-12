import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

// 订阅首页（对应 legado RssFragment）：订阅源列表、导入与未读统计。
Page {
    id: page
    property var nav: null
    readonly property string pageName: "rss"
    title: "订阅"
    background: Rectangle { color: uiPalette.bg }

    readonly property color barText: platform.isMobile ? "#FFFFFF" : uiPalette.text
    readonly property color barBg: platform.isMobile ? uiPalette.primary : uiPalette.surface
    property string pendingDeleteUrl: ""
    property string pendingDeleteName: ""
    property bool pendingEnabled: true

    Rectangle {
        id: bar
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: 52
        color: barBg
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 10
            anchors.rightMargin: 6
            spacing: 2

            Label {
                text: "订阅"
                color: barText
                font.pixelSize: 18
                font.bold: true
                Layout.fillWidth: true
            }

            Button {
                flat: true
                implicitWidth: 38
                padding: 0
                onClicked: importUrlDialog.open()
                contentItem: GlyphIcon { name: "import"; size: 19; color: barText }
                background: Rectangle { color: "transparent" }
            }
            Button {
                flat: true
                implicitWidth: 38
                padding: 0
                onClicked: importJsonDialog.open()
                contentItem: GlyphIcon { name: "add"; size: 19; color: barText }
                background: Rectangle { color: "transparent" }
            }
            Button {
                flat: true
                implicitWidth: 38
                padding: 0
                onClicked: nav.openRssStarred()
                contentItem: GlyphIcon { name: "star"; size: 19; color: barText }
                background: Rectangle { color: "transparent" }
            }
            Button {
                flat: true
                implicitWidth: 38
                padding: 0
                onClicked: sortMenu.popup()
                contentItem: GlyphIcon { name: "filter"; size: 19; color: barText }
                background: Rectangle { color: "transparent" }
            }

            Rectangle {
                radius: 11
                height: 22
                implicitWidth: 56
                color: platform.isMobile ? Qt.rgba(1, 1, 1, 0.18) : uiPalette.primaryLight
                Text {
                    anchors.centerIn: parent
                    text: app.rssSources.length + " 个"
                    color: platform.isMobile ? "#FFFFFF" : uiPalette.primary
                    font.pixelSize: 12
                }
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
        model: app.rssSources

        delegate: Rectangle {
            id: card
            readonly property var info: modelData

            width: list.width - 4
            height: 76
            radius: 8
            color: uiPalette.surface
            border.color: uiPalette.border
            border.width: 1

            RowLayout {
                anchors.fill: parent
                anchors.margins: 12
                spacing: 12

                Rectangle {
                    Layout.preferredWidth: 40
                    Layout.preferredHeight: 40
                    radius: 8
                    color: uiPalette.primaryLight
                    Text {
                        anchors.centerIn: parent
                        text: info.name ? info.name.charAt(0) : "订"
                        color: uiPalette.primary
                        font.pixelSize: 18
                        font.bold: true
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 3
                    RowLayout {
                        Layout.fillWidth: true
                        Label {
                            text: info.name || info.url
                            color: info.enabled ? uiPalette.text : uiPalette.subText
                            font.pixelSize: 15
                            font.bold: true
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                        Rectangle {
                            visible: info.unread > 0
                            radius: 9
                            color: "#E53935"
                            implicitWidth: Math.max(18, badgeText.implicitWidth + 8)
                            implicitHeight: 18
                            Text {
                                id: badgeText
                                anchors.centerIn: parent
                                text: info.unread > 99 ? "99+" : info.unread
                                color: "#FFFFFF"
                                font.pixelSize: 10
                            }
                        }
                    }
                    Label {
                        text: (info.group || "未分组") + "  ·  共 " + info.total + " 条"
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
                    app.openRssSource(info.url)
                    nav.openRssArticles(info.url, info.name)
                }
                onPressAndHold: {
                    page.pendingDeleteUrl = info.url
                    page.pendingDeleteName = info.name || info.url
                    page.pendingEnabled = info.enabled === true
                    sourceMenu.popup()
                }
            }
        }

        footer: Item {
            width: list.width
            // 空列表时 ListView 仍会把 footer 放在内容起点 (0,0)，高度 0 也照样
            // 画子项 —— 提示文字会跑到顶部被裁掉一半（用户反馈「被遮挡」）。
            visible: app.rssSources.length > 0
            height: visible ? 44 : 0
            Text {
                anchors.centerIn: parent
                text: "长按订阅源可编辑、启用 / 停用或删除"
                color: uiPalette.subText
                font.pixelSize: 11
            }
        }
    }

    Item {
        anchors.centerIn: parent
        visible: app.rssSources.length === 0
        width: 320; height: 190
        GlyphIcon {
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.top: parent.top
            name: "rss"; size: 56; color: uiPalette.borderStrong
        }
        Text {
            anchors.top: parent.top; anchors.topMargin: 72
            anchors.horizontalCenter: parent.horizontalCenter
            text: "还没有订阅源"
            color: uiPalette.text; font.pixelSize: 16; font.bold: true
        }
        Text {
            anchors.top: parent.top; anchors.topMargin: 102
            anchors.horizontalCenter: parent.horizontalCenter
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            text: "点击右上角导入 RSS 源 JSON，或直接粘贴订阅源地址"
            color: uiPalette.subText; font.pixelSize: 12
        }
    }

    Menu {
        id: sourceMenu
        MenuItem {
            text: "编辑订阅源…"
            onTriggered: rssEditor.openFor(page.pendingDeleteUrl)
        }
        MenuItem {
            text: page.pendingEnabled ? "停用订阅源" : "启用订阅源"
            onTriggered: app.setRssSourceEnabled(page.pendingDeleteUrl, !page.pendingEnabled)
        }
        MenuItem {
            text: "删除订阅源"
            onTriggered: confirmDelete.open()
        }
        MenuItem {
            text: "全部标记为已读"
            onTriggered: {
                app.openRssSource(page.pendingDeleteUrl)
                app.markRssAllRead()
                app.openRssSource("")
            }
        }
    }

    Menu {
        id: sortMenu
        MenuItem {
            text: "默认顺序"
            checkable: true
            checked: app.rssSort === "custom"
            onTriggered: app.rssSort = "custom"
        }
        MenuItem {
            text: "按名称排序"
            checkable: true
            checked: app.rssSort === "name"
            onTriggered: app.rssSort = "name"
        }
        MenuItem {
            text: "按分组排序"
            checkable: true
            checked: app.rssSort === "group"
            onTriggered: app.rssSort = "group"
        }
    }

    RssSourceEditDialog { id: rssEditor }

    Dialog {
        id: confirmDelete
        anchors.centerIn: parent
        modal: true
        title: "删除订阅"
        standardButtons: Dialog.Ok | Dialog.Cancel
        Label {
            text: "确定删除《" + page.pendingDeleteName + "》及其全部文章？"
            color: uiPalette.text
            wrapMode: Text.Wrap
            width: 280
        }
        onAccepted: app.removeRssSource(page.pendingDeleteUrl)
    }

    Dialog {
        id: importUrlDialog
        anchors.centerIn: parent
        modal: true
        width: 320
        title: "网络导入订阅源"
        standardButtons: Dialog.Ok | Dialog.Cancel
        ColumnLayout {
            width: parent.width
            spacing: 8
            Label { text: "RSS 源 JSON 地址"; color: uiPalette.subText; font.pixelSize: 12 }
            TextField {
                id: rssUrlField
                Layout.fillWidth: true
                placeholderText: "https://…/rssSources.json"
                color: uiPalette.text
                selectByMouse: true
            }
        }
        onAccepted: {
            if (rssUrlField.text.length > 0)
                app.importRssSourcesFromUrl(rssUrlField.text)
        }
    }

    Dialog {
        id: importJsonDialog
        anchors.centerIn: parent
        modal: true
        width: Math.min(parent.width - 40, 460)
        height: 420
        title: "粘贴 RSS 源 JSON"
        standardButtons: Dialog.Ok | Dialog.Cancel
        ColumnLayout {
            anchors.fill: parent
            spacing: 8
            ScrollView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                TextArea {
                    id: rssJsonArea
                    placeholderText: "粘贴 legado RSS 源 JSON 数组…"
                    color: uiPalette.text
                    wrapMode: TextArea.Wrap
                    selectByMouse: true
                }
            }
        }
        onAccepted: {
            if (rssJsonArea.text.length > 0)
                app.importRssSourcesFromText(rssJsonArea.text)
        }
    }
}
