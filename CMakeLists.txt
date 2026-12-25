# SPDX-License-Identifier: GPL-2.0-or-later

cmake_minimum_required(VERSION 3.21)
project(kachel VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Qt6 6.6 REQUIRED COMPONENTS Concurrent Gui Multimedia Qml Quick QuickControls2 Widgets)
qt_standard_project_setup(REQUIRES 6.6)
if(QT_KNOWN_POLICY_QTP0004)
    qt_policy(SET QTP0004 NEW)
endif()

include(GNUInstallDirs)

# Everything except main() lives in a library so the tests can use it too.
qt_add_library(gallery_core STATIC)
qt_add_qml_module(gallery_core
    URI Gallery
    VERSION 1.0
    RESOURCE_PREFIX /qt/qml
    OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/Gallery
    SOURCES
        src/layouts.h src/layouts.cpp
        src/medialibrary.h src/medialibrary.cpp
        src/thumbnails.h src/thumbnails.cpp
        src/videothumbnailer.h src/videothumbnailer.cpp
        src/wallmodel.h src/wallmodel.cpp
    QML_FILES
        qml/Main.qml
        qml/IconButton.qml
        qml/InlineVideo.qml
        qml/Tile.qml
        qml/VideoStage.qml
        qml/Viewer.qml
        qml/ZoomStage.qml
    RESOURCES
        icons/close.svg icons/next.svg icons/pause.svg icons/play.svg
        icons/previous.svg icons/sound-off.svg icons/sound-on.svg
)
target_include_directories(gallery_core PUBLIC src)
target_link_libraries(gallery_core PUBLIC
    Qt6::Concurrent Qt6::Gui Qt6::Multimedia Qt6::Qml Qt6::Quick Qt6::QuickControls2)

qt_add_executable(kachel src/main.cpp)
target_link_libraries(kachel PRIVATE gallery_core gallery_coreplugin Qt6::Widgets)
qt_add_resources(kachel appicon PREFIX / BASE packaging FILES packaging/kachel.svg)
target_compile_definitions(kachel PRIVATE APP_VERSION="${PROJECT_VERSION}")

install(TARGETS kachel RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
if(UNIX AND NOT APPLE)
    install(FILES packaging/kachel.desktop
        DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    install(FILES packaging/kachel.svg
        DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
endif()

option(BUILD_TESTING "Build the tests" OFF)
if(BUILD_TESTING)
    find_package(Qt6 6.6 REQUIRED COMPONENTS Test)
    enable_testing()
    qt_add_executable(tst_gallery tests/tst_gallery.cpp)
    target_link_libraries(tst_gallery PRIVATE gallery_core Qt6::Test)
    add_test(NAME tst_gallery COMMAND tst_gallery)
endif()
