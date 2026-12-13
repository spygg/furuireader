import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

Page {
    id: page
    property var nav: null
    readonly property string pageName: "settings"
    title: "设置"
    background: Rectangle { color: uiPalette.bg }

    readonly property color barText: platform.isMobile ? "#FFFFFF" : uiPalette.text
    readonly property color barBg: platform.isMobile ? uiPalette.primary : uiPalette.surface

    Component.onCompleted: {
        app.refreshCacheStats()
        // 启动后静默检查一次更新（失败不打扰）
        updates.check(true)
    }

    // 顶栏：与其他一级页面保持一致，标题固定显示，避免顶部突兀地留一条空白。
    Rectangle {
        id: bar
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: 52
        color: barBg
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 16
            anchors.rightMargin: 12
            spacing: 8
            Text {
                text: "设置"
                color: page.barText
                font.pixelSize: 18
                font.bold: true
                verticalAlignment: Text.AlignVCenter
            }
            Item { Layout.fillWidth: true }
            Text {
                text: "v" + Qt.application.version
                color: platform.isMobile ? Qt.rgba(1, 1, 1, 0.72) : uiPalette.subText
                font.pixelSize: 12
                verticalAlignment: Text.AlignVCenter
            }
        }
    }

    Flickable {
        anchors.top: bar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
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
                        Label { text: "全角空格"; color: uiPalette.subText; Layout.fillWidth: true; elide: Text.ElideRight }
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
                                tocRulesArea.text = app.localTocRulesJson()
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
                            GlyphIcon { name: "search"; size: 19; color: uiPalette.primary }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2
                                Label { text: "搜索关键词管理"; color: uiPalette.text; font.pixelSize: 14 }
                                Label { text: "屏蔽搜索词、按规则替换后再向书源发起搜索"; color: uiPalette.subText; font.pixelSize: 11; elide: Text.ElideRight; Layout.fillWidth: true }
                            }
                            GlyphIcon { name: "chevron"; size: 17; color: uiPalette.borderStrong }
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: {
                                keywordArea.text = app.searchKeywordConfig()
                                keywordDialog.open()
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
                                Label { text: "保存到 " + app.dataDir + "/bookSources-export.json"; color: uiPalette.subText; font.pixelSize: 11; elide: Text.ElideRight; Layout.fillWidth: true }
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
                                Label { text: "WebDAV 备份"; color: uiPalette.text; font.pixelSize: 14 }
                                Label { text: "上传到私有云 / 从云端恢复，支持 Basic 认证"; color: uiPalette.subText; font.pixelSize: 11; elide: Text.ElideRight; Layout.fillWidth: true }
                            }
                            GlyphIcon { name: "chevron"; size: 17; color: uiPalette.borderStrong }
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: {
                                var cfg = app.webdavConfig()
                                webdavUrlField.text = cfg.url || ""
                                webdavUserField.text = cfg.user || ""
                                webdavPassField.text = cfg.password || ""
                                webdavPathField.text = cfg.path || "furui-backup.json"
                                webdavDialog.open()
                            }
                        }
                    }
                }
            }

            Label {
                text: "服务与更新"
                color: uiPalette.primary
                font.pixelSize: 13
                font.bold: true
                Layout.leftMargin: 4
                Layout.topMargin: 4
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: serviceCol.implicitHeight
                radius: 8
                color: uiPalette.surface
                border.color: uiPalette.border
                ColumnLayout {
                    id: serviceCol
                    anchors.fill: parent
                    spacing: 0

                    Item {
                        Layout.fillWidth: true
                        height: 54
                        RowLayout {
                            anchors.fill: parent
                            anchors.margins: 12
                            GlyphIcon { name: "settings"; size: 19; color: uiPalette.primary }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2
                                Label { text: "开放 API"; color: uiPalette.text; font.pixelSize: 14 }
                                Label {
                                    text: openApi.running
                                          ? "已开启 · " + openApi.url
                                          : "未开启 · 局域网内可用 HTTP/JSON 读取书架与正文"
                                    color: uiPalette.subText
                                    font.pixelSize: 11
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }
                            }
                            GlyphIcon { name: "chevron"; size: 17; color: uiPalette.borderStrong }
                        }
                        MouseArea { anchors.fill: parent; onClicked: apiDialog.open() }
                    }
                    Rectangle { Layout.fillWidth: true; height: 1; color: uiPalette.divider }

                    Item {
                        Layout.fillWidth: true
                        height: 54
                        RowLayout {
                            anchors.fill: parent
                            anchors.margins: 12
                            GlyphIcon { name: "list"; size: 19; color: uiPalette.primary }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2
                                Label { text: "运行日志"; color: uiPalette.text; font.pixelSize: 14 }
                                Label {
                                    text: logger.fileEnabled ? "写入文件 · 可在设置页查看或经 API 下载"
                                                             : "仅内存保留最近 2000 行"
                                    color: uiPalette.subText
                                    font.pixelSize: 11
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }
                            }
                            GlyphIcon { name: "chevron"; size: 17; color: uiPalette.borderStrong }
                        }
                        MouseArea { anchors.fill: parent; onClicked: { logDialog.reload(); logDialog.open() } }
                    }
                    Rectangle { Layout.fillWidth: true; height: 1; color: uiPalette.divider }

                    Item {
                        Layout.fillWidth: true
                        height: 54
                        RowLayout {
                            anchors.fill: parent
                            anchors.margins: 12
                            GlyphIcon { name: "refresh"; size: 19; color: uiPalette.primary }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2
                                Label { text: "在线升级"; color: uiPalette.text; font.pixelSize: 14 }
                                Label {
                                    text: "当前 v" + updates.currentVersion + (updates.hasUpdate ? " · 发现新版本 " + updates.latestVersion : "")
                                    color: updates.hasUpdate ? uiPalette.primary : uiPalette.subText
                                    font.pixelSize: 11
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }
                            }
                            GlyphIcon { name: "chevron"; size: 17; color: uiPalette.borderStrong }
                        }
                        MouseArea { anchors.fill: parent; onClicked: updateDialog.open() }
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 62
                radius: 8
                color: uiPalette.surface
                border.color: uiPalette.border
                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 12
                    Rectangle {
                        width: 36; height: 36; radius: 18
                        color: uiPalette.primaryLight
                        GlyphIcon { anchors.centerIn: parent; name: "edit"; size: 21; color: uiPalette.primary }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        Label { text: "意见反馈"; color: uiPalette.text; font.pixelSize: 14; font.bold: true }
                        Label {
                            text: "提交问题或建议，可附照片与运行日志"
                            color: uiPalette.subText; font.pixelSize: 11
                            elide: Text.ElideRight; Layout.fillWidth: true
                        }
                    }
                    GlyphIcon { name: "chevron"; size: 17; color: uiPalette.borderStrong }
                }
                MouseArea { anchors.fill: parent; onClicked: nav.openFeedback() }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 62
                radius: 8
                color: uiPalette.surface
                border.color: uiPalette.border
                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 12
                    Rectangle {
                        width: 36; height: 36; radius: 18
                        color: uiPalette.primaryLight
                        GlyphIcon { anchors.centerIn: parent; name: "coffee"; size: 21; color: uiPalette.primary }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        Label { text: "支持作者"; color: uiPalette.text; font.pixelSize: 14; font.bold: true }
                        Label {
                            text: "请作者喝杯咖啡，让福瑞阅读持续更新"
                            color: uiPalette.subText; font.pixelSize: 11
                            elide: Text.ElideRight; Layout.fillWidth: true
                        }
                    }
                    GlyphIcon { name: "chevron"; size: 17; color: uiPalette.borderStrong }
                }
                MouseArea { anchors.fill: parent; onClicked: nav.openSupportMe() }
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
                        text: "v" + updates.currentVersion + "  ·  Qt QML 前端 + Qt C++ 后端\n"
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
        id: webdavDialog
        anchors.centerIn: parent
        modal: true
        width: Math.min(page.width - 24, 480)
        height: Math.min(page.height - 48, 440)
        title: "WebDAV 备份"
        standardButtons: Dialog.NoButton

        function saveConfig() {
            return app.setWebdavConfig({
                "url": webdavUrlField.text.trim(),
                "user": webdavUserField.text.trim(),
                "password": webdavPassField.text,
                "path": webdavPathField.text.trim()
            })
        }

        ColumnLayout {
            anchors.fill: parent
            spacing: 8
            Label {
                text: "填写 WebDAV 服务地址（含协议与端口），例如 https://dav.example.com/backup。"
                color: uiPalette.subText; font.pixelSize: 12; wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
            Label { text: "服务地址"; color: uiPalette.subText; font.pixelSize: 12 }
            TextField {
                id: webdavUrlField
                Layout.fillWidth: true
                placeholderText: "https://dav.example.com/backup"
                selectByMouse: true; color: uiPalette.text
                background: Rectangle { color: uiPalette.surface2; radius: 6; border.color: uiPalette.border }
            }
            RowLayout {
                Layout.fillWidth: true
                ColumnLayout {
                    Layout.fillWidth: true
                    Label { text: "账号"; color: uiPalette.subText; font.pixelSize: 12 }
                    TextField {
                        id: webdavUserField
                        Layout.fillWidth: true
                        selectByMouse: true; color: uiPalette.text
                        background: Rectangle { color: uiPalette.surface2; radius: 6; border.color: uiPalette.border }
                    }
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    Label { text: "密码"; color: uiPalette.subText; font.pixelSize: 12 }
                    TextField {
                        id: webdavPassField
                        Layout.fillWidth: true
                        echoMode: TextInput.Password
                        selectByMouse: true; color: uiPalette.text
                        background: Rectangle { color: uiPalette.surface2; radius: 6; border.color: uiPalette.border }
                    }
                }
            }
            Label { text: "远程文件名"; color: uiPalette.subText; font.pixelSize: 12 }
            TextField {
                id: webdavPathField
                Layout.fillWidth: true
                text: "furui-backup.json"
                selectByMouse: true; color: uiPalette.text
                background: Rectangle { color: uiPalette.surface2; radius: 6; border.color: uiPalette.border }
            }
            Label {
                text: "恢复会用云端备份覆盖当前书籍 / 书源 / 订阅与规则，请先做好本地备份。"
                color: uiPalette.subText; font.pixelSize: 11; wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
            RowLayout {
                Layout.fillWidth: true
                Button {
                    text: "测试连接"
                    Layout.fillWidth: true
                    onClicked: { webdavDialog.saveConfig(); app.testWebdav() }
                }
                Button {
                    text: "上传备份"
                    Layout.fillWidth: true
                    onClicked: { webdavDialog.saveConfig(); app.webdavBackup() }
                }
                Button {
                    text: "下载恢复"
                    Layout.fillWidth: true
                    highlighted: true
                    onClicked: { webdavDialog.saveConfig(); webdavConfirm.open() }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                Button { text: "关闭"; onClicked: webdavDialog.close() }
            }
        }
    }

    Dialog {
        id: webdavConfirm
        anchors.centerIn: parent
        modal: true
        title: "从 WebDAV 恢复"
        standardButtons: Dialog.Ok | Dialog.Cancel
        Label {
            text: "确定用云端备份覆盖当前数据？此操作不可撤销。"
            color: uiPalette.text; wrapMode: Text.Wrap
        }
        onAccepted: app.webdavRestore()
    }

    Dialog {
        id: tocRuleDialog
        anchors.centerIn: parent
        modal: true
        width: Math.min(page.width - 24, 480)
        height: Math.min(page.height - 48, 560)
        title: "TXT 目录规则"
        standardButtons: Dialog.Ok | Dialog.Cancel
        onAccepted: {
            app.setLocalTocRegex(tocRuleArea.text)
            app.setLocalTocRulesJson(tocRulesArea.text)
        }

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
            Label {
                text: "规则库：JSON 数组，按顺序尝试，取第一条能切出多章的规则。"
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
                    id: tocRulesArea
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

    Dialog {
        id: keywordDialog
        anchors.centerIn: parent
        modal: true
        width: Math.min(page.width - 24, 520)
        height: Math.min(page.height - 48, 460)
        title: "搜索关键词管理"
        standardButtons: Dialog.Ok | Dialog.Cancel
        onAccepted: app.setSearchKeywordConfig(keywordArea.text)
        ColumnLayout {
            anchors.fill: parent
            spacing: 8
            Label {
                text: "JSON 配置：block 中的词直接拒绝搜索；replace 按顺序替换后再请求书源。示例见输入框。"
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
                    id: keywordArea
                    wrapMode: TextArea.Wrap
                    selectByMouse: true
                    color: uiPalette.text
                    font.pixelSize: 12
                    background: Rectangle { color: uiPalette.surface2; radius: 6; border.color: uiPalette.border }
                }
            }
        }
    }

    // 开放 API：启停、端口、访问地址与网页控制台入口
    Dialog {
        id: apiDialog
        anchors.centerIn: parent
        modal: true
        width: Math.min(page.width - 24, 460)
        title: "开放 API"
        standardButtons: Dialog.Close
        onOpened: apiSwitch.checked = openApi.running
        ColumnLayout {
            anchors.fill: parent
            spacing: 10
            Label {
                text: "在本机/局域网提供 HTTP + JSON 服务，可用于第三方脚本、自建网页书签或调试。"
                    + "所有接口都是 GET，不需要额外鉴权，注意只在可信网络里开启。"
                color: uiPalette.subText
                font.pixelSize: 12
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
            RowLayout {
                Layout.fillWidth: true
                Label { text: "启用服务"; color: uiPalette.text; font.pixelSize: 13; Layout.fillWidth: true }
                Switch {
                    id: apiSwitch
                    // 不能用 checked: openApi.running 双向绑定：开关变化会触发
                    // toggled → apply → 服务状态变化 → checked 再变，来回启停。
                    onToggled: openApi.apply(checked, parseInt(apiPort.text))
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Label { text: "端口"; color: uiPalette.text; font.pixelSize: 13 }
                TextField {
                    id: apiPort
                    text: openApi.port
                    Layout.preferredWidth: 110
                    validator: IntValidator { bottom: 1024; top: 65535 }
                    onEditingFinished: if (openApi.running) openApi.apply(true, parseInt(text))
                }
                Item { Layout.fillWidth: true }
            }
            Label { text: "访问地址"; color: uiPalette.text; font.pixelSize: 13 }
            TextInput {
                readOnly: true
                selectByMouse: true
                text: openApi.running ? openApi.url : "（服务未开启）"
                color: uiPalette.subText
                font.pixelSize: 12
                Layout.fillWidth: true
                Layout.leftMargin: 4
            }
            RowLayout {
                Layout.fillWidth: true
                Button {
                    text: "打开网页控制台"
                    enabled: openApi.running
                    onClicked: platform.openExternal(openApi.url)
                }
                Item { Layout.fillWidth: true }
            }
            Label {
                text: "接口清单：/status（状态） /shelf（书架） /chapters（目录） /content（正文）"
                    + " /read?index=N /logs?lines=400 /logs/download /api"
                color: uiPalette.subText
                font.pixelSize: 11
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
        }
    }

    // 运行日志：查看最近日志、切换落盘、经 API 下载
    Dialog {
        id: logDialog
        property string logText: ""
        function reload() { logText = logger.recentText(400) }
        anchors.centerIn: parent
        modal: true
        width: Math.min(page.width - 24, 560)
        height: Math.min(page.height - 80, 600)
        title: "运行日志"
        standardButtons: Dialog.Close
        // 显式给一个普通 Item 当内容容器：默认内容项按内容隐式高度排布，日志很长时
        // 会把按钮挤出弹窗；这里让内容严格填满可用区域，多余部分在内部滚动。
        contentItem: Item {
            clip: true
            ColumnLayout {
                anchors.fill: parent
                spacing: 8
                RowLayout {
                    Layout.fillWidth: true
                    Label { text: "写入文件"; color: uiPalette.text; font.pixelSize: 13 }
                    Switch {
                        checked: logger.fileEnabled
                        onToggled: logger.fileEnabled = checked
                    }
                    Item { Layout.fillWidth: true }
                }
                Label {
                    text: logger.logFilePath
                    color: uiPalette.subText
                    font.pixelSize: 10
                    elide: Text.ElideMiddle
                    Layout.fillWidth: true
                }
                Flickable {
                    id: logFlick
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    contentWidth: width
                    contentHeight: logArea.implicitHeight
                    boundsBehavior: Flickable.StopAtBounds
                    ScrollBar.vertical: ScrollBar { }
                    // TextArea.flickable 会跟随可视宽度换行：日志里的长 URL 不会把
                    // 内容宽度撑到弹窗之外（竖屏小屏上尤其明显）
                    TextArea.flickable: TextArea {
                        id: logArea
                        text: logDialog.logText
                        readOnly: true
                        selectByMouse: true
                        wrapMode: TextArea.Wrap
                        color: uiPalette.text
                        font.pixelSize: 11
                        background: Rectangle { color: uiPalette.surface2; radius: 6; border.color: uiPalette.border }
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    Button { text: "刷新"; onClicked: logDialog.reload() }
                    Button { text: "清空"; onClicked: { logger.clear(); logDialog.reload() } }
                    Item { Layout.fillWidth: true }
                    Button {
                        // 文案要短：竖屏窄弹窗里「经 API 下载日志」会把按钮顶出右边界
                        text: "下载日志"
                        enabled: openApi.running
                        onClicked: platform.openExternal(openApi.url + "/logs/download")
                    }
                }
            }
        }
    }

    // 在线升级：检查 GitHub Release、下载更新包并拉起安装
    Dialog {
        id: updateDialog
        anchors.centerIn: parent
        modal: true
        width: Math.min(page.width - 24, 480)
        // 按内容自适应高度：没有更新说明时不要留一大块空白。
        height: Math.min(page.height - 120,
                         210 + (notesScroll.visible ? Math.min(notesLabel.implicitHeight, 150) : 0))
        title: "在线升级"
        standardButtons: Dialog.Close
        contentItem: Item {
            clip: true
            ColumnLayout {
                anchors.fill: parent
                spacing: 10
                RowLayout {
                    Layout.fillWidth: true
                    Label { text: "当前版本 v" + updates.currentVersion; color: uiPalette.text; font.pixelSize: 13 }
                    Item { Layout.fillWidth: true }
                    Label {
                        text: updates.hasUpdate ? "最新 v" + updates.latestVersion : ""
                        color: uiPalette.primary
                        font.pixelSize: 13
                        visible: updates.hasUpdate
                    }
                }
                Label {
                    text: updates.statusText
                    color: uiPalette.subText
                    font.pixelSize: 12
                    wrapMode: Text.Wrap
                    Layout.fillWidth: true
                }
                ProgressBar {
                    Layout.fillWidth: true
                    visible: updates.downloading
                    value: updates.progress
                }
                // 更新说明可能很长：放进限高可滚动的区域，避免把下面的按钮挤出弹窗
                ScrollView {
                    id: notesScroll
                    Layout.fillWidth: true
                    Layout.preferredHeight: visible ? Math.min(notesLabel.implicitHeight, 150) : 0
                    visible: updates.hasUpdate && updates.releaseNotes !== ""
                    clip: true
                    Label {
                        id: notesLabel
                        text: updates.releaseNotes
                        width: notesScroll.availableWidth
                        color: uiPalette.subText
                        font.pixelSize: 11
                        wrapMode: Text.Wrap
                    }
                }
                Item { Layout.fillHeight: true }
                RowLayout {
                    Layout.fillWidth: true
                    Button {
                        text: "检查更新"
                        enabled: !updates.checking && !updates.downloading
                        onClicked: updates.check(false)
                    }
                    Button {
                        text: updates.downloading ? "下载中…" : "下载"
                        visible: updates.hasUpdate && !updates.installReady
                        enabled: !updates.downloading && !updates.checking
                        onClicked: updates.download()
                    }
                    Button {
                        text: "立即安装"
                        visible: updates.installReady
                        highlighted: true
                        onClicked: updates.install()
                    }
                    Item { Layout.fillWidth: true }
                    Button {
                        text: "忽略此版本"
                        visible: updates.hasUpdate
                        flat: true
                        onClicked: updates.ignoreThisVersion()
                    }
                }
            }
        }
    }
}
