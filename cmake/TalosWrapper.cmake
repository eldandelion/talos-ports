# Shared CMake helpers for Talos game port wrappers.
#
# Usage from a port's CMakeLists.txt (standalone build):
#
#   list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../../cmake")
#   include(TalosWrapper)
#   talos_resolve_core()
#   talos_wrapper_loader(mygame-loader SOURCES src/main.cpp ...)
#   if(MYGAME_BUILD_TESTS)
#     enable_testing()          # MUST be at directory scope (see note below)
#     talos_wrapper_test(mygame_tests SOURCES tests/test_mygame.cpp ...)
#   endif()
#
# From the repository root CMakeLists.txt (aggregate build, core compiled once):
#
#   include(cmake/TalosWrapper)
#   talos_resolve_core()
#   enable_testing()
#   add_subdirectory(ports/<port>)   # the port's talos_resolve_core() is a no-op
#
# NOTE: enable_testing() is silently ignored when called inside a CMake function
# (CMake 3.13 generates no CTestTestfile.cmake), so it is deliberately NOT called
# by talos_wrapper_test(); callers must enable testing at directory scope.
# scripts/build-armhf.sh additionally fails the run if ctest discovers no tests.

set(TALOS_DIR "" CACHE PATH "Path to local talos core checkout")
set(TALOS_GIT_REPOSITORY "https://github.com/eldandelion/talos.git"
    CACHE STRING "Git repository URL for FetchContent fallback")
set(TALOS_GIT_TAG "main" CACHE STRING "Git tag/branch for FetchContent fallback")

# Compiler cache. The armhf image ships CMake 3.13, which predates
# CMAKE_<LANG>_COMPILER_LAUNCHER (3.17), so fall back to RULE_LAUNCH_COMPILE.
# The chosen executable is published as a global property; talos_resolve_core()
# propagates the 3.17+ launcher variables into the calling directory scope.
function(talos_setup_ccache)
    get_property(_done GLOBAL PROPERTY TALOS_CCACHE_CONFIGURED)
    if(_done)
        return()
    endif()
    set_property(GLOBAL PROPERTY TALOS_CCACHE_CONFIGURED TRUE)

    if(TALOS_CCACHE STREQUAL "OFF")
        message(STATUS "talos-ports: ccache disabled (TALOS_CCACHE=OFF)")
        return()
    endif()
    if(TALOS_CCACHE)
        set(_cc "${TALOS_CCACHE}")
    else()
        find_program(TALOS_CCACHE_PROGRAM ccache)
        set(_cc "${TALOS_CCACHE_PROGRAM}")
    endif()
    if(NOT _cc)
        message(STATUS "talos-ports: ccache not found; building without a compiler cache")
        return()
    endif()
    set_property(GLOBAL PROPERTY TALOS_CCACHE_EXECUTABLE "${_cc}")
    if(CMAKE_VERSION VERSION_LESS 3.17)
        set_property(GLOBAL PROPERTY RULE_LAUNCH_COMPILE "${_cc}")
    endif()
    message(STATUS "talos-ports: ccache enabled (${_cc})")
endfunction()

# Resolve Talos core once: -DTALOS_DIR override -> third_party/talos -> FetchContent.
function(talos_resolve_core)
    talos_setup_ccache()
    get_property(_cc GLOBAL PROPERTY TALOS_CCACHE_EXECUTABLE)
    if(_cc AND NOT CMAKE_VERSION VERSION_LESS 3.17)
        set(CMAKE_C_COMPILER_LAUNCHER "${_cc}" PARENT_SCOPE)
        set(CMAKE_CXX_COMPILER_LAUNCHER "${_cc}" PARENT_SCOPE)
    endif()
    if(TARGET talos::core OR TARGET talos_core)
        return()
    endif()
    set(TALOS_BUILD_CLI OFF CACHE BOOL "" FORCE)
    set(TALOS_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    if(TALOS_DIR AND EXISTS "${TALOS_DIR}/CMakeLists.txt")
        add_subdirectory("${TALOS_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/talos-build")
    elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/talos/CMakeLists.txt")
        add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/third_party/talos"
                         "${CMAKE_CURRENT_BINARY_DIR}/talos-build")
    else()
        include(FetchContent)
        FetchContent_Declare(
            talos
            GIT_REPOSITORY "${TALOS_GIT_REPOSITORY}"
            GIT_TAG "${TALOS_GIT_TAG}"
        )
        FetchContent_MakeAvailable(talos)
    endif()
endfunction()

# Locate SDL2 headers for tests that include <SDL.h> (pkg-config, then find_path).
function(talos_find_sdl2_include_dirs out_var)
    find_package(PkgConfig QUIET)
    set(_dirs "")
    if(PkgConfig_FOUND)
        pkg_check_modules(TALOS_PKG_SDL2 QUIET sdl2)
        if(TALOS_PKG_SDL2_FOUND)
            set(_dirs ${TALOS_PKG_SDL2_INCLUDE_DIRS})
        endif()
    endif()
    if(NOT _dirs)
        find_path(TALOS_SDL2_INCLUDE_DIR NAMES SDL.h PATH_SUFFIXES SDL2)
        if(TALOS_SDL2_INCLUDE_DIR)
            set(_dirs "${TALOS_SDL2_INCLUDE_DIR}")
        endif()
    endif()
    set(${out_var} "${_dirs}" PARENT_SCOPE)
endfunction()

# Put executables in <build>/bin so aggregate and standalone builds agree.
function(talos_set_output_dir target)
    set_target_properties(${target} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
    foreach(_cfg DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)
        set_target_properties(${target} PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY_${_cfg} "${CMAKE_BINARY_DIR}/bin")
    endforeach()
endfunction()

# Define a wrapper loader executable linked against talos::core.
function(talos_wrapper_loader target)
    cmake_parse_arguments(ARG "" "" "SOURCES;INCLUDE_DIRS" ${ARGN})
    if(NOT ARG_SOURCES)
        message(FATAL_ERROR "talos_wrapper_loader(${target}): SOURCES is required")
    endif()
    add_executable(${target} ${ARG_SOURCES})
    target_include_directories(${target} PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
        ${ARG_INCLUDE_DIRS}
    )
    target_compile_options(${target} PRIVATE -Wall -Wextra)
    target_link_libraries(${target} PRIVATE talos::core)
    talos_set_output_dir(${target})
endfunction()

# Define a wrapper test executable linked against talos::core and register it
# with CTest, running from the port directory. The caller must have called
# enable_testing() at directory scope first.
function(talos_wrapper_test target)
    cmake_parse_arguments(ARG "" "" "SOURCES;INCLUDE_DIRS;LIBRARIES" ${ARGN})
    if(NOT ARG_SOURCES)
        message(FATAL_ERROR "talos_wrapper_test(${target}): SOURCES is required")
    endif()
    talos_find_sdl2_include_dirs(_sdl2_include_dirs)
    add_executable(${target} ${ARG_SOURCES})
    target_include_directories(${target} PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
        ${_sdl2_include_dirs}
        ${ARG_INCLUDE_DIRS}
    )
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wno-unused-parameter)
    target_link_libraries(${target} PRIVATE talos::core ${ARG_LIBRARIES})
    add_test(NAME ${target}
             COMMAND ${target}
             WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
    talos_set_output_dir(${target})
endfunction()
