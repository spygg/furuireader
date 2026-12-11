import QtQuick 2.15

// 配色基准来自 legado-master：
//   primary = md_light_blue_600 (#1E88E5)，accent = md_pink_800，
//   背景 md_grey_50 / md_grey_100，卡片白色，夜间阅读沿用 #000000 蓝。
// 阅读主题（paper/sepia/green/dark）只改变底色与正文色，导航主色保持 legado 蓝。
QtObject {
    property string name: app.theme
    readonly property bool dark: name === "dark"

    // legado 品牌色：亮色顶层栏 / 选中态；暗色下用稍亮的蓝保证对比度。
    readonly property color primary: dark ? "#000000" : "#1E88E5"
    readonly property color primaryDark: dark ? "#1B5D65" : "#1976D2"
    readonly property color primaryLight: dark ? "#2E7A84" : "#E3F2FD"
    readonly property color accent: dark ? "#64B5F6" : "#1E88E5"
    readonly property color danger: "#E53935"
    readonly property color success: "#43A047"

    // legado: background = md_grey_50, background_card = md_grey_100（实装为白卡）
    readonly property color bg: dark ? "#181A1F" :
                                name === "green" ? "#E8F1E7" :
                                name === "sepia" ? "#F6EEDF" : "#FAFAFA"
    readonly property color surface: dark ? "#24262C" : "#FFFFFF"
    readonly property color surface2: dark ? "#2E3138" : "#F4F5F7"
    readonly property color text: dark ? "#F2F3F5" : "#212121"
    readonly property color subText: dark ? "#A8ADB7" : "#757575"
    readonly property color border: dark ? "#3A3D45" : "#E4E6E9"
    readonly property color divider: dark ? "#33363D" : "#EEEEEE"
    readonly property color borderStrong: dark ? "#555961" : "#D5D8DC"
    readonly property color cardHover: dark ? "#34373E" : "#EEF4FB"
    readonly property color lineStrong: dark ? "#3A3D45" : "#D8E3EF"

    // 阅读正文色（跟随 paper/sepia/green/dark 阅读主题）
    readonly property color readerText: dark ? "#D6D7DB" : "#2B2B2B"

    readonly property color heroStart: "#42A5F5"
    readonly property color heroEnd: "#1565C0"
}
