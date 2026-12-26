find_package(Qt6 REQUIRED COMPONENTS Test)

function(add_unit_test name)
    list(TRANSFORM ARGN PREPEND ../src/ OUTPUT_VARIABLE sources)
    qt_add_executable(test_${name} test_${name}.cpp ${sources})
    target_include_directories(test_${name} PRIVATE ../src)
    target_link_libraries(test_${name} PRIVATE Qt6::Gui Qt6::Qml Qt6::Test)
    add_test(NAME ${name} COMMAND test_${name})
endfunction()

add_unit_test(arranger arranger.h arranger.cpp)
add_unit_test(previewstore arranger.h arranger.cpp previewstore.h previewstore.cpp)
add_unit_test(settings settings.h settings.cpp)

# Pointer and keyboard simulator for the nested-session test; only built where KDE's protocols are installed.
find_file(FAKE_INPUT_XML fake-input.xml PATHS /usr/share/plasma-wayland-protocols)
if(FAKE_INPUT_XML)
    add_executable(fakeinput nested/fakeinput.c)
    add_wayland_client(fakeinput ${FAKE_INPUT_XML})
endif()
