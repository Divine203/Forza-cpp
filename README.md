# OpenRoad

A small C++17 and OpenGL 3.3 environment built one milestone at a time. This version contains the foundation for procedural terrain: a flat indexed grid, a daytime skybox, and a free camera.

## Included

- A 500×500 flat grid with 100 subdivisions, upward normals, and indexed triangles.
- Simple green ground shading, directional sunlight, and distance fog.
- A daytime cubemap skybox generated in code, with no texture assets required.
- A free camera with mouse look and frame-rate-independent movement.
- GLEW, GLFW, GLM, shaders, depth testing, and resizable rendering.

The next terrain milestone can displace the grid's Y coordinates with noise. Roads, cities, vehicles, and collision remain later work.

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

CMake downloads GLM 1.0.1 into the `build` directory; it is not installed globally. An internet connection is needed the first time CMake configures the project.

## Controls

| Input | Action |
|---|---|
| Mouse | Look around |
| W / A / S / D | Move |
| Space / Left Ctrl | Move up / down |
| Left Shift | Move faster |
| Esc | Release the mouse |
| Left click | Capture the mouse again |

Close the window to exit. The camera can pass through the grid because collision and physics belong to a later milestone.

## Source layout

- `main.cpp`: window setup, input, and the frame loop.
- `src/Camera.*`: free-camera movement and mouse look.
- `src/Terrain.*`: flat grid vertex and index generation.
- `src/Skybox.*`: daytime cubemap and skybox mesh creation.
- `src/Shader.*`: shader loading, compilation, and uniforms.
- `shaders/`: ground and skybox GLSL shaders.
