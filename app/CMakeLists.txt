# SPDX-License-Identifier: GPL-3.0-or-later
find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Qml Quick)
find_package(Qt6 COMPONENTS WaylandClient)
find_package(PkgConfig REQUIRED)

qt_standard_project_setup()

# The app logic, shared by the keyboard and its tests.
add_library(driftwood-keyboard-core STATIC
    src/controller.cpp src/controller.h
    src/localsink.cpp src/localsink.h
    src/textsink.h
    src/keys.h)
target_include_directories(driftwood-keyboard-core PUBLIC src)
target_link_libraries(driftwood-keyboard-core PUBLIC driftwood-engine Qt6::Core)

qt_add_executable(driftwood-keyboard src/main.cpp src/panel.cpp src/panel.h)
target_link_libraries(driftwood-keyboard PRIVATE driftwood-keyboard-core Qt6::Gui Qt6::Qml Qt6::Quick)
target_compile_definitions(driftwood-keyboard PRIVATE
    DRIFTWOOD_VERSION="${PROJECT_VERSION}"
    DRIFTWOOD_BUILD_DICTIONARIES="${CMAKE_BINARY_DIR}/dictionaries")

qt_add_qml_module(driftwood-keyboard
    URI DriftWood
    VERSION 1.0
    RESOURCE_PREFIX /qt/qml
    QML_FILES qml/Main.qml qml/Keyboard.qml qml/Theme.qml qml/layouts.js qml/icons.js)

# The real keyboard needs QtWayland's private API (Qt 6.5 or newer) to give
# the window KWin's input panel role.
set(DRIFTWOOD_HAVE_PANEL OFF)
if(TARGET Qt6::WaylandClient AND Qt6_VERSION VERSION_GREATER_EQUAL 6.5)
    find_package(Qt6 REQUIRED COMPONENTS GuiPrivate WaylandClientPrivate)
    pkg_check_modules(WAYLAND_PROTOCOLS REQUIRED wayland-protocols)
    pkg_check_modules(XKBCOMMON REQUIRED IMPORTED_TARGET xkbcommon)
    pkg_get_variable(WAYLAND_PROTOCOLS_DIR wayland-protocols pkgdatadir)
    # KWin's fake-input, for terminal mode's modifier and special keys.
    find_package(PlasmaWaylandProtocols REQUIRED)
    set(DRIFTWOOD_HAVE_PANEL ON)
endif()

if(DRIFTWOOD_HAVE_PANEL)
    target_sources(driftwood-keyboard PRIVATE
        src/imsink.cpp src/imsink.h
        src/wayland/inputmethod.cpp src/wayland/inputmethod.h
        src/wayland/inputpanel.cpp src/wayland/inputpanel.h)
    if(Qt6_VERSION VERSION_GREATER_EQUAL 6.8)
        set(private_code PRIVATE_CODE)
    endif()
    qt6_generate_wayland_protocol_client_sources(driftwood-keyboard ${private_code} NO_INCLUDE_CORE_ONLY
        FILES ${WAYLAND_PROTOCOLS_DIR}/unstable/input-method/input-method-unstable-v1.xml
              ${WAYLAND_PROTOCOLS_DIR}/unstable/text-input/text-input-unstable-v1.xml
              ${PLASMA_WAYLAND_PROTOCOLS_DIR}/fake-input.xml)
    target_link_libraries(driftwood-keyboard PRIVATE
        Qt6::WaylandClient Qt6::WaylandClientPrivate Qt6::GuiPrivate PkgConfig::XKBCOMMON)
    target_compile_definitions(driftwood-keyboard PRIVATE DRIFTWOOD_HAVE_PANEL=1)
else()
    message(WARNING "Building DriftWood without the Wayland input panel (needs Qt 6.5+ with QtWayland): --preview only.")
    target_compile_definitions(driftwood-keyboard PRIVATE DRIFTWOOD_HAVE_PANEL=0)
endif()

install(TARGETS driftwood-keyboard RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES data/io.github.aurora_stfm.DriftWood.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)

if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    add_executable(controller_test tests/controller_test.cpp)
    target_link_libraries(controller_test PRIVATE driftwood-keyboard-core Qt6::Test)
    target_compile_definitions(controller_test PRIVATE
        DRIFTWOOD_BUILD_DICTIONARIES="${CMAKE_BINARY_DIR}/dictionaries")
    add_dependencies(controller_test dictionaries)
    add_test(NAME controller_test COMMAND controller_test)
endif()
