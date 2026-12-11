import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

// legado 风格导航项：桌面侧栏横向排布，窄屏底部 Tab 纵向排布。
Item {
    id: root
    property string text: ""
    property string icon: "book"
    property bool active: false
    property bool vertical: false
    property color paletteBg: uiPalette.surface
    property color paletteText: uiPalette.text
    property color paletteAccent: uiPalette.primary
    signal clicked()

    implicitWidth: vertical ? 72 : 140
    implicitHeight: vertical ? 52 : 42

    Rectangle {
        anchors.fill: parent
        radius: root.vertical ? 0 : 8
        color: root.active ? (uiPalette.dark ? uiPalette.surface2 : uiPalette.primaryLight)
                           : "transparent"
        Behavior on color { ColorAnimation { duration: 120 } }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 2
        visible: root.vertical
        GlyphIcon {
            Layout.alignment: Qt.AlignHCenter
            name: root.icon
            size: 21
            color: root.active ? root.paletteAccent : root.paletteText
        }
        Text {
            Layout.alignment: Qt.AlignHCenter
            text: root.text
            color: root.active ? root.paletteAccent : root.paletteText
            font.pixelSize: 11
        }
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 12
        anchors.rightMargin: 10
        spacing: 10
        visible: !root.vertical
        GlyphIcon {
            name: root.icon
            size: 18
            color: root.active ? root.paletteAccent : root.paletteText
        }
        Text {
            text: root.text
            color: root.active ? root.paletteAccent : root.paletteText
            font.pixelSize: 14
            font.bold: root.active
            Layout.fillWidth: true
            elide: Text.ElideRight
        }
    }

    MouseArea {
        anchors.fill: parent
        onClicked: root.clicked()
    }
}
