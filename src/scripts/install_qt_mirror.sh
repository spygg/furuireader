#!/usr/bin/env bash
# ============================================================================
# Qt 6.8+ 在线仓库镜像安装器（绕过 aqtinstall，bash 版）
#
# 为什么需要它（移植自 furuimusic）：
#  - Qt 6.11+ 桌面仓库布局从 <host>_x86/desktop/qt6_693/qt6_693/Updates.xml
#    改为 qt6_6111/qt6_6111_mingw/Updates.xml，aqtinstall（install-qt-action
#    默认 pin）仍按旧路径构造 URL，报 "Failed to locate XML data"；
#  - Android kit 自 Qt 6.8 起从 <host>_x86/android 移到 all_os/android/，
#    旧树只服务到 6.7.x 且内容已清空。
#
# 做法：直接读目标 group 的 Updates.xml，按 <DownloadableArchives> 逐个下载
# 7z 包，对照 .sha1 校验后解包到 <Operation name="Extract"> 声明的目标目录
# （@TargetDir@ 即安装根）。需要 curl + 7z（Ubuntu: p7zip-full）+ python3。
#
# 用法：
#   install_qt_mirror.sh --version 6.11.1 --outdir "$RUNNER_TEMP/Qt" --components Android
#   # 产物：<outdir>/<version>/android_arm64_v8a
#   install_qt_mirror.sh --version 6.11.1 --outdir "$RUNNER_TEMP/Qt" --components HostLinux
#   # 产物：<outdir>/<version>/gcc_64   （Android 交叉编译的 QT_HOST_PATH）
#   install_qt_mirror.sh --version 6.11.1 --outdir "$RUNNER_TEMP/Qt" --components DesktopWindows
#   # 产物：<outdir>/<version>/mingw_64 （Windows 桌面 kit）
#   install_qt_mirror.sh --version 6.11.1 --outdir "$RUNNER_TEMP/Qt" --components DesktopLinux
#   # 产物：<outdir>/<version>/gcc_64   （Linux 桌面 kit）
#   install_qt_mirror.sh --version 6.11.1 --outdir "$RUNNER_TEMP/Qt" --components DesktopMac
#   # 产物：<outdir>/<version>/macos    （macOS 桌面 kit）
#
# 组件（逗号分隔，默认 Android,Multimedia,WebSockets,Speech）：
#   Android / Multimedia / WebSockets / Speech  本项目的 Android 依赖
#     （Multimedia 供 Edge TTS 播放，WebSockets 供 Edge TTS 连接，
#      Speech 供系统 TTS 朗读）
#   HostLinux                                   Linux host kit（QT_HOST_PATH）
#   DesktopWindows / DesktopLinux / DesktopMac  三个桌面 kit 及同样三个 addon
# ============================================================================
set -euo pipefail

# 统一错误出口：GitHub Actions 会把 ::error:: 变成 annotation（公开可见），
# 本地跑只是普通文本。
die() { echo "::error::[qt-mirror] $*" >&2; exit 1; }

VERSION=''
OUTDIR=''
COMPONENTS_ARG=''
MIRROR='https://download.qt.io/online/qtsdkrepository'
COMPONENTS='Android,Multimedia,WebSockets,Speech'
RETRIES=3

while [ $# -gt 0 ]; do
    case "$1" in
        --version) VERSION="$2"; shift 2 ;;
        --outdir)  OUTDIR="$2";  shift 2 ;;
        --components) COMPONENTS_ARG="$2"; shift 2 ;;
        --mirror)  MIRROR="$2";  shift 2 ;;
        *) die "未知参数 '$1'" ;;
    esac
done
[ -n "$COMPONENTS_ARG" ] && COMPONENTS="$COMPONENTS_ARG"
echo "$VERSION" | grep -Eq '^[0-9]+\.[0-9]+(\.[0-9]+)?$' \
    || { die "版本号不合法: '$VERSION'"; }
[ -n "$OUTDIR" ] || { die "需要 --outdir"; }

