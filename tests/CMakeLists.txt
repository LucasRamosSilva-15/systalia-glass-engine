find_package(Qt6 REQUIRED COMPONENTS Test)

# Suíte de testes consolidada sem dependências legadas (sge_core / sge_drm_poc / QtWaylandCompositor)

function(sge_add_v2_test target source layer)
    qt_add_executable(${target} ${source})
    target_link_libraries(${target} PRIVATE
        Qt6::Core
        Qt6::Gui
        Qt6::Quick
        Qt6::Test
        sge_compositor_waylib
        sge_shell_valo
    )
    add_test(NAME ${target} COMMAND ${target})
    set_tests_properties(${target} PROPERTIES
        LABELS "${layer}"
        TIMEOUT 45
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    )
endfunction()

# Testes gráficos V2 puros e layout std140
sge_add_v2_test(tst_systalia_engine graphics/tst_SystaliaEngine.cpp unit)
sge_add_v2_test(tst_item_geometry graphics/tst_ItemGeometry.cpp unit)

qt_add_executable(tst_sdf_geometry graphics/tst_SdfGeometry.cpp)
target_link_libraries(tst_sdf_geometry PRIVATE Qt6::Core Qt6::Gui Qt6::Test)
add_test(NAME tst_sdf_geometry COMMAND tst_sdf_geometry)
set_tests_properties(tst_sdf_geometry PROPERTIES LABELS "unit" TIMEOUT 45 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

sge_add_v2_test(tst_backdrop_binding graphics/tst_BackdropBinding.cpp unit)

qt_add_executable(tst_optical_physics graphics/tst_OpticalPhysics.cpp)
target_link_libraries(tst_optical_physics PRIVATE Qt6::Core Qt6::Gui Qt6::Test)
add_test(NAME tst_optical_physics COMMAND tst_optical_physics)
set_tests_properties(tst_optical_physics PROPERTIES LABELS "unit" TIMEOUT 45 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

sge_add_v2_test(tst_unified_composition graphics/tst_UnifiedComposition.cpp unit)

# Testes unitários do motor gráfico V2
sge_add_v2_test(tst_sdf_geometry_math unit/tst_SdfGeometryMath.cpp unit)
target_compile_definitions(tst_sdf_geometry_math PRIVATE SGE_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
sge_add_v2_test(tst_memory_alignment unit/tst_MemoryAlignment.cpp unit)
sge_add_v2_test(tst_valo_theme unit/tst_ValoTheme.cpp unit)
sge_add_v2_test(tst_valo_glass unit/tst_ValoGlass.cpp unit)
sge_add_v2_test(tst_sdf_geometry_math_v2 unit/tst_SdfGeometryMathV2.cpp unit)
sge_add_v2_test(tst_surface_props_alignment_v2 unit/tst_SurfacePropsAlignmentV2.cpp unit)
sge_add_v2_test(tst_valo_organic_transform_v2 unit/tst_ValoOrganicTransformV2.cpp unit)
sge_add_v2_test(tst_valo_glass_shader_v2 unit/tst_ValoGlassShaderV2.cpp unit)
sge_add_v2_test(tst_valo_glass_rendering_v2 unit/tst_ValoGlassRenderingV2.cpp unit)
sge_add_v2_test(tst_valo_backdrop_blur_v2 unit/tst_ValoBackdropBlurV2.cpp unit)
sge_add_v2_test(tst_valo_refraction_optics_v2 unit/tst_ValoRefractionOpticsV2.cpp unit)
sge_add_v2_test(tst_valo_gpu_blur_pipeline_v2 unit/tst_ValoGpuBlurPipelineV2.cpp unit)
target_link_libraries(tst_valo_gpu_blur_pipeline_v2 PRIVATE Qt6::GuiPrivate)
sge_add_v2_test(tst_valo_dock_v2 unit/tst_ValoDockV2.cpp unit)
sge_add_v2_test(tst_valo_shell_v2 unit/tst_ValoShellV2.cpp unit)
sge_add_v2_test(tst_valo_optical_contract_v2 unit/tst_ValoOpticalContractV2.cpp unit)
set_tests_properties(tst_valo_optical_contract_v2 PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=rhi;QSG_RHI_BACKEND=opengl"
)

# Testes unitários e de integração de serviços desacoplados
sge_add_v2_test(tst_linux_parsers unit/tst_LinuxParsers.cpp unit)
sge_add_v2_test(tst_task_switcher unit/tst_TaskSwitcher.cpp unit)
sge_add_v2_test(tst_resource_leak_audit unit/tst_ResourceLeakAudit.cpp unit)
sge_add_v2_test(tst_workspace_manager unit/tst_WorkspaceManager.cpp unit)
sge_add_v2_test(tst_liquid_tiling unit/tst_LiquidTiling.cpp unit)
sge_add_v2_test(tst_phase4_audit unit/tst_Phase4Audit.cpp unit)

sge_add_v2_test(tst_input_hardware_backend unit/tst_InputHardwareBackend.cpp unit)
if(TARGET PkgConfig::LIBINPUT)
    target_link_libraries(tst_input_hardware_backend PRIVATE PkgConfig::LIBINPUT)
endif()
if(TARGET PkgConfig::LIBUDEV)
    target_link_libraries(tst_input_hardware_backend PRIVATE PkgConfig::LIBUDEV)
endif()

sge_add_v2_test(tst_logind_integration unit/tst_LogindIntegration.cpp unit)
target_compile_definitions(tst_logind_integration PRIVATE
    SGE_SOURCE_DIR="${PROJECT_SOURCE_DIR}"
    SGE_BINARY_DIR="${PROJECT_BINARY_DIR}"
)
target_link_libraries(tst_logind_integration PRIVATE Qt6::DBus)

sge_add_v2_test(tst_telemetry unit/tst_Telemetry.cpp integration)
sge_add_v2_test(tst_process_launcher unit/tst_ProcessLauncher.cpp integration)
sge_add_v2_test(tst_app_registry unit/tst_AppRegistry.cpp integration)
sge_add_v2_test(tst_app_model_filtering integration/tst_AppModelFiltering.cpp integration)

qt_add_executable(tst_notification_server unit/tst_NotificationServer.cpp)
target_link_libraries(tst_notification_server PRIVATE
    Qt6::Core
    Qt6::DBus
    Qt6::Test
    sge_compositor_waylib
)
find_program(DBUS_RUN_SESSION_EXECUTABLE dbus-run-session)
if(DBUS_RUN_SESSION_EXECUTABLE)
    add_test(NAME tst_notification_server
        COMMAND "${DBUS_RUN_SESSION_EXECUTABLE}" -- $<TARGET_FILE:tst_notification_server>)
else()
    add_test(NAME tst_notification_server COMMAND tst_notification_server)
endif()
set_tests_properties(tst_notification_server PROPERTIES
    LABELS "integration"
    TIMEOUT 45
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
)

find_package(Python3 COMPONENTS Interpreter REQUIRED)
add_test(NAME tst_evidence_cleanup
    COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/unit/tst_EvidenceCleanup.py"
)
set_tests_properties(tst_evidence_cleanup PROPERTIES LABELS "unit")

add_test(NAME tst_tty3_homolog_scripts
    COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/unit/tst_Tty3HomologScripts.py"
)
set_tests_properties(tst_tty3_homolog_scripts PROPERTIES LABELS "unit")

# Suíte Waylib/wlroots oficial modularizada (unit, integration e e2e Wayland/XWayland)
qt_add_executable(tst_waylib_test_client compositor/tst_WaylibTestClient.cpp)
target_link_libraries(tst_waylib_test_client PRIVATE Qt6::Gui)

function(sge_add_waylib_test target source labels timeout_sec)
    qt_add_executable(${target} ${source} compositor/WaylibTestHarness.hpp)
    target_link_libraries(${target} PRIVATE
        sge_compositor_waylib
        sge_shell_valo
        Qt6::Test
    )
    target_compile_definitions(${target} PRIVATE
        SGE_WAYLIB_QML_IMPORT_PATH="${SGE_WAYLIB_QML_IMPORT_PATH}"
    )
    add_dependencies(${target} tst_waylib_test_client systalia)
    add_test(NAME ${target} COMMAND ${target})
    set_tests_properties(${target} PROPERTIES
        LABELS "${labels}"
        TIMEOUT ${timeout_sec}
    )
endfunction()

sge_add_waylib_test(tst_waylib_compositor_unit compositor/tst_WaylibCompositorUnit.cpp "unit" 30)
sge_add_waylib_test(tst_waylib_shell_integration compositor/tst_WaylibShellIntegration.cpp "integration" 45)
sge_add_waylib_test(tst_waylib_wayland_e2e compositor/tst_WaylibWaylandE2E.cpp "e2e" 60)
sge_add_waylib_test(tst_waylib_xwayland_e2e compositor/tst_WaylibXWaylandE2E.cpp "e2e" 60)

add_custom_target(unit_tests DEPENDS
    tst_systalia_engine
    tst_item_geometry
    tst_sdf_geometry
    tst_backdrop_binding
    tst_optical_physics
    tst_unified_composition
    tst_sdf_geometry_math
    tst_memory_alignment
    tst_valo_theme
    tst_valo_glass
    tst_sdf_geometry_math_v2
    tst_surface_props_alignment_v2
    tst_valo_organic_transform_v2
    tst_valo_glass_shader_v2
    tst_valo_glass_rendering_v2
    tst_valo_backdrop_blur_v2
    tst_valo_refraction_optics_v2
    tst_valo_gpu_blur_pipeline_v2
    tst_valo_dock_v2
    tst_valo_shell_v2
    tst_valo_optical_contract_v2
    tst_linux_parsers
    tst_task_switcher
    tst_resource_leak_audit
    tst_workspace_manager
    tst_liquid_tiling
    tst_phase4_audit
    tst_input_hardware_backend
    tst_logind_integration
    tst_waylib_compositor_unit
)

add_custom_target(integration_tests DEPENDS
    tst_telemetry
    tst_process_launcher
    tst_app_registry
    tst_app_model_filtering
    tst_notification_server
    tst_waylib_shell_integration
    tst_waylib_wayland_e2e
    tst_waylib_xwayland_e2e
)
