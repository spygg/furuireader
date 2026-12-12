import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

// 支持作者：微信 / 支付宝收款码。点击收款码可放大，方便扫码。
Page {
    id: page
    property var nav: null
    readonly property string pageName: "supportme"
    title: "支持作者"
    background: Rectangle { color: uiPalette.bg }

    readonly property color barText: platform.isMobile ? "#FFFFFF" : uiPalette.text
    readonly property color barBg: platform.isMobile ? uiPalette.primary : uiPalette.surface

    // 顶栏（返回 + 标题）：二级页面隐藏底部 Tab 后仍能明确返回。
    Rectangle {
        id: bar
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: 52
        color: barBg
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
                text: "支持作者"
                color: page.barText
                font.pixelSize: 16
                font.bold: true
            }
        }
    }

    function zoom(source, ratio) {
        zoomImage.source = source
        zoomImage.ratio = ratio
        zoomLayer.visible = true
        zoomLayer.forceActiveFocus()
    }

    Flickable {
        anchors.top: bar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 14
        contentHeight: contentCol.implicitHeight + 28
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        ColumnLayout {
            id: contentCol
            width: parent.width
            spacing: 14

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: headRow.implicitHeight + 28
                radius: 10
                color: uiPalette.surface
                border.color: uiPalette.border
                RowLayout {
                    id: headRow
                    anchors.fill: parent
                    anchors.margins: 14
                    spacing: 14
                    Rectangle {
                        Layout.alignment: Qt.AlignTop
                        Layout.preferredWidth: 40; Layout.preferredHeight: 40
                        radius: 20
                        color: uiPalette.primaryLight
                        GlyphIcon { anchors.centerIn: parent; name: "coffee"; size: 24; color: uiPalette.primary }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 6
                        Label {
                            text: "请作者喝杯咖啡"
                            color: uiPalette.text
                            font.pixelSize: 15
                            font.bold: true
                        }
                        Label {
                            text: "福瑞阅读会持续免费更新。如果它陪你读过喜欢的书，欢迎请作者喝杯咖啡 —— 你的每一份支持，都是下一个版本的动力。"
                            color: uiPalette.subText
                            font.pixelSize: 12
                            lineHeight: 1.5
                            wrapMode: Text.Wrap
                            Layout.fillWidth: true
                        }
                    }
                }
            }

            Label {
                text: "扫码支持 · 金额随意，心意收到就好"
                color: uiPalette.primary
                font.pixelSize: 13
                font.bold: true
                Layout.leftMargin: 4
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 14

                Rectangle {
                    Layout.fillWidth: true
                    Layout.maximumWidth: 280
                    Layout.preferredHeight: 320
                    Layout.alignment: Qt.AlignHCenter | Qt.AlignTop
                    radius: 10
                    color: uiPalette.surface
                    border.color: uiPalette.border
                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 8
                        Label {
                            text: "微信支付"
                            color: uiPalette.text
                            font.pixelSize: 13
                            font.bold: true
                            Layout.alignment: Qt.AlignHCenter
                        }
                        Item {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            Image {
                                anchors.fill: parent
                                source: "qrc:/support/wechatpay.jpg"
                                fillMode: Image.PreserveAspectFit
                                mipmap: true
                                asynchronous: true
                            }
                            MouseArea {
                                anchors.fill: parent
                                onClicked: page.zoom("qrc:/support/wechatpay.jpg", 1317 / 1791)
                            }
                        }
                        Label {
                            text: "点击放大"
                            color: uiPalette.subText
                            font.pixelSize: 11
                            Layout.alignment: Qt.AlignHCenter
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.maximumWidth: 280
                    Layout.preferredHeight: 320
                    Layout.alignment: Qt.AlignHCenter | Qt.AlignTop
                    radius: 10
                    color: uiPalette.surface
                    border.color: uiPalette.border
                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 8
                        Label {
                            text: "支付宝"
                            color: uiPalette.text
                            font.pixelSize: 13
                            font.bold: true
                            Layout.alignment: Qt.AlignHCenter
                        }
                        Item {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            Image {
                                anchors.fill: parent
                                source: "qrc:/support/aipay.jpg"
                                fillMode: Image.PreserveAspectFit
                                mipmap: true
                                asynchronous: true
                            }
                            MouseArea {
                                anchors.fill: parent
                                onClicked: page.zoom("qrc:/support/aipay.jpg", 1260 / 1890)
                            }
                        }
                        Label {
                            text: "点击放大"
                            color: uiPalette.subText
                            font.pixelSize: 11
                            Layout.alignment: Qt.AlignHCenter
                        }
                    }
                }
            }

            Label {
                text: "感谢每一位支持者，我们下个版本见。"
                color: uiPalette.subText
                font.pixelSize: 11
                Layout.alignment: Qt.AlignHCenter
                Layout.topMargin: 6
            }
        }
    }

    // 放大查看：黑色遮罩 + 按原比例展示收款码，点击任意处 / Esc 关闭。
    Rectangle {
        id: zoomLayer
        anchors.fill: parent
        color: "#CC000000"
        visible: false
        z: 100
        focus: true
        Keys.onEscapePressed: zoomLayer.visible = false
        MouseArea {
            anchors.fill: parent
            onClicked: zoomLayer.visible = false
        }
        Image {
            id: zoomImage
            property real ratio: 0.7
            anchors.centerIn: parent
            width: Math.min(parent.width - 32, (parent.height - 48) * ratio)
            height: width / ratio
            fillMode: Image.PreserveAspectFit
            smooth: true
        }
    }
}
