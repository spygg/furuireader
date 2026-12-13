import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

// 在线升级弹窗（从 SettingsPage 抽成独立文件：设置页太长，也需要能单独渲染做回归）。
// 高度不写死，交给 contentItem 的 implicitHeight —— 以前用「210 + 说明高度」的死公式，
// 说明短的时候底部按钮行被 clip 裁掉，用户看到的弹窗只剩「关闭」、找不到下载按钮。
Dialog {
    id: dialog
    anchors.centerIn: parent
    modal: true
    width: Math.min((parent ? parent.width : 480) - 24, 480)
    title: "在线升级"
    standardButtons: Dialog.Close

    contentItem: ColumnLayout {
        spacing: 10
        implicitWidth: 400

        RowLayout {
            Layout.fillWidth: true
            Label {
                text: "当前 v" + updates.currentVersion
                color: uiPalette.text
                font.pixelSize: 13
            }
            Item { Layout.fillWidth: true }
            Label {
                text: updates.hasUpdate ? "最新 v" + updates.latestVersion : ""
                color: uiPalette.primary
                font.pixelSize: 13
                font.bold: true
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

        // 更新说明：限高可滚动，内容再长也不会把下面的按钮顶出去
        ScrollView {
            id: notesScroll
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(notesLabel.implicitHeight, 168)
            Layout.maximumHeight: 168
            visible: updates.hasUpdate && updates.releaseNotes !== ""
            clip: true
            Label {
                id: notesLabel
                text: updates.releaseNotes
                width: notesScroll.availableWidth
                color: uiPalette.subText
                font.pixelSize: 11
                lineHeight: 1.35
                wrapMode: Text.Wrap
            }
        }

        ProgressBar {
            Layout.fillWidth: true
            visible: updates.downloading
            value: updates.progress
        }

        // 下载 / 安装：整行主按钮。下载中直接显示百分比，避免「看起来没反应」。
        Button {
            Layout.fillWidth: true
            highlighted: true
            visible: updates.hasUpdate || updates.installReady
            enabled: !updates.checking
            text: {
                if (updates.installReady)
                    return "立即安装";
                if (updates.downloading)
                    return "下载中 " + Math.round(updates.progress * 100) + "%";
                var size = updates.assetSizeText;
                return size && size.length > 0 ? "下载更新包（" + size + "）" : "下载更新包";
            }
            onClicked: updates.installReady ? updates.install() : updates.download()
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 4
            Button {
                text: "检查更新"
                flat: true
                enabled: !updates.checking && !updates.downloading
                onClicked: updates.check(false)
            }
            Button {
                text: "忽略此版本"
                flat: true
                visible: updates.hasUpdate
                onClicked: updates.ignoreThisVersion()
            }
            Item { Layout.fillWidth: true }
            // 想看完整 Markdown 原文 / 更新对比时走系统浏览器
            Button {
                text: "查看详情"
                flat: true
                visible: updates.releaseUrl.length > 0
                onClicked: platform.openExternal(updates.releaseUrl)
            }
        }
    }
}
