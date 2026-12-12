import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

Page {
    id: page
    property var nav: null
    readonly property string pageName: "search"
    property string searchForKeyword: ""
    property bool searched: false
    title: "搜索"
    background: Rectangle { color: uiPalette.bg }
    onSearchForKeywordChanged: {
        if (searchForKeyword.length > 0) {
            keyField.text = searchForKeyword
            doSearch()
        }
    }

    function doSearch() {
        if (keyField.text.trim().length > 0) {
            searched = true
            app.search(keyField.text.trim())
        }
    }

    Rectangle {
        id: searchBar
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: 52
        color: platform.isMobile ? uiPalette.primary : uiPalette.surface
        Rectangle {
            anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
            height: 1
            color: platform.isMobile ? uiPalette.primaryDark : uiPalette.border
        }
        RowLayout {
            anchors.fill: parent
            anchors.margins: 7
            spacing: 8

            // 搜索页是二级页面（底部 Tab 已隐藏），左上角保留明确的返回入口。
            Item {
                Layout.preferredWidth: 30
                Layout.fillHeight: true
                GlyphIcon {
                    anchors.centerIn: parent
                    name: "back"; size: 20
                    color: platform.isMobile ? "#FFFFFF" : uiPalette.text
                }
                MouseArea { anchors.fill: parent; onClicked: nav.back() }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 38
                Layout.alignment: Qt.AlignVCenter
                radius: 19
                color: platform.isMobile ? "#FFFFFF" : uiPalette.surface2
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 12
                    anchors.rightMargin: 12
                    spacing: 8
                    GlyphIcon { name: "search"; size: 18; color: uiPalette.subText }
                    Item {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        TextInput {
                            id: keyField
                            anchors.fill: parent
                            verticalAlignment: TextInput.AlignVCenter
                            color: uiPalette.text
                            font.pixelSize: 14
                            selectByMouse: true
                            clip: true
                            onAccepted: page.doSearch()
                        }
                        Text {
                            anchors.fill: parent
                            verticalAlignment: Text.AlignVCenter
                            text: "输入书名，回车搜索全部启用书源"
                            color: uiPalette.subText
                            font.pixelSize: 14
                            elide: Text.ElideRight
                            visible: keyField.displayText.length === 0
                        }
                    }
                }
            }

            // 自绘按钮：固定 38 高并与搜索框同高居中对齐；用 Rectangle 避免
            // Material Button 的最小高度/内边距把文字挤到省略号。
            Rectangle {
                Layout.preferredWidth: 76
                Layout.preferredHeight: 38
                Layout.alignment: Qt.AlignVCenter
                radius: 19
                color: Qt.rgba(0, 0, 0, 0.14)
                Text {
                    anchors.centerIn: parent
                    text: "搜索"
                    color: "#FFFFFF"
                    font.pixelSize: 14
                }
                MouseArea {
                    anchors.fill: parent
                    enabled: !app.busy
                    onClicked: page.doSearch()
                }
            }
        }
    }

    ListView {
        id: list
        anchors.top: searchBar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.topMargin: 16
        anchors.leftMargin: 12
        anchors.rightMargin: 12
        anchors.bottomMargin: 12
        clip: true
        spacing: 8
        model: app.searchResults
        delegate: Rectangle {
            width: list.width - 4
            height: 96
            radius: 8
            color: uiPalette.surface
            border.color: uiPalette.border
            border.width: 1

            MouseArea {
                anchors.fill: parent
                onClicked: nav.openDetail(app.searchBookAt(index))
            }

            RowLayout {
                anchors.fill: parent
                anchors.margins: 11
                spacing: 12

                Rectangle {
                    Layout.preferredWidth: 50
                    Layout.fillHeight: true
                    radius: 4
                    gradient: Gradient {
                        GradientStop { position: 0.0; color: uiPalette.heroStart }
                        GradientStop { position: 1.0; color: uiPalette.heroEnd }
                    }
                    Text {
                        anchors.centerIn: parent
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
                            visible: model.inShelf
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
                        text: (model.author || "未知作者") + (model.kind ? "  ·  " + model.kind : "")
                        color: uiPalette.subText
                        font.pixelSize: 12
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                    }
                    Label {
                        text: model.latest || "暂无最新章节"
                        color: uiPalette.subText
                        font.pixelSize: 11
                        Layout.fillWidth: true
                        elide: Text.ElideRight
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
    }

    Item {
        anchors.centerIn: parent
        visible: app.searchResults.count === 0 && !app.busy
        width: 300; height: 170
        GlyphIcon {
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.top: parent.top
            name: "search"; size: 52; color: uiPalette.borderStrong
        }
        Text {
            anchors.top: parent.top; anchors.topMargin: 66
            anchors.horizontalCenter: parent.horizontalCenter
            text: page.searched ? "没有找到相关书籍" : "输入书名开始搜索"
            color: uiPalette.text
            font.pixelSize: 16
            font.bold: true
        }
        Text {
            anchors.top: parent.top; anchors.topMargin: 96
            anchors.horizontalCenter: parent.horizontalCenter
            text: page.searched ? "换个关键词，或检查书源是否可用"
                                : "需要先在「书源」中导入或新增文本书源"
            color: uiPalette.subText
            font.pixelSize: 12
        }
    }
}
