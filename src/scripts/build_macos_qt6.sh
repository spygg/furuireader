#!/usr/bin/env bash
# FuruiReader - macOS desktop build (Qt 6 first, Qt 5 fallback; incremental)
set -e
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
SRC="$ROOT/src"

if [ -z "${QT_DIR:-}" ]; then
    for d in "$HOME"/Qt/6.*/clang_64; do
        [ -d "$d" ] && QT_DIR="$d"
    done
fi
QT_DIR="${QT_DIR:-$HOME/Qt/5.15.2/clang_64}"
export PATH="$QT_DIR/bin:$PATH"

mkdir -p "$ROOT/build/macos-qt6" "$ROOT/bin_macos_qt6"
echo "[cmake] configuring with $QT_DIR"
cmake -S "$SRC" -B "$ROOT/build/macos-qt6" \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$QT_DIR" \
    -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0
echo "[build] FuruiReader (incremental)"
cmake --build "$ROOT/build/macos-qt6" --target FuruiReader -j"$(sysctl -n hw.ncpu)"

APP="$ROOT/build/macos-qt6/src/FuruiReader.app"
if [ -d "$APP" ]; then
    # 增量覆盖，不删除旧产物（cp -R 会合并更新，不会清空目标）。
    cp -R "$APP" "$ROOT/bin_macos_qt6/"
    echo "[deploy] macdeployqt bundling frameworks + QML plugins"
    macdeployqt "$ROOT/bin_macos_qt6/FuruiReader.app" -qmldir="$SRC/ui/qml" || true
fi
echo "Build finished: $ROOT/bin_macos_qt6"
