# Motor óptico VALO Glass V2 desacoplado (zero dependências de Wayland/Waylib/DBus)
add_library(sge_graphics_v2 STATIC
    src/graphics/shared/ValoStd140Matrix.hpp
    src/graphics/shared/SystaliaClientClip.hpp
    src/graphics/v2/core/SystaliaSurfacePropsV2.hpp
    src/graphics/v2/core/ValoOpticalContext.hpp
    src/graphics/v2/core/ValoOpticalContext.cpp
    src/graphics/v2/core/ValoGraphicsV2Registration.cpp
    src/graphics/v2/geometry/ValoGeometryEngineV2.hpp
    src/graphics/v2/geometry/ValoGeometryEngineV2.cpp
    src/graphics/v2/geometry/ValoOrganicTransform.hpp
    src/graphics/v2/geometry/ValoOrganicTransform.cpp
    src/graphics/v2/blur/ValoBlurPipelineV2.hpp
    src/graphics/v2/blur/ValoBlurPipelineV2.cpp
    src/graphics/v2/blur/ValoGpuBlurPipelineV2.hpp
    src/graphics/v2/blur/ValoGpuBlurPipelineV2.cpp
    src/graphics/v2/backdrop/ValoBackdropProviderV2.hpp
    src/graphics/v2/backdrop/ValoBackdropProviderV2.cpp
    src/graphics/v2/materials/ValoGlassMaterialV2.hpp
    src/graphics/v2/materials/ValoGlassMaterialV2.cpp
    src/graphics/v2/materials/ValoGlassItemV2.hpp
    src/graphics/v2/materials/ValoGlassItemV2.cpp
    src/graphics/v2/shadows/ValoShadowItemV2.hpp
    src/graphics/v2/shadows/ValoShadowItemV2.cpp
)

add_dependencies(sge_graphics_v2 sge_tokens sge_shaders)

target_include_directories(sge_graphics_v2 PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src/graphics/shared
    ${CMAKE_CURRENT_SOURCE_DIR}/src/graphics/v2/core
    ${CMAKE_CURRENT_SOURCE_DIR}/src/graphics/v2/geometry
    ${CMAKE_CURRENT_SOURCE_DIR}/src/graphics/v2/materials
    ${CMAKE_CURRENT_SOURCE_DIR}/src/graphics/v2/backdrop
    ${CMAKE_CURRENT_SOURCE_DIR}/src/graphics/v2/blur
    ${CMAKE_CURRENT_SOURCE_DIR}/src/graphics/v2/shadows
    ${CMAKE_CURRENT_SOURCE_DIR}/src/theme/tokens
)

target_link_libraries(sge_graphics_v2
    PUBLIC
        Qt6::Core
        Qt6::Gui
        Qt6::Quick
        sge_shaders
    PRIVATE
        Qt6::GuiPrivate
        Vulkan::Vulkan
)
