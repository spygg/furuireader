import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import QtQuick.Dialogs

// 书架（对应 legado BookshelfFragment）：网格 / 列表两种布局，支持排序、置顶、更新与长按菜单。
Page {
    id: page
    property var nav: null
    readonly property string pageName: "shelf"
    title: "书架"
    background: Rectangle { color: uiPalette.bg }

    readonly property color barText: platform.isMobile ? "#FFFFFF" : uiPalette.text
    readonly property color barBg: platform.isMobile ? uiPalette.primary : uiPalette.surface
    readonly property bool compact: width < 520
    property string menuUrl: ""
    property string menuName: ""
    property int menuIndex: -1

    // 批量管理（对应 legado 书架多选）
    property bool selecting: false
    property var selectedUrls: ({})
    function selectedCount() { return Object.keys(selectedUrls).length }
    function toggleSelect(url) {
        var s = Object.assign({}, selectedUrls)
        if (s[url]) delete s[url]
        else s[url] = true
        selectedUrls = s
    }
    function selectAll() {
        var s = ({})
        for (var i = 0; i < app.shelf.count; ++i)
            s[app.shelf.get(i).url] = true
        selectedUrls = s
    }
    function clearSelection() {
        selectedUrls = ({})
    }
    function exitSelect() {
        selecting = false
        selectedUrls = ({})
    }

    function openBookMenu(bookUrl, bookName, row) {
        menuUrl = bookUrl
        menuName = bookName
        menuIndex = row
        bookMenu.popup()
    }

    // 本地 TXT 导入：手动输入路径与原生文件选择共用同一条导入路径。
    function importLocalPath(path) {
        var p = String(path || "").trim()
        if (p.length === 0)
            return
        app.importLocalBook(p)
        pathField.text = ""
        importPanel.visible = false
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
            anchors.rightMargin: 6
            spacing: 2

            Button {
                visible: page.selecting
                text: "全选"
                flat: true
                onClicked: page.selectAll()
                contentItem: Text { text: "全选"; color: barText; font.pixelSize: 14 }
                background: Rectangle { color: "transparent" }
            }
            Button {
                visible: page.selecting
                text: "全不选"
                flat: true
                onClicked: page.clearSelection()
                contentItem: Text { text: "全不选"; color: barText; font.pixelSize: 14 }
                background: Rectangle { color: "transparent" }
            }
            Text {
                visible: page.selecting
                text: "已选 " + page.selectedCount() + " 本"
                color: barText
                font.pixelSize: 13
                Layout.leftMargin: 6
            }
            Item { visible: page.selecting; Layout.fillWidth: true }
            Button {
                visible: page.selecting
                text: "完成"
                flat: true
                onClicked: page.exitSelect()
                contentItem: Text { text: "完成"; color: barText; font.pixelSize: 14 }
                background: Rectangle { color: "transparent" }
            }

            Button {
                id: importBtn
                visible: !page.selecting
                text: page.compact ? "" : "导入 TXT"
                flat: true
                onClicked: importPanel.visible = !importPanel.visible
                contentItem: RowLayout {
                    spacing: 6
                    GlyphIcon { name: "import"; size: 18; color: barText }
                    Text {
                        visible: importBtn.text.length > 0
                        text: importBtn.text; color: barText; font.pixelSize: 14
                        verticalAlignment: Text.AlignVCenter
                    }
                }
                background: Rectangle { color: "transparent" }
            }
            Button {
                id: searchBtn
                visible: !page.selecting
                text: page.compact ? "" : "搜索在线书"
                flat: true
                onClicked: nav.openSearch()
                contentItem: RowLayout {
                    spacing: 6
                    GlyphIcon { name: "search"; size: 18; color: barText }
                    Text {
                        visible: searchBtn.text.length > 0
                        text: searchBtn.text; color: barText; font.pixelSize: 14
                        verticalAlignment: Text.AlignVCenter
                    }
                }
                background: Rectangle { color: "transparent" }
            }
            Button {
                id: sourceBtn
                visible: !page.selecting
                text: page.compact ? "" : "书源"
                flat: true
                onClicked: nav.openSources()
                contentItem: RowLayout {
                    spacing: 6
                    GlyphIcon { name: "source"; size: 18; color: barText }
                    Text {
                        visible: sourceBtn.text.length > 0
                        text: sourceBtn.text; color: barText; font.pixelSize: 14
                        verticalAlignment: Text.AlignVCenter
                    }
                }
                background: Rectangle { color: "transparent" }
            }
            Item { visible: !page.selecting; Layout.fillWidth: true }
            Button {
                visible: !page.selecting
                flat: true
                implicitWidth: 38
                padding: 0
                onClicked: app.shelfGrid = !app.shelfGrid
                contentItem: GlyphIcon {
                    name: app.shelfGrid ? "list" : "books"
                    size: 19
                    color: barText
                }
                background: Rectangle { color: "transparent" }
            }
            Rectangle {
                visible: !page.selecting
                radius: 11
                height: 22
                implicitWidth: groupText.implicitWidth + 18
                color: platform.isMobile ? Qt.rgba(1, 1, 1, 0.18) : uiPalette.primaryLight
                Text {
                    id: groupText
                    anchors.centerIn: parent
                    text: (app.shelfGroup.length > 0 ? app.shelfGroup + " · " : "") + app.shelf.count + " 本"
                    color: platform.isMobile ? "#FFFFFF" : uiPalette.primary
                    font.pixelSize: 12
                }
                MouseArea { anchors.fill: parent; onClicked: groupMenu.popup() }
            }
            Item {
                visible: !page.selecting
                Layout.preferredWidth: 38
                Layout.fillHeight: true
                GlyphIcon { anchors.centerIn: parent; name: "more"; size: 20; color: barText }
                MouseArea { anchors.fill: parent; onClicked: shelfMenu.popup() }
            }
        }
    }

    Menu {
        id: shelfMenu
        MenuItem { text: "更新书架"; onTriggered: app.updateShelf() }
        MenuSeparator {}
        MenuItem {
            text: "按最近阅读排序"
            checkable: true; checked: app.shelfSort === "recent"
            onTriggered: app.shelfSort = "recent"
        }
        MenuItem {
            text: "按书名排序"
            checkable: true; checked: app.shelfSort === "name"
            onTriggered: app.shelfSort = "name"
        }
        MenuItem {
            text: "按最近更新排序"
            checkable: true; checked: app.shelfSort === "update"
            onTriggered: app.shelfSort = "update"
        }
        MenuItem {
            text: "按导入顺序"
            checkable: true; checked: app.shelfSort === "order"
            onTriggered: app.shelfSort = "order"
        }
        MenuSeparator {}
        MenuItem {
            text: app.shelfGrid ? "切换为列表视图" : "切换为网格视图"
            onTriggered: app.shelfGrid = !app.shelfGrid
        }
        MenuSeparator {}
        MenuItem {
            text: "管理书架（批量）"
            onTriggered: {
                page.clearSelection()
                page.selecting = true
            }
        }
    }

    Menu {
        id: groupMenu
        Repeater {
            model: app.shelfGroupCounts
            MenuItem {
                text: (modelData.label || "全部") + "（" + modelData.count + "）"
                checkable: true
                checked: (app.shelfGroup || "") === (modelData.name || "")
                onTriggered: app.shelfGroup = modelData.name || ""
            }
        }
        MenuSeparator {}
        MenuItem { text: "新建分组…"; onTriggered: newGroupDialog.open() }
        MenuItem {
            text: "删除当前分组"
            visible: app.shelfGroup.length > 0
            onTriggered: app.removeBookGroup(app.shelfGroup)
        }
    }

    Dialog {
        id: newGroupDialog
        anchors.centerIn: parent
        modal: true
        title: "新建分组"
        standardButtons: Dialog.Ok | Dialog.Cancel
        width: Math.min(page.width - 32, 320)
        TextField {
            id: newGroupField
            width: parent.width
            placeholderText: "分组名称"
            selectByMouse: true
            color: uiPalette.text
            background: Rectangle { color: uiPalette.surface2; radius: 6; border.color: uiPalette.border }
        }
        onAccepted: {
            if (newGroupField.text.length > 0) {
                app.addBookGroup(newGroupField.text)
                app.shelfGroup = newGroupField.text
            }
            newGroupField.clear()
        }
    }

    Dialog {
        id: moveDialog
        anchors.centerIn: parent
        modal: true
        title: "移动 " + page.selectedCount() + " 本书到分组"
        standardButtons: Dialog.NoButton
        width: Math.min(page.width - 32, 360)
        ColumnLayout {
            width: parent.width
            spacing: 8
            Repeater {
                model: app.bookGroups
                Button {
                    Layout.fillWidth: true
                    text: modelData
                    onClicked: {
                        app.moveBooksToGroup(Object.keys(page.selectedUrls), modelData)
                        moveDialog.close()
                        page.exitSelect()
                    }
                }
            }
            Button {
                Layout.fillWidth: true
                text: "未分组"
                onClicked: {
                    app.moveBooksToGroup(Object.keys(page.selectedUrls), "")
                    moveDialog.close()
                    page.exitSelect()
                }
            }
            Rectangle { Layout.fillWidth: true; height: 1; color: uiPalette.divider }
            TextField {
                id: routeField
                Layout.fillWidth: true
                placeholderText: "或输入新分组名称"
                selectByMouse: true
                color: uiPalette.text
                background: Rectangle { color: uiPalette.surface2; radius: 6; border.color: uiPalette.border }
            }
            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                Button { text: "取消"; onClicked: moveDialog.close() }
                Button {
                    text: "移动"
                    highlighted: true
                    onClicked: {
                        if (routeField.text.length === 0)
                            return
                        app.moveBooksToGroup(Object.keys(page.selectedUrls), routeField.text)
                        routeField.clear()
                        moveDialog.close()
                        page.exitSelect()
                    }
                }
            }
        }
    }

    Menu {
        id: bookMenu
        MenuItem {
            text: "书籍详情"
            onTriggered: nav.openDetail(app.shelfBookAt(page.menuIndex))
        }
        MenuItem { text: "置顶"; onTriggered: app.topBook(page.menuUrl) }
        MenuItem { text: "更新目录"; onTriggered: app.updateBook(page.menuUrl) }
        MenuItem {
            text: "移出书架"
            onTriggered: {
                confirmDelete.bookUrl = page.menuUrl
                confirmDelete.open()
            }
        }
    }

    Dialog {
        id: confirmDelete
        property string bookUrl: ""
        anchors.centerIn: parent
        modal: true
        title: "移出书架"
        width: Math.min(page.width - 48, 360)
        standardButtons: Dialog.Ok | Dialog.Cancel
        Label {
            width: parent.width
            wrapMode: Text.Wrap
            text: "确定将《" + page.menuName + "》移出书架？"
            color: uiPalette.text
        }
        onAccepted: { if (bookUrl.length > 0) app.removeBook(bookUrl) }
    }

    // 原生文件选择：桌面直接拿 file://；Android 由 Activity 把 content:// 复制到可读取路径。
    FileDialog {
        id: bookFileDialog
        title: "选择 TXT / EPUB 书籍"
        nameFilters: ["书籍 (*.txt *.epub)", "所有文件 (*)"]
        onAccepted: {
            var u = ""
            if (selectedFiles && selectedFiles.length > 0)
                u = selectedFiles[0].toString()
            else if (fileUrls && fileUrls.length > 0)
                u = fileUrls[0].toString()
            else if (fileUrl)
                u = fileUrl.toString()
            var p = platform.importBookUri(u)
            if (p.length > 0)
                page.importLocalPath(p)
        }
    }

    Rectangle {
        id: importPanel
        anchors.top: bar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        height: 116
        visible: false
        color: uiPalette.surface
        Rectangle {
            anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
            height: 1; color: uiPalette.border
        }
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 8
            spacing: 6
            RowLayout {
                Layout.fillWidth: true
                TextField {
                    id: pathField
                    Layout.fillWidth: true
                    placeholderText: "选择文件，或粘贴书籍完整路径，例如 G:/books/小说.txt / 小说.epub"
                    color: uiPalette.text
                    selectByMouse: true
                    background: Rectangle { color: uiPalette.surface2; radius: 6; border.color: uiPalette.border }
                }
                Button {
                    text: "选择文件"
                    onClicked: bookFileDialog.open()
                }
                Button {
                    text: "导入"
                    highlighted: true
                    onClicked: page.importLocalPath(pathField.text)
                }
            }
            RowLayout {
                Layout.fillWidth: true
                TextField {
                    id: bookUrlField
                    Layout.fillWidth: true
                    placeholderText: "或粘贴书籍下载地址 http(s)://…（TXT / EPUB）"
                    color: uiPalette.text
                    selectByMouse: true
                    background: Rectangle { color: uiPalette.surface2; radius: 6; border.color: uiPalette.border }
                }
                Button {
                    text: "下载导入"
                    highlighted: true
                    enabled: bookUrlField.text.length > 0 && !app.busy
                    onClicked: {
                        app.importBookFromUrl(bookUrlField.text.trim())
                        bookUrlField.clear()
                        importPanel.visible = false
                    }
                }
            }
        }
    }

    Item {
        anchors.centerIn: parent
        visible: app.shelf.count === 0 && !importPanel.visible
        width: 260; height: 180
        GlyphIcon {
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.top: parent.top
            name: "books"; size: 56; color: uiPalette.borderStrong
        }
        Text {
            anchors.top: parent.top; anchors.topMargin: 72
            anchors.horizontalCenter: parent.horizontalCenter
            text: "书架还是空的"
            color: uiPalette.text
            font.pixelSize: 16
            font.bold: true
        }
        Text {
            anchors.top: parent.top; anchors.topMargin: 102
            anchors.horizontalCenter: parent.horizontalCenter
            text: "导入本地 TXT，或添加书源后在线搜索"
            color: uiPalette.subText
            font.pixelSize: 12
        }
    }

    Rectangle {
        id: batchBar
        visible: page.selecting
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 56
        color: uiPalette.surface
        Rectangle {
            anchors.top: parent.top; anchors.left: parent.left; anchors.right: parent.right
            height: 1; color: uiPalette.border
        }
        RowLayout {
            anchors.fill: parent
            anchors.margins: 8
            spacing: 10
            Button {
                text: "移动分组"
                Layout.fillWidth: true
                onClicked: moveDialog.open()
            }
            Button {
                text: "移出书架"
                Layout.fillWidth: true
                onClicked: batchDelete.open()
            }
            Button {
                text: "取消"
                Layout.fillWidth: true
                onClicked: page.exitSelect()
            }
        }
    }

    Dialog {
        id: batchDelete
        anchors.centerIn: parent
        modal: true
        title: "移出书架"
        standardButtons: Dialog.Ok | Dialog.Cancel
        Label {
            text: "确定将选中的 " + page.selectedCount() + " 本书移出书架？"
            color: uiPalette.text
        }
        onAccepted: {
            app.removeBooks(Object.keys(page.selectedUrls))
            page.exitSelect()
        }
    }

    // 网格视图
    GridView {
        id: grid
        visible: app.shelfGrid
        anchors.top: importPanel.visible ? importPanel.bottom : bar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: page.selecting ? batchBar.top : parent.bottom
        anchors.margins: 12
        clip: true
        readonly property int columns: Math.max(2, Math.floor(width / 128))
        cellWidth: width / columns
        cellHeight: cellWidth * 1.38
        model: app.shelf
        delegate: Item {
            width: grid.cellWidth - 12
            height: grid.cellHeight - 12

            Rectangle {
                anchors.fill: parent
                radius: 8
                color: uiPalette.surface
                border.color: uiPalette.border
                border.width: 1
            }

            // legado 书封：优先显示书源封面，缺图时回退为渐变色块 + 书名首字
            Rectangle {
                id: cover
                anchors.top: parent.top
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.topMargin: 10
                width: Math.min(parent.width * 0.56, 84)
                height: width * 1.34
                radius: 4
                clip: true
                gradient: Gradient {
                    GradientStop { position: 0.0; color: uiPalette.heroStart }
                    GradientStop { position: 1.0; color: uiPalette.heroEnd }
                }
                Image {
                    id: coverImage
                    anchors.fill: parent
                    visible: model.cover !== "" && model.cover !== undefined
                    source: model.cover || ""
                    fillMode: Image.PreserveAspectCrop
                    asynchronous: true
                    cache: true
                    sourceSize.width: 168
                    sourceSize.height: 224
                    // 网络封面加载失败 / 加载中时保持透明，露出下面的渐变+首字，
                    // 不能再像以前那样盖住 fallback（空白封面）。
                    opacity: status === Image.Ready ? 1 : 0
                    Behavior on opacity { NumberAnimation { duration: 120 } }
                }
                Rectangle {
                    anchors.left: parent.left
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    width: 4
                    visible: coverImage.status !== Image.Ready
                    color: Qt.rgba(0, 0, 0, 0.18)
                }
                Text {
                    anchors.centerIn: parent
                    visible: coverImage.status !== Image.Ready
                    text: model.name ? model.name.charAt(0) : "书"
                    color: "#FFFFFF"
                    font.pixelSize: Math.max(22, cover.width * 0.42)
                    font.bold: true
                }
            }

            Label {
                anchors.top: cover.bottom
                anchors.topMargin: 9
                anchors.left: parent.left
                anchors.right: parent.right
                text: model.name
                color: uiPalette.text
                font.pixelSize: 14
                font.bold: true
                elide: Text.ElideRight
                horizontalAlignment: Text.AlignHCenter
            }
            Label {
                anchors.top: cover.bottom
                anchors.topMargin: 29
                anchors.left: parent.left
                anchors.right: parent.right
                text: model.author || "未知作者"
                color: uiPalette.subText
                font.pixelSize: 11
                elide: Text.ElideRight
                horizontalAlignment: Text.AlignHCenter
            }

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.bottomMargin: 10
                anchors.leftMargin: 12
                anchors.rightMargin: 12
                height: 4
                radius: 2
                color: uiPalette.surface2
                Rectangle {
                    width: parent.width * (model.progress || 0) / 100
                    height: parent.height
                    radius: 2
                    color: uiPalette.primary
                }
            }

            Rectangle {
                visible: page.selecting
                anchors.top: parent.top
                anchors.right: parent.right
                anchors.topMargin: 6
                anchors.rightMargin: 6
                width: 22
                height: 22
                radius: 11
                color: page.selectedUrls[model.url] ? uiPalette.primary : uiPalette.surface
                border.color: page.selectedUrls[model.url] ? uiPalette.primary : uiPalette.borderStrong
                GlyphIcon {
                    anchors.centerIn: parent
                    name: "check"
                    size: 14
                    color: "#FFFFFF"
                    visible: page.selectedUrls[model.url] === true
                }
            }

            MouseArea {
                anchors.fill: parent
                onClicked: {
                    if (page.selecting) {
                        page.toggleSelect(model.url)
                    } else {
                        app.openShelfBook(index)
                        nav.openReader()
                    }
                }
                onPressAndHold: if (!page.selecting) page.openBookMenu(model.url, model.name, index)
            }
        }
    }

    // 列表视图
    ListView {
        id: bookList
        visible: !app.shelfGrid
        anchors.top: importPanel.visible ? importPanel.bottom : bar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: page.selecting ? batchBar.top : parent.bottom
        anchors.margins: 12
        clip: true
        spacing: 8
        model: app.shelf
        delegate: Rectangle {
            width: bookList.width - 4
            height: 86
            radius: 8
            color: uiPalette.surface
            border.color: uiPalette.border
            border.width: 1

            RowLayout {
                anchors.fill: parent
                anchors.margins: 10
                spacing: 12

                Rectangle {
                    Layout.preferredWidth: 42
                    Layout.preferredHeight: 56
                    radius: 4
                    clip: true
                    gradient: Gradient {
                        GradientStop { position: 0.0; color: uiPalette.heroStart }
                        GradientStop { position: 1.0; color: uiPalette.heroEnd }
                    }
                    Image {
                        id: listCoverImage
                        anchors.fill: parent
                        visible: model.cover !== "" && model.cover !== undefined
                        source: model.cover || ""
                        fillMode: Image.PreserveAspectCrop
                        asynchronous: true
                        cache: true
                        sourceSize.width: 84
                        sourceSize.height: 112
                        opacity: status === Image.Ready ? 1 : 0
                        Behavior on opacity { NumberAnimation { duration: 120 } }
                    }
                    Text {
                        anchors.centerIn: parent
                        visible: listCoverImage.status !== Image.Ready
                        text: model.name ? model.name.charAt(0) : "书"
                        color: "#FFFFFF"
                        font.pixelSize: 20
                        font.bold: true
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 3
                    Label {
                        text: model.name
                        color: uiPalette.text
                        font.pixelSize: 15
                        font.bold: true
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                    Label {
                        text: (model.author || "未知作者")
                              + (model.chapterCount > 0 ? "  ·  已读 " + (model.chapterIndex + 1) + "/" + model.chapterCount + " 章" : "")
                        color: uiPalette.subText
                        font.pixelSize: 11
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                    Rectangle {
                        Layout.fillWidth: true
                        height: 4
                        radius: 2
                        color: uiPalette.surface2
                        Rectangle {
                            width: parent.width * (model.progress || 0) / 100
                            height: parent.height
                            radius: 2
                            color: uiPalette.primary
                        }
                    }
                }

                Rectangle {
                    visible: page.selecting
                    Layout.preferredWidth: 22
                    Layout.preferredHeight: 22
                    radius: 11
                    color: page.selectedUrls[model.url] ? uiPalette.primary : uiPalette.surface
                    border.color: page.selectedUrls[model.url] ? uiPalette.primary : uiPalette.borderStrong
                    GlyphIcon {
                        anchors.centerIn: parent
                        name: "check"
                        size: 14
                        color: "#FFFFFF"
                        visible: page.selectedUrls[model.url] === true
                    }
                }
                GlyphIcon {
                    visible: !page.selecting
                    name: "chevron"
                    size: 18
                    color: uiPalette.borderStrong
                }
            }

            MouseArea {
                anchors.fill: parent
                onClicked: {
                    if (page.selecting) {
                        page.toggleSelect(model.url)
                    } else {
                        app.openShelfBook(index)
                        nav.openReader()
                    }
                }
                onPressAndHold: if (!page.selecting) page.openBookMenu(model.url, model.name, index)
            }
        }
    }
}
