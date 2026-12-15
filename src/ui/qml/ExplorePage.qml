import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

// 发现页：只展示识典古籍推荐书单，支持直接搜索识典古籍并加入书架。
Page {
    id: page
    property var nav: null
    readonly property string pageName: "explore"
    title: "发现"
    background: Rectangle { color: uiPalette.bg }

    readonly property color barText: platform.isMobile ? "#FFFFFF" : uiPalette.text
    readonly property color barBg: platform.isMobile ? uiPalette.primary : uiPalette.surface
    readonly property int shelfRevision: app.shelf ? app.shelf.count : 0

    function coverSource(url) {
        if (!url)
            return ""
        if (url.indexOf("http://") === 0 || url.indexOf("https://") === 0
                || url.indexOf("file:") === 0 || url.indexOf("qrc:") === 0)
            return url
        return platform.toFileUrl(url)
    }

    function onShelf(url) {
        var rev = shelfRevision
        return rev >= 0 && app.isBookOnShelf(url)
    }

    function doSearch() {
        var key = keywordField.text.trim()
        if (key.length === 0)
            return
        nav.openShidianSearch(key)
    }

    Component.onCompleted: app.loadShidianRecommend()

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

            Label {
                Layout.fillWidth: true
                text: "发现"
                color: barText
                font.pixelSize: 17
                font.bold: true
                elide: Text.ElideRight
            }

            Rectangle {
                radius: 11
                height: 22
                implicitWidth: 68
                color: platform.isMobile ? Qt.rgba(1, 1, 1, 0.18) : uiPalette.primaryLight
                Text {
                    anchors.centerIn: parent
                    text: "识典古籍"
                    color: platform.isMobile ? "#FFFFFF" : uiPalette.primary
                    font.pixelSize: 12
                }
            }
        }
    }

    Rectangle {
        id: searchBar
        anchors.top: bar.bottom
        anchors.topMargin: 10
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: 10
        anchors.rightMargin: 10
        height: 40
        radius: 20
        color: uiPalette.surface
        border.color: uiPalette.border
        border.width: 1

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 12
            anchors.rightMargin: 4
            spacing: 8

            GlyphIcon { name: "search"; size: 18; color: uiPalette.subText }

            TextInput {
                id: keywordField
                Layout.fillWidth: true
                Layout.fillHeight: true
                verticalAlignment: TextInput.AlignVCenter
                color: uiPalette.text
                font.pixelSize: 14
                selectByMouse: true
                clip: true
                Text {
                    anchors.fill: parent
                    verticalAlignment: Text.AlignVCenter
                    visible: keywordField.text.length === 0 && !keywordField.activeFocus
                    text: "搜索识典古籍书名 / 作者"
                    color: uiPalette.subText
                    font.pixelSize: 14
                }
                onAccepted: page.doSearch()
            }

            Rectangle {
                Layout.preferredWidth: 56
                Layout.preferredHeight: 30
                Layout.alignment: Qt.AlignVCenter
                radius: 15
                color: uiPalette.primary
                Text {
                    anchors.centerIn: parent
                    text: "搜索"
                    color: "#FFFFFF"
                    font.pixelSize: 13
                }
                MouseArea {
                    anchors.fill: parent
                    onClicked: page.doSearch()
                }
            }
        }
    }

    Flickable {
        id: scroller
        anchors.top: searchBar.bottom
        anchors.topMargin: 8
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.leftMargin: 10
        anchors.rightMargin: 10
        anchors.bottomMargin: 10
        clip: true
        contentWidth: width
        contentHeight: contentColumn.implicitHeight + 12

        ColumnLayout {
            id: contentColumn
            width: scroller.width
            spacing: 14

            Repeater {
                model: app.shidianRecommend

                delegate: ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6
                        Rectangle {
                            width: 3
                            height: 15
                            radius: 1.5
                            color: uiPalette.primary
                        }
                        Label {
                            Layout.fillWidth: true
                            text: modelData.theme || "推荐"
                            color: uiPalette.text
                            font.pixelSize: 15
                            font.bold: true
                            elide: Text.ElideRight
                        }
                    }

                    ListView {
                        id: bookRow
                        Layout.fillWidth: true
                        Layout.preferredHeight: 220
                        orientation: ListView.Horizontal
                        spacing: 8
                        clip: true
                        model: modelData.books || []
                        boundsBehavior: Flickable.StopAtBounds

                        delegate: Rectangle {
                            id: bookCard
                            width: 104
                            height: bookRow.height
                            color: "transparent"

                            property bool coverFailed: false

                            ColumnLayout {
                                anchors.fill: parent
                                spacing: 4

                                Rectangle {
                                    Layout.preferredWidth: 104
                                    Layout.preferredHeight: 140
                                    radius: 6
                                    clip: true
                                    color: uiPalette.surface2
                                    border.color: uiPalette.border
                                    border.width: 1
                                    gradient: Gradient {
                                        GradientStop { position: 0.0; color: uiPalette.heroStart }
                                        GradientStop { position: 1.0; color: uiPalette.heroEnd }
                                    }

                                    Image {
                                        anchors.fill: parent
                                        fillMode: Image.PreserveAspectCrop
                                        asynchronous: true
                                        cache: true
                                        source: (modelData.coverUrl && !bookCard.coverFailed)
                                                ? page.coverSource(modelData.coverUrl) : ""
                                        onStatusChanged: {
                                            if (status === Image.Error)
                                                bookCard.coverFailed = true
                                        }
                                    }
                                    Text {
                                        anchors.centerIn: parent
                                        visible: !modelData.coverUrl || bookCard.coverFailed
                                        text: modelData.name ? modelData.name.charAt(0) : "书"
                                        color: "#FFFFFF"
                                        font.pixelSize: 38
                                        font.bold: true
                                    }

                                    MouseArea {
                                        anchors.fill: parent
                                        onClicked: nav.openDetail(modelData)
                                    }
                                }

                                Label {
                                    Layout.fillWidth: true
                                    text: modelData.name || ""
                                    color: uiPalette.text
                                    font.pixelSize: 13
                                    font.bold: true
                                    elide: Text.ElideRight
                                    maximumLineCount: 1
                                    MouseArea {
                                        anchors.fill: parent
                                        onClicked: nav.openDetail(modelData)
                                    }
                                }
                                Label {
                                    Layout.fillWidth: true
                                    text: modelData.author || "佚名"
                                    color: uiPalette.subText
                                    font.pixelSize: 11
                                    elide: Text.ElideRight
                                    maximumLineCount: 1
                                    MouseArea {
                                        anchors.fill: parent
                                        onClicked: nav.openDetail(modelData)
                                    }
                                }

                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 28
                                    radius: 14
                                    readonly property bool added: page.onShelf(modelData.url)
                                    color: added ? uiPalette.surface2 : uiPalette.primary
                                    border.color: added ? uiPalette.border : "transparent"
                                    border.width: 1
                                    Text {
                                        anchors.centerIn: parent
                                        text: parent.added ? "已在书架" : "＋ 加入书架"
                                        color: parent.added ? uiPalette.subText : "#FFFFFF"
                                        font.pixelSize: 11
                                    }
                                    MouseArea {
                                        anchors.fill: parent
                                        enabled: !parent.added
                                        onClicked: app.addBookToShelf(modelData.url, modelData.origin)
                                    }
                                }
                            }
                        }
                    }
                }
            }

            Item {
                Layout.fillWidth: true
                Layout.preferredHeight: 64
                visible: app.shidianLoading
                BusyIndicator {
                    anchors.centerIn: parent
                    running: visible
                    width: 34
                    height: 34
                }
            }

            Item {
                Layout.fillWidth: true
                Layout.preferredHeight: 180
                visible: !app.shidianLoading && app.shidianMessage.length > 0
                         && app.shidianRecommend.length === 0
                ColumnLayout {
                    anchors.centerIn: parent
                    width: Math.min(parent.width, 320)
                    spacing: 10
                    GlyphIcon {
                        Layout.alignment: Qt.AlignHCenter
                        name: "books"; size: 48; color: uiPalette.borderStrong
                    }
                    Label {
                        Layout.fillWidth: true
                        text: app.shidianMessage
                        color: uiPalette.subText
                        font.pixelSize: 13
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.Wrap
                    }
                    Button {
                        Layout.alignment: Qt.AlignHCenter
                        text: "重试"
                        onClicked: app.loadShidianRecommend(true)
                    }
                }
            }
        }
    }
}
