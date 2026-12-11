import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

// 发现页（对应 legado ExploreFragment）：按书源分组展示发现分类，点击分类浏览书籍。
Page {
    id: page
    property var nav: null
    readonly property string pageName: "explore"
    title: "发现"
    background: Rectangle { color: uiPalette.bg }

    readonly property color barText: platform.isMobile ? "#FFFFFF" : uiPalette.text
    readonly property color barBg: platform.isMobile ? uiPalette.primary : uiPalette.surface
    property string expandedUrl: ""

    function categories(sourceUrl) {
        return app.exploreCategories(sourceUrl)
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
            anchors.margins: 7
            spacing: 8

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 38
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
                            id: filterField
                            anchors.fill: parent
                            verticalAlignment: TextInput.AlignVCenter
                            color: uiPalette.text
                            font.pixelSize: 14
                            selectByMouse: true
                            clip: true
                        }
                        Text {
                            anchors.fill: parent
                            verticalAlignment: Text.AlignVCenter
                            text: "筛选书源名称 / 分组"
                            color: uiPalette.subText
                            font.pixelSize: 14
                            elide: Text.ElideRight
                            visible: filterField.displayText.length === 0
                        }
                    }
                }
            }

            Rectangle {
                radius: 11
                height: 22
                implicitWidth: 58
                color: platform.isMobile ? Qt.rgba(1, 1, 1, 0.18) : uiPalette.primaryLight
                Text {
                    anchors.centerIn: parent
                    text: app.exploreSources.length + " 源"
                    color: platform.isMobile ? "#FFFFFF" : uiPalette.primary
                    font.pixelSize: 12
                }
            }
        }
    }

    ListView {
        id: sourceList
        anchors.top: bar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.topMargin: 16
        anchors.leftMargin: 10
        anchors.rightMargin: 10
        anchors.bottomMargin: 10
        clip: true
        spacing: 8
        model: app.exploreSources
        delegate: Rectangle {
            id: sourceCard
            readonly property string sourceName: modelData.name || ""
            readonly property string sourceUrl: modelData.url || ""
            readonly property string sourceGroup: modelData.group || ""
            readonly property bool matched: filterField.text.length === 0
                                             || sourceName.toLowerCase().indexOf(filterField.text.toLowerCase()) >= 0
                                             || sourceGroup.toLowerCase().indexOf(filterField.text.toLowerCase()) >= 0
            readonly property bool expanded: page.expandedUrl === sourceUrl

            width: ListView.view.width - 4
            height: matched ? content.implicitHeight + 20 : 0
            visible: matched
            radius: 8
            color: uiPalette.surface
            border.color: uiPalette.border
            border.width: 1
            clip: true

            ColumnLayout {
                id: content
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: 10
                spacing: 8

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10

                    Rectangle {
                        Layout.preferredWidth: 36
                        Layout.preferredHeight: 36
                        radius: 8
                        color: uiPalette.primaryLight
                        Text {
                            anchors.centerIn: parent
                            text: sourceCard.sourceName.length > 0 ? sourceCard.sourceName.charAt(0) : "源"
                            color: uiPalette.primary
                            font.pixelSize: 17
                            font.bold: true
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        Label {
                            text: sourceCard.sourceName
                            color: uiPalette.text
                            font.pixelSize: 14
                            font.bold: true
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                        Label {
                            text: sourceCard.sourceGroup || "未分组"
                            color: uiPalette.subText
                            font.pixelSize: 11
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                    }

                    GlyphIcon {
                        name: "chevron"
                        size: 18
                        color: uiPalette.borderStrong
                        rotation: sourceCard.expanded ? 90 : 0
                        Behavior on rotation { NumberAnimation { duration: 120 } }
                    }
                }

                Flow {
                    Layout.fillWidth: true
                    Layout.preferredHeight: visible ? implicitHeight : 0
                    visible: sourceCard.expanded
                    spacing: 8

                    Repeater {
                        model: sourceCard.expanded ? page.categories(sourceCard.sourceUrl) : []

                        delegate: Rectangle {
                            readonly property bool header: !modelData.url || modelData.url.length === 0
                            width: {
                                if (modelData.span && modelData.span > 0)
                                    return Math.max(60, (parent ? parent.width : 0) * modelData.span - 8)
                                return chipText.implicitWidth + 24
                            }
                            height: 30
                            radius: 15
                            color: header ? uiPalette.surface2
                                         : (chipMouse.containsMouse ? uiPalette.primaryLight : uiPalette.surface2)
                            border.color: header ? "transparent" : uiPalette.border

                            Text {
                                id: chipText
                                anchors.centerIn: parent
                                width: parent.width - 20
                                text: modelData.title || ""
                                color: header ? uiPalette.subText : uiPalette.primary
                                font.pixelSize: 12
                                horizontalAlignment: Text.AlignHCenter
                                elide: Text.ElideRight
                            }

                            MouseArea {
                                id: chipMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                enabled: !parent.header
                                onClicked: nav.openExploreBooks(sourceCard.sourceName,
                                                                sourceCard.sourceUrl,
                                                                modelData.title, modelData.url)
                            }
                        }
                    }
                }
            }

            // 点击卡片空白处展开 / 收起；放在底层避免抢占分类标签的点击。
            MouseArea {
                anchors.fill: parent
                z: -1
                onClicked: page.expandedUrl = sourceCard.expanded ? "" : sourceCard.sourceUrl
            }
        }
    }

    Item {
        anchors.centerIn: parent
        visible: app.exploreSources.length === 0
        width: 320; height: 180
        GlyphIcon {
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.top: parent.top
            name: "compass"; size: 56; color: uiPalette.borderStrong
        }
        Text {
            anchors.top: parent.top; anchors.topMargin: 72
            anchors.horizontalCenter: parent.horizontalCenter
            text: "暂无发现书源"
            color: uiPalette.text; font.pixelSize: 16; font.bold: true
        }
        Text {
            anchors.top: parent.top; anchors.topMargin: 102
            anchors.horizontalCenter: parent.horizontalCenter
            text: "导入带 exploreUrl 的书源后，即可在这里按分类找书"
            color: uiPalette.subText; font.pixelSize: 12
        }
    }
}
