cmake_minimum_required(VERSION 3.24)
project(OpenRoad LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(PkgConfig REQUIRED)
pkg_check_modules(GLEW REQUIRED IMPORTED_TARGET glew)
pkg_check_modules(GLFW REQUIRED IMPORTED_TARGET glfw3)
find_package(OpenGL REQUIRED)

include(FetchContent)

set(GLM_BUILD_TESTS OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
    glm
    GIT_REPOSITORY https://github.com/g-truc/glm.git
    GIT_TAG 1.0.1
    GIT_SHALLOW TRUE
)

FetchContent_Declare(
    fastnoiselite
    GIT_REPOSITORY https://github.com/Auburn/FastNoiseLite.git
    GIT_TAG v1.1.0
    GIT_SHALLOW TRUE
)

FetchContent_MakeAvailable(glm fastnoiselite)

add_library(fast_noise_lite INTERFACE)
target_include_directories(
    fast_noise_lite SYSTEM INTERFACE
    "${fastnoiselite_SOURCE_DIR}/Cpp"
)

add_executable(
    openroad
    main.cpp
    src/Camera.cpp
    src/Shader.cpp
    src/Skybox.cpp
    src/Terrain.cpp
)

target_include_directories(openroad PRIVATE src)
target_compile_definitions(
    openroad PRIVATE
    GLFW_INCLUDE_NONE
    OPENROAD_SHADER_DIR="${CMAKE_CURRENT_SOURCE_DIR}/shaders"
)

target_link_libraries(
    openroad PRIVATE
    PkgConfig::GLEW
    PkgConfig::GLFW
    OpenGL::GL
    glm::glm
    fast_noise_lite
)

if(MSVC)
    target_compile_options(openroad PRIVATE /W4)
else()
    target_compile_options(openroad PRIVATE -Wall -Wextra -Wpedantic)
endif()
