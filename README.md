# OpenRoad

A minimal C++17 and OpenGL 3.3 blank-window application.

## Build and run

Use the **MSYS2 UCRT64** terminal. Install the build tools and system libraries once:

```sh
pacman -S --needed git \
  mingw-w64-ucrt-x86_64-gcc \
  mingw-w64-ucrt-x86_64-cmake \
  mingw-w64-ucrt-x86_64-ninja \
  mingw-w64-ucrt-x86_64-pkgconf \
  mingw-w64-ucrt-x86_64-glfw
```

Configure and build from the project directory:

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
./build/openroad.exe
```

## Source layout

- `main.cpp`: window setup and frame loop.
