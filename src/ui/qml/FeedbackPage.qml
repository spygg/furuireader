import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import QtQuick.Dialogs

// 意见反馈：正文 + 可选照片 + 可选最近日志，经系统邮件应用发送。
Page {
    id: page
    property var nav: null
    readonly property string pageName: "feedback"
    title: "意见反馈"
    background: Rectangle { color: uiPalette.bg }

    readonly property color barText: platform.isMobile ? "#FFFFFF" : uiPalette.text
    readonly property color barBg: platform.isMobile ? uiPalette.primary : uiPalette.surface

    // 顶栏（返回 + 标题）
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
                text: "意见反馈"
                color: page.barText
                font.pixelSize: 16
                font.bold: true
            }
        }
    }

    property var photos: []
    property string statusText: ""

    function addPhotos(urls) {
        for (var i = 0; i < urls.length; ++i) {
            var p = platform.attachPhoto(urls[i].toString())
            if (p && photos.indexOf(p) < 0) {
                photos = photos.concat([p])
                photosModel.append({ path: p })
            }
        }
    }

    Connections {
        target: platform
        onFeedbackResult: {
            page.statusText = message.length ? message : (ok ? "已打开邮件应用，请在邮件中确认发送" : "")
            if (ok) {
                bodyField.text = ""
                photos = []
                photosModel.clear()
                logSwitch.checked = false
            }
        }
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
                        width: 40; height: 40; radius: 20
                        color: uiPalette.primaryLight
                        GlyphIcon { anchors.centerIn: parent; name: "edit"; size: 22; color: uiPalette.primary }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 6
                        Label {
                            text: "告诉我们你的想法"
                            color: uiPalette.text
                            font.pixelSize: 15
                            font.bold: true
                        }
                        Label {
                            text: "遇到 bug 或有好建议，欢迎反馈。附上截图和日志能帮我们更快定位问题。\n收件人：justrock@outlook.com"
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
                text: "反馈内容"
                color: uiPalette.primary
                font.pixelSize: 13
                font.bold: true
                Layout.leftMargin: 4
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 180
                radius: 8
                color: uiPalette.surface
                border.color: uiPalette.border
                TextArea {
                    id: bodyField
                    anchors.fill: parent
                    anchors.margins: 10
                    wrapMode: TextArea.Wrap
                    selectByMouse: true
                    font.pixelSize: 14
                    color: uiPalette.text
                    placeholderText: "请描述你遇到的问题（操作步骤、期望结果）或想提出的建议…"
                    background: Rectangle { color: "transparent" }
                    onTextChanged: page.statusText = ""
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 10
                Button {
                    text: "添加照片"
                    onClicked: photoDialog.open()
                }
                Label {
                    text: photosRepeater.count > 0 ? "已选 " + photosRepeater.count + " 张" : "可选，最多建议 3 张"
                    color: uiPalette.subText
                    font.pixelSize: 11
                    Layout.fillWidth: true
                }
            }

            GridLayout {
                Layout.fillWidth: true
                columns: 3
                visible: photosRepeater.count > 0
                Repeater {
                    id: photosRepeater
                    model: ListModel { id: photosModel }
                    Rectangle {
                        Layout.preferredWidth: 88
                        Layout.preferredHeight: 88
                        radius: 6
                        color: uiPalette.surface2
                        clip: true
                        Image {
                            anchors.fill: parent
                            source: platform.toFileUrl(model.path)
                            fillMode: Image.PreserveAspectCrop
                            asynchronous: true
                        }
                        Rectangle {
                            anchors.top: parent.top; anchors.right: parent.right
                            width: 22; height: 22
                            color: "#AA000000"
                            Text {
                                anchors.centerIn: parent
                                text: "×"
                                color: "#FFF"
                                font.pixelSize: 15
                            }
                            MouseArea {
                                anchors.fill: parent
                                onClicked: {
                                    var idx = photosModel.get(index).path
                                    var rest = []
                                    for (var i = 0; i < photos.length; ++i)
                                        if (page.photos[i] !== idx)
                                            rest.push(page.photos[i])
                                    page.photos = rest
                                    photosModel.remove(index)
                                }
                            }
                        }
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 54
                radius: 8
                color: uiPalette.surface
                border.color: uiPalette.border
                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 12
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        Label { text: "附带最近运行日志"; color: uiPalette.text; font.pixelSize: 13 }
                        Label {
                            text: "便于定位问题，日志可能包含设备信息"
                            color: uiPalette.subText; font.pixelSize: 11
                            elide: Text.ElideRight; Layout.fillWidth: true
                        }
                    }
                    Switch { id: logSwitch }
                }
            }

            Button {
                text: "发送反馈"
                Layout.fillWidth: true
                enabled: bodyField.text.trim().length > 0
                onClicked: platform.sendFeedback(bodyField.text.trim(), page.photos, logSwitch.checked)
            }

            Label {
                text: page.statusText
                visible: page.statusText.length > 0
                color: uiPalette.subText
                font.pixelSize: 11
                wrapMode: Text.Wrap
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignHCenter
            }
        }
    }

    FileDialog {
        id: photoDialog
        title: "选择反馈照片"
        nameFilters: ["图片 (*.jpg *.jpeg *.png *.webp)", "所有文件 (*)"]
        // Qt 6 用 fileMode: OpenFiles，Qt 5 用 selectMultiple，运行时按可用属性设置
        Component.onCompleted: {
            if ("fileMode" in photoDialog)
                photoDialog.fileMode = FileDialog.OpenFiles
            else
                photoDialog.selectMultiple = true
        }
        onAccepted: {
            var urls = selectedFiles && selectedFiles.length > 0 ? selectedFiles : fileUrls
            if (urls && urls.length > 0)
                page.addPhotos(urls)
        }
    }
}
