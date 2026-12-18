cmake_minimum_required(VERSION 3.13)
project(talos_ports LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(TalosWrapper)

# Ports to build: -DTALOS_PORTS="hill-climb-racing;shadowgun" (default: all).
set(TALOS_PORTS "" CACHE STRING "Port directory names to build (default: every port under ports/)")
if(NOT TALOS_PORTS)
    file(GLOB _port_entries RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}/ports"
         "${CMAKE_CURRENT_SOURCE_DIR}/ports/*")
    foreach(_entry ${_port_entries})
        if(IS_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/ports/${_entry}"
           AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/ports/${_entry}/CMakeLists.txt")
            list(APPEND TALOS_PORTS "${_entry}")
        endif()
    endforeach()
endif()
if(NOT TALOS_PORTS)
    message(FATAL_ERROR "talos-ports: no ports found under ports/")
endif()
list(SORT TALOS_PORTS)
message(STATUS "talos-ports: building ports: ${TALOS_PORTS}")

# Core is resolved once here; each port's talos_resolve_core() call is a no-op.
talos_resolve_core()
enable_testing()

foreach(_port ${TALOS_PORTS})
    if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/ports/${_port}/CMakeLists.txt")
        message(FATAL_ERROR "talos-ports: unknown port '${_port}' (no ports/${_port}/CMakeLists.txt)")
    endif()
    add_subdirectory("ports/${_port}")
endforeach()
