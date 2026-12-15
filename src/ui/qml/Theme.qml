import QtQuick 2.15

// 配色基准来自 legado-master defaultData/themeConfig.json 的四套主题：
//   默认   primary #795548 / accent #E53935 / bg #F5F5F5 / bottom #EEEEEE
//   典雅蓝 primary #03A9F4 / accent #AD1457 / bg #F5F5F5 / bottom #EEEEEE
//   黑白   primary #303030 / accent #E0E0E0 / bg #424242 / bottom #424242（夜间）
//   A屏黑  primary #000000 / accent #FFFFFF / bg #000000 / bottom #000000（夜间）
// 文字色沿用 legado colors.xml：浅色主文字 #DE000000、次要 #8A000000；
// 深色主文字 #FFFFFF、次要 #B3FFFFFF。阅读页正文色另由 ReadConfig 预设控制。
QtObject {
    property string name: app.theme
    readonly property bool dark: name === "black" || name === "amoled"
    readonly property bool isDefault: name === "default"
    readonly property bool isBlue: name === "blue"
    readonly property bool isBlack: name === "black"
    readonly property bool isAmoled: name === "amoled"

    // 顶层栏 / 选中态（legado primaryColor）
    readonly property color primary: isAmoled ? "#000000" :
                                     isBlack ? "#303030" :
                                     isBlue ? "#03A9F4" : "#795548"
    readonly property color primaryDark: isAmoled ? "#000000" :
                                         isBlack ? "#212121" :
                                         isBlue ? "#0288D1" : "#5D4037"
    readonly property color primaryLight: isAmoled ? "#1A1A1A" :
                                          isBlack ? "#4A4A4A" :
                                          isBlue ? "#E1F5FE" : "#EFEBE9"
    // legado accentColor：选中描边 / 强调色
    readonly property color accent: isAmoled ? "#FFFFFF" :
                                    isBlack ? "#E0E0E0" :
                                    isBlue ? "#AD1457" : "#E53935"
    readonly property color danger: "#E53935"
    readonly property color success: "#43A047"

    // legado background / bottomBackground
    readonly property color bg: isAmoled ? "#000000" :
                                isBlack ? "#424242" :
                                "#F5F5F5"
    readonly property color bottom: isAmoled ? "#000000" :
                                   isBlack ? "#424242" :
                                   "#EEEEEE"
    // 卡片 / 输入底 / 次级表面：A屏黑 用近黑层级，黑白 用灰阶层级
    readonly property color surface: isAmoled ? "#121212" :
                                     isBlack ? "#4A4A4A" :
                                     "#FFFFFF"
    readonly property color surface2: isAmoled ? "#0D0D0D" :
                                      isBlack ? "#383838" :
                                      "#EEEEEE"
    // legado primaryText / secondaryText（浅色带透明度，Qt 支持 #AARRGGBB）
    readonly property color text: dark ? "#FFFFFFFF" : "#DE000000"
    readonly property color subText: dark ? "#B3FFFFFF" : "#8A000000"
    readonly property color border: dark ? "#1FFFFFFF" : "#1F000000"
    readonly property color divider: dark ? "#1FFFFFFF" : "#1F000000"
    readonly property color borderStrong: dark ? "#4DFFFFFF" : "#61000000"
    readonly property color cardHover: isAmoled ? "#1F1F1F" :
                                       isBlack ? "#505050" :
                                       isBlue ? "#E1F5FE" : "#EFEBE9"
    readonly property color lineStrong: isAmoled ? "#2A2A2A" :
                                        isBlack ? "#555555" :
                                        isBlue ? "#B3E5FC" : "#D7CCC8"

    // 阅读正文色（跟随 app 主题明暗）
    readonly property color readerText: dark ? "#D6D7DB" : "#2B2B2B"

    readonly property color heroStart: isAmoled ? "#303030" :
                                       isBlack ? "#616161" :
                                       isBlue ? "#29B6F6" : "#A1887F"
    readonly property color heroEnd: isAmoled ? "#121212" :
                                     isBlack ? "#212121" :
                                     isBlue ? "#0277BD" : "#5D4037"
}
