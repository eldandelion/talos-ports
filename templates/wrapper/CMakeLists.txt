cmake_minimum_required(VERSION 3.13)
project(talos_mygame LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../../cmake")
include(TalosWrapper)
talos_resolve_core()

option(MYGAME_BUILD_TESTS "Build wrapper tests" ON)

talos_wrapper_loader(mygame-loader
    SOURCES src/main.cpp)

if(MYGAME_BUILD_TESTS)
    enable_testing()
    talos_wrapper_test(mygame_tests
        SOURCES tests/test_mygame.cpp)
endif()
