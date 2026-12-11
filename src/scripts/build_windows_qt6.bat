@echo off
rem FuruiReader - Windows desktop build (Qt 6 first, Qt 5 optional)
rem Primary output: <root>\bin_windows_qt6 (exe + Qt runtime + QML plugins).
rem Incremental by design: never cleans build or output directories.
rem Plain ASCII only: cmd.exe parses .bat files byte-by-byte and non-ASCII bytes
rem desynchronise the parser.
setlocal
set "ROOT=%~dp0..\.."
set "SRC=%ROOT%\src"

rem ---------- locate Qt 6 ----------
rem QT_ROOT_DIR / QT_DIR may point at the Qt root or a version kit directory.
set "QTROOT="
set "QTV="
set "QT_PROBE_ROOT="
if defined QT_ROOT_DIR set "QT_PROBE_ROOT=%QT_ROOT_DIR%"
if not defined QT_PROBE_ROOT if defined QT_DIR set "QT_PROBE_ROOT=%QT_DIR%"
if defined QT_PROBE_ROOT if exist "%QT_PROBE_ROOT%\bin\windeployqt.exe" (
    for %%R in ("%QT_PROBE_ROOT%\..\..") do set "QT_PROBE_ROOT=%%~fR"
)
for %%R in ("%QT_PROBE_ROOT%" "E:\programes\Qt\Qt" "D:\software\Qt" "C:\Qt") do (
    if not defined QTV (
        for %%V in (6.11.3 6.11.1 6.11.2 6.10.0 6.8.3) do (
            if not defined QTV if exist "%%~R\%%V\mingw_64\bin\windeployqt.exe" (
                set "QTROOT=%%~R"
                set "QTV=%%V"
            )
        )
    )
)
if not defined QTV (
    echo [error] Qt 6 mingw_64 not found. Set QT_ROOT_DIR / QT_DIR to the Qt root
    echo         ^(parent of the 6.x version directories^) and retry.
    goto :fail
)
set "QT6_DIR=%QTROOT%\%QTV%\mingw_64"
set "CMAKE_DIR=%QTROOT%\Tools\CMake_64\bin"
set "NINJA_DIR=%QTROOT%\Tools\Ninja"

rem MinGW paired with Qt 6; take the newest installed candidate.
set "MINGW6_DIR="
for %%M in (mingw1310_64 mingw13_64 mingw1210_64 mingw1120_64 mingw_64) do (
    if not defined MINGW6_DIR if exist "%QTROOT%\Tools\%%M\bin\g++.exe" set "MINGW6_DIR=%QTROOT%\Tools\%%M"
)
if not defined MINGW6_DIR (
    echo [error] MinGW toolchain for Qt 6 not found under %QTROOT%\Tools.
    goto :fail
)
set "PATH=%QT6_DIR%\bin;%MINGW6_DIR%\bin;%CMAKE_DIR%;%NINJA_DIR%;%PATH%"

if not exist "%ROOT%\bin_windows_qt6" mkdir "%ROOT%\bin_windows_qt6"

echo [cmake] configuring FuruiReader Qt %QTV% / MinGW
cmake -S "%SRC%" -B "%ROOT%\build\windows-qt6" -G Ninja ^
    -DCMAKE_BUILD_TYPE=Release ^
    -DCMAKE_PREFIX_PATH="%QT6_DIR%" ^
    -DCMAKE_C_COMPILER="%MINGW6_DIR%\bin\gcc.exe" ^
    -DCMAKE_CXX_COMPILER="%MINGW6_DIR%\bin\g++.exe" || goto :fail
echo [build] FuruiReader (incremental)
cmake --build "%ROOT%\build\windows-qt6" --target FuruiReader -j %NUMBER_OF_PROCESSORS% || goto :fail

copy /y "%ROOT%\build\windows-qt6\FuruiReader.exe" "%ROOT%\bin_windows_qt6\" >nul || goto :fail

rem --qmldir is REQUIRED: without it QtQuick / Controls / Layouts plugins are
rem not deployed and qrc:/qml/Main.qml fails at runtime.
echo [deploy] windeployqt ^(QML plugins included^)
windeployqt --no-translations --qmldir "%SRC%\ui\qml" "%ROOT%\bin_windows_qt6\FuruiReader.exe" || goto :fail

rem Qt 5.15 compatibility branch is opt-in: FURUI_BUILD_QT5=1.
if not "%FURUI_BUILD_QT5%"=="1" goto :done
set "QT5_DIR=%QTROOT%\5.15.2\mingw81_64"
set "MINGW5_DIR=%QTROOT%\Tools\mingw810_64"
if not exist "%QT5_DIR%\bin\qmake.exe" (
    echo [warn] Qt 5.15.2 kit not found; skipping compatibility build.
    goto :done
)
if not exist "%MINGW5_DIR%\bin\mingw32-make.exe" (
    echo [warn] MinGW 8.1 not found; skipping compatibility build.
    goto :done
)
if not exist "%ROOT%\build\windows-qt5" mkdir "%ROOT%\build\windows-qt5"
if not exist "%ROOT%\bin_windows_qt5" mkdir "%ROOT%\bin_windows_qt5"
set "PATH=%QT5_DIR%\bin;%MINGW5_DIR%\bin;%PATH%"
rem qmake writes Makefile.Release relative to the CURRENT directory, so cd first.
pushd "%ROOT%\build\windows-qt5" || goto :fail
echo [qmake] Qt 5 compatibility Makefile
qmake "%SRC%\FuruiReader.pro" -o Makefile || goto :fail_qt5
mingw32-make -f Makefile release -j%NUMBER_OF_PROCESSORS% || goto :fail_qt5
popd
copy /y "%ROOT%\build\windows-qt5\release\FuruiReader.exe" "%ROOT%\bin_windows_qt5\" >nul || goto :fail
windeployqt --no-translations --qmldir "%SRC%\ui\qml" "%ROOT%\bin_windows_qt5\FuruiReader.exe" || goto :fail
if exist "%SRC%\thirdparty\openssl1.1\*.dll" (
    xcopy /y /q "%SRC%\thirdparty\openssl1.1\*.dll" "%ROOT%\bin_windows_qt5\" >nul
)
echo [qt5] binary + runtime in bin_windows_qt5

:done
echo.
echo Done. Qt 6 package: %ROOT%\bin_windows_qt6
goto :eof
:fail_qt5
popd
:fail
echo Build FAILED.
exit /b 1
