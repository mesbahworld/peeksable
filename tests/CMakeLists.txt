find_package(Qt6 REQUIRED COMPONENTS Test)

qt_add_executable(test_previewstore test_previewstore.cpp ../src/previewstore.cpp ../src/previewstore.h)
target_include_directories(test_previewstore PRIVATE ../src)
target_link_libraries(test_previewstore PRIVATE Qt6::Gui Qt6::Qml Qt6::Test)
add_test(NAME previewstore COMMAND test_previewstore)

# Pointer simulator for the nested-session test; only built where KDE's protocols are installed.
find_file(FAKE_INPUT_XML fake-input.xml PATHS /usr/share/plasma-wayland-protocols)
if(FAKE_INPUT_XML)
    add_executable(fakepointer nested/fakepointer.c)
    add_wayland_client(fakepointer ${FAKE_INPUT_XML})
endif()
