import QtQuick 2.15
import QtQuick.Shapes 1.15

// 轻量矢量图标：与 legado 的 Material Icons 观感一致，但用 QtQuick.Shapes 绘制，
// 不依赖 SVG 插件或图标字体，Qt 5/6、Windows/Linux/macOS/Android 均可直接使用。
Item {
    id: root
    property string name: "book"
    property color color: uiPalette.primary
    property real size: 20

    implicitWidth: size
    implicitHeight: size

    Shape {
        id: iconShape
        anchors.centerIn: parent
        width: 24
        height: 24
        scale: root.size / 24
        antialiasing: true

        ShapePath {
            id: path
            strokeWidth: root.name === "sun" || root.name === "max" ? 1.8 : 0
            fillColor: strokeWidth > 0 ? "transparent" : root.color
            strokeColor: strokeWidth > 0 ? root.color : "transparent"
            capStyle: ShapePath.RoundCap
            joinStyle: ShapePath.RoundJoin

            PathSvg {
                path: {
                    switch (root.name) {
                    case "search": return "M15.5 14h-.79l-.28-.27C15.41 12.59 16 11.11 16 9.5 16 5.91 13.09 3 9.5 3S3 5.91 3 9.5 5.91 16 9.5 16c1.61 0 3.09-.59 4.23-1.57l.27.28v.79l5 4.99L20.49 19l-4.99-5zm-6 0C7.01 14 5 11.99 5 9.5S7.01 5 9.5 5 14 7.01 14 9.5 11.99 14 9.5 14z"
                    case "books": return "M4 4h4v16H4V4zm6 0h4v16h-4V4zm6 0h4v16h-4V4z"
                    case "compass": return "M12 10.9c-.61 0-1.1.49-1.1 1.1s.49 1.1 1.1 1.1c.61 0 1.1-.49 1.1-1.1s-.49-1.1-1.1-1.1zM12 2C6.48 2 2 6.48 2 12s4.48 10 10 10 10-4.48 10-10S17.52 2 12 2zm2.19 12.19L6 18l3.81-8.19L18 6l-3.81 8.19z"
                    case "book": return "M18 2H6c-1.1 0-2 .9-2 2v16c0 1.1.9 2 2 2h12c1.1 0 2-.9 2-2V4c0-1.1-.9-2-2-2zM6 4h5v8l-2.5-1.5L6 12V4z"
                    case "source": return "M4 6h16v2H4V6zm0 5h16v2H4v-2zm0 5h10v2H4v-2z"
                    case "filter": return "M3 5h18v2H3V5zm3 6h12v2H6v-2zm3 6h6v2H9v-2z"
                    case "settings": return "M19.14 12.94c.04-.3.06-.61.06-.94s-.02-.64-.07-.94l2.03-1.58c.18-.14.23-.41.12-.61l-1.92-3.32c-.12-.22-.37-.29-.59-.22l-2.39.96c-.5-.38-1.03-.7-1.62-.94L14.4 2.81c-.04-.24-.24-.41-.48-.41h-3.84c-.24 0-.43.17-.47.41L9.17 5.35C8.59 5.59 8.05 5.92 7.55 6.3L5.17 5.34c-.22-.08-.47 0-.59.22L2.66 8.88c-.11.2-.06.47.12.61l2.03 1.58c-.05.3-.09.63-.09.94s.02.64.07.94l-2.03 1.58c-.18.14-.23.41-.12.61l1.92 3.32c.12.22.37.29.59.22l2.39-.96c.5.38 1.03.7 1.62.94l.36 2.54c.05.24.24.41.48.41h3.84c.24 0 .43-.17.47-.41l.36-2.54c.59-.24 1.13-.56 1.62-.94l2.39.96c.22.08.47 0 .59-.22l1.92-3.32c.12-.22.07-.47-.12-.61l-2.01-1.58zM12 15.6c-1.98 0-3.6-1.62-3.6-3.6s1.62-3.6 3.6-3.6 3.6 1.62 3.6 3.6-1.62 3.6-3.6 3.6z"
                    case "back": return "M20 11H7.83l5.59-5.59L12 4l-8 8 8 8 1.41-1.41L7.83 13H20v-2z"
                    case "close": return "M19 6.41L17.59 5 12 10.59 6.41 5 5 6.41 10.59 12 5 17.59 6.41 19 12 13.41 17.59 19 19 17.59 13.41 12z"
                    case "min": return "M5 11h14v2H5z"
                    case "max": return "M6 6h12v12H6z"
                    case "list": return "M3 13h2v-2H3v2zm0 4h2v-2H3v2zm0-8h2V7H3v2zm4 4h14v-2H7v2zm0 4h14v-2H7v2zm0-8v2h14V7H7z"
                    case "chapter": return "M3 5h18v2H3V5zm0 4h12v2H3V9zm0 4h18v2H3v-2zm0 4h12v2H3v-2z"
                    case "text": return "M5 4v3h5.5v12h3V7H19V4H5z"
                    case "moon": return "M12.3 22c4.8 0 8.7-3.9 8.7-8.7 0-3.6-2.2-6.7-5.3-8.1.4 1.2.6 2.5.6 3.9 0 4.6-3.7 8.3-8.3 8.3-.5 0-1 0-1.5-.1C7.7 20 9.7 22 12.3 22z"
                    case "sun": return "M12 8a4 4 0 1 0 0 8 4 4 0 0 0 0-8zM12 2v2m0 16v2M4.93 4.93l1.42 1.42m11.3 11.3l1.42 1.42M2 12h2m16 0h2M4.93 19.07l1.42-1.42M17.65 6.35l1.42-1.42"
                    case "add": return "M19 13h-6v6h-2v-6H5v-2h6V5h2v6h6v2z"
                    case "delete": return "M6 19c0 1.1.9 2 2 2h8c1.1 0 2-.9 2-2V7H6v12zM19 4h-3.5l-1-1h-5l-1 1H5v2h14V4z"
                    case "chevron": return "M10 6L8.59 7.41 13.17 12l-4.58 4.59L10 18l6-6-6-6z"
                    case "folder": return "M10 4H4c-1.1 0-2 .9-2 2v12c0 1.1.9 2 2 2h16c1.1 0 2-.9 2-2V8c0-1.1-.9-2-2-2h-8l-2-2z"
                    case "check": return "M9 16.17L4.83 12l-1.42 1.41L9 19 21 7l-1.41-1.41z"
                    case "import": return "M5 20h14v-2H5v2zM12 2L6 10h4v6h4v-6h4l-6-8z"
                    case "export": return "M5 4h14v2H5V4zm7 4l6 8h-4v6h-4v-6H6l6-8z"
                    case "more": return "M6 10a2 2 0 1 0 0 4 2 2 0 0 0 0-4zm6 0a2 2 0 1 0 0 4 2 2 0 0 0 0-4zm6 0a2 2 0 1 0 0 4 2 2 0 0 0 0-4z"
                    case "rss": return "M6.18 15.64a2.18 2.18 0 0 1 2.18 2.18C8.36 19 7.38 20 6.18 20 5 20 4 19 4 17.82a2.18 2.18 0 0 1 2.18-2.18M4 4.44A15.56 15.56 0 0 1 19.56 20h-2.83A12.73 12.73 0 0 0 4 7.27V4.44m0 5.66a9.9 9.9 0 0 1 9.9 9.9h-2.83A7.07 7.07 0 0 0 4 12.93V10.1z"
                    case "refresh": return "M17.65 6.35C16.2 4.9 14.21 4 12 4c-4.42 0-7.99 3.58-7.99 8s3.57 8 7.99 8c3.73 0 6.84-2.55 7.73-6h-2.08c-.82 2.33-3.04 4-5.65 4-3.31 0-6-2.69-6-6s2.69-6 6-6c1.66 0 3.14.69 4.22 1.78L13 11h7V4l-2.35 2.35z"
                    case "star": return "M12 17.27L18.18 21l-1.64-7.03L22 9.24l-7.19-.61L12 2 9.19 8.63 2 9.24l5.46 4.73L5.82 21z"
                    case "coffee": return "M20 3H4v10c0 2.21 1.79 4 4 4h6c2.21 0 4-1.79 4-4v-3h2c1.11 0 2-.89 2-2V5c0-1.11-.89-2-2-2zm-2 7h-2V5h2v5zM4 19h16v2H4z"
                    case "edit": return "M3 17.25V21h3.75L17.81 9.94l-3.75-3.75L3 17.25zM20.71 7.04a.996.996 0 0 0 0-1.41l-2.34-2.34a.996.996 0 0 0-1.41 0l-1.83 1.83 3.75 3.75 1.83-1.83z"
                    case "clock": return "M12 2C6.48 2 2 6.48 2 12s4.48 10 10 10 10-4.48 10-10S17.52 2 12 2zm.5 5v5.25l4.5 2.67-.75 1.23L11 13V7h1.5z"
                    case "storage": return "M2 20h20v-4H2v4zm2-3h2v2H4v-2zM2 4v4h20V4H2zm4 3H4V5h2v2zm-4 7h20v-4H2v4zm2-3h2v2H4v-2z"
                    case "fullscreen": return "M7 14H5v5h5v-2H7v-3zm-2-4h2V7h3V5H5v5zm12 7h-3v2h5v-5h-2v3zM14 5v2h3v3h2V5h-5z"
                    case "fullscreen_exit": return "M5 16h3v3h2v-5H5v2zm3-8H5v2h5V5H8v3zm6 11h2v-3h3v-2h-5v5zm2-11V5h-2v5h5V8h-3z"
                    case "play": return "M8 5v14l11-7z"
                    case "swap": return "M6.99 11L3 15l3.99 4v-3H14v-2H6.99v-3zM21 9l-3.99-4v3H10v2h7.01v3L21 9z"
                    default: return "M12 2a10 10 0 1 0 0 20 10 10 0 0 0 0-20z"
                    }
                }
            }
        }
    }
}
