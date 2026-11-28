cmake_minimum_required(VERSION 3.22)
project(systalia_glass_engine LANGUAGES C CXX)

include(GNUInstallDirs)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# Mantém compatibilidade com invocações que passam -DSGE_ENABLE_WAYLIB_BACKEND=ON no cache;
# a bifurcação OFF foi removida definitivamente na consolidação arquitetural (ARQ-03).
if(DEFINED SGE_ENABLE_WAYLIB_BACKEND AND NOT SGE_ENABLE_WAYLIB_BACKEND)
    message(FATAL_ERROR "SGE_ENABLE_WAYLIB_BACKEND=OFF não é mais suportado; Waylib é o backend único oficial.")
endif()
set(SGE_ENABLE_WAYLIB_BACKEND ON CACHE BOOL "Backend Waylib/wlroots (único oficial)" FORCE)

include(cmake/Dependencies.cmake)

add_compile_options("$<$<COMPILE_LANGUAGE:CXX>:-Wall;-Wextra;-Werror>")
add_link_options(-Wl,--disable-new-dtags)

include(cmake/SgeTokens.cmake)
include(cmake/SgeShaders.cmake)
include(cmake/SgeGraphicsV2.cmake)
include(cmake/SgeWaylib.cmake)
include(cmake/SgeCompositorWaylib.cmake)
include(cmake/SgeShellValo.cmake)
include(cmake/SgeInstall.cmake)

enable_testing()
add_subdirectory(tests)

include(cmake/SgeTools.cmake)
