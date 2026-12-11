#!/usr/bin/env bash
# 福瑞阅读 - Android APK（Qt 6 + CMake，Linux/macOS 主机；Windows 用 build_android_qt6.bat）
# 只产出 Qt 的未签名 release APK，签名由 CI（release.yml）用仓库内 debug keystore 完成，
# 保证与本地构建的安装包签名一致（否则在线升级装不上）。
set -e
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
SRC="$ROOT/src"
QT_VERSION="${QT_VERSION:-6.11.1}"
UNAME_S="$(uname -s)"
case "$UNAME_S" in
    Darwin) QT_HOST_DEFAULT="$HOME/Qt/$QT_VERSION/clang_64" ;;
    *)      QT_HOST_DEFAULT="$HOME/Qt/$QT_VERSION/gcc_64" ;;
esac
QT_ANDROID="${QT_ANDROID:-$HOME/Qt/$QT_VERSION/android_arm64_v8a}"
QT_HOST="${QT_HOST:-$QT_HOST_DEFAULT}"
export ANDROID_SDK_ROOT="${ANDROID_SDK_ROOT:-$HOME/Android/Sdk}"
export ANDROID_NDK_ROOT="${ANDROID_NDK_ROOT:-$ANDROID_SDK_ROOT/ndk/27.1.12297006}"
# Honour an inherited JAVA_HOME; otherwise probe the usual Linux/macOS JDK 17 homes.
if [ -z "${JAVA_HOME:-}" ] || [ ! -x "$JAVA_HOME/bin/java" ]; then
    for candidate in \
        /usr/lib/jvm/java-17-openjdk-amd64 \
        /usr/lib/jvm/java-17-openjdk-arm64 \
        /usr/lib/jvm/java-17-openjdk \
        /Library/Java/JavaVirtualMachines/jdk-17.jdk/Contents/Home; do
        if [ -x "$candidate/bin/java" ]; then JAVA_HOME="$candidate"; break; fi
    done
    if [ -z "${JAVA_HOME:-}" ] && [ -x /usr/libexec/java_home ]; then
        JAVA_HOME="$(/usr/libexec/java_home -v 17 2>/dev/null || true)"
    fi
fi
if [ -z "${JAVA_HOME:-}" ] || [ ! -x "$JAVA_HOME/bin/java" ]; then
    echo "[error] JDK 17 not found; set JAVA_HOME to a JDK 17 installation." >&2
    exit 1
fi
export JAVA_HOME
export PATH="$QT_HOST/bin:$JAVA_HOME/bin:$PATH"
case "$UNAME_S" in
    Darwin) JOB_COUNT="$(sysctl -n hw.ncpu 2>/dev/null || echo 4)" ;;
    *)      JOB_COUNT="${FURUI_JOBS:-$(nproc 2>/dev/null || echo 4)}" ;;
esac

test -f "$QT_ANDROID/bin/qt-cmake" \
    || { echo "[error] Qt Android kit not found: $QT_ANDROID" >&2; exit 1; }
test -f "$ANDROID_NDK_ROOT/build/cmake/android.toolchain.cmake" \
    || { echo "[error] Android NDK not found: $ANDROID_NDK_ROOT" >&2; exit 1; }

BUILD_DIR="$ROOT/build/android_qt6"
# Qt6AndroidMacros 读的是 CMake 变量 ANDROID_SDK_ROOT（不是环境变量），
# 不传会报 "Could not locate Android SDK build tools under /build-tools"
cmake -S "$SRC" -B "$BUILD_DIR" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_PREFIX_PATH="$QT_ANDROID" \
    -DQT_HOST_PATH="$QT_HOST" \
    -DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK_ROOT/build/cmake/android.toolchain.cmake" \
    -DANDROID_SDK_ROOT="$ANDROID_SDK_ROOT" \
    -DANDROID_NDK_ROOT="$ANDROID_NDK_ROOT" \
    -DANDROID_ABI=arm64-v8a \
    -DANDROID_PLATFORM=android-23 \
    -DCMAKE_FIND_ROOT_PATH_MODE_PACKAGE=BOTH
cmake --build "$BUILD_DIR" --target FuruiReader_make_apk -j"$JOB_COUNT"
echo "APK output under: $BUILD_DIR/android-build/build/outputs/apk/release/"
