cmake_minimum_required(VERSION 4.5)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_SCAN_FOR_MODULES true)
set(CMAKE_CXX_MODULE_STD ON)

set(CMAKE_EXPORT_COMPILE_COMMANDS true)

project(MiniGame LANGUAGES CXX)

find_package(Vulkan REQUIRED COMPONENTS glslc)

# manually create module target if it was not previously provided
if( NOT TARGET Vulkan::HppModule )
    add_library( Vulkan-HppModule OBJECT )
    add_library( Vulkan::HppModule ALIAS Vulkan-HppModule )
    target_sources( Vulkan-HppModule PUBLIC
        FILE_SET CXX_MODULES
        BASE_DIRS ${Vulkan_INCLUDE_DIR}
        FILES
            ${Vulkan_INCLUDE_DIR}/vulkan/vulkan.cppm
            ${Vulkan_INCLUDE_DIR}/vulkan/vulkan_video.cppm)
    target_compile_features( Vulkan-HppModule PUBLIC cxx_std_23 )
    set_target_properties( Vulkan-HppModule PROPERTIES CXX_MODULE_STD ON )
    target_include_directories( Vulkan-HppModule PUBLIC ${Vulkan_INCLUDE_DIR} )

    target_compile_definitions(Vulkan-HppModule PUBLIC 
        VULKAN_HPP_NO_STRUCT_CONSTRUCTORS
        VULKAN_HPP_HANDLE_ERROR_OUT_OF_DATE_AS_SUCCESS
        VULKAN_HPP_CXX_MODULE_EXPERIMENTAL_WARNING
    )
endif()

find_package(glfw3 REQUIRED)

# ----- ImGui as C++20 modules (import imgui; import imgui_impl_glfw; import imgui_impl_vulkan;) -----
# Module bindings come from the imgui-module submodule, the ImGui sources from the imgui submodule.
# Both must be on the same ImGui version!
add_library(imgui_module)
target_include_directories(imgui_module PRIVATE
    imgui/
    imgui/backends/)
target_sources(imgui_module
    PUBLIC
        FILE_SET CXX_MODULES
        BASE_DIRS imgui-module/generated
        FILES
            imgui-module/generated/imgui.cppm
            imgui-module/generated/backends/imgui_impl_glfw.cppm
            imgui-module/generated/backends/imgui_impl_vulkan.cppm
    PRIVATE
        imgui/imgui.cpp
        imgui/imgui_demo.cpp
        imgui/imgui_draw.cpp
        imgui/imgui_tables.cpp
        imgui/imgui_widgets.cpp
        imgui/backends/imgui_impl_glfw.cpp
        imgui/backends/imgui_impl_vulkan.cpp)
target_compile_definitions(imgui_module PRIVATE IMGUI_DISABLE_OBSOLETE_FUNCTIONS)
target_link_libraries(imgui_module PUBLIC glfw Vulkan::Vulkan)

# ----- Third-party libraries as C++20 modules (import glfw; import glm; import glm.hash; import stb_image; import tinyobj;) -----
add_library(third_party_modules)
target_sources(third_party_modules
    PUBLIC
        FILE_SET CXX_MODULES
        FILES
            modules/glfw.cppm
            modules/stb_image.cppm
            modules/tinyobj.cppm
    PUBLIC
        FILE_SET glm_module TYPE CXX_MODULES
        BASE_DIRS ${Vulkan_INCLUDE_DIR}
        FILES
            ${Vulkan_INCLUDE_DIR}/glm/glm.cppm
)
target_include_directories(third_party_modules PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
# glm's config macros must be identical everywhere glm headers are parsed
target_compile_definitions(third_party_modules PUBLIC
    GLM_FORCE_RADIANS
    GLM_FORCE_DEPTH_ZERO_TO_ONE
)
target_compile_definitions(third_party_modules PRIVATE
    GLM_ENABLE_EXPERIMENTAL
    GLM_GTC_INLINE_NAMESPACE
    GLM_EXT_INLINE_NAMESPACE
)
target_link_libraries(third_party_modules PUBLIC glfw Vulkan::Vulkan)

# ----- Game -----
add_executable(Game)

target_link_libraries(Game PRIVATE
    glfw
    Vulkan::Vulkan
    imgui_module
    Vulkan::HppModule
    third_party_modules
)

target_sources(Game PRIVATE
    FILE_SET CXX_MODULES
    FILES
        Renderer.ixx)

target_sources(Game
    PRIVATE
        VulkanGame.cpp)

if(MINGW)
    target_link_options(Game PRIVATE -static)
endif()

# ----- Runtime assets: compiled into / copied next to Game.exe, so the build folder is runnable on its own -----
include(cmake/Shaders.cmake)

# Shaders: shaders/<file> -> <build>/shaders/<file>.spv
add_shaders(Game
    shaders/shader.vert
    shaders/shader.frag)

set(GAME_RUNTIME_FILES)

# Models and textures: copied 1:1 (CONFIGURE_DEPENDS picks up newly added files on the next build)
file(GLOB_RECURSE ASSET_FILES CONFIGURE_DEPENDS
    RELATIVE ${CMAKE_CURRENT_SOURCE_DIR}
    models/*
    textures/*)
foreach(asset IN LISTS ASSET_FILES)
    set(dst ${CMAKE_CURRENT_BINARY_DIR}/${asset})
    get_filename_component(dst_dir ${dst} DIRECTORY)
    add_custom_command(
        OUTPUT ${dst}
        COMMAND ${CMAKE_COMMAND} -E make_directory ${dst_dir}
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_CURRENT_SOURCE_DIR}/${asset} ${dst}
        DEPENDS ${asset}
        COMMENT "Copying ${asset}")
    list(APPEND GAME_RUNTIME_FILES ${dst})
endforeach()

add_custom_target(GameAssets DEPENDS ${GAME_RUNTIME_FILES})
add_dependencies(Game GameAssets)
