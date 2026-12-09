cmake_minimum_required(VERSION 3.24)
project(OpenRoad LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(PkgConfig REQUIRED)
pkg_check_modules(GLEW REQUIRED IMPORTED_TARGET glew)
pkg_check_modules(GLFW REQUIRED IMPORTED_TARGET glfw3)
pkg_check_modules(OPENAL REQUIRED IMPORTED_TARGET openal)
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

set(TINYGLTF_BUILD_LOADER_EXAMPLE OFF CACHE BOOL "" FORCE)
set(TINYGLTF_INSTALL OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
    tinygltf
    GIT_REPOSITORY https://github.com/syoyo/tinygltf.git
    GIT_TAG v2.9.7
    GIT_SHALLOW TRUE
)

set(DOUBLE_PRECISION OFF CACHE BOOL "" FORCE)
set(GENERATE_DEBUG_SYMBOLS OFF CACHE BOOL "" FORCE)
set(INTERPROCEDURAL_OPTIMIZATION OFF CACHE BOOL "" FORCE)
set(ENABLE_ALL_WARNINGS OFF CACHE BOOL "" FORCE)
set(ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
    jolt
    GIT_REPOSITORY https://github.com/jrouwe/JoltPhysics.git
    GIT_TAG v5.4.0
    GIT_SHALLOW TRUE
    SOURCE_SUBDIR Build
)

FetchContent_MakeAvailable(glm fastnoiselite tinygltf jolt)

add_library(fast_noise_lite INTERFACE)
target_include_directories(
    fast_noise_lite SYSTEM INTERFACE
    "${fastnoiselite_SOURCE_DIR}/Cpp"
)

add_executable(
    openroad
    main.cpp
    src/AudioManager.cpp
    src/Camera.cpp
    src/Car.cpp
    src/Model.cpp
    src/PhysicsWorld.cpp
    src/PostProcessor.cpp
    src/Road.cpp
    src/RoadPath.cpp
    src/Shader.cpp
    src/ShadowMap.cpp
    src/Skybox.cpp
    src/Terrain.cpp
    src/TerrainChunk.cpp
    src/TerrainGenerator.cpp
    src/WorldProps.cpp
)

target_include_directories(openroad PRIVATE src)
target_compile_definitions(
    openroad PRIVATE
    GLFW_INCLUDE_NONE
    OPENROAD_SHADER_DIR="${CMAKE_CURRENT_SOURCE_DIR}/shaders"
    OPENROAD_ASSET_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets"
)

target_link_libraries(
    openroad PRIVATE
    PkgConfig::GLEW
    PkgConfig::GLFW
    PkgConfig::OPENAL
    OpenGL::GL
    glm::glm
    fast_noise_lite
    tinygltf
    Jolt
)

if(MSVC)
    target_compile_options(openroad PRIVATE /W4)
else()
    target_compile_options(openroad PRIVATE -Wall -Wextra -Wpedantic)
endif()