SEVENZ="$(command -v 7z || command -v 7za || command -v 7zr || true)"
# Windows runner 装了 7-Zip 但可能不在 Git Bash 的 PATH 上，按默认安装位置补探测。
if [ -z "$SEVENZ" ]; then
    for cand in "/c/Program Files/7-Zip/7z.exe" "/c/Program Files (x86)/7-Zip/7z.exe" \
                "C:/Program Files/7-Zip/7z.exe" \
                "/c/ProgramData/chocolatey/bin/7z.exe" \
                "${LOCALAPPDATA:-/nonexistent}/Programs/7-Zip/7z.exe"; do
        if [ -f "$cand" ]; then SEVENZ="$cand"; break; fi
    done
fi
[ -n "$SEVENZ" ] || die "找不到 7z（Ubuntu: apt-get install p7zip-full；Windows: 装 7-Zip）"

# python3 / python 都行，但必须真的能跑：Windows 上 python3.exe 常是应用商店
# 存根（存在、可 command -v，执行却返回错误）。
PY=''
for cand in python3 python py; do
    if command -v "$cand" >/dev/null 2>&1 \
       && "$cand" -c 'import sys; sys.exit(0 if sys.version_info[0] == 3 else 1)' >/dev/null 2>&1; then
        PY="$cand"; break
    fi
done
[ -n "$PY" ] || die "需要可用的 Python 3 解析 Updates.xml"
echo "[qt-mirror] python   : $(command -v "$PY") ($("$PY" -V 2>&1 | tr -d '\r'))"

NO_DOTS="${VERSION//./}"
DL="$OUTDIR/_downloads"
mkdir -p "$DL"

fetch() { # fetch <url> <dest>
    local i
    for i in $(seq 1 "$RETRIES"); do
        if curl -sSL --fail --connect-timeout 30 --retry 2 -o "$2" "$1"; then
            return 0
        fi
        echo "[qt-mirror] 下载失败($i/$RETRIES): $1" >&2
        rm -f "$2"
        sleep $((5 * i))
    done
    return 1
}

# install_group <groupUrl> <packageName> <defaultTarget>
install_group() {
    local groupUrl="$1" pkg="$2" defaultTarget="$3"
    local xml="$DL/$(echo "$pkg" | tr -c 'A-Za-z0-9._-' '_').Updates.xml"
    fetch "$groupUrl/Updates.xml" "$xml" \
        || { die "无法获取 $groupUrl/Updates.xml"; }

    # 解析出 (版本号, 归档名, 解包目标) 三元组；@TargetDir@ 是安装根
    "$PY" - "$xml" "$pkg" "$defaultTarget" "$OUTDIR" > "$DL/plan.txt" <<'PY'
import re, sys
xml_path, pkg, default_target, outdir = sys.argv[1:5]
xml = open(xml_path, encoding="utf-8").read()
m = re.search(r'<Name>' + re.escape(pkg) + r'</Name>(.*?)</PackageUpdate>', xml, re.S)
if not m:
    sys.stderr.write("::error::[qt-mirror] 包 %s 不在该 group（Qt 版本或仓库布局变了？）\n" % pkg)
    sys.exit(2)
blk = m.group(1)
ver = re.search(r'<Version>([^<]+)</Version>', blk).group(1)
archives = [a.strip() for a in
            re.search(r'<DownloadableArchives>([^<]+)</DownloadableArchives>', blk).group(1).split(',')
            if a.strip()]
targets = {}
for op in re.findall(r'<Operation name="Extract">(.*?)</Operation>', blk, re.S):
    args = re.findall(r'<Argument>([^<]*)</Argument>', op)
    if len(args) >= 2:
        targets[args[1]] = args[0]
for a in archives:
    t = default_target
    if a in targets:
        t = targets[a].replace("@TargetDir@", outdir)
    print(ver + "\t" + a + "\t" + t)
PY

    # Windows python 的 print 是 \r\n 结尾，目标路径尾部会带 \r，必须剥掉
    tr -d '\r' < "$DL/plan.txt" > "$DL/plan.unix.txt" && mv "$DL/plan.unix.txt" "$DL/plan.txt"
    local n=0 total
    total="$(wc -l < "$DL/plan.txt")"
    while IFS=$'\t' read -r ver archive target; do
        n=$((n + 1))
        local url="$groupUrl/$pkg/$ver$archive"
        local dest="$DL/$archive"
        echo "[qt-mirror] [$n/$total] $archive"
        fetch "$url" "$dest" || { die "下载失败 $url"; }
        # sha1 校验：镜像侧发布 <archive>.sha1，取不到即失败而非跳过
        fetch "$url.sha1" "$dest.sha1" || { die "无法获取校验文件 $url.sha1"; }
        local expect actual
        expect="$(awk '{print tolower($1)}' "$dest.sha1" | tr -d '\\\r')"
        if [ "$(uname -s)" = "Darwin" ]; then
            actual="$(shasum -a 1 < "$dest" | awk '{print $1}')"
        else
            actual="$(sha1sum < "$dest" | awk '{print $1}')"
        fi
        rm -f "$dest.sha1"
        [ "$expect" = "$actual" ] || { die "SHA1 不匹配 $archive (期望 $expect, 实际 $actual)"; }
        mkdir -p "$target"
        # 7z 是原生程序：Git Bash 下以 '-' 开头的参数不会被 MSYS 转成盘符路径
        if command -v cygpath >/dev/null 2>&1; then
            "$SEVENZ" x "-o$(cygpath -w "$target")" -y "$dest" >/dev/null
        else
            "$SEVENZ" x "-o$target" -y "$dest" >/dev/null
        fi
        rm -f "$dest"
    done < "$DL/plan.txt"
    rm -f "$DL/plan.txt"
    echo "[qt-mirror] $pkg 安装完成（$total 个归档）"
}

