cmake_minimum_required(VERSION 3.13)
project(talos_hotline_miami LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../../cmake")
include(TalosWrapper)
talos_resolve_core()

option(HLM_BUILD_TESTS "Build Hotline Miami integration test binary" ON)

talos_wrapper_loader(hotline-miami-loader
    SOURCES src/main.cpp src/hlm_hooks.cpp)

if(HLM_BUILD_TESTS)
    enable_testing()
    talos_wrapper_test(hlm_integration_tests
        SOURCES tests/test_hlm_integration.cpp src/hlm_hooks.cpp)
endif()
