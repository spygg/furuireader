import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Controls.Material 2.15
import QtQuick.Layouts 1.15
import QtQuick.Dialogs

Page {
    id: page
    property var nav: null
    readonly property string pageName: "source"
    title: "书源管理"
    background: Rectangle { color: uiPalette.bg }

    readonly property color barText: platform.isMobile ? "#FFFFFF" : uiPalette.text
    readonly property color barBg: platform.isMobile ? uiPalette.primary : uiPalette.surface
    // 360dp 手机上放不下 4 个带文字的操作按钮：窄屏只留图标。
    readonly property bool compact: width < 600
    property int menuRow: -1

    // 导入进行中：点击导入后先让遮罩动画画出来；核心层读取 / 解析放 worker，
    // 结束时隐藏（用户反馈导入没有任何反馈，不知道是否点上了）。
    property bool importing: false
    property string pendingText: ""
    property string pendingFile: ""

    function beginFileImport(path) {
        if (!path || path.length === 0)
            return
        pendingFile = path
        pendingText = ""
        importing = true
        importTimer.restart()
    }

    function beginTextImport(text) {
        if (!text || text.trim().length === 0)
            return
        pendingFile = ""
        pendingText = text
        importing = true
        importTimer.restart()
    }

    function beginUrlImport() {
        const url = urlField.text.trim()
        if (url.length === 0)
            return
        importing = true
        app.importSourcesFromUrl(url)
    }

    // 延迟一帧让遮罩先绘制；读取 / 解析不阻塞 UI 线程。
    Timer {
        id: importTimer
        interval: 40
        onTriggered: {
            if (page.pendingFile.length > 0)
                app.importSourcesFromFile(page.pendingFile)
            else if (page.pendingText.length > 0)
                app.importSourcesFromText(page.pendingText)
            page.pendingFile = ""
            page.pendingText = ""
            // importing 在核心层发布最终状态后由 onStatusChanged 收起。
        }
    }

    Connections {
        target: app
        // 网络导入 + worker 解析 + 排队提交都完成后才收起动画。
        function onStatusChanged() {
            if (!page.importing)
                return
            if (app.statusMessage.indexOf("已导入") === 0
                || app.statusMessage.indexOf("未识别到书源") === 0
                || app.statusMessage.indexOf("书源导入失败") === 0
                || app.statusMessage.indexOf("书源下载失败") === 0
                || app.statusMessage.indexOf("书源文件读取失败") === 0
                || app.statusMessage.indexOf("请输入书源链接") === 0)
                page.importing = false
        }
    }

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

            Text {
                text: "书源"
                color: barText
                font.pixelSize: 18
                font.bold: true
                verticalAlignment: Text.AlignVCenter
                Layout.leftMargin: 6
                Layout.rightMargin: 6
            }
            Item { Layout.fillWidth: true }

            Button {
                id: fileBtn
                text: page.compact ? "" : "文件导入"
                flat: true
                onClicked: {
                    if (filePath.text.length > 0) {
                        page.beginFileImport(filePath.text)
                        filePath.clear()
                    } else {
                        sourceFileDialog.open()
                    }
                }
                contentItem: RowLayout {
                    spacing: 6
                    GlyphIcon { name: "folder"; size: 17; color: barText }
                    Text { visible: fileBtn.text.length > 0; text: fileBtn.text; color: barText; font.pixelSize: 14; verticalAlignment: Text.AlignVCenter }
                }
                background: Rectangle { color: "transparent" }
            }
            Button {
                id: pasteBtn
                text: page.compact ? "" : "粘贴 JSON"
                flat: true
                onClicked: {
                    importPanel.visible = !importPanel.visible
                    if (importPanel.visible)
                        urlPanel.visible = false
                }
                contentItem: RowLayout {
                    spacing: 6
                    GlyphIcon { name: "import"; size: 17; color: barText }
                    Text { visible: pasteBtn.text.length > 0; text: pasteBtn.text; color: barText; font.pixelSize: 14; verticalAlignment: Text.AlignVCenter }
                }
                background: Rectangle { color: "transparent" }
            }
            Button {
                id: urlBtn
                text: page.compact ? "" : "网络导入"
                flat: true
                onClicked: {
                    urlPanel.visible = !urlPanel.visible
                    if (urlPanel.visible)
                        importPanel.visible = false
                }
                contentItem: RowLayout {
                    spacing: 6
                    GlyphIcon { name: "search"; size: 17; color: barText }
                    Text { visible: urlBtn.text.length > 0; text: urlBtn.text; color: barText; font.pixelSize: 14; verticalAlignment: Text.AlignVCenter }
                }
                background: Rectangle { color: "transparent" }
            }
            Button {
                id: addBtn
                text: page.compact ? "" : "新增"
                flat: true
                onClicked: sourceEditor.openFor(-1)
                contentItem: RowLayout {
                    spacing: 6
                    GlyphIcon { name: "add"; size: 17; color: barText }
                    Text { visible: addBtn.text.length > 0; text: addBtn.text; color: barText; font.pixelSize: 14; verticalAlignment: Text.AlignVCenter }
                }
                background: Rectangle { color: "transparent" }
            }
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
                        page.beginTextImport(jsonArea.text)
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
                onAccepted: if (importUrlBtn.enabled) page.beginUrlImport()
            }
            Button {
                id: importUrlBtn
                text: "下载并导入"
                highlighted: true
                enabled: !app.busy && urlField.text.trim().length > 0
                Layout.alignment: Qt.AlignRight
                onClicked: page.beginUrlImport()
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
        anchors.top: bar.bottom
        // 两个面板高度不同且可能有一帧同时可见（按钮里先开一个再关另一个），
        // 这里用数值 topMargin 取较高者；直接比较 anchor line 会得到
        // “Unable to assign double to QQuickAnchorLine”，列表顶部会失效。
        anchors.topMargin: {
            var m = 0
            if (importPanel.visible) m = Math.max(m, importPanel.height)
            if (urlPanel.visible) m = Math.max(m, urlPanel.height)
            return m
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

    // 导入遮罩：挡住重复点击，转圈表示正在解析 / 下载。
    Rectangle {
        id: importOverlay
        anchors.fill: parent
        visible: page.importing
        color: Qt.rgba(0, 0, 0, 0.35)
        z: 100
        MouseArea {
            anchors.fill: parent
            preventStealing: true
        }
        Column {
            anchors.centerIn: parent
            spacing: 14
            BusyIndicator {
                width: 52; height: 52
                running: page.importing
                anchors.horizontalCenter: parent.horizontalCenter
            }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "正在导入书源…"
                color: "#FFFFFF"
                font.pixelSize: 14
            }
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

    // Android 上直接选文件导入（SAF），不必手动输入路径。
    FileDialog {
        id: sourceFileDialog
        title: "选择书源 JSON 文件"
        nameFilters: ["JSON 文件 (*.json)", "所有文件 (*)"]
        onAccepted: {
            var p = ""
            if (selectedFiles && selectedFiles.length > 0)
                p = selectedFiles[0].toString()
            else if (fileUrls && fileUrls.length > 0)
                p = fileUrls[0].toString()
            if (p.length > 0)
                page.beginFileImport(p)
        }
    }
}