echo "[qt-mirror] 版本     : $VERSION"
echo "[qt-mirror] 安装根   : $OUTDIR"
echo "[qt-mirror] 镜像     : $MIRROR"
echo "[qt-mirror] 组件     : $COMPONENTS"
echo "[qt-mirror] 系统     : $(uname -srm 2>/dev/null || echo unknown)"
echo "[qt-mirror] 7z       : $SEVENZ"

ANDROID_GROUP="$MIRROR/all_os/android/qt6_$NO_DOTS/qt6_${NO_DOTS}_arm64_v8a"
ANDROID_DIR="$OUTDIR/$VERSION/android_arm64_v8a"

for c in $(echo "$COMPONENTS" | tr ',' ' '); do
    case "$c" in
        Android)
            install_group "$ANDROID_GROUP" "qt.qt6.$NO_DOTS.android_arm64_v8a" "$ANDROID_DIR"
            [ -f "$ANDROID_DIR/bin/qt-cmake" ] \
                || { die "未找到 qt-cmake，Android kit 安装不完整"; }
            ;;
        Multimedia)
            install_group "$ANDROID_GROUP" "qt.qt6.$NO_DOTS.addons.qtmultimedia.android_arm64_v8a" "$ANDROID_DIR"
            find "$ANDROID_DIR" -name 'Qt6MultimediaConfig.cmake' | grep -q . \
                || { die "未找到 Qt6MultimediaConfig.cmake"; }
            ;;
        WebSockets)
            install_group "$ANDROID_GROUP" "qt.qt6.$NO_DOTS.addons.qtwebsockets.android_arm64_v8a" "$ANDROID_DIR"
            find "$ANDROID_DIR" -name 'Qt6WebSocketsConfig.cmake' | grep -q . \
                || { die "未找到 Qt6WebSocketsConfig.cmake"; }
            ;;
        Speech)
            # 系统 TTS（QtTextToSpeech）。缺它编译仍通过，只是朗读退化为无引擎。
            install_group "$ANDROID_GROUP" "qt.qt6.$NO_DOTS.addons.qtspeech.android_arm64_v8a" "$ANDROID_DIR"
            find "$ANDROID_DIR" -name 'Qt6TextToSpeechConfig.cmake' | grep -q . \
                || { die "未找到 Qt6TextToSpeechConfig.cmake"; }
            ;;
        HostLinux)
            # Android 交叉编译的 host kit（QT_HOST_PATH）：基础包含 qtbase/qtdeclarative/qttools，
            # moc/qmlcachegen 等 host 工具都在里面。Qt 6.11 的 Linux 包解包到 gcc_64。
            install_group "$MIRROR/linux_x64/desktop/qt6_$NO_DOTS/qt6_${NO_DOTS}" \
                "qt.qt6.$NO_DOTS.linux_gcc_64" "$OUTDIR/$VERSION/gcc_64"
            if [ ! -f "$OUTDIR/$VERSION/gcc_64/bin/qmlcachegen" ] \
               && [ ! -f "$OUTDIR/$VERSION/gcc_64/libexec/qmlcachegen" ]; then
                die "未找到 qmlcachegen（bin/ 与 libexec/ 都没有），host kit 安装不完整"
            fi
            ;;
        DesktopLinux)
            # Linux 桌面 kit：解包目标 <ver>/gcc_64。
            LG="$MIRROR/linux_x64/desktop/qt6_$NO_DOTS/qt6_${NO_DOTS}"
            LDIR="$OUTDIR/$VERSION/gcc_64"
            install_group "$LG" "qt.qt6.$NO_DOTS.linux_gcc_64" "$LDIR"
            install_group "$LG" "qt.qt6.$NO_DOTS.addons.qtmultimedia.linux_gcc_64" "$LDIR"
            install_group "$LG" "qt.qt6.$NO_DOTS.addons.qtwebsockets.linux_gcc_64" "$LDIR"
            install_group "$LG" "qt.qt6.$NO_DOTS.addons.qtspeech.linux_gcc_64" "$LDIR"
            [ -x "$LDIR/bin/qmake" ] \
                || { die "未找到 qmake，Linux kit 安装不完整"; }
            ;;
        DesktopMac)
            # macOS kit 解包目标固定为 <ver>/macos（clang_64 只是包名）
            MG="$MIRROR/mac_x64/desktop/qt6_$NO_DOTS/qt6_${NO_DOTS}"
            MDIR="$OUTDIR/$VERSION/macos"
            install_group "$MG" "qt.qt6.$NO_DOTS.clang_64" "$MDIR"
            install_group "$MG" "qt.qt6.$NO_DOTS.addons.qtmultimedia.clang_64" "$MDIR"
            install_group "$MG" "qt.qt6.$NO_DOTS.addons.qtwebsockets.clang_64" "$MDIR"
            install_group "$MG" "qt.qt6.$NO_DOTS.addons.qtspeech.clang_64" "$MDIR"
            [ -x "$MDIR/bin/macdeployqt" ] \
                || { die "未找到 macdeployqt，macOS kit 安装不完整"; }
            ;;
        DesktopWindows)
            # Windows 桌面 kit：win64_mingw（配套 MinGW 13.1 工具链由 CI 另装）。
            WG="$MIRROR/windows_x86/desktop/qt6_$NO_DOTS/qt6_${NO_DOTS}_mingw"
            WDIR="$OUTDIR/$VERSION/mingw_64"
            install_group "$WG" "qt.qt6.$NO_DOTS.win64_mingw" "$WDIR"
            install_group "$WG" "qt.qt6.$NO_DOTS.addons.qtmultimedia.win64_mingw" "$WDIR"
            install_group "$WG" "qt.qt6.$NO_DOTS.addons.qtwebsockets.win64_mingw" "$WDIR"
            install_group "$WG" "qt.qt6.$NO_DOTS.addons.qtspeech.win64_mingw" "$WDIR"
            [ -f "$WDIR/bin/windeployqt.exe" ] \
                || { die "未找到 windeployqt.exe，Windows kit 不完整"; }
            find "$WDIR" -name 'Qt6MultimediaConfig.cmake' | grep -q . \
                || { die "未找到 Qt6MultimediaConfig.cmake"; }
            ;;
        *) die "未知组件 '$c'（支持: Android, Multimedia, WebSockets, Speech, HostLinux, DesktopWindows, DesktopLinux, DesktopMac）" ;;
    esac
done

echo "[qt-mirror] 全部组件已安装到 $OUTDIR"
