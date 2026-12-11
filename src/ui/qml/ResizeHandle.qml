import QtQuick 2.15
import QtQuick.Window 2.15

// 无边框窗口的边缘拉伸热区。优先走 Qt 5.15+ 的 startSystemResize，
// 旧 Qt 或窗口管理器不支持时退化为直接改窗口几何。
MouseArea {
    id: handle
    property var win: null
    property int edges: 0          // 1=left 2=top 4=right 8=bottom
    acceptedButtons: Qt.LeftButton
    hoverEnabled: true
    visible: platform.framelessSupported && win && !platform.isMaximized(win)
    enabled: visible

    cursorShape: {
        if (edges === 1 || edges === 4) return Qt.SizeHorCursor
        if (edges === 2 || edges === 8) return Qt.SizeVerCursor
        if (edges === 3 || edges === 12) return Qt.SizeFDiagCursor
        return Qt.SizeBDiagCursor
    }

    property bool manual: false
    property point pressMouse
    property point startPos
    property size startSize

    onPressed: function (mouse) {
        if (!win)
            return
        manual = !platform.startSystemResize(win, edges)
        pressMouse = Qt.point(mouse.x, mouse.y)
        startPos = Qt.point(win.x, win.y)
        startSize = Qt.size(win.width, win.height)
    }

    onPositionChanged: function (mouse) {
        if (!pressed || !manual || !win)
            return
        const dx = mouse.x - pressMouse.x
        const dy = mouse.y - pressMouse.y
        if (edges & 1) {
            const w = Math.max(360, startSize.width - dx)
            win.x = startPos.x + (startSize.width - w)
            win.width = w
        }
        if (edges & 4)
            win.width = Math.max(360, startSize.width + dx)
        if (edges & 2) {
            const h = Math.max(520, startSize.height - dy)
            win.y = startPos.y + (startSize.height - h)
            win.height = h
        }
        if (edges & 8)
            win.height = Math.max(520, startSize.height + dy)
    }
}
