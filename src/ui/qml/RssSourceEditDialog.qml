import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

// 订阅源编辑（对应 legado RssSourceEditActivity）：字段与 legado RSS 源 JSON 同构。
Dialog {
    id: dialog
    property string originalUrl: ""
    anchors.centerIn: parent
    modal: true
    width: Math.min(parent.width - 24, 480)
    height: Math.min(parent.height - 80, 560)
    title: "编辑订阅源"
    standardButtons: Dialog.NoButton

    function openFor(url) {
        var f = app.rssSourceFields(url)
        if (!f || !f.sourceUrl)
            return
        originalUrl = url
        nameField.text = f.sourceName || ""
        groupField.text = f.sourceGroup || ""
        urlField.text = f.sourceUrl || ""
        sortField.text = f.sortUrl || ""
        headerField.text = f.header || ""
        singleBox.checked = f.singleUrl === true
        articlesField.text = f.ruleArticles || ""
        titleField.text = f.ruleTitle || ""
        linkField.text = f.ruleLink || ""
        dateField.text = f.rulePubDate || ""
        descField.text = f.ruleDescription || ""
        contentField.text = f.ruleContent || ""
        imageField.text = f.ruleImage || ""
        open()
    }

    function save() {
        var fields = {
            "sourceName": nameField.text,
            "sourceGroup": groupField.text,
            "sourceUrl": urlField.text,
            "sortUrl": sortField.text,
            "header": headerField.text,
            "singleUrl": singleBox.checked,
            "ruleArticles": articlesField.text,
            "ruleTitle": titleField.text,
            "ruleLink": linkField.text,
            "rulePubDate": dateField.text,
            "ruleDescription": descField.text,
            "ruleContent": contentField.text,
            "ruleImage": imageField.text
        }
        if (app.saveRssSourceFields(dialog.originalUrl, fields))
            dialog.close()
    }

    component FieldLabel: Label {
        color: uiPalette.subText
        font.pixelSize: 12
    }

    component Field: TextField {
        Layout.fillWidth: true
        selectByMouse: true
        color: uiPalette.text
        background: Rectangle { color: uiPalette.surface2; radius: 6; border.color: uiPalette.border }
    }

    ColumnLayout {
        width: parent.width
        height: parent.height
        spacing: 6

        ScrollView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            ColumnLayout {
                width: parent.width
                spacing: 6
                FieldLabel { text: "名称" }
                Field { id: nameField }
                FieldLabel { text: "分组" }
                Field { id: groupField; placeholderText: "可选" }
                FieldLabel { text: "订阅地址" }
                Field { id: urlField; placeholderText: "https://…" }
                FieldLabel { text: "列表地址（可选，留空用订阅地址）" }
                Field { id: sortField }
                FieldLabel { text: "请求头（可选 JSON）" }
                Field { id: headerField; placeholderText: "{\"User-Agent\":\"…\"}" }
                CheckBox {
                    id: singleBox
                    text: "列表条目自带正文（singleUrl）"
                    font.pixelSize: 12
                }
                Rectangle { Layout.fillWidth: true; height: 1; color: uiPalette.divider }
                FieldLabel { text: "文章列表规则" }
                Field { id: articlesField; placeholderText: "item / entry / CSS 选择器" }
                FieldLabel { text: "标题规则" }
                Field { id: titleField; placeholderText: "title" }
                FieldLabel { text: "链接规则" }
                Field { id: linkField; placeholderText: "link@href" }
                FieldLabel { text: "时间规则" }
                Field { id: dateField; placeholderText: "pubDate" }
                FieldLabel { text: "摘要规则" }
                Field { id: descField; placeholderText: "description" }
                FieldLabel { text: "正文规则" }
                Field { id: contentField; placeholderText: "正文所在 CSS 选择器" }
                FieldLabel { text: "图片规则" }
                Field { id: imageField; placeholderText: "可选" }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            Button { text: "取消"; onClicked: dialog.close() }
            Button { text: "保存"; highlighted: true; onClicked: dialog.save() }
        }
    }
}
