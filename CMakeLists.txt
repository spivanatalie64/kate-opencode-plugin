# SPDX-License-Identifier: GPL-2.0-or-later
#
# Deliberately plain CMake. The installed KF6TextEditorConfig.cmake only pulls
# in KF6Parts and KF6SyntaxHighlighting as dependencies, so extra-cmake-modules
# is not needed just to link against KF6::TextEditor — keeping the build
# dependency-free means it works on a base system.

cmake_minimum_required(VERSION 3.20)
project(kateopencodeplugin VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)

include(GNUInstallDirs)

find_package(Qt6 6.0 REQUIRED COMPONENTS Gui Widgets Network)
find_package(KF6TextEditor 6.0 REQUIRED)
find_package(KF6CoreAddons 6.0 REQUIRED)
find_package(KF6I18n 6.0 REQUIRED)

# Kate calls KPluginMetaData::findPlugins("kf6/ktexteditor") — that literal
# lives in libkateprivate.so — which resolves to <Qt plugin path>/kf6/ktexteditor.
# Keep it overridable so a distribution with a different Qt plugin prefix can
# point at its own directory without patching the build.
set(KTE_PLUGIN_INSTALL_DIR "${CMAKE_INSTALL_LIBDIR}/qt6/plugins/kf6/ktexteditor"
    CACHE PATH "Directory Kate scans for KTextEditor plugins")

add_library(kateopencodeplugin MODULE
    src/opencodeclient.cpp
    src/opencodeplugin.cpp
    src/pluginview.cpp
)

target_include_directories(kateopencodeplugin PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")

target_link_libraries(kateopencodeplugin
    PRIVATE
        Qt6::Gui
        Qt6::Widgets
        Qt6::Network
        KF6::TextEditor
        KF6::CoreAddons
        KF6::I18n
)

# Kate opens these with QPluginLoader and the shipped ones carry no "lib"
# prefix, so drop the default MODULE prefix to stay consistent.
set_target_properties(kateopencodeplugin PROPERTIES PREFIX "")

install(TARGETS kateopencodeplugin DESTINATION "${KTE_PLUGIN_INSTALL_DIR}")
install(FILES src/kateopencodeplugin.json DESTINATION "${KTE_PLUGIN_INSTALL_DIR}")
