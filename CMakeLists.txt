cmake_minimum_required(VERSION 3.21)

# 版本号唯一来源：项目根目录的 VERSION 文件。
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" NANO_TRANSLATOR_VERSION LIMIT_COUNT 1)
string(STRIP "${NANO_TRANSLATOR_VERSION}" NANO_TRANSLATOR_VERSION)
if(NOT NANO_TRANSLATOR_VERSION)
    set(NANO_TRANSLATOR_VERSION "0.0.0")
endif()

project(NanoTranslator VERSION ${NANO_TRANSLATOR_VERSION} LANGUAGES CXX)
message(STATUS "NanoTranslator: 版本 ${NANO_TRANSLATOR_VERSION}")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 生成 version.h（NANO_TRANSLATOR_VERSION 宏）
configure_file(src/version.h.in "${CMAKE_CURRENT_BINARY_DIR}/version.h" @ONLY)

if(MSVC)
    # 源码里有中文字符串，MSVC 需要显式声明 UTF-8。
    add_compile_options(/utf-8 /W3)
    # 注意：官方 Qt 二进制使用动态 CRT（/MD），所以这里保持默认，不要改成 /MT，
    # 否则 Qt6EntryPoint.lib 与静态 CRT 混用会产生 LNK4098/LNK4217。
endif()

# ---------------------------------------------------------------------------
# Qt 依赖
#   1. imported/qt         : qtbase 的 git submodule（源码）
#   2. imported/qt-install : 由 scripts/build_qt.ps1 从上面源码构建出的安装树
#   3. 其它情况            : 回退到系统 / 预编译的 Qt（CMAKE_PREFIX_PATH 指定）
# ---------------------------------------------------------------------------
set(NANO_TRANSLATOR_VENDOR_QT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/imported/qt")
set(NANO_TRANSLATOR_QT_PREFIX "${CMAKE_CURRENT_SOURCE_DIR}/imported/qt-install")

if(NOT Qt6_DIR AND EXISTS "${NANO_TRANSLATOR_QT_PREFIX}/lib/cmake/Qt6/Qt6Config.cmake")
    set(Qt6_DIR "${NANO_TRANSLATOR_QT_PREFIX}/lib/cmake/Qt6")
    message(STATUS "NanoTranslator: 使用项目内 vendored Qt -> ${NANO_TRANSLATOR_QT_PREFIX}")
endif()

find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets Network)
qt_standard_project_setup()

set(APP_SOURCES
    src/main.cpp
    src/version.h.in
    src/appicon.cpp
    src/appicon.h
    src/appconfig.cpp
    src/appconfig.h
    src/translator.cpp
    src/translator.h
    src/dotwindow.cpp
    src/dotwindow.h
    src/settingsdialog.cpp
    src/settingsdialog.h
    src/aboutdialog.cpp
    src/aboutdialog.h
)

qt_add_executable(NanoTranslator WIN32 ${APP_SOURCES})

target_include_directories(NanoTranslator PRIVATE src "${CMAKE_CURRENT_BINARY_DIR}")
target_link_libraries(NanoTranslator PRIVATE Qt6::Widgets Qt6::Network)

set_target_properties(NanoTranslator PROPERTIES
    WIN32_EXECUTABLE TRUE
    OUTPUT_NAME "NanoTranslator"
)

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/res/app.rc")
    target_sources(NanoTranslator PRIVATE res/app.rc)
endif()

include(GNUInstallDirs)
install(TARGETS NanoTranslator RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
