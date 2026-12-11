import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

Page {
    id: page
    property var nav: null
    readonly property string pageName: "settings"
    title: "设置"
    background: Rectangle { color: uiPalette.bg }

    Component.onCompleted: app.refreshCacheStats()

    Flickable {
        anchors.fill: parent
        anchors.margins: 12
        contentHeight: column.implicitHeight + 24
        clip: true
        ColumnLayout {
            id: column
            width: parent.width
            spacing: 12

            Label {
                text: "阅读设置"
                color: uiPalette.primary
                font.pixelSize: 13
                font.bold: true
                Layout.leftMargin: 4
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: readingCol.implicitHeight + 24
                radius: 8
                color: uiPalette.surface
                border.color: uiPalette.border
                ColumnLayout {
                    id: readingCol
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 12

                    RowLayout {
                        Layout.fillWidth: true
                        GlyphIcon { name: "text"; size: 18; color: uiPalette.primary }
                        Label { text: "正文字号"; color: uiPalette.text; Layout.minimumWidth: 76 }
                        Slider {
                            from: 12; to: 42; stepSize: 1
                            value: app.fontSize
                            onMoved: app.fontSize = Math.round(value)
                            Layout.fillWidth: true
                        }
                        Label { text: app.fontSize + " px"; color: uiPalette.subText; Layout.minimumWidth: 48 }
                    }
                    Rectangle { Layout.fillWidth: true; height: 1; color: uiPalette.divider }
                    RowLayout {
                        Layout.fillWidth: true
                        GlyphIcon { name: "list"; size: 18; color: uiPalette.primary }
                        Label { text: "行距"; color: uiPalette.text; Layout.minimumWidth: 76 }
                        Slider {
                            from: 1.2; to: 2.4; stepSize: 0.1
                            value: app.lineHeight
                            onMoved: app.lineHeight = Math.round(value * 10) / 10
                            Layout.fillWidth: true
                        }
                        Label { text: app.lineHeight.toFixed(1); color: uiPalette.subText; Layout.minimumWidth: 48 }
                    }
                    Rectangle { Layout.fillWidth: true; height: 1; color: uiPalette.divider }
                    RowLayout {
                        Layout.fillWidth: true
                        GlyphIcon { name: "text"; size: 18; color: uiPalette.primary }
                        Label { text: "段首缩进"; color: uiPalette.text; Layout.minimumWidth: 76 }
                        SpinBox {
                            from: 0; to: 4
                            value: app.paragraphIndent
                            onValueChanged: app.paragraphIndent = value
                        }
                        Label { text: "全角空格数"; color: uiPalette.subText; Layout.fillWidth: true }
                    }
                    Rectangle { Layout.fillWidth: true; height: 1; color: uiPalette.divider }
                    RowLayout {
                        Layout.fillWidth: true
                        GlyphIcon { name: "moon"; size: 18; color: uiPalette.primary }
                        Label { text: "阅读主题"; color: uiPalette.text; Layout.minimumWidth: 76 }
                        ComboBox {
                            Layout.fillWidth: true
                            model: app.themes
                            currentIndex: Math.max(0, app.themes.indexOf(app.theme))
                            onActivated: app.theme = app.themes[index]
                        }
                    }
                }
            }

            Label {
                text: "内容与数据"
                color: uiPalette.primary
                font.pixelSize: 13
                font.bold: true
                Layout.leftMargin: 4
                Layout.topMargin: 4
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: dataCol.implicitHeight
                radius: 8
                color: uiPalette.surface
                border.color: uiPalette.border
                ColumnLayout {
                    id: dataCol
                    anchors.fill: parent
                    spacing: 0

                    Item {
                        Layout.fillWidth: true
                        height: 54
                        RowLayout {
                            anchors.fill: parent
                            anchors.margins: 12
                            GlyphIcon { name: "filter"; size: 19; color: uiPalette.primary }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2
                                Label { text: "正文净化规则"; color: uiPalette.text; font.pixelSize: 14 }
                                Label { text: "当前 " + app.replaceRules.count + " 条 · 与 legado 替换规则兼容"; color: uiPalette.subText; font.pixelSize: 11 }
                            }
                            GlyphIcon { name: "chevron"; size: 17; color: uiPalette.borderStrong }
                        }
                        MouseArea { anchors.fill: parent; onClicked: nav.openReplaceRules() }
                    }
                    Rectangle { Layout.fillWidth: true; height: 1; color: uiPalette.divider }

                    Item {
                        Layout.fillWidth: true
                        height: 54
                        RowLayout {
                            anchors.fill: parent
                            anchors.margins: 12
                            GlyphIcon { name: "storage"; size: 19; color: uiPalette.primary }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2
                                Label { text: "阅读缓存"; color: uiPalette.text; font.pixelSize: 14 }
                                Label { text: "已缓存 " + app.cacheBooks.length + " 本 · " + app.cacheTotalText; color: uiPalette.subText; font.pixelSize: 11 }
                            }
                            GlyphIcon { name: "chevron"; size: 17; color: uiPalette.borderStrong }
                        }
                        MouseArea { anchors.fill: parent; onClicked: nav.openCache() }
                    }
                    Rectangle { Layout.fillWidth: true; height: 1; color: uiPalette.divider }

                    Item {
                        Layout.fillWidth: true
                        height: 54
                        RowLayout {
                            anchors.fill: parent
                            anchors.margins: 12
                            GlyphIcon { name: "clock"; size: 19; color: uiPalette.primary }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2
                                Label { text: "阅读记录"; color: uiPalette.text; font.pixelSize: 14 }
                                Label { text: "共 " + app.readingStats.length + " 本书 · 统计阅读时长"; color: uiPalette.subText; font.pixelSize: 11 }
                            }
                            GlyphIcon { name: "chevron"; size: 17; color: uiPalette.borderStrong }
                        }
                        MouseArea { anchors.fill: parent; onClicked: nav.openReadingStats() }
                    }
                    Rectangle { Layout.fillWidth: true; height: 1; color: uiPalette.divider }

                    Item {
                        Layout.fillWidth: true
                        height: 54
                        RowLayout {
                            anchors.fill: parent
                            anchors.margins: 12
                            GlyphIcon { name: "text"; size: 19; color: uiPalette.primary }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2
                                Label { text: "TXT 目录规则"; color: uiPalette.text; font.pixelSize: 14 }
                                Label { text: "本地 TXT 章节识别正则 · 重新导入后生效"; color: uiPalette.subText; font.pixelSize: 11; elide: Text.ElideRight; Layout.fillWidth: true }
                            }
                            GlyphIcon { name: "chevron"; size: 17; color: uiPalette.borderStrong }
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: {
                                tocRuleArea.text = app.localTocRegex()
                                tocRuleDialog.open()
                            }
                        }
                    }
                    Rectangle { Layout.fillWidth: true; height: 1; color: uiPalette.divider }

                    Item {
                        Layout.fillWidth: true
                        height: 54
                        RowLayout {
                            anchors.fill: parent
                            anchors.margins: 12
                            GlyphIcon { name: "export"; size: 19; color: uiPalette.primary }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2
                                Label { text: "导出书源"; color: uiPalette.text; font.pixelSize: 14 }
                                Label { text: "保存到 " + app.dataDir + "/bookSources-export.json"; color: uiPalette.subText; font.pixelSize: 11; elide: Text.ElideRight }
                            }
                            GlyphIcon { name: "chevron"; size: 17; color: uiPalette.borderStrong }
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: app.exportSources(app.dataDir + "/bookSources-export.json")
                        }
                    }
                    Rectangle { Layout.fillWidth: true; height: 1; color: uiPalette.divider }

                    Item {
                        Layout.fillWidth: true
                        height: 54
                        RowLayout {
                            anchors.fill: parent
                            anchors.margins: 12
                            GlyphIcon { name: "export"; size: 19; color: uiPalette.primary }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2
                                Label { text: "备份数据"; color: uiPalette.text; font.pixelSize: 14 }
                                Label { text: "书籍 / 书源 / 订阅 / 规则 / 设置 → backups/furui-backup.json"; color: uiPalette.subText; font.pixelSize: 11; elide: Text.ElideRight; Layout.fillWidth: true }
                            }
                            GlyphIcon { name: "chevron"; size: 17; color: uiPalette.borderStrong }
                        }
                        MouseArea { anchors.fill: parent; onClicked: app.backupData() }
                    }
                    Rectangle { Layout.fillWidth: true; height: 1; color: uiPalette.divider }

                    Item {
                        Layout.fillWidth: true
                        height: 54
                        RowLayout {
                            anchors.fill: parent
                            anchors.margins: 12
                            GlyphIcon { name: "import"; size: 19; color: uiPalette.primary }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2
                                Label { text: "恢复备份"; color: uiPalette.text; font.pixelSize: 14 }
                                Label { text: "从 backups/furui-backup.json 覆盖当前数据"; color: uiPalette.subText; font.pixelSize: 11; elide: Text.ElideRight; Layout.fillWidth: true }
                            }
                            GlyphIcon { name: "chevron"; size: 17; color: uiPalette.borderStrong }
                        }
                        MouseArea { anchors.fill: parent; onClicked: confirmRestore.open() }
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: aboutCol.implicitHeight + 24
                radius: 8
                color: uiPalette.surface
                border.color: uiPalette.border
                ColumnLayout {
                    id: aboutCol
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 6
                    Label { text: "关于福瑞阅读"; color: uiPalette.text; font.pixelSize: 14; font.bold: true }
                    Label {
                        text: "v0.1.0  ·  Qt QML 前端 + Qt C++ 后端\n"
                            + "迁移自 legado（开源阅读）核心阅读链路：书架 / 书源 / 搜索 / 目录 / 正文 / 进度。\n"
                            + "书源规则支持 JSONPath、CSS 选择器、正则与常见 @js / {{js}} 写法的子集。"
                        color: uiPalette.subText
                        wrapMode: Text.Wrap
                        font.pixelSize: 12
                        lineHeight: 1.5
                        Layout.fillWidth: true
                    }
                }
            }
        }
    }

    Dialog {
        id: confirmRestore
        anchors.centerIn: parent
        modal: true
        title: "恢复备份"
        standardButtons: Dialog.Ok | Dialog.Cancel
        Label {
            text: "恢复会用备份内容覆盖当前书籍、书源、订阅与规则，确定继续？"
            color: uiPalette.text
            wrapMode: Text.Wrap
            width: 280
        }
        onAccepted: app.restoreBackup()
    }

    Dialog {
        id: tocRuleDialog
        anchors.centerIn: parent
        modal: true
        width: Math.min(page.width - 24, 480)
        height: 400
        title: "TXT 目录规则"
        standardButtons: Dialog.Ok | Dialog.Cancel
        onAccepted: app.setLocalTocRegex(tocRuleArea.text)

        ColumnLayout {
            anchors.fill: parent
            spacing: 8
            Label {
                text: "按行匹配章节标题的正则；每行最多 40 字。留空或点「恢复默认」使用内置规则。"
                color: uiPalette.subText
                font.pixelSize: 12
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
            ScrollView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                TextArea {
                    id: tocRuleArea
                    wrapMode: TextArea.Wrap
                    selectByMouse: true
                    color: uiPalette.text
                    font.pixelSize: 12
                    background: Rectangle { color: uiPalette.surface2; radius: 6; border.color: uiPalette.border }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                Button {
                    text: "恢复默认"
                    onClicked: {
                        app.setLocalTocRegex("")
                        tocRuleArea.text = app.localTocRegex()
                    }
                }
            }
        }
    }
}
