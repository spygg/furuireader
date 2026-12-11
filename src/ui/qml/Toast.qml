import QtQuick 2.15
import QtQuick.Controls 2.15

Rectangle {
    id: toast
    property string message: ""
    property color paletteBg: "#222222"
    property color paletteText: "#ffffff"

    visible: message.length > 0
    anchors.horizontalCenter: parent.horizontalCenter
    anchors.bottom: parent.bottom
    anchors.bottomMargin: 24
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
