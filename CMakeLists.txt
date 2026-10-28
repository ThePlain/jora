cmake_minimum_required(VERSION 3.26)
project(Jora C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)

# A free-threaded interpreter (3.13t) has no stable ABI: there the modules build against the full API,
# for that exact version. Everywhere else it is one abi3 module for 3.12 and later.
find_package(Python3 3.12 REQUIRED COMPONENTS Interpreter)
execute_process(
    COMMAND ${Python3_EXECUTABLE} -c "import sysconfig; print(int(bool(sysconfig.get_config_var('Py_GIL_DISABLED'))))"
    OUTPUT_VARIABLE JORA_FREE_THREADED OUTPUT_STRIP_TRAILING_WHITESPACE)

# `cmake --install <build> --component jora` puts the package where the interpreter imports it from:
# its site-packages unless told otherwise (the user's site, a venv's).
set(JORA_INSTALL_DIR "${Python3_SITEARCH}" CACHE PATH "Where the jora package is installed")

# LTO is not optional: everything, glad included, is built for link-time code generation.
include(CheckIPOSupported)
check_ipo_supported(RESULT JORA_LTO OUTPUT JORA_LTO_ERROR LANGUAGES C)
if(NOT JORA_LTO)
    message(FATAL_ERROR "LTO is required and this toolchain cannot do it: ${JORA_LTO_ERROR}")
endif()
set(CMAKE_INTERPROCEDURAL_OPTIMIZATION ON)

add_subdirectory(extern/glad)

# GLFW 3.4, static, nothing but the library.
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
add_subdirectory(extern/glfw)

# Box3D 0.1.0, static; as a subproject it builds no samples, tests or heavy validation. Its CMake asks
# for the static CRT (/MT): the extension modules use the DLL one.
# miniaudio 0.11.25, a single header: its implementation as a static library of its own.
add_library(miniaudio_impl STATIC extern/miniaudio/miniaudio.c)
target_include_directories(miniaudio_impl PUBLIC extern/miniaudio)
set_target_properties(miniaudio_impl PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(MSVC)
    target_compile_options(miniaudio_impl PRIVATE /W0)       # third-party, not ours to fix
endif()

add_subdirectory(extern/box3d)
set_target_properties(box3d PROPERTIES MSVC_RUNTIME_LIBRARY "MultiThreadedDLL" POSITION_INDEPENDENT_CODE ON)

if(JORA_FREE_THREADED)
    find_package(Python3 REQUIRED COMPONENTS Development.Module)
else()
    find_package(Python3 REQUIRED COMPONENTS Development.SABIModule)
endif()

# jora.<name>: source/<target>/*.c and source/shared/*.c built as bin/jora/<name>.pyd, its stub
# <name>.pyi beside it. shared/ includes <stdafx.h>, so each module gets its own.
function(jora_module target name)
    file(GLOB sources CONFIGURE_DEPENDS ${Jora_SOURCE_DIR}/source/${target}/*.c ${Jora_SOURCE_DIR}/source/shared/*.c)
    if(JORA_FREE_THREADED)
        Python3_add_library(${target} MODULE WITH_SOABI ${sources})
        target_compile_definitions(${target} PRIVATE Py_GIL_DISABLED=1)
    else()
        Python3_add_library(${target} MODULE USE_SABI 3.12 ${sources})
    endif()
    target_include_directories(${target} PRIVATE ${Jora_SOURCE_DIR}/source/${target} ${Jora_SOURCE_DIR}/source/shared)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /utf-8 /wd4100 /wd4152)  # PyType_Slot holds functions as void*
    endif()
    set_target_properties(${target} PROPERTIES
        OUTPUT_NAME              ${name}
        LIBRARY_OUTPUT_DIRECTORY $<1:${Jora_SOURCE_DIR}/bin/jora>
        RUNTIME_OUTPUT_DIRECTORY $<1:${Jora_SOURCE_DIR}/bin/jora>)
    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${Jora_SOURCE_DIR}/source/${target}/${name}.pyi ${Jora_SOURCE_DIR}/bin/jora/${name}.pyi
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${Jora_SOURCE_DIR}/source/jora/__init__.py ${Jora_SOURCE_DIR}/bin/jora/__init__.py)
    install(TARGETS ${target} COMPONENT jora
        LIBRARY DESTINATION ${JORA_INSTALL_DIR}/jora
        RUNTIME DESTINATION ${JORA_INSTALL_DIR}/jora)
    install(FILES ${Jora_SOURCE_DIR}/source/${target}/${name}.pyi DESTINATION ${JORA_INSTALL_DIR}/jora COMPONENT jora)
endfunction()

install(FILES ${Jora_SOURCE_DIR}/source/jora/__init__.py DESTINATION ${JORA_INSTALL_DIR}/jora COMPONENT jora)

jora_module(pygl gl)
target_link_libraries(pygl PRIVATE glad)

jora_module(pymath math)
target_link_libraries(pymath PRIVATE $<$<NOT:$<C_COMPILER_ID:MSVC>>:m>)

jora_module(pyglfw glfw)
target_link_libraries(pyglfw PRIVATE glfw)

jora_module(pybox3d box3d)
target_link_libraries(pybox3d PRIVATE box3d)

jora_module(pyminiaudio miniaudio)
target_link_libraries(pyminiaudio PRIVATE miniaudio_impl)
