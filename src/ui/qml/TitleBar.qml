import QtQuick 2.15
import QtQuick.Window 2.15
import QtQuick.Layouts 1.15

// legado 风格蓝色顶栏；桌面端承载无边框窗口的拖动、最大化与关闭。
Rectangle {
    id: root
    implicitHeight: 44
    color: uiPalette.primary

    property var viewStack: null

    readonly property var win: Window.window
    readonly property bool macStyle: platform.titleBarStyle === "mac"
    readonly property bool maximized: win && platform.isMaximized(win)

    signal themeToggleRequested()

    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 1
        color: uiPalette.primaryDark
    }

    MouseArea {
        id: dragArea
        anchors.fill: parent
        acceptedButtons: Qt.LeftButton
        property bool manualMove: false
        property point pressPos
        property point windowPos

        onPressed: function (mouse) {
            if (!root.win)
                return
            manualMove = !platform.startSystemMove(root.win)
            pressPos = Qt.point(mouse.x, mouse.y)
            windowPos = Qt.point(root.win.x, root.win.y)
        }
        onPositionChanged: function (mouse) {
            if (!pressed || !manualMove || !root.win)
                return
            root.win.x = windowPos.x + (mouse.x - pressPos.x)
            root.win.y = windowPos.y + (mouse.y - pressPos.y)
        }
        onDoubleClicked: {
            if (root.win)
                platform.toggleMaximize(root.win)
        }
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: root.macStyle ? 14 : 12
        anchors.rightMargin: 6
        spacing: 10

        // macOS 交通灯，Windows/Linux 用右侧自绘按钮
        Row {
            visible: root.macStyle
            spacing: 8
            Layout.alignment: Qt.AlignVCenter
            Repeater {
                model: [
                    { color: "#FF5F57", glyph: "×", action: "close" },
                    { color: "#FEBC2E", glyph: "−", action: "min" },
                    { color: "#28C840", glyph: "+", action: "max" }
                ]
                delegate: Rectangle {
                    width: 13; height: 13; radius: 6.5
                    color: modelData.color
                    Layout.alignment: Qt.AlignVCenter
                    Text {
                        anchors.centerIn: parent
                        text: dotHover.containsMouse ? modelData.glyph : ""
                        color: "#5A1A16"
                        font.pixelSize: 9
                        font.bold: true
                    }
                    MouseArea {
                        id: dotHover
                        anchors.fill: parent
                        hoverEnabled: true
                        onClicked: {
                            if (modelData.action === "close") platform.closeWindow(root.win)
                            else if (modelData.action === "min") platform.minimizeWindow(root.win)
                            else platform.toggleMaximize(root.win)
                        }
                    }
                }
            }
        }

        Image {
            source: "qrc:/icons/app.png"
            // 在 RowLayout 里直接写 width/height 无效：布局按 implicitWidth/Height
            // （即原图 256x256）排布，图标会被放大到整个顶栏。必须用 Layout.preferred*。
            Layout.preferredWidth: 22
            Layout.preferredHeight: 22
            fillMode: Image.PreserveAspectFit
            mipmap: true
            Layout.alignment: Qt.AlignVCenter
        }

        Text {
            text: "福瑞阅读"
            color: "#FFFFFF"
            font.pixelSize: 15
            font.bold: true
            Layout.alignment: Qt.AlignVCenter
        }

        Text {
            text: viewStack && viewStack.currentItem ? (viewStack.currentItem.title || "") : ""
            color: "#BBDEFB"
            font.pixelSize: 12
            Layout.alignment: Qt.AlignVCenter
            elide: Text.ElideRight
            Layout.maximumWidth: 220
        }

        Item { Layout.fillWidth: true }

        Rectangle {
            Layout.alignment: Qt.AlignVCenter
            width: 30; height: 30; radius: 15
            color: themeBtn.containsMouse ? Qt.rgba(1, 1, 1, 0.18) : "transparent"
            GlyphIcon {
                anchors.centerIn: parent
                name: uiPalette.dark ? "sun" : "moon"
                size: 16
                color: "#FFFFFF"
            }
            MouseArea {
                id: themeBtn
                anchors.fill: parent
                hoverEnabled: true
                onClicked: root.themeToggleRequested()
            }
        }

        Row {
            visible: !root.macStyle
            spacing: 2
            Layout.alignment: Qt.AlignVCenter

            Repeater {
                model: ["min", "max", "close"]
                delegate: Rectangle {
                    width: 42; height: 32; radius: 4
                    color: {
                        if (modelData === "close")
                            return closeHover.pressed ? "#C62828"
                                                      : (closeHover.containsMouse ? uiPalette.danger : "transparent")
                        return btnHover.pressed ? Qt.rgba(1, 1, 1, 0.28)
                                                : (btnHover.containsMouse ? Qt.rgba(1, 1, 1, 0.15) : "transparent")
                    }
                    GlyphIcon {
                        anchors.centerIn: parent
                        name: modelData === "max" && root.maximized ? "check" : modelData
                        size: modelData === "min" ? 16 : 13
                        color: modelData === "close" && closeHover.containsMouse ? "#FFFFFF" : "#FFFFFF"
                    }
                    MouseArea {
                        id: btnHover
                        anchors.fill: parent
                        hoverEnabled: true
                        visible: modelData !== "close"
                        onClicked: modelData === "min" ? platform.minimizeWindow(root.win)
                                                       : platform.toggleMaximize(root.win)
                    }
                    MouseArea {
                        id: closeHover
                        anchors.fill: parent
                        hoverEnabled: true
                        visible: modelData === "close"
                        onClicked: platform.closeWindow(root.win)
                    }
                }
            }
        }
    }
}
