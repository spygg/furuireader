import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

Page {
    id: page
    property var nav: null
    readonly property string pageName: "detail"
    title: book.name || "书籍详情"
    property var book: ({})
    background: Rectangle { color: uiPalette.bg }

    readonly property color barText: platform.isMobile ? "#FFFFFF" : uiPalette.text
    readonly property color barBg: platform.isMobile ? uiPalette.primary : uiPalette.surface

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
                visible: page.book.inShelf === true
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
                        gradient: Gradient {
                            GradientStop { position: 0.0; color: uiPalette.heroStart }
                            GradientStop { position: 1.0; color: uiPalette.heroEnd }
                        }
                        Text {
                            anchors.centerIn: parent
                            text: book.name ? book.name.charAt(0) : "书"
                            color: "#FFFFFF"
                            font.pixelSize: 42
                            font.bold: true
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
                                text: book.inShelf ? "已在书架" : "加入书架"
                                enabled: !book.inShelf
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
