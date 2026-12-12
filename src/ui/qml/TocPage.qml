import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

// 目录 + 书签（对应 legado TocDialog 的"目录/书签"双 Tab）
Page {
    id: page
    property var nav: null
    readonly property string pageName: "toc"
    property int curTab: 0    // 0 目录 1 书签
    title: (curTab === 0 ? "目录 · " : "书签 · ") + app.currentBookName
    background: Rectangle { color: uiPalette.bg }

    // 打开目录时自动滚到当前章节（legado 行为），避免 2000 章的书要手动翻。
    // 必须等 ListView 完成布局拿到高度后再定位，否则 Center 会按 height=0 计算。
    // 布局期间 positionViewAtIndex 可能被同帧的布局重置，所以延迟到下一帧再调用。
    function scrollToCurrent() {
        if (page.curTab !== 0 || list.count === 0 || app.currentChapterIndex < 0)
            return
        if (list.height <= 0)
            return
        list.positionViewAtIndex(Math.min(app.currentChapterIndex, list.count - 1),
                                 ListView.Center)
    }
    Component.onCompleted: Qt.callLater(scrollToCurrent)
    // 兜底：StackView 完成转场后再定位一次（部分设备首帧高度为 0）。
    Timer {
        interval: 350
        running: true
        repeat: false
        onTriggered: page.scrollToCurrent()
    }

    // 返回入口：目录是二级页面（底部 Tab 隐藏），桌面端也要能明确回到阅读页。
    Item {
        anchors.left: parent.left
        anchors.leftMargin: 4
        anchors.top: parent.top
        anchors.topMargin: 4
        width: 36; height: 34
        GlyphIcon { anchors.centerIn: parent; name: "back"; size: 18; color: uiPalette.text }
        MouseArea { anchors.fill: parent; onClicked: nav.back() }
    }

    // Tab 切换（目录 / 书签）
    Row {
        id: tabs
        anchors.top: parent.top
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.topMargin: 6
        spacing: 8
        Repeater {
            model: ["目录", "书签"]
            Rectangle {
                width: 72; height: 30; radius: 15
                color: page.curTab === index ? uiPalette.primary : uiPalette.surface2
                Text { anchors.centerIn: parent; text: modelData
                       color: page.curTab === index ? "#FFFFFF" : uiPalette.text
                       font.pixelSize: 13 }
                MouseArea { anchors.fill: parent; onClicked: page.curTab = index }
            }
        }
    }

    // ---- 目录 ----
    ListView {
        id: list
        anchors.top: tabs.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 12
        clip: true
        spacing: 1
        visible: page.curTab === 0
        model: app.chapters
        onHeightChanged: if (height > 0) Qt.callLater(page.scrollToCurrent)
        onCountChanged: Qt.callLater(page.scrollToCurrent)
        delegate: Rectangle {
            width: list.width - 4
            height: 48
            color: model.current ? uiPalette.primaryLight : uiPalette.surface
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 10
                spacing: 10
                Rectangle {
                    Layout.preferredWidth: 3
                    Layout.fillHeight: true
                    color: model.current ? uiPalette.primary : "transparent"
                }
                Label {
                    text: model.title
                    color: model.current ? uiPalette.primary : uiPalette.text
                    font.pixelSize: 14
                    font.bold: model.current
                    verticalAlignment: Text.AlignVCenter
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
                GlyphIcon {
                    visible: model.current
                    name: "check"
                    size: 16
                    color: uiPalette.primary
                }
            }
            MouseArea {
                anchors.fill: parent
                onClicked: {
                    app.loadChapter(model.index)
                    nav.back()
                }
            }
        }
    }

    // ---- 书签 ----
    ListView {
        id: bmList
        anchors.top: tabs.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 12
        clip: true
        spacing: 4
        visible: page.curTab === 1
        model: app.bookmarks
        delegate: Rectangle {
            width: bmList.width - 4
            height: 76
            color: uiPalette.surface
            radius: 6
            ColumnLayout {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 8
                anchors.topMargin: 8
                anchors.bottomMargin: 8
                spacing: 2
                RowLayout {
                    Layout.fillWidth: true
                    Label {
                        text: modelData.chapterTitle
                        color: uiPalette.primary; font.pixelSize: 13; font.bold: true
                        elide: Text.ElideRight; Layout.fillWidth: true
                    }
                    Label { text: modelData.time; color: uiPalette.subText; font.pixelSize: 11 }
                    Item {
                        width: 26; height: 26
                        GlyphIcon { anchors.centerIn: parent; name: "close"; size: 13; color: uiPalette.subText }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: app.removeBookmark(index)
                        }
                    }
                }
                Label {
                    text: modelData.book + "  ·  " + (modelData.progress || 0) + "%"
                    color: uiPalette.subText; font.pixelSize: 11
                    elide: Text.ElideRight; Layout.fillWidth: true
                }
            }
            MouseArea {
                anchors.fill: parent
                onClicked: {
                    app.gotoBookmark(index)
                    nav.back()
                }
            }
        }
        Text {
            anchors.centerIn: parent
            visible: app.bookmarks.length === 0
            text: "还没有书签\n阅读时点菜单 → 更多 → 添加书签"
            color: uiPalette.subText; font.pixelSize: 13
            horizontalAlignment: Text.AlignHCenter
        }
    }

    Item {
        anchors.centerIn: parent
        visible: page.curTab === 0 && app.chapters.count === 0
        width: 220; height: 140
        GlyphIcon {
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.top: parent.top
            name: "chapter"; size: 46; color: uiPalette.borderStrong
        }
        Text {
            anchors.top: parent.top; anchors.topMargin: 58
            anchors.horizontalCenter: parent.horizontalCenter
            text: "目录尚未加载"
            color: uiPalette.subText
            font.pixelSize: 14
        }
    }
}
