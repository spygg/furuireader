import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

// 书源分组管理：新建（允许空分组）、重命名（同名即合并）、删除（从所有书源移除该组）。
Popup {
    id: dlg
    anchors.centerIn: parent
    width: Math.min(460, parent.width - 32)
    height: Math.min(520, parent.height - 60)
    modal: true
    dim: true
    padding: 14

    // 非空 = 正在重命名该分组
    property string editing: ""

    function openFor() {
        editing = ""
        nameField.clear()
        dlg.open()
    }

    function apply() {
        if (editing.length > 0)
            app.renameSourceGroup(editing, nameField.text)
        else
            app.createSourceGroup(nameField.text)
        editing = ""
        nameField.clear()
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 10

        Label {
            text: "书源分组管理"
            color: uiPalette.text
            font.pixelSize: 16
            font.bold: true
        }
        Label {
            text: "分组写入书源的 bookSourceGroup 字段；删除分组不会删除书源。"
            color: uiPalette.subText
            font.pixelSize: 11
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
        }

        ListView {
            id: groupList
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 6
            model: app.sourceGroups
            delegate: Rectangle {
                width: groupList.width
                height: 46
                radius: 6
                color: uiPalette.surface2
                border.color: uiPalette.border
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 10
                    anchors.rightMargin: 6
                    spacing: 4
                    Label {
                        text: modelData
                        color: uiPalette.text
                        font.pixelSize: 13
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                    }
                    Button {
                        text: "重命名"
                        flat: true
                        onClicked: {
                            dlg.editing = modelData
                            nameField.text = modelData
                            nameField.forceActiveFocus()
                        }
                    }
                    Button {
                        text: "删除"
                        flat: true
                        onClicked: app.removeSourceGroup(modelData)
                    }
                }
            }
        }

        Label {
            visible: app.sourceGroups.length === 0
            text: "还没有分组。导入带分组的书源，或在下面新建一个。"
            color: uiPalette.subText
            font.pixelSize: 12
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            TextField {
                id: nameField
                Layout.fillWidth: true
                color: uiPalette.text
                placeholderText: (dlg.editing.length > 0
                                   ? "重命名「" + dlg.editing + "」" : "新分组名称")
                onAccepted: dlg.apply()
            }
            Button {
                text: dlg.editing.length > 0 ? "保存" : "新建"
                highlighted: true
                onClicked: dlg.apply()
            }
            Button {
                visible: dlg.editing.length > 0
                text: "取消"
                onClicked: {
                    dlg.editing = ""
                    nameField.clear()
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            Button { text: "关闭"; onClicked: dlg.close() }
        }
    }
}
