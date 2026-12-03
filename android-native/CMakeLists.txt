cmake_minimum_required(VERSION 3.22.1)
project(windroid_jni LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../emulator-core emulator_core_build)

add_library(windroid_jni SHARED
    src/windroid_jni.cpp
)

target_link_libraries(windroid_jni
    PRIVATE
    windroid_core
    log
    android
)
