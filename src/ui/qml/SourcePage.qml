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

    // 批量管理
    property bool batchMode: false
    property var selectedUrls: ({})
    property int selectedCount: 0
    property int checkVersion: 0
    property string moveOneUrl: ""

    function isSelected(url) { return !!selectedUrls[url] }
    function toggleSelected(url) {
        var m = Object.assign({}, selectedUrls)
        if (m[url]) { delete m[url]; selectedCount = Math.max(0, selectedCount - 1) }
        else { m[url] = true; selectedCount = selectedCount + 1 }
        selectedUrls = m
    }
    function clearSelection() { selectedUrls = ({}); selectedCount = 0 }
    function selectAllVisible() {
        var m = selectedUrls
        var n = 0
        for (var i = 0; i < app.sources.count; ++i) {
            var it = app.sources.get(i)
            if (it && it.url) { m[it.url] = true }
        }
        // recount
        n = 0
        for (var k in m) if (m[k]) n++
        selectedUrls = m
        selectedCount = n
    }
    function selectedUrlList() {
        var out = []
        for (var k in selectedUrls) if (selectedUrls[k]) out.push(k)
        return out
    }
    function checkResultText(url) {
        var _v = checkVersion
        var r = app.sourceCheckResult(url)
        if (!r || !r.message) return ""
        return r.message
    }
    function checkResultOk(url) {
        var _v = checkVersion
        var r = app.sourceCheckResult(url)
        return !!(r && r.ok)
    }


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
        function onSourceCheckChanged() { page.checkVersion++ }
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
            Button {
                id: batchBtn
                text: page.compact ? "" : (page.batchMode ? "完成" : "批量")
                flat: true
                onClicked: {
                    page.batchMode = !page.batchMode
                    if (!page.batchMode) page.clearSelection()
                }
                contentItem: RowLayout {
                    spacing: 6
                    GlyphIcon { name: "settings"; size: 17; color: barText }
                    Text { visible: batchBtn.text.length > 0; text: batchBtn.text; color: barText; font.pixelSize: 14; verticalAlignment: Text.AlignVCenter }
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

    // 书源分组筛选与管理（对应 legado 书源分组）
    Rectangle {
        id: groupBar
        anchors.top: bar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        height: 46
        color: uiPalette.surface
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 14
            anchors.rightMargin: 14
            spacing: 10
            Text {
                text: "分组"
                color: uiPalette.text
                font.pixelSize: 13
            }
            ComboBox {
                id: groupBox
                Layout.fillWidth: true
                Layout.maximumWidth: 320
                font.pixelSize: 13
                model: app.sourceGroupCounts
                textRole: "label"
                valueRole: "name"
                function syncIndex() {
                    for (let i = 0; i < app.sourceGroupCounts.length; ++i) {
                        if ((app.sourceGroupCounts[i].name || "") === app.sourceGroup) {
                            currentIndex = i
                            return
                        }
                    }
                    currentIndex = 0
                }
                Component.onCompleted: syncIndex()
                onActivated: {
                    app.sourceGroup = (app.sourceGroupCounts[index].name || "")
                    syncIndex()
                }
                delegate: ItemDelegate {
                    width: groupBox.width
                    contentItem: Text {
                        text: (modelData.label || "全部") + "  (" + modelData.count + ")"
                        color: uiPalette.text
                        font.pixelSize: 13
                        elide: Text.ElideRight
                    }
                    highlighted: groupBox.highlightedIndex === index
                }
                contentItem: Text {
                    leftPadding: 10
                    text: groupBox.displayText
                    color: uiPalette.text
                    font.pixelSize: 13
                    verticalAlignment: Text.AlignVCenter
                    elide: Text.ElideRight
                }
            }
            Item { Layout.fillWidth: true }
            Rectangle {
                width: 52; height: 28; radius: 4
                color: uiPalette.surface2
                border.color: uiPalette.border
                Text {
                    anchors.centerIn: parent
                    text: "管理"
                    color: uiPalette.text
                    font.pixelSize: 12
                }
                MouseArea {
                    anchors.fill: parent
                    onClicked: groupDialog.openFor()
                }
            }
        }
        Connections {
            target: app
            function onSourceGroupsChanged() { groupBox.syncIndex() }
        }
    }

    Rectangle {
        id: importPanel
        anchors.top: groupBar.bottom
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
        anchors.top: groupBar.bottom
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
        anchors.top: groupBar.bottom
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
        anchors.bottom: batchBar.visible ? batchBar.top : parent.bottom
        anchors.margins: 12
        anchors.bottomMargin: batchBar.visible ? 8 : 12
        clip: true
        spacing: 8
        model: app.sources
        delegate: Rectangle {
            width: list.width - 4
            height: 76
            radius: 8
            color: uiPalette.surface
            border.color: page.batchMode && page.isSelected(model.url) ? uiPalette.primary : uiPalette.border
            border.width: 1

            MouseArea {
                anchors.fill: parent
                enabled: page.batchMode
                onClicked: page.toggleSelected(model.url)
                z: 0
            }
            RowLayout {
                anchors.fill: parent
                anchors.margins: 11
                spacing: 10
                z: 1

                CheckBox {
                    visible: page.batchMode
                    checked: page.isSelected(model.url)
                    onClicked: page.toggleSelected(model.url)
                }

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
                    Label {
                        visible: page.checkResultText(model.url).length > 0
                        text: page.checkResultText(model.url)
                        color: page.checkResultOk(model.url) ? "#2e7d32" : "#c62828"
                        font.pixelSize: 10
                        elide: Text.ElideRight; Layout.fillWidth: true
                    }
                }
                Switch {
                    visible: !page.batchMode
                    checked: model.enabled
                    onToggled: app.setSourceEnabled(model.url, checked)
                }
                Item {
                    visible: !page.batchMode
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
            text: "校验书源"
            onTriggered: {
                if (page.menuRow >= 0)
                    app.checkSources([app.sources.get(page.menuRow).url])
            }
        }
        MenuItem {
            text: "移到分组..."
            onTriggered: {
                if (page.menuRow < 0) return
                moveOneUrl = app.sources.get(page.menuRow).url
                moveGroupField.text = app.sources.get(page.menuRow).group || ""
                moveGroupDialog.open()
            }
        }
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
    SourceGroupDialog { id: groupDialog }


    Rectangle {
        id: batchBar
        visible: page.batchMode
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: visible ? 112 : 0
        color: uiPalette.surface
        border.color: uiPalette.border

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 8
            spacing: 6

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Label {
                    text: "已选 " + page.selectedCount + " / " + app.sources.count
                    color: uiPalette.subText
                    font.pixelSize: 12
                }
                Item { Layout.fillWidth: true }
                Button {
                    text: "全选"
                    flat: true
                    onClicked: page.selectAllVisible()
                }
                Button {
                    text: "清空"
                    flat: true
                    onClicked: page.clearSelection()
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 6
                Button {
                    text: "启用"
                    enabled: page.selectedCount > 0
                    onClicked: app.setSourcesEnabled(page.selectedUrlList(), true)
                }
                Button {
                    text: "禁用"
                    enabled: page.selectedCount > 0
                    onClicked: app.setSourcesEnabled(page.selectedUrlList(), false)
                }
                Button {
                    text: "移到分组"
                    enabled: page.selectedCount > 0
                    onClicked: {
                        moveOneUrl = ""
                        moveGroupField.text = app.sourceGroup === "" ? "" : app.sourceGroup
                        moveGroupDialog.open()
                    }
                }
                Button {
                    text: page.selectedCount > 0 ? "校验所选" : "校验分组"
                    onClicked: {
                        if (page.selectedCount > 0) {
                            app.checkSources(page.selectedUrlList())
                        } else {
                            var urls = []
                            for (var i = 0; i < app.sources.count; ++i) {
                                var it = app.sources.get(i)
                                if (it && it.url) urls.push(it.url)
                            }
                            app.checkSources(urls)
                        }
                    }
                }
                Button {
                    text: "删除"
                    enabled: page.selectedCount > 0
                    onClicked: {
                        app.removeSources(page.selectedUrlList())
                        page.clearSelection()
                    }
                }
            }
        }
    }

    Dialog {
        id: moveGroupDialog
        title: page.moveOneUrl.length > 0 ? "移动到分组" : "批量移动到分组"
        modal: true
        standardButtons: Dialog.Ok | Dialog.Cancel
        anchors.centerIn: Overlay.overlay
        width: Math.min(420, page.width - 40)

        ColumnLayout {
            anchors.fill: parent
            spacing: 8
            Label {
                text: page.moveOneUrl.length > 0 ? "为所选书源设置分组（留空表示移出分组）" : "为已选 " + page.selectedCount + " 个书源设置分组（留空表示移出分组）"
                wrapMode: Text.Wrap
                Layout.fillWidth: true
                color: uiPalette.subText
                font.pixelSize: 12
            }
            ComboBox {
                id: moveGroupPreset
                Layout.fillWidth: true
                editable: false
                model: {
                    var arr = [""]
                    var gs = app.sourceGroups
                    for (var i = 0; i < gs.length; ++i) arr.push(gs[i])
                    return arr
                }
                displayText: currentText === "" ? "(无分组)" : currentText
                onActivated: moveGroupField.text = currentText
            }
            TextField {
                id: moveGroupField
                Layout.fillWidth: true
                placeholderText: "分组名，可用逗号分隔多个分组"
                selectByMouse: true
            }
        }

        onAccepted: {
            var g = moveGroupField.text.trim()
            if (page.moveOneUrl.length > 0)
                app.moveSourcesToGroup([page.moveOneUrl], g)
            else
                app.moveSourcesToGroup(page.selectedUrlList(), g)
            page.moveOneUrl = ""
        }
    }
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
