# FuruiReader - Qt QML 阅读器（Qt 5.15 / Qt 6）
# 组织方式与 furuimusic 一致：
#   FuruiCore    纯 C++ 后端静态库（书源规则、搜索、目录、正文、本地书、持久化）
#   FuruiReader  统一 QML 前端（Windows / macOS / Linux）
cmake_minimum_required(VERSION 3.16)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/core/Version.h" _reader_version_h)
string(REGEX MATCH "#define FURUI_READER_VERSION \"([0-9]+\\.[0-9]+\\.[0-9]+)\""
       _reader_version_match "${_reader_version_h}")
if(NOT _reader_version_match)
    message(FATAL_ERROR "无法从 core/Version.h 解析 FURUI_READER_VERSION")
endif()
project(FuruiReader VERSION "${CMAKE_MATCH_1}" LANGUAGES CXX)

# androiddeployqt 不读 project() 的 VERSION，APK 的 versionCode 必须显式算。
if(ANDROID)
    math(EXPR FURUI_ANDROID_VERSION_CODE
         "1 * 100000 + ${PROJECT_VERSION_MAJOR} * 10000 + ${PROJECT_VERSION_MINOR} * 100 + ${PROJECT_VERSION_PATCH}")
endif()

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)
if(MSVC)
    add_compile_options(/utf-8)
endif()

set(READER_QT_COMPONENTS Core Gui Network Qml Quick QuickControls2 Concurrent)
find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS ${READER_QT_COMPONENTS})
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS ${READER_QT_COMPONENTS})
set(QT Qt${QT_VERSION_MAJOR})
# 语音朗读（可选：缺 TextToSpeech 模块时编译仍通过，运行时提示无引擎）
set(READER_HAS_TTS OFF)
find_package(Qt${QT_VERSION_MAJOR} COMPONENTS TextToSpeech QUIET)
if(Qt${QT_VERSION_MAJOR}TextToSpeech_FOUND)
    set(READER_HAS_TTS ON)
    message(STATUS "FuruiReader: TextToSpeech 模块可用，启用语音朗读")
else()
    message(STATUS "FuruiReader: 未找到 TextToSpeech 模块，语音朗读将不可用")
endif()
# Edge 在线朗读（可选：需要 WebSockets + Multimedia；移植自 furuiPolyglot）
set(READER_HAS_EDGE_TTS OFF)
find_package(Qt${QT_VERSION_MAJOR} COMPONENTS WebSockets Multimedia QUIET)
if(Qt${QT_VERSION_MAJOR}WebSockets_FOUND AND Qt${QT_VERSION_MAJOR}Multimedia_FOUND)
    set(READER_HAS_EDGE_TTS ON)
    message(STATUS "FuruiReader: WebSockets+Multimedia 可用，启用 Edge 在线朗读")
else()
    message(STATUS "FuruiReader: 缺 WebSockets/Multimedia，Edge 在线朗读不可用")
endif()
if(QT_VERSION_MAJOR GREATER_EQUAL 6)
    set(CMAKE_CXX_STANDARD 17)
endif()

set(CORE_FILES
    core/Version.h
    core/Settings.h core/Settings.cpp
    core/Types.h core/Types.cpp
    core/JsonStore.h core/JsonStore.cpp
    core/HttpClient.h core/HttpClient.cpp
    core/ShidianClient.h core/ShidianClient.cpp
    core/RuleEngine.h core/RuleEngine.cpp
    core/BookSourceManager.h core/BookSourceManager.cpp
    core/ReplaceRule.h core/ReplaceRule.cpp
    core/LocalBook.h core/LocalBook.cpp
    core/EpubBook.h core/EpubBook.cpp
    core/Paginator.h core/Paginator.cpp
    core/ReadConfig.h core/ReadConfig.cpp
    core/TtsController.h core/TtsController.cpp
    core/AppController.h core/AppController.cpp
    core/Logger.h core/Logger.cpp
    core/OpenApiServer.h core/OpenApiServer.cpp
    core/UpdateChecker.h core/UpdateChecker.cpp
    core/core.qrc
)

