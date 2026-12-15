import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import QtQuick.Dialogs

Page {
    id: page
    property var nav: null
    readonly property string pageName: "detail"
    title: book.name || "书籍详情"
    property var book: ({})
    readonly property int shelfRevision: app.shelf ? app.shelf.count : 0
    function onShelf() {
        var rev = shelfRevision
        return rev >= 0 && (book.inShelf === true || (book.url && app.isBookOnShelf(book.url)))
    }
    background: Rectangle { color: uiPalette.bg }

    readonly property color barText: platform.isMobile ? "#FFFFFF" : uiPalette.text
    readonly property color barBg: platform.isMobile ? uiPalette.primary : uiPalette.surface

    function coverSource(url) {
        if (!url)
            return ""
        if (url.indexOf("http://") === 0 || url.indexOf("https://") === 0
                || url.indexOf("file:") === 0 || url.indexOf("qrc:") === 0)
            return url
        return platform.toFileUrl(url)
    }

    Rectangle {
        id: detailBar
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
            anchors.rightMargin: 12
            spacing: 4
            Item {
                Layout.preferredWidth: 40
                Layout.fillHeight: true
                GlyphIcon { anchors.centerIn: parent; name: "back"; size: 20; color: page.barText }
                MouseArea { anchors.fill: parent; onClicked: nav.back() }
            }
            Label {
                Layout.fillWidth: true
                text: "书籍详情"
                color: page.barText
                font.pixelSize: 16
                font.bold: true
            }
            Item {
                visible: page.onShelf()
                Layout.preferredWidth: 40
                Layout.fillHeight: true
                GlyphIcon { anchors.centerIn: parent; name: "edit"; size: 19; color: page.barText }
                MouseArea { anchors.fill: parent; onClicked: editDialog.openFor(page.book.url) }
            }
        }
    }

    Flickable {
        anchors.top: detailBar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 12
        contentHeight: content.implicitHeight + 24
        clip: true
        ColumnLayout {
            id: content
            width: parent.width
            spacing: 12

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: heroRow.implicitHeight + 32
                radius: 10
                color: uiPalette.surface
                border.color: uiPalette.border
                RowLayout {
                    id: heroRow
                    anchors.fill: parent
                    anchors.margins: 16
                    spacing: 16

                    Rectangle {
                        Layout.preferredWidth: 96
                        Layout.preferredHeight: 132
                        radius: 6
                        clip: true
                        gradient: Gradient {
                            GradientStop { position: 0.0; color: uiPalette.heroStart }
                            GradientStop { position: 1.0; color: uiPalette.heroEnd }
                        }
                        Image {
                            anchors.fill: parent
                            fillMode: Image.PreserveAspectCrop
                            source: page.coverSource(book.coverUrl || "")
                        }
                        Text {
                            anchors.centerIn: parent
                            visible: !book.coverUrl
                            text: book.name ? book.name.charAt(0) : "书"
                            color: "#FFFFFF"
                            font.pixelSize: 42
                            font.bold: true
                        }
                        Rectangle {
                            anchors.right: parent.right; anchors.bottom: parent.bottom
                            anchors.margins: 4
                            width: 24; height: 24; radius: 12
                            color: "#CC000000"
                            GlyphIcon { anchors.centerIn: parent; name: "edit"; size: 13; color: "#FFFFFF" }
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: coverDialog.openFor(book.url, book.coverUrl || "", true, "image")
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 6
                        Label {
                            text: book.name || ""
                            color: uiPalette.text
                            font.pixelSize: 20
                            font.bold: true
                            wrapMode: Text.Wrap
                            Layout.fillWidth: true
                        }
                        Label {
                            text: {
                                var kind = (book.kind || "").trim()
                                return (book.author || "未知作者") + (kind.length > 0 ? "  ·  " + kind : "")
                            }
                            color: uiPalette.subText
                            font.pixelSize: 13
                            Layout.fillWidth: true
                        }
                        Rectangle {
                            radius: 10; implicitHeight: 22; implicitWidth: 68
                            color: uiPalette.primaryLight
                            Text {
                                anchors.centerIn: parent
                                text: book.originName || book.origin || "在线书源"
                                color: uiPalette.primary
                                font.pixelSize: 11
                            }
                        }
                        Item { Layout.fillHeight: true }
                        RowLayout {
                            Layout.fillWidth: true
                            Button {
                                text: page.onShelf() ? "已在书架" : "加入书架"
                                enabled: !page.onShelf()
                                onClicked: {
                                    app.addBookToShelf(book.url, book.origin)
                                    book = Object.assign({}, book, { inShelf: true })
                                }
                            }
                            Button {
                                text: book.type === 1 ? "开始播放"
                                      : (book.type === 2 ? "开始看图" : "开始阅读")
                                highlighted: true
                                onClicked: {
                                    app.openBook(book.url, book.origin)
                                    nav.openReader()
                                }
                            }
                        }
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: introCol.implicitHeight + 28
                radius: 8
                color: uiPalette.surface
                border.color: uiPalette.border
                ColumnLayout {
                    id: introCol
                    anchors.fill: parent
                    anchors.margins: 14
                    spacing: 10
                    RowLayout {
                        Layout.fillWidth: true
                        GlyphIcon { name: "chapter"; size: 18; color: uiPalette.primary }
                        Label { text: "最新章节"; color: uiPalette.subText; font.pixelSize: 12; Layout.minimumWidth: 64 }
                        Label {
                            text: book.latest || "暂无"
                            color: uiPalette.text
                            font.pixelSize: 13
                            wrapMode: Text.Wrap
                            Layout.fillWidth: true
                        }
                    }
                    Rectangle { Layout.fillWidth: true; height: 1; color: uiPalette.divider }
                    RowLayout {
                        Layout.fillWidth: true
                        GlyphIcon { name: "book"; size: 18; color: uiPalette.primary }
                        Label { text: "简介"; color: uiPalette.subText; font.pixelSize: 12; Layout.minimumWidth: 64 }
                        Item { Layout.fillWidth: true }
                    }
                    Label {
                        text: book.intro || "书源未提供简介"
                        color: uiPalette.text
                        font.pixelSize: 13
                        wrapMode: Text.Wrap
                        lineHeight: 1.5
                        Layout.fillWidth: true
                    }
                }
            }
        }
    }

    Dialog {
        id: editDialog
        anchors.centerIn: parent
        modal: true
        title: "编辑书籍信息"
        width: Math.min(page.width - 24, 440)
        standardButtons: Dialog.NoButton
        property string bookUrl: ""
        property string bookName: ""

        function openFor(url) {
            var info = app.bookInfo(url)
            if (!info || !info.url)
                return
            bookUrl = url
            bookName = info.name || ""
            nameField.text = info.name || ""
            authorField.text = info.author || ""
            coverField.text = info.coverUrl || ""
            groupField.text = info.group || ""
            introArea.text = info.intro || ""
            open()
        }

        ColumnLayout {
            width: parent.width
            spacing: 8
            Label { text: "书名"; color: uiPalette.subText; font.pixelSize: 12 }
            TextField {
                id: nameField
                Layout.fillWidth: true
                selectByMouse: true
                color: uiPalette.text
                background: Rectangle { color: uiPalette.surface2; radius: 6; border.color: uiPalette.border }
            }
            Label { text: "作者"; color: uiPalette.subText; font.pixelSize: 12 }
            TextField {
                id: authorField
                Layout.fillWidth: true
                selectByMouse: true
                color: uiPalette.text
                background: Rectangle { color: uiPalette.surface2; radius: 6; border.color: uiPalette.border }
            }
            Label { text: "封面地址（留空使用书源封面）"; color: uiPalette.subText; font.pixelSize: 12 }
            TextField {
                id: coverField
                Layout.fillWidth: true
                placeholderText: "https://…"
                selectByMouse: true
                color: uiPalette.text
                background: Rectangle { color: uiPalette.surface2; radius: 6; border.color: uiPalette.border }
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 6
                Button {
                    text: "选择图片"
                    Layout.fillWidth: true
                    onClicked: coverDialog.openFor(editDialog.bookUrl, coverField.text, false, "image", coverField)
                }
                Button {
                    text: "生成封面"
                    Layout.fillWidth: true
                    onClicked: coverDialog.openFor(editDialog.bookUrl, coverField.text, false, "generate", coverField)
                }
                Button {
                    text: "恢复书源"
                    Layout.fillWidth: true
                    onClicked: coverField.text = ""
                }
            }
            Label { text: "分组（留空为未分组）"; color: uiPalette.subText; font.pixelSize: 12 }
            TextField {
                id: groupField
                Layout.fillWidth: true
                selectByMouse: true
                color: uiPalette.text
                background: Rectangle { color: uiPalette.surface2; radius: 6; border.color: uiPalette.border }
            }
            Label { text: "简介"; color: uiPalette.subText; font.pixelSize: 12 }
            ScrollView {
                Layout.fillWidth: true
                Layout.preferredHeight: 96
                clip: true
                TextArea {
                    id: introArea
                    wrapMode: TextArea.Wrap
                    selectByMouse: true
                    color: uiPalette.text
                    background: Rectangle { color: uiPalette.surface2; radius: 6; border.color: uiPalette.border }
                }
            }
            Rectangle { Layout.fillWidth: true; height: 1; color: uiPalette.divider }
            RowLayout {
                Layout.fillWidth: true
                Button {
                    text: "删除书籍"
                    onClicked: {
                        editDialog.close()
                        confirmDelete.open()
                    }
                }
                Item { Layout.fillWidth: true }
                Button {
                    text: "取消"
                    onClicked: editDialog.close()
                }
                Button {
                    text: "保存"
                    highlighted: true
                    onClicked: {
                        var fields = {
                            "name": nameField.text,
                            "author": authorField.text,
                            "coverUrl": coverField.text,
                            "intro": introArea.text,
                            "group": groupField.text
                        }
                        if (app.saveBookInfo(editDialog.bookUrl, fields)) {
                            page.book = app.bookInfo(editDialog.bookUrl)
                            editDialog.close()
                        }
                    }
                }
            }
        }
    }

    FileDialog {
        id: coverFileDialog
        title: "选择封面图片"
        nameFilters: ["图片文件 (*.png *.jpg *.jpeg *.webp *.bmp)"]
        onAccepted: {
            // Android SAF 的 content:// 由平台层复制到应用私有目录后返回真实路径。
            var local = platform.attachPhoto(String(selectedFileUrl))
            if (!local) {
                app.setStatus("图片读取失败")
                return
            }
            coverDialog.draftPath = local
            coverDialog.previewSource = platform.toFileUrl(local)
        }
    }

    Dialog {
        id: coverDialog
        anchors.centerIn: parent
        modal: true
        width: Math.min(page.width - 24, 460)
        height: Math.min(page.height - 48, 640)
        title: "更换封面"
        standardButtons: Dialog.NoButton

        property string bookUrl: ""
        property string draftPath: ""
        property string previewSource: ""
        property bool directMode: false
        property string mode: "image"
        property var targetField: null

        function openFor(url, current, direct, initialMode, field) {
            bookUrl = url
            directMode = direct
            targetField = field || null
            mode = initialMode || "image"
            draftPath = (current && current.indexOf("http") !== 0) ? current : ""
            previewSource = page.coverSource(current || "")
            coverText.text = page.book.name || "书"
            coverColor.text = "#3F51B5"
            coverUrlInput.text = (current && current.indexOf("http") === 0) ? current : ""
            zoomSlider.value = 1
            offsetXSlider.value = 0
            offsetYSlider.value = 0
            open()
        }

        function generate() {
            var p = app.createGeneratedCover(bookUrl, coverText.text, coverColor.text)
            if (!p) {
                app.setStatus("封面生成失败")
                return
            }
            draftPath = p
            previewSource = platform.toFileUrl(p)
            mode = "image"
        }

        function apply(path) {
            if (!path) {
                app.setStatus("请先选择或生成封面")
                return
            }
            if (directMode) {
                var fields = { "coverUrl": path }
                if (app.saveBookInfo(bookUrl, fields))
                    page.book = app.bookInfo(bookUrl)
            } else if (targetField) {
                targetField.text = path
            }
            coverDialog.close()
        }

        ColumnLayout {
            anchors.fill: parent
            spacing: 8

            RowLayout {
                Layout.fillWidth: true
                spacing: 6
                Button {
                    text: "图片"; Layout.fillWidth: true
                    highlighted: coverDialog.mode === "image"
                    onClicked: coverDialog.mode = "image"
                }
                Button {
                    text: "纯色 / 首字"; Layout.fillWidth: true
                    highlighted: coverDialog.mode === "generate"
                    onClicked: coverDialog.mode = "generate"
                }
                Button {
                    text: "网址"; Layout.fillWidth: true
                    highlighted: coverDialog.mode === "url"
                    onClicked: coverDialog.mode = "url"
                }
            }

            Rectangle {
                Layout.alignment: Qt.AlignHCenter
                width: 150; height: 200
                radius: 6
                clip: true
                color: uiPalette.surface2
                border.color: uiPalette.border
                Image {
                    id: coverPreview
                    source: coverDialog.previewSource
                    fillMode: Image.PreserveAspectCrop
                    width: parent.width * zoomSlider.value
                    height: parent.height * zoomSlider.value
                    x: parent.width / 2 - width / 2
                       + offsetXSlider.value * Math.max(0, width - parent.width) / 2
                    y: parent.height / 2 - height / 2
                       + offsetYSlider.value * Math.max(0, height - parent.height) / 2
                }
                Text {
                    anchors.centerIn: parent
                    visible: !coverDialog.previewSource
                    text: "暂无预览"
                    color: uiPalette.subText
                    font.pixelSize: 12
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                visible: coverDialog.mode === "image"
                spacing: 4
                Button {
                    text: "从相册 / 文件选择图片"
                    Layout.fillWidth: true
                    onClicked: coverFileDialog.open()
                }
                Label { text: "缩放"; color: uiPalette.subText; font.pixelSize: 11 }
                Slider {
                    id: zoomSlider
                    Layout.fillWidth: true
                    from: 1; to: 3; stepSize: 0.05; value: 1
                }
                RowLayout {
                    Layout.fillWidth: true
                    Label { text: "左右"; color: uiPalette.subText; font.pixelSize: 11 }
                    Slider { id: offsetXSlider; Layout.fillWidth: true; from: -1; to: 1; value: 0 }
                    Label { text: "上下"; color: uiPalette.subText; font.pixelSize: 11 }
                    Slider { id: offsetYSlider; Layout.fillWidth: true; from: -1; to: 1; value: 0 }
                }
                Label {
                    text: "按 3:4 居中裁剪；拖动滑块调整取景后点「应用」。"
                    color: uiPalette.subText; font.pixelSize: 11; wrapMode: Text.Wrap
                    Layout.fillWidth: true
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                visible: coverDialog.mode === "generate"
                spacing: 6
                Label { text: "封面文字（留空为纯色）"; color: uiPalette.subText; font.pixelSize: 12 }
                TextField {
                    id: coverText
                    Layout.fillWidth: true
                    selectByMouse: true
                    color: uiPalette.text
                    background: Rectangle { color: uiPalette.surface2; radius: 6; border.color: uiPalette.border }
                }
                Label { text: "背景色（#RRGGBB）"; color: uiPalette.subText; font.pixelSize: 12 }
                TextField {
                    id: coverColor
                    Layout.fillWidth: true
                    text: "#3F51B5"
                    selectByMouse: true
                    color: uiPalette.text
                    background: Rectangle { color: uiPalette.surface2; radius: 6; border.color: uiPalette.border }
                }
                RowLayout {
                    Layout.fillWidth: true
                    Repeater {
                        model: ["#3F51B5", "#C62828", "#2E7D32", "#EF6C00", "#6A1B9A", "#37474F"]
                        Rectangle {
                            Layout.preferredWidth: 28; Layout.preferredHeight: 28
                            radius: 14; color: modelData
                            border.width: coverColor.text.toLowerCase() === modelData ? 3 : 1
                            border.color: uiPalette.primary
                            MouseArea { anchors.fill: parent; onClicked: coverColor.text = modelData }
                        }
                    }
                    Item { Layout.fillWidth: true }
                }
                Button {
                    text: "生成预览"
                    Layout.fillWidth: true
                    onClicked: coverDialog.generate()
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                visible: coverDialog.mode === "url"
                spacing: 6
                Label { text: "网络封面地址"; color: uiPalette.subText; font.pixelSize: 12 }
                TextField {
                    id: coverUrlInput
                    Layout.fillWidth: true
                    placeholderText: "https://…"
                    selectByMouse: true
                    color: uiPalette.text
                    background: Rectangle { color: uiPalette.surface2; radius: 6; border.color: uiPalette.border }
                }
            }

            Item { Layout.fillHeight: true }
            RowLayout {
                Layout.fillWidth: true
                Button {
                    text: "恢复书源封面"
                    onClicked: {
                        if (directMode) {
                            var fields = { "coverUrl": "" }
                            if (app.saveBookInfo(bookUrl, fields))
                                page.book = app.bookInfo(bookUrl)
                        } else if (targetField) {
                            targetField.text = ""
                        }
                        coverDialog.close()
                    }
                }
                Item { Layout.fillWidth: true }
                Button { text: "取消"; onClicked: coverDialog.close() }
                Button {
                    text: "应用"
                    highlighted: true
                    onClicked: {
                        if (coverDialog.mode === "url")
                            coverDialog.apply(coverUrlInput.text.trim())
                        else
                            coverDialog.apply(coverDialog.draftPath)
                    }
                }
            }
        }
    }

    Dialog {
        id: confirmDelete
        anchors.centerIn: parent
        modal: true
        title: "删除书籍"
        standardButtons: Dialog.Ok | Dialog.Cancel
        Label {
            text: "确定删除《" + editDialog.bookName + "》及其缓存？"
            color: uiPalette.text
        }
        onAccepted: {
            app.deleteBook(editDialog.bookUrl)
            nav.back()
        }
    }
}
