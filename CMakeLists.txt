cmake_minimum_required(VERSION 3.22)
project(peeksable VERSION 0.2.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

include(GNUInstallDirs)
find_package(Qt6 6.7 REQUIRED COMPONENTS Core DBus Gui Qml Quick Widgets)
find_package(KF6GlobalAccel REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(WaylandClient REQUIRED IMPORTED_TARGET wayland-client)
pkg_get_variable(WAYLAND_PROTOCOLS_DIR wayland-protocols pkgdatadir)
find_program(WAYLAND_SCANNER wayland-scanner REQUIRED)
qt_standard_project_setup(REQUIRES 6.7)
if(QT_KNOWN_POLICY_QTP0004)
    qt_policy(SET QTP0004 OLD) # the QML files are listed one by one
endif()

# Generates client bindings for a Wayland protocol XML file and adds them to a target.
function(add_wayland_client target xml)
    get_filename_component(name ${xml} NAME_WE)
    set(base ${CMAKE_CURRENT_BINARY_DIR}/${name})
    add_custom_command(OUTPUT ${base}-client.h ${base}.c
        COMMAND ${WAYLAND_SCANNER} client-header ${xml} ${base}-client.h
        COMMAND ${WAYLAND_SCANNER} private-code ${xml} ${base}.c
        DEPENDS ${xml} VERBATIM)
    target_sources(${target} PRIVATE ${base}-client.h ${base}.c)
    target_include_directories(${target} PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
    target_link_libraries(${target} PRIVATE PkgConfig::WaylandClient)
endfunction()

qt_add_executable(peeksable src/main.cpp src/tray.h src/tray.cpp)
qt_add_qml_module(peeksable
    URI Peeksable
    VERSION 1.0
    # Compiled QML uses private Qt interfaces: the program would stop working with the next Qt release,
    # and a package would keep the system from updating to it.
    NO_CACHEGEN
    SOURCES
        src/arranger.h src/arranger.cpp
        src/desktop.h src/desktop.cpp
        src/dragtracker.h src/dragtracker.cpp
        src/globalshortcut.h src/globalshortcut.cpp
        src/previewstore.h src/previewstore.cpp
        src/remote.h src/remote.cpp
        src/settings.h src/settings.cpp
    QML_FILES
        src/qml/Main.qml
        src/qml/Preview.qml
        src/qml/MainWindow.qml
        src/qml/Splash.qml
        src/qml/Logo.qml
        src/qml/IconButton.qml
)
foreach(file Main MainWindow Preview Splash Logo IconButton)
    set_source_files_properties(src/qml/${file}.qml PROPERTIES QT_RESOURCE_ALIAS ${file}.qml)
endforeach()
target_include_directories(peeksable PRIVATE src)
target_compile_definitions(peeksable PRIVATE PEEKSABLE_VERSION="${PROJECT_VERSION}")
target_link_libraries(peeksable PRIVATE Qt6::Core Qt6::DBus Qt6::Gui Qt6::Qml Qt6::Quick Qt6::Widgets KF6::GlobalAccel)
add_wayland_client(peeksable
    ${WAYLAND_PROTOCOLS_DIR}/unstable/relative-pointer/relative-pointer-unstable-v1.xml)

install(TARGETS peeksable RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES data/io.github.mesbahworld.peeksable.desktop
    DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES data/io.github.mesbahworld.peeksable.svg data/io.github.mesbahworld.peeksable-symbolic.svg
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)

install(FILES LICENSE.md DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/peeksable)

include(CTest)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

# Used by tools/build-rpm.sh. Libraries are found automatically; QML modules have to be named.
set(CPACK_PACKAGE_NAME peeksable)
set(CPACK_PACKAGE_VENDOR "Peeksable")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Floating live previews of running windows for KDE Plasma")
set(CPACK_RPM_PACKAGE_LICENSE "PolyForm-Noncommercial-1.0.0")
set(CPACK_RPM_FILE_NAME RPM-DEFAULT)
set(CPACK_RPM_PACKAGE_RELEASE_DIST ON)
set(CPACK_RPM_PACKAGE_REQUIRES "layer-shell-qt, kpipewire, plasma-workspace, kf6-kirigami, kf6-qqc2-desktop-style")
set(CPACK_STRIP_FILES ON)
set(CPACK_RPM_EXCLUDE_FROM_AUTO_FILELIST_ADDITION
    /usr/share/applications /usr/share/licenses /usr/share/icons /usr/share/icons/hicolor
    /usr/share/icons/hicolor/scalable /usr/share/icons/hicolor/scalable/apps)
include(CPack)
