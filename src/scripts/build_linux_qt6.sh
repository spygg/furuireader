#!/usr/bin/env bash
# FuruiReader - Linux desktop build (Qt 6 first, Qt 5 fallback; incremental)
set -e
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
SRC="$ROOT/src"

if [ -z "${QT_DIR:-}" ]; then
    for d in "$HOME"/Qt/6.*/gcc_64; do
        [ -d "$d" ] && QT_DIR="$d"
    done
fi
QT_DIR="${QT_DIR:-$HOME/Qt/5.15.2/gcc_64}"
export PATH="$QT_DIR/bin:$PATH"
export LD_LIBRARY_PATH="$QT_DIR/lib:${LD_LIBRARY_PATH:-}"

mkdir -p "$ROOT/build/linux-qt6" "$ROOT/bin_linux_qt6"
echo "[cmake] configuring with $QT_DIR"
cmake -S "$SRC" -B "$ROOT/build/linux-qt6" \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$QT_DIR"
echo "[build] FuruiReader (incremental)"
cmake --build "$ROOT/build/linux-qt6" --target FuruiReader -j"$(nproc)"

cp -f "$ROOT/build/linux-qt6/src/FuruiReader" "$ROOT/bin_linux_qt6/"
echo "[deploy] binary: $ROOT/bin_linux_qt6/FuruiReader"

if command -v linuxdeployqt >/dev/null 2>&1; then
    echo "[deploy] linuxdeployqt bundling Qt libs + QML plugins"
    (cd "$ROOT/bin_linux_qt6" && linuxdeployqt FuruiReader -qmldir="$SRC/ui/qml" -appimage || true)
fi
echo "Build finished: $ROOT/bin_linux_qt6"
