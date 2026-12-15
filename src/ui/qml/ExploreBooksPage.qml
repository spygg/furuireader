import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

// 识典古籍搜索结果页：支持继续加载更多并进入详情/加入书架。
Page {
    id: page
    property var nav: null
    readonly property string pageName: "exploreBooks"
    property string searchKeyword: ""
    title: "识典古籍搜索"
    background: Rectangle { color: uiPalette.bg }

    readonly property color barText: platform.isMobile ? "#FFFFFF" : uiPalette.text
    readonly property color barBg: platform.isMobile ? uiPalette.primary : uiPalette.surface
    property bool searched: false

    function coverSource(url) {
        if (!url)
            return ""
        if (url.indexOf("http://") === 0 || url.indexOf("https://") === 0
                || url.indexOf("file:") === 0 || url.indexOf("qrc:") === 0)
            return url
        return platform.toFileUrl(url)
    }

    function doSearch() {
        var key = keyField.text.trim()
        if (key.length === 0)
            return
        searched = true
        app.shidianSearch(key)
    }

    Component.onCompleted: {
        keyField.text = searchKeyword
        if (searchKeyword.trim().length > 0)
            doSearch()
    }

    Rectangle {
        id: bar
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
            anchors.rightMargin: 7
            spacing: 6

            Item {
                Layout.preferredWidth: 36
                Layout.fillHeight: true
                GlyphIcon {
                    anchors.centerIn: parent
                    name: "back"; size: 20; color: barText
                }
                MouseArea { anchors.fill: parent; onClicked: nav.back() }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 36
                Layout.alignment: Qt.AlignVCenter
                radius: 18
                color: platform.isMobile ? "#FFFFFF" : uiPalette.surface2
                border.color: platform.isMobile ? "transparent" : uiPalette.border
                border.width: 1

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 11
                    anchors.rightMargin: 6
                    spacing: 6

                    GlyphIcon { name: "search"; size: 17; color: uiPalette.subText }

                    TextInput {
                        id: keyField
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        verticalAlignment: TextInput.AlignVCenter
                        color: uiPalette.text
                        font.pixelSize: 14
                        selectByMouse: true
                        clip: true
                        onAccepted: page.doSearch()
                    }

                    Rectangle {
                        Layout.preferredWidth: 48
                        Layout.preferredHeight: 28
                        Layout.alignment: Qt.AlignVCenter
                        radius: 14
                        color: uiPalette.primary
                        Text {
                            anchors.centerIn: parent
                            text: "搜索"
                            color: "#FFFFFF"
                            font.pixelSize: 12
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: page.doSearch()
                        }
                    }
                }
            }

            BusyIndicator {
                visible: app.exploreLoading
                running: app.exploreLoading
                Layout.preferredWidth: 28
                Layout.preferredHeight: 28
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
        model: app.exploreResults

        onContentYChanged: {
            if (app.exploreHasMore && !app.exploreLoading
                    && contentY + height > contentHeight - 240)
                app.exploreMore()
        }

        delegate: Rectangle {
            width: list.width - 4
            height: 108
            radius: 8
            color: uiPalette.surface
            border.color: uiPalette.border
            border.width: 1

            MouseArea {
                anchors.fill: parent
                onClicked: nav.openDetail(app.exploreBookAt(index))
            }

            RowLayout {
                anchors.fill: parent
                anchors.margins: 11
                spacing: 12

                Rectangle {
                    Layout.preferredWidth: 56
                    Layout.preferredHeight: 82
                    radius: 4
                    clip: true
                    gradient: Gradient {
                        GradientStop { position: 0.0; color: uiPalette.heroStart }
                        GradientStop { position: 1.0; color: uiPalette.heroEnd }
                    }
                    Image {
                        anchors.fill: parent
                        fillMode: Image.PreserveAspectCrop
                        asynchronous: true
                        cache: true
                        source: model.cover ? page.coverSource(model.cover) : ""
                    }
                    Text {
                        anchors.centerIn: parent
                        visible: !model.cover
                        text: model.name ? model.name.charAt(0) : "书"
                        color: "#FFFFFF"
                        font.pixelSize: 24
                        font.bold: true
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: 3
                    RowLayout {
                        Layout.fillWidth: true
                        Label {
                            text: model.name
                            color: uiPalette.text
                            font.pixelSize: 15
                            font.bold: true
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                        }
                        Rectangle {
                            visible: model.inShelf === true
                            radius: 8
                            color: uiPalette.primaryLight
                            implicitWidth: 48; implicitHeight: 18
                            Text {
                                anchors.centerIn: parent
                                text: "已加入"
                                color: uiPalette.primary
                                font.pixelSize: 10
                            }
                        }
                    }
                    Label {
                        text: (model.author || "佚名") + (model.kind ? "  ·  " + model.kind : "")
                        color: uiPalette.subText
                        font.pixelSize: 12
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                    }
                    Label {
                        Layout.fillWidth: true
                        text: model.intro || model.latest || ""
                        color: uiPalette.subText
                        font.pixelSize: 11
                        elide: Text.ElideRight
                        maximumLineCount: 2
                        wrapMode: Text.Wrap
                    }
                    Label {
                        text: model.originName || ""
                        color: uiPalette.primary
                        font.pixelSize: 11
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                    }
                }

                GlyphIcon {
                    Layout.alignment: Qt.AlignVCenter
                    name: "chevron"
                    size: 18
                    color: uiPalette.borderStrong
                }
            }
        }

        footer: Item {
            width: list.width
            height: 56
            visible: app.exploreResults.count > 0
            Button {
                anchors.centerIn: parent
                visible: app.exploreHasMore
                text: app.exploreLoading ? "加载中…" : "加载更多"
                enabled: !app.exploreLoading
                onClicked: app.exploreMore()
            }
            Text {
                anchors.centerIn: parent
                visible: !app.exploreHasMore
                text: app.exploreMessage || "没有更多了"
                color: uiPalette.subText
                font.pixelSize: 12
            }
        }
    }

    Item {
        anchors.centerIn: parent
        visible: !app.exploreLoading && app.exploreResults.count === 0
        width: 320; height: 180
        GlyphIcon {
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.top: parent.top
            name: "compass"; size: 52; color: uiPalette.borderStrong
        }
        Text {
            anchors.top: parent.top; anchors.topMargin: 66
            anchors.horizontalCenter: parent.horizontalCenter
            text: !page.searched ? "搜索识典古籍" : "没有找到相关书籍"
            color: uiPalette.text; font.pixelSize: 16; font.bold: true
        }
        Text {
            anchors.top: parent.top; anchors.topMargin: 98
            anchors.horizontalCenter: parent.horizontalCenter
            width: parent.width - 20
            text: app.exploreMessage || (page.searched ? "换个书名或作者试试" : "输入古籍书名或作者开始搜索")
            color: uiPalette.subText; font.pixelSize: 12
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
        }
    }
}