set(UI_FILES
    ui/main.cpp
    ui/PlatformAdapter.h ui/PlatformAdapter.cpp
    ui/i18n.qrc
    ui/qml.qrc
    ui/qml/Main.qml
    ui/qml/Theme.qml
    ui/qml/GlyphIcon.qml
    ui/qml/TitleBar.qml
    ui/qml/ResizeHandle.qml
    ui/qml/NavButton.qml
    ui/qml/Toast.qml
    ui/qml/BookshelfPage.qml
    ui/qml/ExplorePage.qml
    ui/qml/ExploreBooksPage.qml
    ui/qml/SearchPage.qml
    ui/qml/RssPage.qml
    ui/qml/RssStarredPage.qml
    ui/qml/RssSourceEditDialog.qml
    ui/qml/RssArticlesPage.qml
    ui/qml/RssArticlePage.qml
    ui/qml/SourcePage.qml
    ui/qml/SourceEditDialog.qml
    ui/qml/SourceDebugDialog.qml
    ui/qml/SourceGroupDialog.qml
    ui/qml/ReplaceRulePage.qml
    ui/qml/BookDetailPage.qml
    ui/qml/TocPage.qml
    ui/qml/ReaderPage.qml
    ui/qml/SettingsPage.qml
    ui/qml/UpdateDialog.qml
    ui/qml/CachePage.qml
    ui/qml/ReadingStatsPage.qml
    ui/qml/SupportMePage.qml
    ui/qml/FeedbackPage.qml
    supportme/supportme.qrc
)

add_library(FuruiCore STATIC ${CORE_FILES})
target_include_directories(FuruiCore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/core)
target_link_libraries(FuruiCore PUBLIC
    ${QT}::Core ${QT}::Gui ${QT}::Network ${QT}::Concurrent ${QT}::Qml)
# EPUB 解析使用 Qt 自带的 QZipReader（Qt6 在 QtCore 私有头、Qt5 在 QtGui 私有头；符号由该模块导出）。
# 私有头根目录 <R> 的判定标准是「<R>/QtCore/private/qzipreader_p.h 存在」，两种布局各取不同 R：
#   安装布局   _inc=<prefix>/include/QtCore    → R=<prefix>/include/QtCore/<ver>
#   framework  _inc=<prefix>/lib/QtCore.framework/Headers → R=<inc>/<ver>   ← macOS
# 注意要同时加 <R> 与 <R>/QtCore：qzipreader_p.h 里又 include 了 <QtCore/private/qglobal_p.h>。
# 旧写法只认「INTERFACE_INCLUDE_DIRECTORIES 以 /include 结尾」，macOS 上是 .../QtCore.framework/Headers，
# 匹配不到 → macOS job 编译时 'private/qzipreader_p.h' file not found（v0.2.7 发版失败的根因）。
# CMake 组件名（Core/Gui）与头文件目录名（QtCore/QtGui）不同，别混用。
set(_furui_zip_module Core)
set(_furui_zip_dirname QtCore)
if(QT_VERSION_MAJOR LESS 6)
    set(_furui_zip_module Gui)
    set(_furui_zip_dirname QtGui)
endif()
set(_furui_have_private FALSE)
if(QT_VERSION_MAJOR GREATER_EQUAL 6 AND TARGET ${QT}::CorePrivate)
    # Qt 官方导出的私有头目标：include 目录已含「<ver>」与「<ver>/QtCore」两层，直接信任它。
    target_link_libraries(FuruiCore PRIVATE ${QT}::CorePrivate)
    set(_furui_have_private TRUE)
    message(STATUS "FuruiReader: 由 ${QT}::CorePrivate 提供 QZipReader 私有头")
endif()

set(_furui_qzip_root "")
set(_furui_zip_ver "${${QT}${_furui_zip_module}_VERSION}")
if(NOT _furui_zip_ver)
    set(_furui_zip_ver "${QT_VERSION}")
endif()
get_target_property(_furui_zip_includes ${QT}::${_furui_zip_module} INTERFACE_INCLUDE_DIRECTORIES)
if(_furui_zip_includes)
    foreach(_inc IN LISTS _furui_zip_includes)
        # 逐个候选根目录试「<R>/QtCore/private/qzipreader_p.h」，命中即停（不对布局做字符串假设）
        foreach(_cand
                "${_inc}/${_furui_zip_ver}"
                "${_inc}/${_furui_zip_dirname}/${_furui_zip_ver}"
                "${_inc}/Headers/${_furui_zip_ver}"                 # macOS: <inc>=X.framework
                "${_inc}/Versions/A/Headers/${_furui_zip_ver}"      # macOS: 显式版本目录
                "${_inc}/Versions/Current/Headers/${_furui_zip_ver}"
                "${_inc}"
                "${_inc}/${_furui_zip_ver}/${_furui_zip_dirname}")
            if(EXISTS "${_cand}/${_furui_zip_dirname}/private/qzipreader_p.h")
                set(_furui_qzip_root "${_cand}")
                break()
            endif()
        endforeach()
        if(_furui_qzip_root)
            break()
        endif()
    endforeach()
