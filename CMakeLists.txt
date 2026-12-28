cmake_minimum_required(VERSION 3.21)
project(freesbee-media VERSION 0.45.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(CTest)
include(GNUInstallDirs)

# ---------------------------------------------------------------- Qt 6
find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Qml Quick)
# GuiPrivate gives the window's wl_surface to the idle inhibitor
# (QPlatformNativeInterface); the port rebuilds with each Qt update anyway.
set(QT_NO_PRIVATE_MODULE_WARNING ON)
# One find_package per optional module: in a single call, a module that is
# missing (Multimedia, without qt6-multimedia) stops the search for the ones
# after it, and WaylandClient and GuiPrivate were never found on FreeBSD.
foreach(_media_qt_module IN ITEMS OpenGL Multimedia WaylandClient GuiPrivate)
    find_package(Qt6 6.5 QUIET COMPONENTS ${_media_qt_module})
endforeach()
qt_standard_project_setup(REQUIRES 6.5)

if(QT_KNOWN_POLICY_QTP0004)
    qt_policy(SET QTP0004 NEW)
endif()
if(QT_KNOWN_POLICY_QTP0005)
    qt_policy(SET QTP0005 NEW)
endif()
if(QT_KNOWN_POLICY_QTP0006)
    qt_policy(SET QTP0006 NEW)
endif()

# ---------------------------------------------------------------- Playback engine detection
# libmpv on FreeBSD (multimedia/mpv, native OSS audio). Qt6::Multimedia is a
# fallback for development elsewhere only: on FreeBSD it needs PulseAudio or
# PipeWire for sound, so a build there without libmpv stops here.
find_package(PkgConfig QUIET)
set(FREESBEE_USE_MPV FALSE)
set(FREESBEE_USE_QT_MULTIMEDIA FALSE)

if(PkgConfig_FOUND)
    pkg_check_modules(MPV QUIET IMPORTED_TARGET mpv)
endif()

if(MPV_FOUND AND Qt6OpenGL_FOUND)
    set(FREESBEE_USE_MPV TRUE)
    message(STATUS "freesbee-media: using libmpv (${MPV_VERSION}) playback backend")
elseif(Qt6Multimedia_FOUND)
    set(FREESBEE_USE_QT_MULTIMEDIA TRUE)
    message(STATUS "freesbee-media: libmpv not found, using Qt6::Multimedia fallback backend")
else()
    message(WARNING "freesbee-media: neither libmpv nor Qt6Multimedia found: only the --demo modes will play")
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "FreeBSD" AND NOT FREESBEE_USE_MPV)
    message(FATAL_ERROR "freesbee-media needs libmpv and Qt OpenGL on FreeBSD: pkg install mpv qt6-base")
endif()

# The screens stay on during a video through a Wayland idle inhibitor
# (idle-inhibit-unstable-v1, which labwc honors); Freesbee runs on Wayland,
# so on FreeBSD it is required.
set(FREESBEE_USE_WAYLAND FALSE)
if(Qt6WaylandClient_FOUND AND TARGET Qt6::GuiPrivate)
    set(FREESBEE_USE_WAYLAND TRUE)
elseif(CMAKE_SYSTEM_NAME STREQUAL "FreeBSD")
    message(FATAL_ERROR "freesbee-media needs Qt Wayland on FreeBSD: pkg install qt6-wayland")
else()
    message(STATUS "freesbee-media: Qt Wayland not found, the screens may sleep during a video")
endif()

