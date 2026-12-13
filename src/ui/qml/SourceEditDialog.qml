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
    // 规则文本按组存放：Repeater 的 delegate 是 GroupBox，没有 text 属性，
    // 用数组绑定而不是 itemAt(i).text，否则赋值会抛错、弹窗打不开。
    property var ruleTexts: ["{}", "{}", "{}", "{}", "{}"]

    anchors.centerIn: parent
    width: Math.min(720, parent.width - 28)
    height: Math.min(660, parent.height - 40)
    modal: true
    dim: true
    padding: 14

    function openFor(targetRow) {
        dlg.row = targetRow
        const m = targetRow >= 0 ? app.sourceFields(targetRow) : ({})
        const texts = []
        nameField.text = m.bookSourceName || ""
        urlField.text = m.bookSourceUrl || ""
        urlField.readOnly = targetRow >= 0
        groupField.text = m.bookSourceGroup || ""
        typeField.text = String(m.bookSourceType || 0)
        headerField.text = m.header || ""
        searchUrlField.text = m.searchUrl || ""
        exploreUrlField.text = m.exploreUrl || ""
        loginUrlField.text = m.loginUrl || ""
        cookieField.text = m.cookie || ""
        for (let i = 0; i < dlg.ruleGroups.length; ++i) {
            const prefix = "rule_" + dlg.ruleGroups[i] + "_"
            const obj = {}
            for (const k in m) {
                if (k.indexOf(prefix) === 0)
                    obj[k.substring(prefix.length)] = m[k]
            }
            texts.push(JSON.stringify(obj, null, 2))
        }
        dlg.ruleTexts = texts
        dlg.open()
    }

    function save() {
        const fields = {
            bookSourceName: nameField.text,
            bookSourceGroup: groupField.text,
            bookSourceType: Number(typeField.text) || 0,
            header: headerField.text,
            searchUrl: searchUrlField.text,
            exploreUrl: exploreUrlField.text,
            loginUrl: loginUrlField.text.trim(),
            cookie: cookieField.text.trim()
        }
        if (dlg.row < 0)
            fields.bookSourceUrl = urlField.text
        for (let i = 0; i < dlg.ruleGroups.length; ++i) {
            let obj = {}
            try {
                obj = JSON.parse(dlg.ruleTexts[i] || "{}")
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

    Flickable {
        id: formFlick
        anchors.fill: parent
        anchors.bottomMargin: 56
        contentWidth: width
        contentHeight: form.implicitHeight
        clip: true

        ColumnLayout {
            id: form
            width: formFlick.width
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

        // 书源登录：需登录的书源填登录地址，登录后把 Cookie 存进书源，
        // 之后所有搜索 / 目录 / 正文请求自动携带（Android 支持 WebView 内嵌登录并自动导出 Cookie）。
        Rectangle { Layout.fillWidth: true; height: 1; color: uiPalette.divider }
        Label {
            text: "登录设置（需要登录的书源）"
            color: uiPalette.accent
            font.bold: true
        }
        RowLayout {
            Layout.fillWidth: true
            Label { text: "登录地址"; color: uiPalette.text; Layout.minimumWidth: 76 }
            TextField {
                id: loginUrlField
                Layout.fillWidth: true
                color: uiPalette.text
                placeholderText: "可选，书源登录页 URL"
                selectByMouse: true
            }
            Button {
                text: "打开登录页"
                enabled: loginUrlField.text.trim().length > 0
                onClicked: {
                    const target = loginUrlField.text.trim()
                    if (dlg.row >= 0)
                        app.saveSourceFields(dlg.row, {loginUrl: target})
                    platform.openLoginPage(target)
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Label { text: "Cookie"; color: uiPalette.text; Layout.minimumWidth: 76 }
            TextField {
                id: cookieField
                Layout.fillWidth: true
                color: uiPalette.text
                placeholderText: "登录后自动导出，或手动粘贴"
                selectByMouse: true
                echoMode: TextInput.Password
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Label { text: " "; Layout.minimumWidth: 76 }
            Button {
                text: "从登录页抓取 Cookie"
                enabled: dlg.row >= 0 && loginUrlField.text.trim().length > 0
                visible: platform.canCaptureLoginCookie()
                onClicked: {
                    const cookies = platform.loginCookies(loginUrlField.text.trim())
                    if (cookies && cookies.length > 0) {
                        cookieField.text = cookies
                        app.setSourceCookie(dlg.row, cookies)
                    } else {
                        app.notify("未取到 Cookie，请确认已在登录页完成登录")
                    }
                }
            }
            Button {
                text: "粘贴"
                onClicked: cookieField.text = platform.clipboardText()
            }
            Button {
                text: "测试登录"
                enabled: dlg.row >= 0
                onClicked: app.testSourceLogin(dlg.row, cookieField.text.trim())
            }
            Button {
                text: "清除"
                enabled: dlg.row >= 0
                onClicked: {
                    cookieField.text = ""
                    app.clearSourceCookie(dlg.row)
                    platform.clearLoginCookies(loginUrlField.text.trim())
                }
            }
        }

        Label {
            text: "规则 JSON（字段名与 legado 书源一致，留空对象表示不使用）"
            color: uiPalette.accent
            font.bold: true
        }

        ColumnLayout {
            id: rulesColumn
            Layout.fillWidth: true
            spacing: 6
            Repeater {
                id: ruleRepeater
                model: dlg.groupTitles
                delegate: GroupBox {
                    id: ruleBox
                    Layout.fillWidth: true
                    title: modelData
                    label: Label { text: parent.title; color: uiPalette.accent; font.pixelSize: 12 }
                    TextArea {
                        width: parent.width
                        height: 92
                        color: uiPalette.text
                        font.pixelSize: 11
                        placeholderText: "{}"
                        text: dlg.ruleTexts[index] === undefined ? "{}" : dlg.ruleTexts[index]
                        onTextChanged: {
                            const arr = dlg.ruleTexts.slice()
                            arr[index] = text
                            dlg.ruleTexts = arr
                        }
                    }
                }
            }
        }
        }
    }

    // 固定底栏：表单在小屏上滚动，保存/取消始终可达
    RowLayout {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 48
        spacing: 8
        Item { Layout.fillWidth: true }
        Button { text: "取消"; onClicked: dlg.close() }
        Button { text: "保存"; onClicked: dlg.save() }
    }
}


