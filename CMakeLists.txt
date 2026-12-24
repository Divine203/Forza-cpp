cmake_minimum_required(VERSION 3.24)
project(OpenRoad LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(PkgConfig REQUIRED)
pkg_check_modules(GLFW REQUIRED IMPORTED_TARGET glfw3)
find_package(OpenGL REQUIRED)

add_executable(openroad main.cpp)

target_link_libraries(
    openroad PRIVATE
    PkgConfig::GLFW
    OpenGL::GL
)

if(MSVC)
    target_compile_options(openroad PRIVATE /W4)
else()
    target_compile_options(openroad PRIVATE -Wall -Wextra -Wpedantic)
endif()
