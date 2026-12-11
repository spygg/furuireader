import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

// 书源规则调试（对应 legado 书源调试）：搜索 → 目录 → 正文逐项输出命中情况。
Dialog {
    id: dialog
    anchors.centerIn: parent
    modal: true
    width: Math.min(parent.width - 24, 480)
    height: Math.min(parent.height - 80, 560)
    title: "书源规则调试"
    standardButtons: Dialog.NoButton
    property int sourceRow: -1

    function openFor(row, sourceName) {
        sourceRow = row
        title = "规则调试 · " + (sourceName || "")
        keyField.text = ""
        open()
    }

    ColumnLayout {
        width: parent.width
        height: parent.height
        spacing: 8
        RowLayout {
            Layout.fillWidth: true
            TextField {
                id: keyField
                Layout.fillWidth: true
                placeholderText: "搜索关键字，留空用「测试」"
                selectByMouse: true
                color: uiPalette.text
                background: Rectangle { color: uiPalette.surface2; radius: 6; border.color: uiPalette.border }
                onAccepted: if (!app.sourceDebugging) app.debugSource(dialog.sourceRow, keyField.text)
            }
            Button {
                text: "开始调试"
                highlighted: true
                enabled: !app.sourceDebugging
                onClicked: app.debugSource(dialog.sourceRow, keyField.text)
            }
        }
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: 6
            color: uiPalette.surface2
            border.color: uiPalette.border
            ScrollView {
                anchors.fill: parent
                anchors.margins: 8
                clip: true
                TextArea {
                    text: app.sourceDebugText
                    readOnly: true
                    wrapMode: TextArea.Wrap
                    color: uiPalette.text
                    font.pixelSize: 12
                    background: null
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Text {
                text: app.sourceDebugging ? "调试中…" : ""
                color: uiPalette.subText
                font.pixelSize: 12
            }
            Item { Layout.fillWidth: true }
            Button { text: "关闭"; onClicked: dialog.close() }
        }
    }
}
