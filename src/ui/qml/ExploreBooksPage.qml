import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

// 发现书籍列表（对应 legado ExploreShowActivity）：按分类地址抓取并支持加载更多。
Page {
    id: page
    property var nav: null
    readonly property string pageName: "exploreBooks"
    property string sourceName: ""
    property string sourceUrl: ""
    property string categoryTitle: ""
    property string categoryUrl: ""
    title: categoryTitle || "发现"
    background: Rectangle { color: uiPalette.bg }

    readonly property color barText: platform.isMobile ? "#FFFFFF" : uiPalette.text
    readonly property color barBg: platform.isMobile ? uiPalette.primary : uiPalette.surface

    Component.onCompleted: app.exploreBooks(sourceUrl, categoryUrl)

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
            anchors.rightMargin: 12
            spacing: 4

            Item {
                Layout.preferredWidth: 40
                Layout.fillHeight: true
                GlyphIcon {
                    anchors.centerIn: parent
                    name: "back"; size: 20; color: barText
                }
                MouseArea { anchors.fill: parent; onClicked: nav.back() }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0
                Label {
                    text: page.categoryTitle
                    color: barText
                    font.pixelSize: 15
                    font.bold: true
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
                Label {
                    text: page.sourceName
                    color: platform.isMobile ? Qt.rgba(1, 1, 1, 0.75) : uiPalette.subText
                    font.pixelSize: 11
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
            }

            BusyIndicator {
                visible: app.exploreLoading
                running: app.exploreLoading
                Layout.preferredWidth: 30
                Layout.preferredHeight: 30
            }

            Rectangle {
                radius: 11; height: 22; implicitWidth: 52
                color: platform.isMobile ? Qt.rgba(1, 1, 1, 0.18) : uiPalette.primaryLight
                Text {
                    anchors.centerIn: parent
                    text: app.exploreResults.count + " 本"
                    color: platform.isMobile ? "#FFFFFF" : uiPalette.primary
                    font.pixelSize: 12
                }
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
            height: 96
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

        footer: Item {
            width: list.width
            height: 56
            visible: app.exploreResults.count > 0
            Text {
                anchors.centerIn: parent
                visible: !app.exploreHasMore
                text: "没有更多了"
                color: uiPalette.subText
                font.pixelSize: 12
            }
            Button {
                anchors.centerIn: parent
                visible: app.exploreHasMore
                text: app.exploreLoading ? "加载中…" : "加载更多"
                enabled: !app.exploreLoading
                onClicked: app.exploreMore()
            }
        }
    }

    Item {
        anchors.centerIn: parent
        visible: !app.exploreLoading && app.exploreResults.count === 0
        width: 300; height: 160
        GlyphIcon {
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.top: parent.top
            name: "compass"; size: 52; color: uiPalette.borderStrong
        }
        Text {
            anchors.top: parent.top; anchors.topMargin: 66
            anchors.horizontalCenter: parent.horizontalCenter
            text: "该分类暂无内容"
            color: uiPalette.text; font.pixelSize: 16; font.bold: true
        }
        Text {
            anchors.top: parent.top; anchors.topMargin: 96
            anchors.horizontalCenter: parent.horizontalCenter
            width: parent.width
            text: app.exploreMessage || "可尝试切换其他分类"
            color: uiPalette.subText; font.pixelSize: 12
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
        }
    }
}
