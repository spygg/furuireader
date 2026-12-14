import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

Page {
    id: page
    property var nav: null
    readonly property string pageName: "replaceRules"
    title: "替换净化"
    background: Rectangle { color: uiPalette.bg }

    property int editingRow: -1

    function refreshPreview() {
        previewOut.text = app.previewReplace(previewIn.text, patternField.text,
                                             replacementField.text, regexCheck.checked)
    }

    // 顶栏（返回 + 标题 + 条数）：窄屏不再挤在一行，操作按钮放下方单独一行。
    Rectangle {
        id: bar
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: 50
        color: platform.isMobile ? uiPalette.primary : uiPalette.surface
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 4
            anchors.rightMargin: 12
            spacing: 4
            Item {
                visible: page.nav !== null
                Layout.preferredWidth: 40
                Layout.fillHeight: true
                GlyphIcon {
                    anchors.centerIn: parent
                    name: "back"
                    size: 20
                    color: platform.isMobile ? "#FFFFFF" : uiPalette.text
                }
                MouseArea { anchors.fill: parent; onClicked: if (page.nav) page.nav.back() }
            }
            Label {
                Layout.fillWidth: true
                text: "替换净化"
                color: platform.isMobile ? "#FFFFFF" : uiPalette.text
                font.pixelSize: 16
                font.bold: true
            }
            Label {
                text: app.replaceRules.count + " 条"
                color: platform.isMobile ? "#E8F0FE" : uiPalette.subText
                font.pixelSize: 12
            }
        }
    }

    Rectangle {
        id: actions
        anchors.top: bar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        height: 44
        color: uiPalette.surface
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 6
            anchors.rightMargin: 8
            spacing: 2
            Button {
                text: "新增规则"
                flat: true
                onClicked: {
                    page.editingRow = -1
                    editor.open()
                }
                contentItem: Text { text: parent.text; color: uiPalette.accent; verticalAlignment: Text.AlignVCenter; font.pixelSize: 13 }
            }
            Button {
                text: "导入 JSON"
                flat: true
                onClicked: importPanel.visible = !importPanel.visible
                contentItem: Text { text: parent.text; color: uiPalette.accent; verticalAlignment: Text.AlignVCenter; font.pixelSize: 13 }
            }
            Button {
                text: "导出"
                flat: true
                onClicked: {
                    exportArea.text = app.exportReplaceRulesJson()
                    exportPanel.visible = true
                }
                contentItem: Text { text: parent.text; color: uiPalette.accent; verticalAlignment: Text.AlignVCenter; font.pixelSize: 13 }
            }
            Item { Layout.fillWidth: true }
        }
    }

    Rectangle {
        id: importPanel
        anchors.top: actions.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        height: 116
        visible: false
        color: uiPalette.surface2
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 8
            TextArea {
                id: importArea
                Layout.fillWidth: true
                Layout.fillHeight: true
                placeholderText: "粘贴 legado 替换规则 JSON（数组 / {\"replaceRules\":[...]} / JSON Lines）"
                color: uiPalette.text
            }
            Button {
                text: "导入"
                onClicked: {
                    app.importReplaceRulesFromText(importArea.text)
                    importArea.clear()
                    importPanel.visible = false
                }
            }
        }
    }

    Rectangle {
        id: exportPanel
        anchors.fill: parent
        anchors.margins: 24
        visible: false
        color: uiPalette.surface2
        radius: 8
        border.color: uiPalette.border
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 12
            TextArea {
                id: exportArea
                Layout.fillWidth: true
                Layout.fillHeight: true
                readOnly: true
                selectByMouse: true
                color: uiPalette.text
            }
            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                Button { text: "关闭"; onClicked: exportPanel.visible = false }
            }
        }
    }

    ListView {
        id: list
        anchors.top: importPanel.visible ? importPanel.bottom : actions.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 12
        clip: true
        model: app.replaceRules
        delegate: Rectangle {
            width: list.width - 4
            height: 86
            color: uiPalette.surface
            radius: 6
            border.color: uiPalette.border
            border.width: 1
            MouseArea {
                anchors.fill: parent
                onClicked: {
                    page.editingRow = index
                    editor.open()
                }
            }
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 9
                spacing: 2
                RowLayout {
                    Layout.fillWidth: true
                    Label {
                        text: model.name
                        color: uiPalette.text
                        font.bold: true
                        font.pixelSize: 14
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                    Label {
                        text: (model.isRegex ? "正则" : "文本")
                              + (model.scopeTitle ? " · 标题" : "")
                              + (model.scopeContent ? " · 正文" : "")
                        color: uiPalette.subText
                        font.pixelSize: 11
                    }
                    Switch {
                        checked: model.enabled
                        onToggled: app.setReplaceRuleEnabled(index, checked)
                    }
                    Button {
                        text: "删除"
                        flat: true
                        onClicked: app.removeReplaceRule(index)
                        contentItem: Text { text: parent.text; color: "#c0504d"; verticalAlignment: Text.AlignVCenter }
                    }
                }
                Label {
                    text: "查找：" + model.pattern
                    color: uiPalette.subText
                    font.pixelSize: 11
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
                Label {
                    text: "替换为：" + (model.replacement || "(空)")
                    color: uiPalette.subText
                    font.pixelSize: 11
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
            }
        }
    }

    Label {
        anchors.centerIn: parent
        width: Math.min(parent.width - 48, 520)
        visible: app.replaceRules.count === 0 && !exportPanel.visible
        text: "还没有替换规则。可导入 legado 规则，或新增一条过滤广告 / 乱码。"
        color: uiPalette.subText
        font.pixelSize: 14
        wrapMode: Text.WordWrap
        horizontalAlignment: Text.AlignHCenter
    }

    Popup {
        id: editor
        anchors.centerIn: parent
        width: Math.min(660, page.width - 28)
        height: Math.min(610, page.height - 40)
        modal: true
        dim: true
        padding: 14
        onOpened: {
            const r = page.editingRow >= 0 ? app.replaceRuleAt(page.editingRow) : ({})
            nameField.text = r.name || ""
            groupField.text = r.group || ""
            patternField.text = r.pattern || ""
            replacementField.text = r.replacement || ""
            scopeField.text = r.scope || ""
            orderField.text = String(r.sortOrder || 0)
            regexCheck.checked = r.isRegex !== undefined ? r.isRegex : true
            titleCheck.checked = r.scopeTitle || false
            contentCheck.checked = r.scopeContent !== undefined ? r.scopeContent : true
            enabledCheck.checked = r.isEnabled !== undefined ? r.isEnabled : true
            page.refreshPreview()
        }

        ColumnLayout {
            anchors.fill: parent
            spacing: 8
            RowLayout {
                Layout.fillWidth: true
                Label { text: "规则名称"; color: uiPalette.text; Layout.minimumWidth: 76 }
                TextField { id: nameField; Layout.fillWidth: true; color: uiPalette.text; placeholderText: "例如：去除广告" }
                Label { text: "分组"; color: uiPalette.text }
                TextField { id: groupField; Layout.preferredWidth: 110; color: uiPalette.text }
            }
            RowLayout {
                Layout.fillWidth: true
                Label { text: "查找"; color: uiPalette.text; Layout.minimumWidth: 76 }
                TextField { id: patternField; Layout.fillWidth: true; color: uiPalette.text; onTextChanged: page.refreshPreview() }
            }
            RowLayout {
                Layout.fillWidth: true
                Label { text: "替换为"; color: uiPalette.text; Layout.minimumWidth: 76 }
                TextField { id: replacementField; Layout.fillWidth: true; color: uiPalette.text; onTextChanged: page.refreshPreview() }
            }
            RowLayout {
                Layout.fillWidth: true
                CheckBox { id: regexCheck; text: "正则"; checked: true; onToggled: page.refreshPreview() }
                CheckBox { id: titleCheck; text: "标题"; checked: false }
                CheckBox { id: contentCheck; text: "正文"; checked: true }
                CheckBox { id: enabledCheck; text: "启用"; checked: true }
                Item { Layout.fillWidth: true }
            }
            RowLayout {
                Layout.fillWidth: true
                Label { text: "顺序"; color: uiPalette.text }
                TextField {
                    id: orderField
                    Layout.preferredWidth: 72
                    color: uiPalette.text
                    validator: IntValidator { bottom: -9999; top: 9999 }
                }
                Item { Layout.fillWidth: true }
            }
            RowLayout {
                Layout.fillWidth: true
                Label { text: "作用书源"; color: uiPalette.text; Layout.minimumWidth: 76 }
                TextField {
                    id: scopeField
                    Layout.fillWidth: true
                    color: uiPalette.text
                    placeholderText: "留空或 * 表示全局；多个书源 URL 用逗号分隔"
                }
            }
            Label { text: "预览"; color: uiPalette.accent; font.bold: true }
            TextArea {
                id: previewIn
                Layout.fillWidth: true
                Layout.preferredHeight: 64
                color: uiPalette.text
                placeholderText: "输入样本文本，查看替换效果"
                onTextChanged: page.refreshPreview()
            }
            TextArea {
                id: previewOut
                Layout.fillWidth: true
                Layout.fillHeight: true
                readOnly: true
                color: uiPalette.text
            }
            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                Button { text: "取消"; onClicked: editor.close() }
                Button {
                    text: "保存"
                    onClicked: {
                        const fields = {
                            id: page.editingRow >= 0 ? app.replaceRuleAt(page.editingRow).id : "",
                            name: nameField.text,
                            group: groupField.text,
                            pattern: patternField.text,
                            replacement: replacementField.text,
                            scope: scopeField.text,
                            sortOrder: Number(orderField.text) || 0,
                            isRegex: regexCheck.checked,
                            scopeTitle: titleCheck.checked,
                            scopeContent: contentCheck.checked,
                            isEnabled: enabledCheck.checked
                        }
                        if (page.editingRow >= 0)
                            app.updateReplaceRule(page.editingRow, fields)
                        else
                            app.addReplaceRule(fields)
                        editor.close()
                    }
                }
            }
        }
    }
}
