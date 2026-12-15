import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Controls.Material 2.15
import QtQuick.Layouts 1.15
import QtQuick.Dialogs

// 书源管理页（参考 legado 的 activity_book_source / item_book_source）：
// - 顶部标题栏 + 搜索框，导入/新增收进溢出菜单，不再挤一排文字按钮；
// - 列表项为扁平行（名称 + 分组·网址 + 开关 + 编辑 + 更多），无卡片边框；
// - 网络/JSON 导入改为弹窗，避免内嵌面板挤压列表和占位文字重叠。
Page {
    id: page
    property var nav: null
    readonly property string pageName: "source"
    title: "书源管理"
    background: Rectangle { color: uiPalette.bg }

    readonly property color barText: platform.isMobile ? "#FFFFFF" : uiPalette.text
    readonly property color barBg: platform.isMobile ? uiPalette.primary : uiPalette.surface
    property int menuRow: -1

    property bool importing: false

    // 批量管理
    property bool batchMode: false
    property var selectedUrls: ({})
    property int selectedCount: 0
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
        var m = Object.assign({}, selectedUrls)
        for (var i = 0; i < app.sources.count; ++i) {
            var it = app.sources.get(i)
            if (it && it.url) m[it.url] = true
        }
        var n = 0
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
    property int checkVersion: 0

    function beginFileImport(path) {
        if (!path || path.length === 0) return
        importing = true
        importTimer.path = path
        importTimer.text = ""
        importTimer.restart()
    }
    function beginTextImport(text) {
        if (!text || text.trim().length === 0) return
        importing = true
        importTimer.path = ""
        importTimer.text = text
        importTimer.restart()
    }
    function beginUrlImport() {
        const url = urlField.text.trim()
        if (url.length === 0) return
        importing = true
        app.importSourcesFromUrl(url)
    }

    Timer {
        id: importTimer
        interval: 40
        property string path: ""
        property string text: ""
        onTriggered: {
            if (path.length > 0) app.importSourcesFromFile(path)
            else if (text.length > 0) app.importSourcesFromText(text)
            path = ""; text = ""
            // importing 在核心层发布最终状态后由 onStatusChanged 收起。
        }
    }

    Connections {
        target: app
        function onSourceCheckChanged() { page.checkVersion++ }
        function onStatusChanged() {
            if (!page.importing) return
            var s = app.statusMessage
            if (s.indexOf("已导入") === 0 || s.indexOf("未识别到书源") === 0
                || s.indexOf("书源导入失败") === 0 || s.indexOf("书源下载失败") === 0
                || s.indexOf("书源文件读取失败") === 0 || s.indexOf("请输入书源链接") === 0) {
                page.importing = false
                if (s.indexOf("已导入") === 0) {
                    urlField.clear()
                    urlDialog.close()
                    jsonDialog.close()
                }
            }
        }
    }

    // ── 顶部标题栏 ──────────────────────────────────────────────────────────
    Rectangle {
        id: bar
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: 56
        color: barBg
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 12
            anchors.rightMargin: 6
            spacing: 4

            Text {
                text: "书源"
                color: barText
                font.pixelSize: 19
                font.bold: true
                Layout.rightMargin: 4
            }

            // legado 顶部搜索框：实时按名称/分组/网址过滤。
            TextField {
                id: searchField
                Layout.fillWidth: true
                Layout.maximumWidth: 420
                height: 36
                leftPadding: 34
                rightPadding: 8
                font.pixelSize: 13
                color: platform.isMobile ? "#FFFFFF" : uiPalette.text
                placeholderText: "搜索书源名称 / 分组 / 网址"
                placeholderTextColor: platform.isMobile ? Qt.rgba(1,1,1,0.72) : uiPalette.subText
                selectByMouse: true
                onTextChanged: app.sources.setSearchFilter(searchField.text)
                background: Rectangle {
                    radius: 18
                    color: platform.isMobile ? Qt.rgba(1,1,1,0.18) : uiPalette.surface2
                    border.color: platform.isMobile ? Qt.rgba(1,1,1,0.28) : uiPalette.border
                }
                GlyphIcon {
                    x: 10
                    anchors.verticalCenter: parent.verticalCenter
                    name: "search"; size: 16
                    color: platform.isMobile ? Qt.rgba(1,1,1,0.85) : uiPalette.subText
                }
            }

            Item { Layout.fillWidth: true }

            // 分组筛选（legado 的 group 菜单）
            ToolButton {
                id: groupBtn
                Layout.preferredWidth: 40
                onClicked: groupMenu.popup(groupBtn, 0, groupBtn.height)
                contentItem: GlyphIcon {
                    anchors.centerIn: parent
                    name: "filter"; size: 20; color: barText
                }
                background: Rectangle { color: "transparent" }
                ToolTip.text: "分组"; ToolTip.visible: hovered
            }
            // 批量模式切换
            ToolButton {
                id: batchBtn
                Layout.preferredWidth: 40
                checked: page.batchMode
                onClicked: {
                    page.batchMode = !page.batchMode
                    if (!page.batchMode) page.clearSelection()
                }
                contentItem: GlyphIcon {
                    anchors.centerIn: parent
                    name: page.batchMode ? "check" : "list"; size: 20; color: barText
                }
                background: Rectangle { color: "transparent" }
                ToolTip.text: page.batchMode ? "完成" : "批量管理"; ToolTip.visible: hovered
            }
            // 新增 / 导入 / 帮助（legado 的溢出菜单）
            ToolButton {
                id: moreBtn
                Layout.preferredWidth: 40
                onClicked: moreMenu.popup(moreBtn, 0, moreBtn.height)
                contentItem: GlyphIcon {
                    anchors.centerIn: parent
                    name: "more"; size: 20; color: barText
                }
                background: Rectangle { color: "transparent" }
                ToolTip.text: "更多"; ToolTip.visible: hovered
            }
        }
    }

    // ── 分组下拉菜单（全部 / 各分组 / 分组管理）──────────────────────────────
    Menu {
        id: groupMenu
        MenuItem {
            text: "全部"
            onTriggered: { app.sourceGroup = ""; groupMenu.close() }
        }
        MenuSeparator {}
        Repeater {
            model: app.sourceGroupCounts
            MenuItem {
                text: (modelData.label || "未分组") + "  (" + modelData.count + ")"
                onTriggered: { app.sourceGroup = (modelData.name || ""); groupMenu.close() }
            }
        }
        MenuSeparator {}
        MenuItem {
            text: "分组管理…"
            onTriggered: groupDialog.openFor()
        }
    }

    // ── 溢出菜单：导入 / 新增 ────────────────────────────────────────────────
    Menu {
        id: moreMenu
        MenuItem {
            text: "新增书源"
            onTriggered: sourceEditor.openFor(-1)
        }
        MenuSeparator {}
        MenuItem {
            text: "文件导入"
            onTriggered: sourceFileDialog.open()
        }
        MenuItem {
            text: "粘贴 JSON 导入"
            onTriggered: jsonDialog.open()
        }
        MenuItem {
            text: "网络导入"
            onTriggered: urlDialog.open()
        }
        MenuSeparator {}
        MenuItem {
            text: "校验全部书源"
            onTriggered: {
                var urls = []
                for (var i = 0; i < app.sources.count; ++i) {
                    var it = app.sources.get(i)
                    if (it && it.url) urls.push(it.url)
                }
                app.checkSources(urls)
            }
        }
    }

    // ── 当前分组提示条（窄，弱化存在感）─────────────────────────────────────
    Rectangle {
        id: groupBar
        anchors.top: bar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        height: 40
        color: uiPalette.surface
        Rectangle {
            anchors.bottom: parent.bottom
            anchors.left: parent.left
            anchors.right: parent.right
            height: 1
            color: uiPalette.border
        }
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 14
            anchors.rightMargin: 12
            spacing: 8
            GlyphIcon { name: "source"; size: 16; color: uiPalette.subText }
            Text {
                text: app.sourceGroup ? ("分组：" + app.sourceGroup) : "全部书源"
                color: uiPalette.subText
                font.pixelSize: 12
                Layout.fillWidth: true
                elide: Text.ElideRight
            }
            Text {
                text: app.sources.count + " 个"
                color: uiPalette.subText
                font.pixelSize: 12
            }
        }
    }

    // ── 书源列表（扁平行，无卡片）───────────────────────────────────────────
    ListView {
        id: list
        anchors.top: groupBar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: batchBar.visible ? batchBar.top : parent.bottom
        anchors.bottomMargin: batchBar.visible ? 0 : 0
        clip: true
        model: app.sources
        delegate: Rectangle {
            width: list.width
            height: 68
            color: page.batchMode && page.isSelected(model.url)
                   ? Qt.rgba(uiPalette.surface.r * 0.92 + uiPalette.primary.r * 0.08,
                             uiPalette.surface.g * 0.92 + uiPalette.primary.g * 0.08,
                             uiPalette.surface.b * 0.92 + uiPalette.primary.b * 0.08, 1)
                   : uiPalette.surface

            Rectangle {
                anchors.bottom: parent.bottom
                anchors.left: parent.left
                anchors.right: parent.right
                height: 1
                color: uiPalette.border
                opacity: 0.55
            }

            MouseArea {
                anchors.fill: parent
                onClicked: {
                    if (page.batchMode) page.toggleSelected(model.url)
                    else sourceEditor.openFor(index)
                }
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 14
                anchors.rightMargin: 8
                spacing: 10

                CheckBox {
                    visible: page.batchMode
                    checked: page.isSelected(model.url)
                    onClicked: page.toggleSelected(model.url)
                }

                // legado 列表项里"名称"本身就是主标签，这里保留分组·网址做副标题。
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 3
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6
                        Label {
                            text: model.name
                            color: model.enabled ? uiPalette.text : uiPalette.subText
                            font.bold: true
                            font.pixelSize: 14
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                        // 校验结果角标（legado 的 debug 行）
                        Label {
                            visible: page.checkResultText(model.url).length > 0
                            text: page.checkResultText(model.url)
                            color: page.checkResultOk(model.url) ? "#2e7d32" : "#c62828"
                            font.pixelSize: 10
                            elide: Text.ElideMiddle
                            Layout.maximumWidth: 100
                        }
                    }
                    Label {
                        text: (model.group ? model.group + "  ·  " : "") + model.url
                        color: uiPalette.subText
                        font.pixelSize: 11
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                }

                Switch {
                    visible: !page.batchMode
                    checked: model.enabled
                    onToggled: app.setSourceEnabled(model.url, checked)
                }
                ToolButton {
                    visible: !page.batchMode
                    Layout.preferredWidth: 36
                    onClicked: sourceEditor.openFor(index)
                    contentItem: GlyphIcon {
                        anchors.centerIn: parent
                        name: "edit"; size: 17; color: uiPalette.subText
                    }
                    background: Rectangle { color: "transparent" }
                }
                ToolButton {
                    visible: !page.batchMode
                    Layout.preferredWidth: 36
                    onClicked: { page.menuRow = index; sourceMenu.popup() }
                    contentItem: GlyphIcon {
                        anchors.centerIn: parent
                        name: "more"; size: 19; color: uiPalette.subText
                    }
                    background: Rectangle { color: "transparent" }
                }
            }
        }
    }

    // ── 空状态 ───────────────────────────────────────────────────────────────
    Item {
        anchors.centerIn: parent
        visible: app.sources.count === 0 && !page.importing
        width: 320; height: 170
        GlyphIcon {
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.top: parent.top
            name: "source"; size: 52; color: uiPalette.borderStrong
        }
        Text {
            anchors.top: parent.top; anchors.topMargin: 66
            anchors.horizontalCenter: parent.horizontalCenter
            text: searchField.text.length > 0 ? "没有匹配的书源" : "还没有书源"
            color: uiPalette.text; font.pixelSize: 16; font.bold: true
        }
        Text {
            anchors.top: parent.top; anchors.topMargin: 96
            anchors.horizontalCenter: parent.horizontalCenter
            text: searchField.text.length > 0 ? "换个关键词试试" : "从右上角菜单导入 legado 书源，或新增书源"
            color: uiPalette.subText; font.pixelSize: 12
        }
    }

    // ── 导入遮罩 ─────────────────────────────────────────────────────────────
    Rectangle {
        id: importOverlay
        anchors.fill: parent
        visible: page.importing
        color: Qt.rgba(0, 0, 0, 0.35)
        z: 100
        MouseArea { anchors.fill: parent; preventStealing: true }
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

    // ── 列表项菜单 ───────────────────────────────────────────────────────────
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

    // ── 批量操作栏 ───────────────────────────────────────────────────────────
    Rectangle {
        id: batchBar
        visible: page.batchMode
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: visible ? 104 : 0
        color: uiPalette.surface
        Rectangle {
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            height: 1
            color: uiPalette.border
        }
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 8
            spacing: 4
            RowLayout {
                Layout.fillWidth: true
                Label {
                    text: "已选 " + page.selectedCount + " / " + app.sources.count
                    color: uiPalette.subText
                    font.pixelSize: 12
                }
                Item { Layout.fillWidth: true }
                Button { text: "全选"; flat: true; onClicked: page.selectAllVisible() }
                Button { text: "清空"; flat: true; onClicked: page.clearSelection() }
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 4
                Button {
                    text: "启用"; enabled: page.selectedCount > 0
                    onClicked: app.setSourcesEnabled(page.selectedUrlList(), true)
                }
                Button {
                    text: "禁用"; enabled: page.selectedCount > 0
                    onClicked: app.setSourcesEnabled(page.selectedUrlList(), false)
                }
                Button {
                    text: "移到分组"; enabled: page.selectedCount > 0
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
                    text: "删除"; enabled: page.selectedCount > 0
                    onClicked: {
                        app.removeSources(page.selectedUrlList())
                        page.clearSelection()
                    }
                }
            }
        }
    }

    // ── 网络导入弹窗 ─────────────────────────────────────────────────────────
    Dialog {
        id: urlDialog
        title: "网络导入书源"
        modal: true
        anchors.centerIn: Overlay.overlay
        width: Math.min(560, page.width - 32)
        standardButtons: Dialog.Close
        ColumnLayout {
            anchors.fill: parent
            spacing: 10
            Label {
                text: "粘贴书源订阅地址（raw / CDN 直链）"
                color: uiPalette.subText
                font.pixelSize: 12
                Layout.fillWidth: true
            }
            TextField {
                id: urlField
                Layout.fillWidth: true
                placeholderText: "https://cdn.jsdelivr.net/gh/liufuyou/read@main/sources/yiove-novel.json"
                font.pixelSize: 12
                selectByMouse: true
                onAccepted: if (importUrlBtn.enabled) page.beginUrlImport()
                background: Rectangle { color: uiPalette.surface2; radius: 4; border.color: uiPalette.border }
            }
            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                Button {
                    id: importUrlBtn
                    text: "下载并导入"
                    highlighted: true
                    enabled: !app.busy && urlField.text.trim().length > 0
                    onClicked: page.beginUrlImport()
                }
            }
        }
    }

    // ── 粘贴 JSON / 文件导入弹窗 ─────────────────────────────────────────────
    Dialog {
        id: jsonDialog
        title: "导入书源 JSON"
        modal: true
        anchors.centerIn: Overlay.overlay
        width: Math.min(600, page.width - 32)
        height: Math.min(480, page.height - 80)
        standardButtons: Dialog.Close
        ColumnLayout {
            anchors.fill: parent
            spacing: 8
            RowLayout {
                Layout.fillWidth: true
                spacing: 6
                TextField {
                    id: filePath
                    Layout.fillWidth: true
                    placeholderText: "JSON 文件路径（可选）"
                    font.pixelSize: 12
                    selectByMouse: true
                    background: Rectangle { color: uiPalette.surface2; radius: 4; border.color: uiPalette.border }
                }
                Button {
                    text: "选择文件"
                    onClicked: sourceFileDialog.open()
                }
            }
            TextArea {
                id: jsonArea
                Layout.fillWidth: true
                Layout.fillHeight: true
                placeholderText: "或直接粘贴 legado 书源 JSON（数组 / 单行对象 / JSON Lines）"
                font.pixelSize: 12
                wrapMode: TextEdit.Wrap
                background: Rectangle { color: uiPalette.surface2; radius: 4; border.color: uiPalette.border }
            }
            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                Button {
                    text: "导入"
                    highlighted: true
                    enabled: jsonArea.text.trim().length > 0 || filePath.text.trim().length > 0
                    onClicked: {
                        if (jsonArea.text.trim().length > 0) {
                            page.beginTextImport(jsonArea.text)
                            jsonArea.clear()
                        } else if (filePath.text.trim().length > 0) {
                            page.beginFileImport(filePath.text.trim())
                        }
                        jsonDialog.close()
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
            if (p.length > 0) {
                filePath.text = p
                page.beginFileImport(p)
            }
        }
    }
}
