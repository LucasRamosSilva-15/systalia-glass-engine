# Biblioteca estática do compositor Waylib/wlroots e serviços de sistema desacoplados
add_library(sge_compositor_waylib STATIC
    src/compositor/waylib/WaylibCompositorAdapter.hpp
    src/compositor/waylib/WaylibCompositorAdapter.cpp
    src/compositor/waylib/WaylibOutputAdapter.hpp
    src/compositor/waylib/WaylibOutputAdapter.cpp
    src/compositor/waylib/WaylibSurfaceAdapter.hpp
    src/compositor/waylib/WaylibSurfaceAdapter.cpp
    src/compositor/waylib/WaylibWindowController.hpp
    src/compositor/waylib/WaylibWindowController.cpp
    src/services/system/SystemTelemetryService.hpp
    src/services/system/SystemTelemetryService.cpp
    src/services/applications/ProcessLauncherService.hpp
    src/services/applications/ProcessLauncherService.cpp
    src/services/applications/AppRegistryService.hpp
    src/services/applications/AppRegistryService.cpp
    src/services/notifications/NotificationServer.hpp
    src/services/notifications/NotificationServer.cpp
    src/services/system/SystemControlService.hpp
    src/services/system/SystemControlService.cpp
    src/services/windows/WorkspaceManagerService.hpp
    src/services/windows/WorkspaceManagerService.cpp
    src/services/windows/LiquidTilingService.hpp
    src/services/windows/LiquidTilingService.cpp
    src/services/input/InputDeviceManager.hpp
    src/services/input/InputDeviceManager.cpp
    src/services/session/LogindSessionService.hpp
    src/services/session/LogindSessionService.cpp
)

add_dependencies(sge_compositor_waylib sge_tokens)

target_include_directories(sge_compositor_waylib PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/src/compositor/waylib
    ${CMAKE_CURRENT_SOURCE_DIR}/src/services/applications
    ${CMAKE_CURRENT_SOURCE_DIR}/src/services/input
    ${CMAKE_CURRENT_SOURCE_DIR}/src/services/session
    ${CMAKE_CURRENT_SOURCE_DIR}/src/services/windows
    ${CMAKE_CURRENT_SOURCE_DIR}/src/services/notifications
    ${CMAKE_CURRENT_SOURCE_DIR}/src/services/system
    ${CMAKE_CURRENT_SOURCE_DIR}/src/theme/tokens
)

target_compile_definitions(sge_compositor_waylib PUBLIC
    SGE_HAS_WAYLIB_BACKEND=1
    WLR_USE_UNSTABLE=1
)

target_link_libraries(sge_compositor_waylib
    PUBLIC
        sge_graphics_v2
        Sge::WaylibServer
        Qt6::Core
        Qt6::Gui
        Qt6::Qml
        Qt6::Quick
        Qt6::DBus
        PkgConfig::WAYLAND_SERVER
)

if(TARGET PkgConfig::LIBUDEV)
    target_compile_definitions(sge_compositor_waylib PUBLIC SGE_HAVE_LIBUDEV=1)
    target_link_libraries(sge_compositor_waylib PUBLIC PkgConfig::LIBUDEV)
endif()
if(TARGET PkgConfig::LIBINPUT)
    target_compile_definitions(sge_compositor_waylib PUBLIC SGE_HAVE_LIBINPUT=1)
    target_link_libraries(sge_compositor_waylib PUBLIC PkgConfig::LIBINPUT)
endif()
if(TARGET PkgConfig::XCB)
    target_compile_definitions(sge_compositor_waylib PUBLIC SGE_HAVE_XCB=1)
    target_link_libraries(sge_compositor_waylib PUBLIC PkgConfig::XCB)
endif()
