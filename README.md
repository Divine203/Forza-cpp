# OpenRoad

A small C++17 and OpenGL 3.3 environment for exploring procedurally generated terrain. This is the first playable rendering milestone before roads, cities, and vehicles.

## Included

- Deterministic hills and mountains generated with FastNoiseLite.
- Terrain normals, slope-based materials, directional sunlight, and distance fog.
- A daytime cubemap skybox generated in code, with no texture assets required.
- A free camera with mouse look and frame-rate-independent movement.
- GLEW, GLFW, GLM, shaders, indexed meshes, depth testing, and resizable rendering.

## Build and run

Use the **MSYS2 UCRT64** terminal. Install the build tools and system libraries once:

```sh
pacman -S --needed git \
  mingw-w64-ucrt-x86_64-gcc \
  mingw-w64-ucrt-x86_64-cmake \
  mingw-w64-ucrt-x86_64-ninja \
  mingw-w64-ucrt-x86_64-pkgconf \
  mingw-w64-ucrt-x86_64-glew \
  mingw-w64-ucrt-x86_64-glfw
```

Configure and build from the project directory:

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
./build/openroad.exe
```

CMake downloads GLM 1.0.1 and FastNoiseLite 1.1.0 into the `build` directory. They are not installed globally. An internet connection is needed the first time CMake configures the project.

## Controls

| Input | Action |
|---|---|
| Mouse | Look around |
| W / A / S / D | Move |
| Space / Left Ctrl | Move up / down |
| Left Shift | Move faster |
| Esc | Release the mouse |
| Left click | Capture the mouse again |
| 1 | Simple flat grid |
| 2 | Height projections (vertical lines) |
| 3 | Triangle connections |
| 4 | Full terrain colors |

Close the window to exit. The camera can pass through the terrain because collision and physics belong to a later milestone.

## Source layout

- `main.cpp`: window setup, input, and the frame loop.
- `src/Camera.*`: free-camera movement and mouse look.
- `src/Terrain.*`: deterministic height sampling and terrain mesh creation.
- `src/Skybox.*`: daytime cubemap and skybox mesh creation.
- `src/Shader.*`: shader loading, compilation, and uniforms.
- `shaders/`: terrain and skybox GLSL shaders.
