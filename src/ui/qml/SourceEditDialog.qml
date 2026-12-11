import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

// 书源可视化编辑：基本信息 + 四组规则（以 JSON 形式展示，保存时还原为 legado 扁平字段）。
Popup {
    id: dlg
    property int row: -1
    signal saved()

    readonly property var ruleGroups: ["Search", "Explore", "BookInfo", "Toc", "Content"]
    readonly property var groupTitles: ["搜索规则 ruleSearch", "发现规则 ruleExplore",
                                        "详情规则 ruleBookInfo", "目录规则 ruleToc",
                                        "正文规则 ruleContent"]

    anchors.centerIn: parent
    width: Math.min(720, parent.width - 28)
    height: Math.min(660, parent.height - 40)
    modal: true
    dim: true
    padding: 14

    function openFor(targetRow) {
        dlg.row = targetRow
        const m = targetRow >= 0 ? app.sourceFields(targetRow) : ({})
        nameField.text = m.bookSourceName || ""
        urlField.text = m.bookSourceUrl || ""
        urlField.readOnly = targetRow >= 0
        groupField.text = m.bookSourceGroup || ""
        typeField.text = String(m.bookSourceType || 0)
        headerField.text = m.header || ""
        searchUrlField.text = m.searchUrl || ""
        exploreUrlField.text = m.exploreUrl || ""
        for (let i = 0; i < dlg.ruleGroups.length; ++i) {
            const prefix = "rule_" + dlg.ruleGroups[i] + "_"
            const obj = {}
            for (const k in m) {
                if (k.indexOf(prefix) === 0)
                    obj[k.substring(prefix.length)] = m[k]
            }
            ruleRepeater.itemAt(i).text = JSON.stringify(obj, null, 2)
        }
        dlg.open()
    }

    function save() {
        const fields = {
            bookSourceName: nameField.text,
            bookSourceGroup: groupField.text,
            bookSourceType: Number(typeField.text) || 0,
            header: headerField.text,
            searchUrl: searchUrlField.text,
            exploreUrl: exploreUrlField.text
        }
        if (dlg.row < 0)
            fields.bookSourceUrl = urlField.text
        for (let i = 0; i < dlg.ruleGroups.length; ++i) {
            let obj = {}
            try {
                obj = JSON.parse(ruleRepeater.itemAt(i).text || "{}")
            } catch (e) {
                obj = {}
            }
            for (const k in obj)
                fields["rule_" + dlg.ruleGroups[i] + "_" + k] = obj[k]
        }
        if (dlg.row >= 0)
            app.saveSourceFields(dlg.row, fields)
        else
            app.addSourceFromFields(fields)
        dlg.saved()
        dlg.close()
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            Label { text: "书源名称"; color: uiPalette.text; Layout.minimumWidth: 76 }
            TextField { id: nameField; Layout.fillWidth: true; color: uiPalette.text; placeholderText: "例如：某某书源" }
            Label { text: "类型"; color: uiPalette.text }
            TextField { id: typeField; Layout.preferredWidth: 52; color: uiPalette.text; validator: IntValidator { bottom: 0; top: 9 } }
        }
        RowLayout {
            Layout.fillWidth: true
            Label { text: "书源 URL"; color: uiPalette.text; Layout.minimumWidth: 76 }
            TextField {
                id: urlField
                Layout.fillWidth: true
                color: uiPalette.text
                placeholderText: "唯一标识，创建后不可修改"
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Label { text: "分组"; color: uiPalette.text; Layout.minimumWidth: 76 }
            TextField { id: groupField; Layout.fillWidth: true; color: uiPalette.text }
        }
        RowLayout {
            Layout.fillWidth: true
            Label { text: "请求头"; color: uiPalette.text; Layout.minimumWidth: 76 }
            TextField { id: headerField; Layout.fillWidth: true; color: uiPalette.text; placeholderText: "可选，例如 User-Agent=..." }
        }
        RowLayout {
            Layout.fillWidth: true
            Label { text: "搜索地址"; color: uiPalette.text; Layout.minimumWidth: 76 }
            TextField { id: searchUrlField; Layout.fillWidth: true; color: uiPalette.text; placeholderText: "支持 {{searchKey}} / {{page}}" }
        }
        RowLayout {
            Layout.fillWidth: true
            Label { text: "发现地址"; color: uiPalette.text; Layout.minimumWidth: 76 }
            TextField {
                id: exploreUrlField
                Layout.fillWidth: true
                color: uiPalette.text
                placeholderText: "分类::地址（每行一个），支持 {{page}} 或 JSON 数组"
            }
        }

        Label {
            text: "规则 JSON（字段名与 legado 书源一致，留空对象表示不使用）"
            color: uiPalette.accent
            font.bold: true
        }

        Flickable {
            Layout.fillWidth: true
            Layout.fillHeight: true
            contentHeight: rulesColumn.implicitHeight
            clip: true
            ColumnLayout {
                id: rulesColumn
                width: parent.width
                spacing: 6
                Repeater {
                    id: ruleRepeater
                    model: dlg.groupTitles
                    delegate: GroupBox {
                        Layout.fillWidth: true
                        title: modelData
                        label: Label { text: parent.title; color: uiPalette.accent; font.pixelSize: 12 }
                        TextArea {
                            width: parent.width
                            height: 92
                            color: uiPalette.text
                            font.pixelSize: 11
                            placeholderText: "{}"
                        }
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            Button { text: "取消"; onClicked: dlg.close() }
            Button { text: "保存"; onClicked: dlg.save() }
        }
    }
}
