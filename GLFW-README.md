# Running OpenRoad with GLEW and GLFW on Windows

This project uses the MSYS2 UCRT64 toolchain, C++17, OpenGL 3.3, GLEW, and GLFW. Use the **MSYS2 UCRT64** terminal rather than the plain MSYS terminal.

The build produces a Windows executable. For Linux or macOS, use a compiler and OpenGL libraries intended for that platform instead.

## Install the toolchain and system libraries

```sh
pacman -S --needed git \
  mingw-w64-ucrt-x86_64-gcc \
  mingw-w64-ucrt-x86_64-cmake \
  mingw-w64-ucrt-x86_64-ninja \
  mingw-w64-ucrt-x86_64-pkgconf \
  mingw-w64-ucrt-x86_64-glew \
  mingw-w64-ucrt-x86_64-glfw
```

GLM, FastNoiseLite, tinygltf, and Jolt Physics do not need separate packages. CMake downloads them into the project's `build` directory during the first configuration.

## Build and run

Change to the project directory, then run:

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
./build/openroad.exe
```

Use `build-openroad` as a descriptive directory name if `build` is already used for something else.

## Troubleshooting

- **`Package glew was not found` or `Package glfw3 was not found`:** Install the UCRT64 GLEW or GLFW package listed above in the MSYS2 UCRT64 terminal.
- **`CMAKE_MAKE_PROGRAM is not set`:** Install the UCRT64 Ninja package and configure with `-G Ninja`.
- **Missing or incompatible runtime DLL errors:** Confirm that `g++`, `pkg-config`, and the executable are all using UCRT64. In Git Bash, prefix commands with `PATH=/c/msys64/ucrt64/bin:$PATH` to avoid mixing MinGW and UCRT64 runtimes.
- **Shader file errors:** Reconfigure with CMake after moving the project. CMake supplies the absolute shader directory used by this development build.
- **Linker errors mentioning OpenGL:** Keep the `OpenGL::GL` linkage in `CMakeLists.txt`; it resolves to `opengl32` on Windows.

Do not link GLFW `.lib` files built for MSVC with this MinGW/UCRT64 build. Use libraries installed for the same toolchain as `g++`.



# Run

```cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release```
```cmake --build build --parallel```
```.\build\openroad.exe```


