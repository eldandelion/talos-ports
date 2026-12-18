cmake_minimum_required(VERSION 3.13)
project(talos_hillclimb LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../../cmake")
include(TalosWrapper)
talos_resolve_core()

option(HCR_BUILD_TESTS "Build wrapper unit tests" ON)

talos_wrapper_loader(hcr-loader
    SOURCES src/main.cpp src/hcr_profile.cpp src/hcr_hooks.cpp)

if(HCR_BUILD_TESTS)
    enable_testing()
    talos_wrapper_test(hcr-wrapper-tests
        SOURCES tests/test_hcr_wrapper.cpp src/hcr_profile.cpp src/hcr_hooks.cpp)
endif()