# ---------------------------------------------------------------- Core media library
add_library(media_core STATIC
    src/media_types.h
    src/media_utils.h
    src/media_utils.cpp
    src/media_state_store.h
    src/media_state_store.cpp
)
target_include_directories(media_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(media_core PUBLIC Qt6::Core)

if(BUILD_TESTING)
    add_executable(test_media tests/test_media.cpp)
    target_link_libraries(test_media PRIVATE media_core)
    add_test(NAME media_core COMMAND test_media)
endif()

# ---------------------------------------------------------------- FreesbeeUI
if(NOT TARGET FreesbeeUI::FreesbeeUI)
    set(FREESBEE_GIT_REPOSITORY "https://github.com/freesbee-desktop/freesbee.git"
        CACHE STRING "Freesbee git repository")
    set(FREESBEE_GIT_TAG "v0.45.0"
        CACHE STRING "Freesbee branch or tag")

    include(FetchContent)
    FetchContent_Declare(freesbee
        GIT_REPOSITORY ${FREESBEE_GIT_REPOSITORY}
        GIT_TAG        ${FREESBEE_GIT_TAG}
    )
    FetchContent_MakeAvailable(freesbee)
endif()

# ---------------------------------------------------------------- Application
set(MEDIA_APP_SOURCES
    src/main.cpp
    src/idle_inhibitor.h
    src/idle_inhibitor.cpp
    src/media_controller.h
    src/media_controller.cpp
)

if(FREESBEE_USE_MPV)
    list(APPEND MEDIA_APP_SOURCES
        src/mpv_video_item.h
        src/mpv_video_item.cpp
    )
endif()

qt_add_executable(freesbee-media ${MEDIA_APP_SOURCES})

if(FREESBEE_USE_WAYLAND)
    enable_language(C)  # wayland-scanner writes the protocol code in C
    qt6_generate_wayland_protocol_client_sources(freesbee-media FILES
        ${CMAKE_CURRENT_SOURCE_DIR}/protocols/idle-inhibit-unstable-v1.xml)
    target_link_libraries(freesbee-media PRIVATE Qt6::WaylandClient Qt6::GuiPrivate)
endif()

set(MEDIA_QML_FILES
    qml/Main.qml
    qml/MediaView.qml
    qml/VideoCanvas.qml
    qml/AudioCard.qml
    qml/WelcomeView.qml
    qml/AboutDialog.qml
)
foreach(_qml IN LISTS MEDIA_QML_FILES)
    get_filename_component(_qml_name "${_qml}" NAME)
    set_source_files_properties("${_qml}" PROPERTIES QT_RESOURCE_ALIAS "${_qml_name}")
endforeach()

qt_add_qml_module(freesbee-media
    URI Freesbee.Media
    VERSION 1.0
    DEPENDENCIES TARGET FreesbeeUI TARGET Mahina
    QML_FILES ${MEDIA_QML_FILES}
    RESOURCES
        assets/icons/freesbee-media.svg
)

target_include_directories(freesbee-media PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_definitions(freesbee-media PRIVATE
    MEDIA_VERSION="${PROJECT_VERSION}"
    MEDIA_BUILD_TRANSLATIONS="${CMAKE_BINARY_DIR}/translations"
    MEDIA_INSTALL_TRANSLATIONS="${CMAKE_INSTALL_FULL_DATADIR}/freesbee-media/translations"
    FREESBEE_MEDIA_HAS_MPV=$<BOOL:${FREESBEE_USE_MPV}>
    FREESBEE_MEDIA_HAS_QT_MULTIMEDIA=$<BOOL:${FREESBEE_USE_QT_MULTIMEDIA}>
    FREESBEE_MEDIA_HAS_WAYLAND=$<BOOL:${FREESBEE_USE_WAYLAND}>
)

target_link_libraries(freesbee-media PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    FreesbeeUI::FreesbeeUI
    media_core
)

if(FREESBEE_USE_MPV)
    target_link_libraries(freesbee-media PRIVATE PkgConfig::MPV Qt6::OpenGL)
endif()

if(FREESBEE_USE_QT_MULTIMEDIA)
    target_link_libraries(freesbee-media PRIVATE Qt6::Multimedia)
endif()


add_subdirectory(translations)

# ---------------------------------------------------------------- Install
install(TARGETS freesbee-media RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES freesbee-media.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES assets/icons/freesbee-media.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/docs/help/
        DESTINATION ${CMAKE_INSTALL_DATADIR}/freesbee/help)
