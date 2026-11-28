cmake_minimum_required(VERSION 3.30)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_SCAN_FOR_MODULES true)

set(CMAKE_EXPORT_COMPILE_COMMANDS true)

project(MiniGame LANGUAGES CXX)


find_package(Vulkan REQUIRED)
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

# ----- Game -----
add_executable(Game)

target_link_libraries(Game PRIVATE glfw Vulkan::Vulkan imgui_module)

target_sources(Game PRIVATE
    FILE_SET CXX_MODULES
    FILES
        Renderer.ixx)

target_sources(Game
    PRIVATE
        VulkanGame.cpp
        tiny_obj_loader.h
        stb_image.h)
