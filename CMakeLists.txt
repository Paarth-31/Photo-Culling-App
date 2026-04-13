cmake_minimum_required(VERSION 3.16)
project(PhotoCullingAssistant LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Strict warnings
if (MSVC)
    add_compile_options(/W4 /WX)
else()
    add_compile_options(-Wall -Wextra -Wpedantic -Wno-unused-parameter)
endif()

add_executable(photo_cull main.cpp)
target_include_directories(photo_cull PRIVATE ${CMAKE_SOURCE_DIR})