# Running GLFW with g++ on Windows

This guide uses the MSYS2 UCRT64 toolchain. You can edit the project in VS Code; use the MSYS2 UCRT64 terminal to install dependencies, build, and run it.

## Platform considerations

The build commands in this guide produce a Windows executable. The `main.exe`, MSYS2 UCRT64 libraries, and `-lopengl32` are Windows-specific; the executable will not run natively on Linux or macOS.

GLFW and standard C++ can be used across platforms, but you need to build separately for each target with that platform's compiler and GLFW/OpenGL dependencies. Linux uses its own compiler and development packages. macOS uses Apple's toolchain and supports OpenGL only up to version 4.1; OpenGL is deprecated there.

Keep game code portable by preferring standard C++ and GLFW over operating-system-specific APIs, and watch for platform-specific paths and behavior. If you later target multiple platforms, consider CMake to manage per-platform build settings.

## Install the compiler and GLFW

Open **MSYS2 UCRT64** from the Start menu and install the required packages:

```sh
pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-glfw mingw-w64-ucrt-x86_64-pkgconf
```

Check that the compiler and GLFW's package configuration are available:

```sh
g++ --version
pkg-config --modversion glfw3
```

## Build and run

Change to this project directory (adjust the path if you put the project somewhere else):

```sh
cd /c/Users/Divine203/Desktop/learning-cpp
```

Build and run the GLFW program:

```sh
g++ main.cpp -o main.exe $(pkg-config --cflags --libs glfw3) -lopengl32
./main.exe
```

The source should include GLFW with:

```cpp
#include <GLFW/glfw3.h>
```

`-lopengl32` links Windows' OpenGL library, which provides functions such as `glClear`. It must appear after `main.cpp` and the GLFW libraries in the command.

## Troubleshooting

- **`g++: command not found`**: Open the **MSYS2 UCRT64** terminal, not the plain MSYS2 MSYS terminal. Install the packages above if needed.
- **`Package glfw3 was not found`**: In the UCRT64 terminal, install `mingw-w64-ucrt-x86_64-glfw` and `mingw-w64-ucrt-x86_64-pkgconf`.
- **`undefined reference to __imp_glClear`**: Add `-lopengl32` at the end of the build command as shown above.
- **Do not link the `.lib` files in `dependencies/GLFW/lib-vc2026` with this `g++` setup**: those are for MSVC. Use the GLFW package installed into the same MSYS2 UCRT64 environment as `g++`.
