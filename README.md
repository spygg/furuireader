# 福瑞阅读 (FuruiReader)

基于 Qt 6 / QML 的跨平台小说阅读器，界面与阅读体验对齐 legado（阅读 App）：
自定义书源解析、在线阅读与本地 TXT 导入、分页排版、朗读、RSS 订阅等。

## 功能

- **书架**：网格 / 列表两种布局，分组、置顶、批量管理、更新书架、封面显示（缺图回退书名首字）
- **书源**：支持导入 legado 书源 JSON（本地文件 / 网络地址 / 剪贴板文本），规则引擎解析搜索、详情、目录、正文
- **阅读**：C++ 分页排版（与 QML 渲染同一字体度量），字号 / 字重 / 字体 / 字距 / 行距 / 段距 / 缩进 / 边距可调；
  覆盖、滑动、仿真、滚动、无动画五种翻页；九宫格点击区域可自定义；页眉页脚、主题预设、夜间模式、背景图、亮度
- **朗读**：系统 TTS / Edge TTS，按段落高亮与跳转，语速与定时
- **缓存**：整本缓存、阅读时后台预取后续章节
- **RSS**：订阅源管理、文章列表与阅读
- **开放 API**：本机/局域网 HTTP + JSON 服务，可读取当前阅读状态、书架、目录、章节正文，
  查看与下载运行日志（`/status` `/shelf` `/chapters` `/content` `/read` `/logs` `/logs/download` `/api`）
- **日志**：统一接管 Qt 日志（内存 2000 行 + 可选落盘 `logs/furui.log` 8MB 滚动），设置页可查看/清空，也可经 API 下载
- **在线升级**：检查 GitHub Release → 比较版本号 → 下载前并行测速多条线路（GitHub 原链 +
  公开反代）选最快可用的一条，失败按耗时依次回退 → Android 经 FileProvider 拉起系统安装器
- **其他**：全文搜索、书签、阅读统计、导出 TXT、简繁转换

## 构建

依赖 Qt 6（Core / Gui / Network / Qml / Quick Controls 2，可选 TextToSpeech、WebSockets、Multimedia）。

Windows：

```powershell
$env:PATH = "E:\programes\Qt\Qt\Tools\mingw1310_64\bin;E:\programes\Qt\Qt\6.11.1\mingw_64\bin;" + $env:PATH
cmake -S . -B build/windows-qt6 -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/windows-qt6
```

Android（需配置 Qt for Android 与 NDK，产物为 arm64-v8a APK）：

```powershell
& "src\scripts\build_android_qt6.bat"
```

产物：`bin_android_qt6/FuruiReader-android-arm64-v8a.apk`。

Linux / macOS：

```bash
bash src/scripts/build_linux_qt6.sh   # 产物 bin_linux_qt6/FuruiReader
bash src/scripts/build_macos_qt6.sh   # 产物 bin_macos_qt6/FuruiReader.app
```

三个桌面平台与 Android 的发布包由 CI 统一构建（见下节），本地脚本只用于自测。

## 发版

应用内「在线升级」读 GitHub Release，所以发版必须打 tag：

1. 改 `src/core/Version.h` 的 `FURUI_READER_VERSION`（如 `0.2.2`）；
2. 提交并推送 `main`；
3. 打 tag 并推送：`git tag v0.2.2 && git push origin v0.2.2`。

`.github/workflows/release.yml` 收到 `v*` tag 后构建四个产物并发布 GitHub Release，
APK 与本地构建用同一把 debug keystore 签名（可覆盖安装）：

| 平台 | 资产名 |
| --- | --- |
| Windows x64 | `FuruiReader-windows-x64.zip` |
| Linux x86_64 | `FuruiReader-linux-x86_64.AppImage` |
| macOS x86_64 | `FuruiReader-macos-x86_64.zip` |
| Android arm64-v8a | `FuruiReader-android-arm64-v8a.apk` |

发布前流水线会核对 Version.h 与 tag、APK 的包名 / 应用名 / versionName。手动触发
（workflow_dispatch）只产出 artifacts，不发布 Release。

## 目录结构

```
src/
  core/        # 书源规则引擎、分页排版、控制器、配置、缓存、RSS、TTS
  ui/qml/      # 界面（书架 / 发现 / 搜索 / 阅读 / 目录 / 设置 / RSS 等）
  platform/    # Windows / Android 平台适配（状态栏、全屏、文件导入）
  tools/       # 规则 / 分页自检探针
  scripts/     # 构建脚本
```

## 许可

本项目采用 [MIT License](LICENSE)。
