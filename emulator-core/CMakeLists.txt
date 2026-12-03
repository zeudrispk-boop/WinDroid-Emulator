cmake_minimum_required(VERSION 3.22.1)
project(windroid_native_engine LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

add_library(windroid_core STATIC
    src/host_detector.cpp
    src/qmp_client.cpp
    src/emulator_engine.cpp
    ../qemu-engine/src/qemu_command_builder.cpp
    ../qemu-engine/src/qemu_img_wrapper.cpp
)

target_include_directories(windroid_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../qemu-engine/include
)

find_package(Threads REQUIRED)
target_link_libraries(windroid_core PUBLIC Threads::Threads)

if(NOT ANDROID OR DEFINED ENV{TERMUX_VERSION})
    add_executable(windroid_cli_test tests/windroid_cli_test.cpp)
    target_link_libraries(windroid_cli_test PRIVATE windroid_core)
endif()
