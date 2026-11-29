include_guard(GLOBAL)

# add_shaders(<target> <shader>...)
#
# Compiles GLSL shaders with glslc into <build>/shaders/<file>.spv (e.g. shader.vert -> shader.vert.spv)
# and makes <target> depend on them.
# - Incremental: a shader is only recompiled when it, or a file it #includes, changes (via glslc depfile).
# - #include paths are resolved relative to the shader's own directory.
# - Requires find_package(Vulkan COMPONENTS glslc) beforehand.
function(add_shaders TARGET_NAME)
    if(NOT ARGN)
        message(FATAL_ERROR "add_shaders(${TARGET_NAME}): no shader files given")
    endif()
    if(NOT TARGET Vulkan::glslc)
        message(FATAL_ERROR "add_shaders(${TARGET_NAME}): Vulkan::glslc not found, call find_package(Vulkan COMPONENTS glslc) first")
    endif()

    set(out_dir ${CMAKE_CURRENT_BINARY_DIR}/shaders)
    set(spv_files)

    foreach(shader IN LISTS ARGN)
        cmake_path(ABSOLUTE_PATH shader BASE_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} NORMALIZE OUTPUT_VARIABLE src)
        cmake_path(GET src FILENAME name)
        cmake_path(GET src PARENT_PATH src_dir)
        set(spv ${out_dir}/${name}.spv)

        add_custom_command(
            OUTPUT ${spv}
            COMMAND ${CMAKE_COMMAND} -E make_directory ${out_dir}
            COMMAND Vulkan::glslc ${src} -I ${src_dir} -MD -MF ${spv}.d -o ${spv}
            DEPENDS ${src}
            DEPFILE ${spv}.d
            COMMENT "Compiling shader ${shader}"
            VERBATIM)

        list(APPEND spv_files ${spv})
    endforeach()

    # SOURCES makes the shader files show up in IDE project views
    add_custom_target(${TARGET_NAME}_shaders DEPENDS ${spv_files} SOURCES ${ARGN})
    add_dependencies(${TARGET_NAME} ${TARGET_NAME}_shaders)
endfunction()
