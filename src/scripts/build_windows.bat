@echo off
setlocal
set QT_ROOT=E:\programes\Qt\Qt\5.15.2\mingw81_64
set MINGW_ROOT=E:\programes\Qt\Qt\Tools\mingw810_64
set PATH=%QT_ROOT%\bin;%MINGW_ROOT%\bin;%PATH%

set PROJECT_DIR=%~dp0..
set BUILD_DIR=%PROJECT_DIR%\..\build

cmake -S %PROJECT_DIR% -B %BUILD_DIR% -G "MinGW Makefiles" ^
    -DCMAKE_PREFIX_PATH="%QT_ROOT%" ^
    -DCMAKE_C_COMPILER="%MINGW_ROOT%\bin\gcc.exe" ^
    -DCMAKE_CXX_COMPILER="%MINGW_ROOT%\bin\g++.exe" || exit /b 1

mingw32-make -C %BUILD_DIR% -j8
