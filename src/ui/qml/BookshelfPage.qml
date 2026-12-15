import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import QtQuick.Dialogs

// 书架 —— 对照 legado BookshelfFragment1 / item_bookshelf_list / item_bookshelf_grid：
//   · 顶栏：标题「书架」+ 搜索图标 + 更多菜单（legado menu/main_bookshelf）
//   · 顶栏下方：可横滑的分组 Tab 行（全部 / 各分组），选中项 accent 下划线
//   · 列表：扁平无卡片行 = 66x90 封面 + 书名 16 + 作者/更新时间 + 已读章节 + 最新章节，
//     右上角未读角标（未读章数 = 总章数 - 当前章 - 1）
//   · 网格：2:3 封面 + 书名（最多两行、居中），无卡片边框
//   · 长按书本弹菜单；排序 / 布局 / 分组 / 导入 / 批量管理收进「更多」溢出菜单
Page {
    id: page
    property var nav: null
    readonly property string pageName: "shelf"
    title: "书架"
    background: Rectangle { color: uiPalette.bg }

    readonly property color barText: platform.isMobile ? "#FFFFFF" : uiPalette.text
    readonly property color barBg: platform.isMobile ? uiPalette.primary : uiPalette.surface
    readonly property color barSubText: platform.isMobile ? Qt.rgba(1, 1, 1, 0.72) : uiPalette.subText
    readonly property bool compact: width < 520
    property string menuUrl: ""
    property string menuName: ""
    property int menuIndex: -1

    // 批量管理（对应 legado 书架多选 / BookshelfManageActivity）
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

    // legado Book.getUnreadChapterNum()：总章数 - 已读章索引 - 1
    function unreadCount(idx) {
        if (idx < 0 || idx >= app.shelf.count)
            return 0
        var m = app.shelf.get(idx)
        if (!m)
            return 0
        return Math.max(0, (m.chapterCount || 0) - (m.chapterIndex || 0) - 1)
    }

    // legado toTimeAgo 的简化版：最近更新时间（毫秒时间戳）
    function timeAgo(ms) {
        if (!ms || ms <= 0)
            return ""
        var diff = Math.max(0, Date.now() - ms)
        var min = Math.floor(diff / 60000)
        if (min < 1) return "刚刚"
        if (min < 60) return min + "分钟前"
        var hr = Math.floor(min / 60)
        if (hr < 24) return hr + "小时前"
        var day = Math.floor(hr / 24)
        if (day < 30) return day + "天前"
        var d = new Date(ms)
        return (d.getMonth() + 1) + "-" + ("0" + d.getDate()).slice(-2)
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

    // ---- 顶栏（标题 + 搜索 + 更多）与分组 Tab ----
    Rectangle {
        id: header
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: page.selecting ? 52 : (tabsRow.visible ? 92 : 52)
        color: barBg

        // 行 1：标题栏（52dp）
        Item {
            id: bar
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            height: 52

            RowLayout {
                anchors.fill: parent
                visible: page.selecting
                anchors.leftMargin: 8
                anchors.rightMargin: 6
                spacing: 2
                Button {
                    text: "全选"
                    flat: true
                    onClicked: page.selectAll()
                    contentItem: Text { text: "全选"; color: barText; font.pixelSize: 14 }
                    background: Rectangle { color: "transparent" }
                }
                Button {
                    text: "全不选"
                    flat: true
                    onClicked: page.clearSelection()
                    contentItem: Text { text: "全不选"; color: barText; font.pixelSize: 14 }
                    background: Rectangle { color: "transparent" }
                }
                Text {
                    text: "已选 " + page.selectedCount() + " 本"
                    color: barText
                    font.pixelSize: 13
                    Layout.leftMargin: 6
                }
                Item { Layout.fillWidth: true }
                Button {
                    text: "完成"
                    flat: true
                    onClicked: page.exitSelect()
                    contentItem: Text { text: "完成"; color: barText; font.pixelSize: 14 }
                    background: Rectangle { color: "transparent" }
                }
            }

            RowLayout {
                anchors.fill: parent
                visible: !page.selecting
                anchors.leftMargin: 16
                anchors.rightMargin: 6
                spacing: 0
                Text {
                    text: "书架"
                    color: barText
                    font.pixelSize: 19
                    font.bold: true
                }
                Item { Layout.fillWidth: true }
                Item {
                    Layout.preferredWidth: 44
                    Layout.fillHeight: true
                    GlyphIcon { anchors.centerIn: parent; name: "search"; size: 20; color: barText }
                    MouseArea { anchors.fill: parent; onClicked: nav.openSearch() }
                }
                Item {
                    id: moreBtn
                    Layout.preferredWidth: 44
                    Layout.fillHeight: true
                    GlyphIcon { anchors.centerIn: parent; name: "more"; size: 20; color: barText }
                    MouseArea { anchors.fill: parent; onClicked: shelfMenu.popup(moreBtn, 0, moreBtn.height) }
                }
            }
        }

        // 行 2：分组 Tab（legado TabLayout MODE_SCROLLABLE）
        Rectangle {
            id: tabsRow
            anchors.top: bar.bottom
            anchors.left: parent.left
            anchors.right: parent.right
            height: 40
            visible: !page.selecting && app.shelf.count > 0
            color: barBg

            Flickable {
                anchors.fill: parent
                anchors.leftMargin: 8
                anchors.rightMargin: 8
                contentWidth: tabs.implicitWidth
                contentHeight: height
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                flickableDirection: Flickable.HorizontalFlick
                Row {
                    id: tabs
                    height: parent.height
                    spacing: 0
                    Repeater {
                        model: app.shelfGroupCounts
                        Item {
                            readonly property bool active: (app.shelfGroup || "") === (modelData.name || "")
                            width: tabLabel.implicitWidth + 28
                            height: tabs.height
                            Text {
                                id: tabLabel
                                anchors.centerIn: parent
                                text: modelData.label || "全部"
                                color: parent.active ? barText : page.barSubText
                                font.pixelSize: 14
                                font.bold: parent.active
                            }
                            Rectangle {
                                anchors.bottom: parent.bottom
                                anchors.horizontalCenter: parent.horizontalCenter
                                width: tabLabel.implicitWidth + 12
                                height: 2
                                radius: 1
                                color: uiPalette.accent
                                visible: parent.active
                            }
                            MouseArea {
                                anchors.fill: parent
                                onClicked: app.shelfGroup = modelData.name || ""
                            }
                        }
                    }
                }
            }
            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: 1
                color: platform.isMobile ? Qt.rgba(1, 1, 1, 0.16) : uiPalette.border
            }
        }
    }

    // 更多菜单（对应 legado menu/main_bookshelf：搜索单独放顶栏，其余收进溢出）
    Menu {
        id: shelfMenu
        MenuItem { text: "更新书架"; onTriggered: app.updateShelf() }
        MenuItem {
            text: importPanel.visible ? "收起导入面板" : "导入本地 / 网络书籍"
            onTriggered: importPanel.visible = !importPanel.visible
        }
        MenuItem {
            text: "管理书架（批量）"
            onTriggered: {
                page.clearSelection()
                page.selecting = true
            }
        }
        MenuSeparator {}
        MenuItem {
            text: "新建分组…"
            onTriggered: newGroupDialog.open()
        }
        MenuItem {
            text: "删除当前分组"
            visible: app.shelfGroup.length > 0
            onTriggered: app.removeBookGroup(app.shelfGroup)
        }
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
        anchors.top: header.bottom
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

    // 空书架（legado string: 书架还空着，先去搜索书籍或从发现里添加吧！）
    Item {
        anchors.centerIn: parent
        visible: app.shelf.count === 0 && !importPanel.visible
        width: 300; height: 190
        GlyphIcon {
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.top: parent.top
            name: "books"; size: 60; color: uiPalette.borderStrong
        }
        Text {
            anchors.top: parent.top; anchors.topMargin: 78
            anchors.horizontalCenter: parent.horizontalCenter
            text: "书架还空着"
            color: uiPalette.text
            font.pixelSize: 17
            font.bold: true
        }
        Text {
            anchors.top: parent.top; anchors.topMargin: 108
            anchors.horizontalCenter: parent.horizontalCenter
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: "先去搜索书籍，或从右上角菜单导入本地书籍吧！"
            color: uiPalette.subText
            font.pixelSize: 13
            wrapMode: Text.Wrap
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

    // 未读角标（legado BadgeView：右下角数字角标 / 无未读不显示）
    component UnreadBadge: Rectangle {
        property int count: 0
        visible: count > 0
        width: count > 99 ? 30 : 18
        height: 18
        radius: 9
        color: uiPalette.accent
        Text {
            anchors.centerIn: parent
            text: parent.count > 99 ? "99+" : String(parent.count)
            color: "#FFFFFF"
            font.pixelSize: 10
            font.bold: true
        }
    }

    // 选择态圆点勾选（批量管理）
    component SelectDot: Rectangle {
        id: dot
        property string bookUrl: ""
        visible: page.selecting
        width: 22
        height: 22
        radius: 11
        color: page.selectedUrls[bookUrl] ? uiPalette.accent : uiPalette.surface
        border.color: page.selectedUrls[bookUrl] ? uiPalette.accent : uiPalette.borderStrong
        GlyphIcon {
            anchors.centerIn: parent
            name: "check"
            size: 14
            color: "#FFFFFF"
            visible: page.selectedUrls[dot.bookUrl] === true
        }
    }

    // 网格视图（legado item_bookshelf_grid：无卡片，2:3 封面 + 2 行书名）
    GridView {
        id: grid
        visible: app.shelfGrid
        anchors.top: importPanel.visible ? importPanel.bottom : header.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: page.selecting ? batchBar.top : parent.bottom
        clip: true
        readonly property int columns: Math.max(3, Math.floor(width / 112))
        cellWidth: width / columns
        cellHeight: (cellWidth - 16) * 1.45 + 48
        model: app.shelf
        delegate: Item {
            width: grid.cellWidth
            height: grid.cellHeight

            Rectangle {
                id: gridCover
                anchors.top: parent.top
                anchors.topMargin: 8
                anchors.horizontalCenter: parent.horizontalCenter
                width: parent.width - 16
                height: width * 1.45
                radius: 2
                clip: true
                gradient: Gradient {
                    GradientStop { position: 0.0; color: uiPalette.heroStart }
                    GradientStop { position: 1.0; color: uiPalette.heroEnd }
                }
                Image {
                    id: gridCoverImage
                    anchors.fill: parent
                    visible: model.cover !== "" && model.cover !== undefined
                    source: model.cover || ""
                    fillMode: Image.PreserveAspectCrop
                    asynchronous: true
                    cache: true
                    sourceSize.width: 240
                    sourceSize.height: 348
                    opacity: status === Image.Ready ? 1 : 0
                    Behavior on opacity { NumberAnimation { duration: 120 } }
                }
                Text {
                    anchors.centerIn: parent
                    visible: gridCoverImage.status !== Image.Ready
                    text: model.name ? model.name.charAt(0) : "书"
                    color: "#FFFFFF"
                    font.pixelSize: Math.max(24, gridCover.width * 0.40)
                    font.bold: true
                }
            }

            Text {
                anchors.top: gridCover.bottom
                anchors.topMargin: 6
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.leftMargin: 6
                anchors.rightMargin: 6
                text: model.name
                color: uiPalette.text
                font.pixelSize: 12
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                maximumLineCount: 2
                elide: Text.ElideRight
                lineHeight: 1.15
            }

            UnreadBadge {
                anchors.top: gridCover.top
                anchors.right: gridCover.right
                anchors.topMargin: -4
                anchors.rightMargin: -4
                count: page.unreadCount(index)
            }

            SelectDot {
                anchors.top: gridCover.top
                anchors.right: gridCover.right
                anchors.topMargin: 4
                anchors.rightMargin: 4
                bookUrl: model.url
            }

            Rectangle {
                anchors.fill: parent
                color: gridMouse.pressed ? uiPalette.cardHover : "transparent"
            }
            MouseArea {
                id: gridMouse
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

    // 列表视图（legado item_bookshelf_list：扁平行、66x90 封面、四行文字）
    ListView {
        id: bookList
        visible: !app.shelfGrid
        anchors.top: importPanel.visible ? importPanel.bottom : header.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: page.selecting ? batchBar.top : parent.bottom
        clip: true
        spacing: 0
        model: app.shelf
        delegate: Item {
            width: bookList.width
            height: 116

            Rectangle {
                anchors.fill: parent
                color: listMouse.pressed ? uiPalette.cardHover : "transparent"
            }

            Rectangle {
                id: listCover
                anchors.left: parent.left
                anchors.leftMargin: 16
                anchors.verticalCenter: parent.verticalCenter
                width: 66
                height: 90
                radius: 2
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
                    sourceSize.width: 132
                    sourceSize.height: 180
                    opacity: status === Image.Ready ? 1 : 0
                    Behavior on opacity { NumberAnimation { duration: 120 } }
                }
                Text {
                    anchors.centerIn: parent
                    visible: listCoverImage.status !== Image.Ready
                    text: model.name ? model.name.charAt(0) : "书"
                    color: "#FFFFFF"
                    font.pixelSize: 26
                    font.bold: true
                }
            }

            ColumnLayout {
                anchors.left: listCover.right
                anchors.leftMargin: 10
                anchors.right: parent.right
                anchors.rightMargin: 16
                anchors.top: parent.top
                anchors.topMargin: 12
                anchors.bottom: parent.bottom
                anchors.bottomMargin: 10
                spacing: 2

                Text {
                    Layout.fillWidth: true
                    text: model.name
                    color: uiPalette.text
                    font.pixelSize: 16
                    elide: Text.ElideRight
                    maximumLineCount: 1
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    Text {
                        Layout.fillWidth: true
                        text: model.author || "未知作者"
                        color: uiPalette.subText
                        font.pixelSize: 13
                        elide: Text.ElideRight
                        maximumLineCount: 1
                    }
                    Text {
                        text: page.timeAgo(model.latestChapterTime)
                        color: uiPalette.subText
                        font.pixelSize: 13
                        visible: text.length > 0
                    }
                }
                Text {
                    Layout.fillWidth: true
                    text: "读到  " + (model.durChapterTitle || (model.chapterCount > 0
                          ? "第 " + (model.chapterIndex + 1) + " 章" : "尚未开始"))
                    color: uiPalette.subText
                    font.pixelSize: 13
                    elide: Text.ElideRight
                    maximumLineCount: 1
                }
                Text {
                    Layout.fillWidth: true
                    text: "最新  " + (model.latest || "暂无目录")
                    color: uiPalette.subText
                    font.pixelSize: 13
                    elide: Text.ElideRight
                    maximumLineCount: 1
                }
            }

            UnreadBadge {
                anchors.top: parent.top
                anchors.topMargin: 14
                anchors.right: parent.right
                anchors.rightMargin: 16
                count: page.unreadCount(index)
            }

            SelectDot {
                anchors.verticalCenter: parent.verticalCenter
                anchors.right: parent.right
                anchors.rightMargin: 12
                bookUrl: model.url
            }

            MouseArea {
                id: listMouse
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
}
