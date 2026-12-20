cmake_minimum_required(VERSION 3.22.1)
project(mapforge LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Motor MAPFORGE: engine + editor em C++17 nativo (OpenGL ES 3.0).
# A casca Android (Java) só cuida de janela, toque e seletor de arquivos.
add_library(mapforge SHARED
    platform/android/main_jni.cpp)

target_include_directories(mapforge PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/engine
    ${CMAKE_CURRENT_SOURCE_DIR}/editor
    ${CMAKE_CURRENT_SOURCE_DIR}/platform/android)

target_compile_options(mapforge PRIVATE -Wall -Wextra -O2 -Wno-unused-parameter)
target_link_libraries(mapforge android EGL GLESv3 log z)
target_link_options(mapforge PRIVATE -Wl,-z,max-page-size=16384)
