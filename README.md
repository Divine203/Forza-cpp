# OpenRoad

A C++17 and OpenGL 3.3 driving environment with procedural terrain, an endless generated road, and a Jolt-powered rigid-body vehicle. This branch replaces the simple movement controller with suspension, tire, collision, and drivetrain simulation.

## Included

### World and rendering

- Deterministic hills and mountains generated with FastNoiseLite.
- 128-meter terrain chunks with a 9×9 active area around the camera or car and a 3,000-meter far plane.
- A deterministic, curving, 16-meter-wide road that continues in both directions without a fixed endpoint.
- A low, smooth road elevation profile with long gentle slopes and alternating left/right curves.
- Chunk-synchronized terrain and road rendering, cross-width road tessellation, and gradual 35-meter shoulders.
- The `assets/black-lambo.glb` player car loaded with tinygltf, including node transforms, materials, and embedded textures.
- A close third-person follow camera with mouse orbit, speed-aware catch-up, smoothed targets, delayed yaw tracking, and frame-spike protection, plus an optional free camera.
- Directional lighting, simple specular highlights, distance fog, and a generated daytime cubemap skybox.
- Forward-facing headlights illuminate the road and nearby scenery when night is selected.

### Vehicle physics

- Jolt Physics 5.4.0 running at a fixed 60 Hz simulation step.
- Static collision meshes owned by terrain chunks, including asphalt-height road collision and enhanced internal-edge removal.
- A 1,400 kg rigid chassis with mass and inertia, gravity, and full rotation.
- Four independently simulated suspension wheels with spring frequency, damping, preload, and travel limits.
- Rear-wheel drive, an engine torque curve, automatic gears, and a limited-slip differential.
- Longitudinal and lateral tire-friction curves for acceleration, braking, cornering, and sliding.
- Responsive speed-sensitive steering and a rear-wheel handbrake for drifting.
- Natural slope acceleration, chassis collisions, rollovers, and flips rather than scripted movement.
- Contact-based crash detection that temporarily cuts throttle and applies the brakes.
- Automatic upright recovery after one second upside down, preserving the last upright heading, plus a full manual reset that restores position, rotation, wheel state, and velocity.
- OpenAL Soft playback for RPM-layered engine loops, tire slip, speed-dependent wind, and impact sounds.

The visual model follows the physics body’s complete transform. Independent wheel-spin animation, suspension animation, camera collision, tire smoke, and crash particles remain future polish work. The road is one continuous route rather than a road network with intersections.

## Build and run

Use the **MSYS2 UCRT64** terminal. Install the build tools and system libraries once:

```sh
pacman -S --needed git \
  mingw-w64-ucrt-x86_64-gcc \
  mingw-w64-ucrt-x86_64-cmake \
  mingw-w64-ucrt-x86_64-ninja \
  mingw-w64-ucrt-x86_64-pkgconf \
  mingw-w64-ucrt-x86_64-glew \
  mingw-w64-ucrt-x86_64-glfw \
  mingw-w64-ucrt-x86_64-openal
```

Configure and build from the project directory:

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
./build/openroad.exe
```

CMake downloads GLM 1.0.1, FastNoiseLite 1.1.0, tinygltf 2.9.7, and Jolt Physics 5.4.0 into the `build` directory. They are not installed globally. An internet connection is needed the first time CMake configures the project.

## Controls

### Driving mode

| Input | Action |
|---|---|
| W | Accelerate |
| S | Brake and reverse |
| A / D | Steer left / right |
| Space | Rear-wheel handbrake / drift |
| Mouse | Orbit the third-person camera |
| R | Reset the car, including crashes and rollovers |
| C | Switch to the free camera |
| 1 | Switch to night |
| T | Cycle time of day |
| Esc | Release the mouse |
| Left click | Capture the mouse again |

### Free camera

| Input | Action |
|---|---|
| Mouse | Look around |
| W / A / S / D | Move |
| Space / Left Ctrl | Move up / down |
| Left Shift | Move faster |
| C | Return to the third-person car camera |

Close the window to exit. Camera constants are in `src/Camera.h`. Vehicle setup is in `src/Car.cpp`, and road dimensions and spawn position are in `src/RoadPath.h`.

## Source layout

- `main.cpp`: window setup, input routing, physics stepping, rendering, and the frame loop.
- `src/Car.*`: Jolt chassis, wheels, drivetrain, controls, crash/rollover detection, reset, and visual transform.
- `src/AudioManager.*`: WAV loading, OpenAL playback, listener positioning, engine RPM layers, skid/wind ambience, and crash effects.
- `src/Camera.*`: third-person follow behavior and the optional free camera.
- `src/PhysicsWorld.*`: Jolt initialization, collision filtering, fixed-step simulation, and broad-phase management.
- `src/PhysicsLayers.h`: static and dynamic collision-layer definitions.
- `src/Model.*`: glTF loading, embedded textures, materials, and model rendering.
- `src/TerrainGenerator.*`: natural terrain heights, road elevation, and collision-height sampling.
- `src/TerrainChunk.*`: rendering and static collision geometry for one terrain chunk and its road.
- `src/Terrain.*`: active chunk loading, unloading, and synchronized terrain/road drawing.
- `src/RoadPath.*`: shared road position, spawn, and dimension constants.
- `src/Road.*`: chunk-local, cross-width-tessellated road mesh generation.
- `src/Skybox.*`: daytime cubemap and skybox mesh creation.
- `src/Shader.*`: shader loading, compilation, and uniforms.
- `shaders/`: terrain, model, and skybox GLSL shaders.
- `assets/`: vehicle and environment models plus the WAV files in `assets/audio/`. Author and license metadata are embedded in the GLB files.
