# Executável principal único `systalia` e regras de instalação para sessão Wayland / SDDM
qt_add_executable(systalia
    src/app/main.cpp
)

target_link_libraries(systalia PRIVATE
    sge_compositor_waylib
    sge_shell_valo
    Qt6::QuickControls2
)

target_compile_definitions(systalia PRIVATE
    SGE_WAYLIB_QML_IMPORT_PATH="${SGE_WAYLIB_QML_IMPORT_PATH}"
    SGE_DATA_INSTALL_DIR="${CMAKE_INSTALL_FULL_DATADIR}/systalia"
)

# Shared Qt loads QML plugins at runtime; static builds still need import scanning.
get_target_property(qt_core_type Qt6::Core TYPE)
if(qt_core_type STREQUAL "SHARED_LIBRARY")
    set_property(TARGET systalia PROPERTY QT_QML_MODULE_NO_IMPORT_SCAN TRUE)
endif()

configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/data/systalia-session.in"
    "${CMAKE_CURRENT_BINARY_DIR}/data/systalia-session"
    @ONLY
)

configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/data/systalia.desktop.in"
    "${CMAKE_CURRENT_BINARY_DIR}/data/systalia.desktop"
    @ONLY
)

install(TARGETS systalia
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

install(PROGRAMS "${CMAKE_CURRENT_BINARY_DIR}/data/systalia-session"
    DESTINATION ${CMAKE_INSTALL_BINDIR}
    PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE
                GROUP_READ GROUP_EXECUTE
                WORLD_READ WORLD_EXECUTE
)

install(FILES "${CMAKE_CURRENT_BINARY_DIR}/data/systalia.desktop"
    DESTINATION ${CMAKE_INSTALL_DATADIR}/wayland-sessions
)
