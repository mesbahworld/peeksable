cmake_minimum_required(VERSION 3.22)
project(peeksable VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

include(GNUInstallDirs)
find_package(Qt6 6.6 REQUIRED COMPONENTS Core DBus Gui Qml Quick Widgets)
find_package(PkgConfig REQUIRED)
pkg_check_modules(WaylandClient REQUIRED IMPORTED_TARGET wayland-client)
pkg_get_variable(WAYLAND_PROTOCOLS_DIR wayland-protocols pkgdatadir)
find_program(WAYLAND_SCANNER wayland-scanner REQUIRED)
qt_standard_project_setup(REQUIRES 6.6)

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
    SOURCES
        src/previewstore.h src/previewstore.cpp
        src/dragtracker.h src/dragtracker.cpp
        src/remote.h src/remote.cpp
    QML_FILES
        src/qml/Main.qml
        src/qml/Preview.qml
        src/qml/Picker.qml
        src/qml/IconButton.qml
)
foreach(file Main Preview Picker IconButton)
    set_source_files_properties(src/qml/${file}.qml PROPERTIES QT_RESOURCE_ALIAS ${file}.qml)
endforeach()
target_include_directories(peeksable PRIVATE src)
target_compile_definitions(peeksable PRIVATE PEEKSABLE_VERSION="${PROJECT_VERSION}")
target_link_libraries(peeksable PRIVATE Qt6::Core Qt6::DBus Qt6::Gui Qt6::Qml Qt6::Quick Qt6::Widgets)
add_wayland_client(peeksable
    ${WAYLAND_PROTOCOLS_DIR}/unstable/relative-pointer/relative-pointer-unstable-v1.xml)

install(TARGETS peeksable RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES data/io.github.mesbahworld.peeksable.desktop
    DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES data/io.github.mesbahworld.peeksable.svg
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)

include(CTest)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
