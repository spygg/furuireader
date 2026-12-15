import QtQuick 2.15
import QtQuick.Controls 2.15

Rectangle {
    id: toast
    property string message: ""
    property color paletteBg: "#222222"
    property color paletteText: "#ffffff"
    // 由 Main 传入：当前页有底部 Tab 栏时再抬高一个 Tab 高度，避免 Toast 压在图标上。
    property real bottomInset: 0

    visible: message.length > 0
    anchors.horizontalCenter: parent.horizontalCenter
    anchors.bottom: parent.bottom
    // 内容区（shellRoot）用 osSafeBottom 避开了系统三键导航 / 手势条；Toast 贴的是
    // 整个窗口底边，必须同样加上这个偏移，否则会落进系统导航栏被切掉半截。
    anchors.bottomMargin: 24 + platform.osSafeBottom + bottomInset
    radius: 8
    color: paletteBg
    opacity: 0.94
    z: 100

    implicitWidth: Math.min(label.implicitWidth + 32, parent.width - 40)
    implicitHeight: label.implicitHeight + 20

    Text {
        id: label
        anchors.centerIn: parent
        text: toast.message
        color: paletteText
        font.pixelSize: 14
        wrapMode: Text.Wrap
        horizontalAlignment: Text.AlignHCenter
    }

    Timer {
        interval: 3200
        running: toast.message.length > 0
        onTriggered: app.clearStatus()
    }
}
