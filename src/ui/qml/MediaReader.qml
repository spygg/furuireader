import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import QtMultimedia

// 音频 / 图片书源阅读界面（对应 legado AudioPlayActivity + 图片阅读）
// 文本模式仍走 ReaderPage 分页排版；这里只接管 Book.type 为 1/2 的书。
Item {
    id: media
    property var nav: null
    readonly property var rc: app.readConfig
    readonly property bool audioMode: app.currentBookType === 1
    readonly property bool imageMode: app.currentBookType === 2
    property string audioUrl: ""
    property var images: []
    property string errorText: ""
    property bool autoPlay: false

    // 拦截底层阅读页的翻页手势
    MouseArea { anchors.fill: parent }

    function refresh() {
        errorText = ""
        if (audioMode) {
            const url = app.currentChapterAudioUrl()
            if (url !== audioUrl) {
                audioUrl = url
                player.stop()
                if (autoPlay && url.length > 0) {
                    player.play()
                    autoPlay = false
                }
            }
        } else {
            images = app.currentChapterImages()
        }
    }
    Component.onCompleted: refresh()
    Connections {
        target: app
        function onReaderChanged() { media.refresh() }
    }

    // ---------- 顶栏 ----------
    Rectangle {
        id: topBar
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: 52
        color: media.rc.bgColor
        Rectangle {
            anchors.bottom: parent.bottom
            width: parent.width
            height: 1
            color: Qt.rgba(media.rc.textColor.r, media.rc.textColor.g, media.rc.textColor.b, 0.12)
        }
        Text {
            anchors.left: parent.left
            anchors.leftMargin: 16
            anchors.verticalCenter: parent.verticalCenter
            text: "‹"
            font.pixelSize: 30
            color: media.rc.textColor
            MouseArea {
                anchors.fill: parent
                anchors.margins: -10
                onClicked: if (media.nav) media.nav.back()
            }
        }
        Column {
            anchors.centerIn: parent
            spacing: 1
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: app.currentBookName
                font.pixelSize: 15
                color: media.rc.textColor
                elide: Text.ElideRight
                width: Math.min(implicitWidth, media.width - 160)
            }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: app.currentChapterTitle
                font.pixelSize: 11
                color: media.menuSubColor
                elide: Text.ElideRight
                width: Math.min(implicitWidth, media.width - 160)
            }
        }
        Text {
            anchors.right: parent.right
            anchors.rightMargin: 16
            anchors.verticalCenter: parent.verticalCenter
            text: "目录"
            font.pixelSize: 13
            color: media.rc.textColor
            MouseArea {
                anchors.fill: parent
                anchors.margins: -8
                onClicked: if (media.nav) media.nav.openToc()
            }
        }
    }

    readonly property color menuSubColor:
        Qt.rgba(rc.textColor.r, rc.textColor.g, rc.textColor.b, 0.62)
    readonly property color chipColor:
        Qt.rgba(rc.textColor.r, rc.textColor.g, rc.textColor.b, 0.10)

    // ---------- 音频播放 ----------
    MediaPlayer {
        id: player
        source: media.audioUrl
        audioOutput: AudioOutput { volume: 1.0 }
        onErrorOccurred: media.errorText = errorString
        onPositionChanged: if (!posSlider.pressed) posSlider.value = position
        onDurationChanged: posSlider.to = Math.max(duration, 1)
        onMediaStatusChanged: {
            if (mediaStatus === MediaPlayer.EndOfMedia) {
                // 自动进入下一章并继续播放（与 legado 音频连播一致）
                if (app.currentChapterIndex + 1 < app.chapterCount) {
                    media.autoPlay = true
                    app.nextChapter()
                }
            }
        }
    }

    ColumnLayout {
        id: audioPanel
        visible: media.audioMode
        anchors.centerIn: parent
        width: Math.min(media.width - 48, 460)
        spacing: 18

        Text {
            Layout.fillWidth: true
            text: app.currentChapterTitle
            color: media.rc.textColor
            font.pixelSize: 18
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
        }
        Text {
            Layout.fillWidth: true
            visible: media.errorText.length > 0 || media.audioUrl.length === 0
            text: media.errorText.length > 0 ? media.errorText
                   : (app.busy ? "正在加载播放地址…" : "本章没有可播放的音频地址")
            color: media.menuSubColor
            font.pixelSize: 13
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
        }

        Slider {
            id: posSlider
            Layout.fillWidth: true
            from: 0
            to: Math.max(player.duration, 1)
            onMoved: player.setPosition(value)
        }
        RowLayout {
            Layout.fillWidth: true
            Text {
                text: media.formatTime(player.position)
                color: media.menuSubColor
                font.pixelSize: 11
            }
            Item { Layout.fillWidth: true }
            Text {
                text: media.formatTime(player.duration)
                color: media.menuSubColor
                font.pixelSize: 11
            }
        }

        RowLayout {
            Layout.alignment: Qt.AlignHCenter
            spacing: 36
            Text {
                text: "上一章"
                color: media.rc.textColor
                font.pixelSize: 13
                MouseArea {
                    anchors.fill: parent
                    anchors.margins: -10
                    onClicked: app.prevChapter()
                }
            }
            Rectangle {
                Layout.preferredWidth: 62
                Layout.preferredHeight: 62
                radius: 31
                color: media.chipColor
                Text {
                    anchors.centerIn: parent
                    text: player.playbackState === MediaPlayer.PlayingState ? "❚❚" : "▶"
                    font.pixelSize: 22
                    color: media.rc.textColor
                }
                MouseArea {
                    anchors.fill: parent
                    onClicked: {
                        if (media.audioUrl.length === 0)
                            return
                        if (player.playbackState === MediaPlayer.PlayingState)
                            player.pause()
                        else
                            player.play()
                    }
                }
            }
            Text {
                text: "下一章"
                color: media.rc.textColor
                font.pixelSize: 13
                MouseArea {
                    anchors.fill: parent
                    anchors.margins: -10
                    onClicked: app.nextChapter()
                }
            }
        }
    }

    // ---------- 图片阅读 ----------
    ListView {
        id: imageList
        visible: media.imageMode
        anchors.top: topBar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: bottomBar.top
        clip: true
        spacing: 2
        model: media.images
        ScrollBar.vertical: ScrollBar { }
        delegate: Image {
            width: imageList.width
            source: modelData
            asynchronous: true
            cache: true
            fillMode: Image.PreserveAspectFit
            height: sourceSize.height > 0
                    ? width * sourceSize.height / sourceSize.width : width * 1.4
        }
    }
    Text {
        visible: media.imageMode && media.images.length === 0
        anchors.centerIn: parent
        width: media.width - 64
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        color: media.menuSubColor
        font.pixelSize: 13
        text: app.busy ? "正在加载图片…" : "本章没有解析到图片"
    }

    // ---------- 底栏 ----------
    Rectangle {
        id: bottomBar
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        height: 56
        color: media.rc.bgColor
        Rectangle {
            anchors.top: parent.top
            width: parent.width
            height: 1
            color: Qt.rgba(media.rc.textColor.r, media.rc.textColor.g, media.rc.textColor.b, 0.12)
        }
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 24
            anchors.rightMargin: 24
            Text {
                text: "上一章"
                color: media.rc.textColor
                font.pixelSize: 13
                MouseArea {
                    anchors.fill: parent
                    anchors.margins: -10
                    onClicked: app.prevChapter()
                }
            }
            Item { Layout.fillWidth: true }
            Text {
                text: (app.currentChapterIndex + 1) + " / " + app.chapterCount
                color: media.menuSubColor
                font.pixelSize: 12
            }
            Item { Layout.fillWidth: true }
            Text {
                text: "下一章"
                color: media.rc.textColor
                font.pixelSize: 13
                MouseArea {
                    anchors.fill: parent
                    anchors.margins: -10
                    onClicked: app.nextChapter()
                }
            }
        }
    }

    function formatTime(ms) {
        if (!ms || ms < 0)
            return "0:00"
        const total = Math.floor(ms / 1000)
        const m = Math.floor(total / 60)
        const s = total % 60
        return m + ":" + (s < 10 ? "0" : "") + s
    }
}