endif()
if(_furui_qzip_root)
    message(STATUS "FuruiReader: QZipReader 私有头根目录 ${_furui_qzip_root}")
    target_include_directories(FuruiCore PRIVATE
        "${_furui_qzip_root}"
        "${_furui_qzip_root}/${_furui_zip_dirname}")
    set(_furui_have_private TRUE)
endif()

if(NOT _furui_have_private)
    message(FATAL_ERROR
        "找不到 QZipReader 私有头 <private/qzipreader_p.h>（EPUB 解析依赖它）。\n"
        "Qt=${QT_VERSION}，${_furui_zip_module} 的 include 目录：${_furui_zip_includes}\n"
        "说明 Qt 安装包缺少私有头（private headers）；请安装完整 Qt 或去掉 EPUB 支持。")
endif()
if(READER_HAS_TTS)
    target_link_libraries(FuruiCore PUBLIC ${QT}::TextToSpeech)
    target_compile_definitions(FuruiCore PUBLIC FURUI_HAS_TTS=1)
endif()
if(READER_HAS_EDGE_TTS)
    target_sources(FuruiCore PRIVATE
        core/edgetoken.h core/edgetoken.cpp core/edgetts.h core/edgetts.cpp)
    target_link_libraries(FuruiCore PUBLIC ${QT}::WebSockets ${QT}::Multimedia)
    target_compile_definitions(FuruiCore PUBLIC FURUI_HAVE_EDGE_TTS=1)
endif()

option(FURUI_BUILD_TESTS "构建单元测试 / 回归测试" OFF)
if(FURUI_BUILD_TESTS)
    enable_testing()
    find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Test)

    add_executable(AppControllerRaceTest tests/AppControllerRaceTest.cpp)
    target_link_libraries(AppControllerRaceTest PRIVATE
        FuruiCore
        ${QT}::Core ${QT}::Gui ${QT}::Network ${QT}::Qml ${QT}::Test)
    add_test(NAME AppControllerRaceTest COMMAND AppControllerRaceTest)
endif()

option(FURUI_BUILD_PROBE "构建书源规则 / 本地书自检工具" OFF)
if(FURUI_BUILD_PROBE)
    add_executable(RuleProbe tools/rule_probe.cpp)
    target_link_libraries(RuleProbe PRIVATE FuruiCore ${QT}::Core)
    add_executable(ReadProbe tools/read_probe.cpp)
    target_link_libraries(ReadProbe PRIVATE FuruiCore ${QT}::Core ${QT}::Network)
    add_executable(PaginateProbe tools/paginate_probe.cpp)
    target_link_libraries(PaginateProbe PRIVATE FuruiCore ${QT}::Core ${QT}::Gui)
    add_executable(EpubProbe tools/epub_probe.cpp)
    target_link_libraries(EpubProbe PRIVATE FuruiCore ${QT}::Core ${QT}::Gui)
    if(READER_HAS_EDGE_TTS)
        add_executable(EdgeProbe tools/edge_probe.cpp)
        target_link_libraries(EdgeProbe PRIVATE FuruiCore ${QT}::Gui)
    endif()
endif()

# Windows 资源脚本：把 ico 编进 exe，资源管理器/任务栏/标题栏统一显示应用图标。
set(WINDOWS_RESOURCE_FILES "")
if(WIN32 AND NOT ANDROID)
    file(TO_CMAKE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/platform/windows/furui-reader.ico"
         FURUI_ICON_FILE)
    configure_file(platform/windows/furui-reader.rc.in
                   ${CMAKE_CURRENT_BINARY_DIR}/furui-reader.rc @ONLY)
    list(APPEND WINDOWS_RESOURCE_FILES ${CMAKE_CURRENT_BINARY_DIR}/furui-reader.rc)
endif()

