@echo off
rem FuruiReader - Android arm64-v8a APK (Qt 6 + CMake, NDK 27, JDK 17)
rem Final signed APK: <root>\bin_android_qt6\FuruiReader-android-arm64-v8a.apk
rem Incremental by design: never cleans build or output directories.
rem Plain ASCII only (cmd.exe .bat parser).
setlocal
set "ROOT=%~dp0..\.."
set "SRC=%ROOT%\src"

rem ---------- Qt 6 Android kit ----------
set "QTROOT="
set "QTV="
set "QT_PROBE_ROOT="
if defined QT_ROOT_DIR set "QT_PROBE_ROOT=%QT_ROOT_DIR%"
if not defined QT_PROBE_ROOT if defined QT_DIR set "QT_PROBE_ROOT=%QT_DIR%"
if defined QT_PROBE_ROOT if exist "%QT_PROBE_ROOT%\bin\qmake.bat" (
    for %%R in ("%QT_PROBE_ROOT%\..\..") do set "QT_PROBE_ROOT=%%~fR"
)
for %%R in ("%QT_PROBE_ROOT%" "E:\programes\Qt\Qt" "D:\software\Qt" "C:\Qt") do (
    if not defined QTV (
        for %%V in (6.11.3 6.11.1 6.11.2 6.10.0 6.8.3) do (
            if not defined QTV if exist "%%~R\%%V\android_arm64_v8a\bin\qmake.bat" (
                set "QTROOT=%%~R"
                set "QTV=%%V"
            )
        )
    )
)
if not defined QTV (
    echo [error] Qt 6 Android arm64-v8a kit not found. Set QT_ROOT_DIR / QT_DIR.
    goto :fail
)
set "QT_ANDROID=%QTROOT%\%QTV%\android_arm64_v8a"
set "QT_HOST=%QTROOT%\%QTV%\mingw_64"
set "CMAKE_DIR=%QTROOT%\Tools\CMake_64\bin"
set "NINJA_DIR=%QTROOT%\Tools\Ninja"

rem ---------- Android SDK / NDK / JDK ----------
set "ANDROID_SDK_ROOT="
if defined ANDROID_HOME set "ANDROID_SDK_ROOT=%ANDROID_HOME%"
for %%R in ("E:\programes\Android\SDK" "D:\software\Android\SDK" "C:\Android\Sdk") do (
    if not defined ANDROID_SDK_ROOT if exist "%%~R\platform-tools\adb.exe" set "ANDROID_SDK_ROOT=%%~R"
)
if not defined ANDROID_SDK_ROOT (
    echo [error] Android SDK not found. Set ANDROID_HOME / ANDROID_SDK_ROOT.
    goto :fail
)
set "ANDROID_NDK_ROOT="
for %%V in (27.2.12479018 27.1.12297006 27.0.12077973) do (
    if not defined ANDROID_NDK_ROOT if exist "%ANDROID_SDK_ROOT%\ndk\%%V\build\cmake\android.toolchain.cmake" set "ANDROID_NDK_ROOT=%ANDROID_SDK_ROOT%\ndk\%%V"
)
if not defined ANDROID_NDK_ROOT (
    for /d %%D in ("%ANDROID_SDK_ROOT%\ndk\27*") do set "ANDROID_NDK_ROOT=%%~fD"
)
if not defined ANDROID_NDK_ROOT (
    echo [error] Android NDK 27.x not found under %ANDROID_SDK_ROOT%\ndk.
    goto :fail
)
set "FOUND_JDK="
for %%R in ("E:\programes\Android" "D:\software\Android" "C:\Program Files\Java") do (
    if not defined FOUND_JDK (
        for /d %%J in ("%%~R\jdk-17*") do set "FOUND_JDK=%%~fJ"
    )
)
if defined FOUND_JDK (
    set "JAVA_HOME=%FOUND_JDK%"
) else (
    echo [warn] JDK 17 not found under known roots; using inherited JAVA_HOME.
)
set "PATH=%QT_HOST%\bin;%CMAKE_DIR%;%NINJA_DIR%;%JAVA_HOME%\bin;%ANDROID_SDK_ROOT%\platform-tools;%PATH%"

if not exist "%ROOT%\build\android_qt6" mkdir "%ROOT%\build\android_qt6"
echo [cmake] configuring Android arm64-v8a
cmake -S "%SRC%" -B "%ROOT%\build\android_qt6" -G Ninja ^
    -DCMAKE_BUILD_TYPE=Release ^
    -DCMAKE_PREFIX_PATH="%QT_ANDROID%" ^
    -DQT_HOST_PATH="%QT_HOST%" ^
    -DCMAKE_TOOLCHAIN_FILE="%ANDROID_NDK_ROOT%\build\cmake\android.toolchain.cmake" ^
    -DANDROID_ABI=arm64-v8a ^
    -DANDROID_PLATFORM=android-23 ^
    -DCMAKE_FIND_ROOT_PATH_MODE_PACKAGE=BOTH ^
    -DANDROID_SDK_ROOT="%ANDROID_SDK_ROOT%" ^
    -DANDROID_NDK_ROOT="%ANDROID_NDK_ROOT%" || goto :fail

echo [build] APK ^(incremental, capped jobs^)
set "JOBS=4"
if defined FURUI_JOBS set "JOBS=%FURUI_JOBS%"
cmake --build "%ROOT%\build\android_qt6" --target FuruiReader_make_apk -j %JOBS% || goto :fail

rem Gradle daemon inherits the build pipe stdout handle; stop it so external
rem `| tail` sees EOF.
echo [gradle] stopping daemon to release pipe handles
pushd "%ROOT%\build\android_qt6\android-build" && (call gradlew.bat --stop >nul 2>&1 & popd)

echo [sign] zipalign + apksigner ^(debug keystore^)
set "BT="
for %%V in (37.0.0 36.0.0 35.0.0 34.0.0 33.0.1 31.0.0 30.0.3) do (
    if not defined BT if exist "%ANDROID_SDK_ROOT%\build-tools\%%V\apksigner.bat" set "BT=%ANDROID_SDK_ROOT%\build-tools\%%V"
)
if not defined BT (
    echo [error] Android build-tools with apksigner not found.
    goto :fail
)
set "KS=%SRC%\platform\android-qt6\furui-reader-debug.keystore"
if not exist "%KS%" (
    echo [error] signing keystore missing: %KS%
    goto :fail
)
set "UNSIGNED=%ROOT%\build\android_qt6\android-build\build\outputs\apk\release\android-build-release-unsigned.apk"
if not exist "%UNSIGNED%" (
    echo [error] Qt unsigned release APK not found: %UNSIGNED%
    goto :fail
)
if not exist "%ROOT%\bin_android_qt6" mkdir "%ROOT%\bin_android_qt6"
set "ALIGNED=%ROOT%\build\android_qt6\FuruiReader-aligned.apk"
set "OUT=%ROOT%\bin_android_qt6\FuruiReader-android-arm64-v8a.apk"
"%BT%\zipalign.exe" -f -p 4 "%UNSIGNED%" "%ALIGNED%" || goto :fail
call "%BT%\apksigner.bat" sign --ks "%KS%" --ks-key-alias androiddebugkey --ks-pass pass:android --key-pass pass:android --v1-signing-enabled true --v2-signing-enabled true --v3-signing-enabled true --out "%OUT%" "%ALIGNED%" || goto :fail
call "%BT%\apksigner.bat" verify --verbose "%OUT%" || goto :fail

echo.
echo APK ^(signed / installable^): %OUT%
goto :eof
:fail
echo Android Qt6 build FAILED.
exit /b 1
