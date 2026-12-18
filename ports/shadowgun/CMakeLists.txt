cmake_minimum_required(VERSION 3.13)
project(talos_shadowgun LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../../cmake")
include(TalosWrapper)
talos_resolve_core()

option(SHADOWGUN_BUILD_TESTS "Build Shadowgun integration test binary" ON)

talos_wrapper_loader(shadowgun-loader
    SOURCES src/main.cpp src/shadowgun_hooks.cpp)

if(SHADOWGUN_BUILD_TESTS)
    enable_testing()
    talos_wrapper_test(shadowgun_integration_tests
        SOURCES tests/test_shadowgun_integration.cpp src/shadowgun_hooks.cpp)
endif()
