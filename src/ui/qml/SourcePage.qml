import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Controls.Material 2.15
import QtQuick.Layouts 1.15

Page {
    id: page
    property var nav: null
    readonly property string pageName: "source"
    title: "书源管理"
    background: Rectangle { color: uiPalette.bg }

    readonly property color barText: platform.isMobile ? "#FFFFFF" : uiPalette.text
    readonly property color barBg: platform.isMobile ? uiPalette.primary : uiPalette.surface
    property int menuRow: -1

    Rectangle {
        id: bar
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: 52
        color: barBg
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 8
            anchors.rightMargin: 12
            spacing: 2

            Button {
                id: fileBtn
                text: "文件导入"
                flat: true
                onClicked: {
                    if (filePath.text.length > 0) {
                        app.importSourcesFromFile(filePath.text)
                        filePath.clear()
                    } else {
                        importPanel.visible = !importPanel.visible
                        if (importPanel.visible)
                            urlPanel.visible = false
                    }
                }
                contentItem: RowLayout {
                    spacing: 6
                    GlyphIcon { name: "folder"; size: 17; color: barText }
                    Text { text: fileBtn.text; color: barText; font.pixelSize: 14; verticalAlignment: Text.AlignVCenter }
                }
                background: Rectangle { color: "transparent" }
            }
            Button {
                id: pasteBtn
                text: "粘贴 JSON"
                flat: true
                onClicked: {
                    importPanel.visible = !importPanel.visible
                    if (importPanel.visible)
                        urlPanel.visible = false
                }
                contentItem: RowLayout {
                    spacing: 6
                    GlyphIcon { name: "import"; size: 17; color: barText }
                    Text { text: pasteBtn.text; color: barText; font.pixelSize: 14; verticalAlignment: Text.AlignVCenter }
                }
                background: Rectangle { color: "transparent" }
            }
            Button {
                id: urlBtn
                text: "网络导入"
                flat: true
                onClicked: {
                    urlPanel.visible = !urlPanel.visible
                    if (urlPanel.visible)
                        importPanel.visible = false
                }
                contentItem: RowLayout {
                    spacing: 6
                    GlyphIcon { name: "search"; size: 17; color: barText }
                    Text { text: urlBtn.text; color: barText; font.pixelSize: 14; verticalAlignment: Text.AlignVCenter }
                }
                background: Rectangle { color: "transparent" }
            }
            Button {
                id: addBtn
                text: "新增"
                flat: true
                onClicked: sourceEditor.openFor(-1)
                contentItem: RowLayout {
                    spacing: 6
                    GlyphIcon { name: "add"; size: 17; color: barText }
                    Text { text: addBtn.text; color: barText; font.pixelSize: 14; verticalAlignment: Text.AlignVCenter }
                }
                background: Rectangle { color: "transparent" }
            }
            Item { Layout.fillWidth: true }
            Rectangle {
                radius: 11; height: 22; implicitWidth: 58
                color: platform.isMobile ? Qt.rgba(1,1,1,0.18) : uiPalette.primaryLight
                Text {
                    anchors.centerIn: parent
                    text: app.sources.count + " 个"
                    color: platform.isMobile ? "#FFFFFF" : uiPalette.primary
                    font.pixelSize: 12
                }
            }
        }
    }

    Rectangle {
        id: importPanel
        anchors.top: bar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        height: 142
        visible: false
        color: uiPalette.surface
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 8
            spacing: 6
            TextField {
                id: filePath
                Layout.fillWidth: true
                placeholderText: "书源 JSON 文件完整路径"
                color: uiPalette.text
                selectByMouse: true
                background: Rectangle { color: uiPalette.surface2; radius: 6; border.color: uiPalette.border }
            }
            TextArea {
                id: jsonArea
                Layout.fillWidth: true
                Layout.fillHeight: true
                placeholderText: "或直接粘贴 legado 书源 JSON（数组 / 单行对象 / JSON Lines）"
                color: uiPalette.text
                background: Rectangle { color: uiPalette.surface2; radius: 6; border.color: uiPalette.border }
            }
            Button {
                text: "导入粘贴内容"
                highlighted: true
                Layout.alignment: Qt.AlignRight
                onClicked: {
                    if (jsonArea.text.trim().length > 0) {
                        app.importSourcesFromText(jsonArea.text)
                        jsonArea.clear()
                        importPanel.visible = false
                    }
                }
            }
        }
    }

    Rectangle {
        id: urlPanel
        anchors.top: bar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        height: 108
        visible: false
        color: uiPalette.surface
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 8
            spacing: 8
            TextField {
                id: urlField
                Layout.fillWidth: true
                placeholderText: "书源网络链接，如 https://cdn.jsdelivr.net/gh/.../sources.json"
                color: uiPalette.text
                selectByMouse: true
                background: Rectangle { color: uiPalette.surface2; radius: 6; border.color: uiPalette.border }
                onAccepted: if (importUrlBtn.enabled) app.importSourcesFromUrl(urlField.text.trim())
            }
            Button {
                id: importUrlBtn
                text: "下载并导入"
                highlighted: true
                enabled: !app.busy && urlField.text.trim().length > 0
                Layout.alignment: Qt.AlignRight
                onClicked: {
                    app.importSourcesFromUrl(urlField.text.trim())
                }
            }
        }
        Connections {
            target: app
            function onStatusChanged() {
                if (app.statusMessage.indexOf("已导入") === 0) {
                    urlField.clear()
                    urlPanel.visible = false
                    importPanel.visible = false
                }
            }
        }
    }

    ListView {
        id: list
        anchors.top: {
            if (importPanel.visible && urlPanel.visible)
                return Math.max(importPanel.bottom, urlPanel.bottom)
            if (importPanel.visible) return importPanel.bottom
            if (urlPanel.visible) return urlPanel.bottom
            return bar.bottom
        }
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 12
        clip: true
        spacing: 8
        model: app.sources
        delegate: Rectangle {
            width: list.width - 4
            height: 76
            radius: 8
            color: uiPalette.surface
            border.color: uiPalette.border
            border.width: 1

            RowLayout {
                anchors.fill: parent
                anchors.margins: 11
                spacing: 10
                Rectangle {
                    Layout.preferredWidth: 36; Layout.fillHeight: true
                    radius: 6
                    color: model.enabled ? uiPalette.primaryLight : uiPalette.surface2
                    GlyphIcon {
                        anchors.centerIn: parent
                        name: "source"; size: 20
                        color: model.enabled ? uiPalette.primary : uiPalette.subText
                    }
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    Label {
                        text: model.name
                        color: model.enabled ? uiPalette.text : uiPalette.subText
                        font.bold: true; font.pixelSize: 14
                        elide: Text.ElideRight; Layout.fillWidth: true
                    }
                    Label {
                        text: (model.group ? model.group + "  ·  " : "") + model.url
                        color: uiPalette.subText; font.pixelSize: 11
                        elide: Text.ElideRight; Layout.fillWidth: true
                    }
                }
                Switch {
                    checked: model.enabled
                    onToggled: app.setSourceEnabled(model.url, checked)
                }
                Item {
                    Layout.preferredWidth: 34
                    Layout.fillHeight: true
                    GlyphIcon { anchors.centerIn: parent; name: "more"; size: 18; color: uiPalette.subText }
                    MouseArea {
                        anchors.fill: parent
                        onClicked: {
                            page.menuRow = index
                            sourceMenu.popup()
                        }
                    }
                }
            }
        }
    }

    Item {
        anchors.centerIn: parent
        visible: app.sources.count === 0
        width: 320; height: 170
        GlyphIcon {
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.top: parent.top
            name: "source"; size: 52; color: uiPalette.borderStrong
        }
        Text {
            anchors.top: parent.top; anchors.topMargin: 66
            anchors.horizontalCenter: parent.horizontalCenter
            text: "还没有书源"
            color: uiPalette.text; font.pixelSize: 16; font.bold: true
        }
        Text {
            anchors.top: parent.top; anchors.topMargin: 96
            anchors.horizontalCenter: parent.horizontalCenter
            text: "导入 legado 书源 JSON，或点击「新增」手动创建"
            color: uiPalette.subText; font.pixelSize: 12
        }
    }

    Menu {
        id: sourceMenu
        MenuItem {
            text: "规则调试"
            onTriggered: {
                var info = page.menuRow >= 0 ? app.sources.get(page.menuRow) : ({})
                sourceDebugger.openFor(page.menuRow, info.name || "")
            }
        }
        MenuItem {
            text: "编辑书源"
            onTriggered: sourceEditor.openFor(page.menuRow)
        }
        MenuItem {
            text: "删除书源"
            onTriggered: if (page.menuRow >= 0) app.removeSource(app.sources.get(page.menuRow).url)
        }
    }

    SourceEditDialog { id: sourceEditor }
    SourceDebugDialog { id: sourceDebugger }
}