# Qt6 必须用 qt_add_executable 才会生成 Android APK target（FuruiReader_make_apk）；
# Qt5 桌面继续用普通 add_executable，保持老工具链可用。
if(QT_VERSION_MAJOR GREATER_EQUAL 6)
    qt_add_executable(FuruiReader ${UI_FILES} ${WINDOWS_RESOURCE_FILES})
else()
    add_executable(FuruiReader ${UI_FILES} ${WINDOWS_RESOURCE_FILES})
endif()
target_include_directories(FuruiReader PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/core ${CMAKE_CURRENT_SOURCE_DIR}/ui)
target_link_libraries(FuruiReader PRIVATE FuruiCore
    ${QT}::Qml ${QT}::Quick ${QT}::QuickControls2)
if(WIN32 AND NOT ANDROID)
    option(FURUI_DEBUG_CONSOLE "调试时保留控制台输出（默认关闭）" OFF)
    if(FURUI_DEBUG_CONSOLE)
        set(FURUI_WIN32_GUI FALSE)
    else()
        set(FURUI_WIN32_GUI TRUE)
    endif()
    set_target_properties(FuruiReader PROPERTIES WIN32_EXECUTABLE ${FURUI_WIN32_GUI})
endif()

# macOS 必须打成 .app：macdeployqt 只接受 bundle，直接双击裸可执行文件也无法正常启动
if(APPLE AND NOT ANDROID)
    set_target_properties(FuruiReader PROPERTIES
        MACOSX_BUNDLE TRUE
        MACOSX_BUNDLE_BUNDLE_NAME "福瑞阅读"
        MACOSX_BUNDLE_GUI_IDENTIFIER "cn.furui.reader"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
        MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}")
endif()

if(ANDROID)
    if(QT_VERSION_MAJOR LESS 6)
        message(FATAL_ERROR "CMake 的 Android 打包需要 Qt 6；Qt 5 Android 请用 FuruiReader.pro + qmake")
    endif()
    set(FURUI_ANDROID_PACKAGE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/platform/android-qt6")
    set_target_properties(FuruiReader PROPERTIES
        QT_ANDROID_PACKAGE_SOURCE_DIR "${FURUI_ANDROID_PACKAGE_DIR}"
        QT_ANDROID_VERSION_NAME "${PROJECT_VERSION}"
        QT_ANDROID_VERSION_CODE ${FURUI_ANDROID_VERSION_CODE}
        QT_ANDROID_MIN_SDK_VERSION 23
        QT_ANDROID_TARGET_SDK_VERSION 35)
    # Android 系统只带 BoringSSL，Qt 6 的 OpenSSL 后端按 _3 后缀查找运行库；
    # 缺失时所有 HTTPS 书源/发现加载都会报 "TLS initialization failed"。
    set(FURUI_ANDROID_OPENSSL_LIBS
        "${FURUI_ANDROID_PACKAGE_DIR}/libs/${ANDROID_ABI}/libssl_3.so"
        "${FURUI_ANDROID_PACKAGE_DIR}/libs/${ANDROID_ABI}/libcrypto_3.so")
    foreach(_ssl_lib IN LISTS FURUI_ANDROID_OPENSSL_LIBS)
        if(EXISTS "${_ssl_lib}")
            set_property(TARGET FuruiReader APPEND PROPERTY
                QT_ANDROID_EXTRA_LIBS "${_ssl_lib}")
        endif()
    endforeach()
endif()

# Qt 5 Windows 的 HTTPS 需要 OpenSSL 1.1 运行库；允许外部指定目录后自动随 exe 拷贝。
if(WIN32 AND QT_VERSION_MAJOR EQUAL 5)
    set(FURUI_OPENSSL_DIR "" CACHE PATH "Qt 5 HTTPS 运行库目录（含 libssl-1_1*.dll / libcrypto-1_1*.dll）")
    if(FURUI_OPENSSL_DIR)
        add_custom_command(TARGET FuruiReader POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${FURUI_OPENSSL_DIR}/libssl-1_1-x64.dll" "$<TARGET_FILE_DIR:FuruiReader>/libssl-1_1-x64.dll"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${FURUI_OPENSSL_DIR}/libcrypto-1_1-x64.dll" "$<TARGET_FILE_DIR:FuruiReader>/libcrypto-1_1-x64.dll"
            VERBATIM)
    endif()
endif()
