# OpenRoad — C++ Procedural Driving Simulator

> A 3D open-world driving simulator built from scratch in C++ and OpenGL, featuring procedural landscapes, an explorable city, realistic vehicle physics, dynamic weather, and racing AI.

## Project Overview

The goal is to build a Forza-inspired driving experience featuring a sports car that can freely explore a procedurally generated 3D environment.

The world will consist of large landscapes, mountains, roads, and a distant city. As the player drives, the environment will be rendered and managed dynamically to create the illusion of a large, continuous world.

The project will feature two primary game modes:

1. **Free Drive:** Explore the procedurally generated world without restrictions.
2. **Race:** Race against simple AI-controlled vehicles on predefined or generated routes.

The focus is on creating an immersive driving experience, with particular attention to vehicle handling, environmental visuals, lighting, and world generation.

---

# 1. Technology Stack

## Core Technologies

| Technology | Purpose |
|---|---|
| C++17/20 | Main programming language |
| OpenGL 3.3+ / 4.x | Graphics rendering |
| GLFW | Window creation and input handling |
| GLEW | OpenGL function loading |
| GLM | Mathematics and linear algebra |

## Suggested Utility Libraries

| Library | Purpose |
|---|---|
| Jolt Physics | Rigid-body physics, collision detection and vehicle physics |
| FastNoiseLite | Procedural terrain and noise generation |
| Assimp | 3D model importing |
| stb_image | Texture and image loading |
| Dear ImGui | Debug interface and development tools |
| OpenAL Soft | 3D audio and engine sound |
| EnTT (optional) | Entity Component System |
| nlohmann/json | Configuration and world data serialization |

### Engine Development Philosophy

The following systems must be implemented from scratch:

- Rendering engine.
- Shader programs and GLSL shaders.
- Camera system.
- Procedural world generation.
- Terrain mesh generation.
- Material and lighting system.
- Shadow rendering.
- Skybox and atmospheric rendering.
- Day/night cycle.
- Weather system.
- World streaming and chunk management.
- Game mode management.
- Race management and AI behavior.
- Vehicle control and driving-feel tuning.

External libraries should provide supporting functionality rather than replace the core engine.

---

# 2. Project Structure

Suggested initial directory structure:

```text
OpenRoad/
│
├── CMakeLists.txt
├── README.md
│
├── assets/
│   ├── models/
│   │   ├── vehicles/
│   │   └── environment/
│   │
│   ├── textures/
│   ├── skyboxes/
│   ├── audio/
│   └── fonts/
│
├── shaders/
│   ├── terrain/
│   ├── vehicle/
│   ├── lighting/
│   ├── shadows/
│   ├── skybox/
│   ├── water/
│   └── postprocessing/
│
├── src/
│   ├── main.cpp
│   │
│   ├── core/
│   │   ├── Application.cpp
│   │   ├── Window.cpp
│   │   ├── Input.cpp
│   │   └── Time.cpp
│   │
│   ├── renderer/
│   │   ├── Renderer.cpp
│   │   ├── Camera.cpp
│   │   ├── Shader.cpp
│   │   ├── Mesh.cpp
│   │   ├── Texture.cpp
│   │   ├── Lighting.cpp
│   │   └── ShadowMap.cpp
│   │
│   ├── world/
│   │   ├── World.cpp
│   │   ├── Terrain.cpp
│   │   ├── TerrainGenerator.cpp
│   │   ├── CityGenerator.cpp
│   │   ├── RoadGenerator.cpp
│   │   └── WorldChunk.cpp
│   │
│   ├── vehicle/
│   │   ├── Vehicle.cpp
│   │   ├── VehicleController.cpp
│   │   ├── VehiclePhysics.cpp
│   │   └── VehicleCamera.cpp
│   │
│   ├── physics/
│   │   └── PhysicsWorld.cpp
│   │
│   ├── environment/
│   │   ├── Skybox.cpp
│   │   ├── DayNightCycle.cpp
│   │   ├── Weather.cpp
│   │   └── Atmosphere.cpp
│   │
│   ├── gameplay/
│   │   ├── GameMode.cpp
│   │   ├── FreeDrive.cpp
│   │   ├── Race.cpp
│   │   ├── RaceAI.cpp
│   │   └── RaceManager.cpp
│   │
│   └── audio/
│       └── AudioManager.cpp
│
└── external/
    └── third-party dependencies
```

---

# 3. Development Roadmap / TODO

## Phase 1 — Project Foundation

- [ ] Set up C++ project using CMake.
- [ ] Integrate GLFW.
- [ ] Integrate GLEW.
- [ ] Integrate GLM.
- [ ] Integrate OpenGL.
- [ ] Create application entry point.
- [ ] Create window management system.
- [ ] Implement game loop.
- [ ] Implement delta time and frame timing.
- [ ] Implement keyboard and mouse input.
- [ ] Create basic OpenGL rendering pipeline.
- [ ] Create shader compilation and management system.
- [ ] Implement a basic 3D camera.
- [ ] Implement perspective projection.
- [ ] Implement basic mesh rendering.
- [ ] Implement a debug interface using ImGui.

**Milestone:** A functioning C++ application capable of rendering and navigating a basic 3D scene.

## Phase 2 — 3D Rendering Engine

- [ ] Implement vertex buffer objects (VBO).
- [ ] Implement vertex array objects (VAO).
- [ ] Implement element buffer objects (EBO).
- [ ] Implement model and mesh management.
- [ ] Implement texture loading.
- [ ] Implement material management.
- [ ] Implement transformation matrices.
- [ ] Implement model loading through Assimp.
- [ ] Implement directional lighting.
- [ ] Implement point lighting.
- [ ] Implement ambient lighting.
- [ ] Implement normal-based diffuse lighting.
- [ ] Implement specular reflections.
- [ ] Implement physically based rendering (PBR).
- [ ] Implement tone mapping and gamma correction.
- [ ] Implement frustum culling.
- [ ] Implement basic post-processing.

**Milestone:** A functional custom rendering engine capable of rendering detailed 3D objects with realistic materials and lighting.

## Phase 3 — Procedural World Generation

### Terrain

- [ ] Implement procedural terrain generation using FastNoiseLite.
- [ ] Generate large landscape meshes.
- [ ] Generate hills and mountain formations.
- [ ] Implement terrain heightmaps.
- [ ] Implement terrain normals.
- [ ] Implement multiple terrain materials.
- [ ] Implement grass and ground textures.
- [ ] Implement terrain level of detail (LOD).
- [ ] Implement terrain chunk generation.
- [ ] Implement terrain chunk loading and unloading.
- [ ] Ensure terrain collision matches generated geometry.

### Roads

- [ ] Generate roads across the landscape.
- [ ] Implement road curves and elevation changes.
- [ ] Implement road mesh generation.
- [ ] Implement road markings.
- [ ] Implement road collision.
- [ ] Connect roads to the city environment.

### City Environment

- [ ] Generate a distant procedural city.
- [ ] Generate placeholder buildings with varied dimensions.
- [ ] Generate building layouts and street patterns.
- [ ] Generate building materials and textures.
- [ ] Implement a city boundary wall.
- [ ] Prevent the player from entering the city.
- [ ] Implement city collision boundaries.
- [ ] Ensure the city remains visible from surrounding landscapes.

The city is primarily an environmental backdrop. Buildings do not need interiors or interactive functionality.

**Milestone:** A large, explorable procedural landscape featuring mountains, roads, and a visually convincing 3D city in the distance.

## Phase 4 — Vehicle System

### Vehicle Model

- [ ] Import a detailed sports car model.
- [ ] Implement vehicle positioning and rotation.
- [ ] Implement wheel positioning and rotation.
- [ ] Implement steering wheel animation if available.
- [ ] Implement wheel suspension animation.
- [ ] Implement brake lights.
- [ ] Implement headlights.
- [ ] Implement vehicle materials and reflections.

### Vehicle Physics

- [ ] Integrate Jolt Physics.
- [ ] Implement vehicle rigid-body physics.
- [ ] Implement wheel collision and suspension.
- [ ] Implement acceleration.
- [ ] Implement braking.
- [ ] Implement reverse gear.
- [ ] Implement steering.
- [ ] Implement friction and tire grip.
- [ ] Implement weight distribution.
- [ ] Implement suspension response.
- [ ] Implement vehicle traction.
- [ ] Implement collision response.
- [ ] Implement vehicle interaction with slopes and uneven terrain.
- [ ] Implement collision with buildings, mountains, walls, and other vehicles.
- [ ] Implement vehicle speed and RPM calculations.
- [ ] Implement smooth vehicle control and handling.

### Driving Experience

- [ ] Implement acceleration curves.
- [ ] Implement realistic steering response.
- [ ] Implement speed-dependent steering sensitivity.
- [ ] Implement braking distance and stopping behavior.
- [ ] Implement tire grip and drifting behavior.
- [ ] Implement camera follow system.
- [ ] Implement camera smoothing.
- [ ] Implement speed-sensitive camera effects.
- [ ] Implement basic vehicle audio.
- [ ] Implement engine pitch based on RPM.
- [ ] Implement tire skid sounds.
- [ ] Implement collision sounds.

**Milestone:** A fully controllable sports car with convincing driving physics and responsive handling.

## Phase 5 — Lighting, Sky and Atmosphere

### Skybox

- [ ] Implement skybox rendering.
- [ ] Implement daytime skybox.
- [ ] Implement sunset skybox.
- [ ] Implement nighttime skybox.
- [ ] Implement cloud rendering.
- [ ] Implement sky transitions.

### Day and Night Cycle

- [ ] Implement an internal world clock.
- [ ] Implement a continuous day/night cycle.
- [ ] Animate sun position.
- [ ] Animate moon position.
- [ ] Implement dynamic sunlight direction.
- [ ] Implement changing ambient lighting.
- [ ] Implement nighttime darkness.
- [ ] Implement automatic vehicle headlights at night.
- [ ] Implement city lighting.

### Shadows and Lighting

- [ ] Implement shadow mapping.
- [ ] Implement directional light shadows.
- [ ] Implement dynamic vehicle shadows.
- [ ] Implement terrain shadows.
- [ ] Implement building shadows.
- [ ] Implement shadow filtering.
- [ ] Implement ambient occlusion.
- [ ] Implement realistic lighting transitions throughout the day.

### Weather

- [ ] Implement weather management system.
- [ ] Implement randomized weather events.
- [ ] Implement rain.
- [ ] Implement rain particle effects.
- [ ] Implement wet road materials.
- [ ] Implement road reflections.
- [ ] Implement changes in tire grip during rain.
- [ ] Implement rain sound effects.
- [ ] Implement weather transitions.
- [ ] Implement randomized weather duration and intensity.

**Milestone:** A dynamic environment with changing lighting, realistic shadows, day/night transitions, and randomly occurring rain.

## Phase 6 — Gameplay Modes

### Free Drive

- [ ] Implement Free Drive mode.
- [ ] Spawn the player vehicle.
- [ ] Allow unrestricted exploration of the accessible landscape.
- [ ] Implement vehicle reset functionality.
- [ ] Implement basic pause menu.
- [ ] Implement vehicle respawning.
- [ ] Implement world boundary handling.

### Race Mode

- [ ] Implement Race mode.
- [ ] Create race starting positions.
- [ ] Implement race checkpoints.
- [ ] Implement starting countdown.
- [ ] Implement finish line.
- [ ] Implement lap system.
- [ ] Implement race timer.
- [ ] Implement position tracking.
- [ ] Implement race completion screen.
- [ ] Implement basic race HUD.

### AI Vehicles

- [ ] Implement AI vehicle spawning.
- [ ] Implement AI vehicle physics.
- [ ] Implement waypoint-based navigation.
- [ ] Implement steering towards waypoints.
- [ ] Implement acceleration and braking behavior.
- [ ] Implement cornering behavior.
- [ ] Implement basic obstacle avoidance.
- [ ] Implement AI race progression.
- [ ] Implement AI position tracking.
- [ ] Implement AI collision handling.

**Milestone:** Both gameplay modes are functional, with the ability to race against AI-controlled vehicles.

## Phase 7 — UI and Final Polish

- [ ] Implement main menu.
- [ ] Implement game mode selection.
- [ ] Implement loading screen.
- [ ] Implement pause menu.
- [ ] Implement speedometer.
- [ ] Implement RPM indicator.
- [ ] Implement gear indicator.
- [ ] Implement minimap or basic navigation display.
- [ ] Implement race HUD.
- [ ] Implement graphics settings.
- [ ] Implement audio settings.
- [ ] Implement vehicle reset controls.
- [ ] Implement basic settings persistence.

## Phase 8 — Optimization and Testing

- [ ] Optimize terrain rendering.
- [ ] Optimize terrain chunk loading.
- [ ] Implement asynchronous world generation.
- [ ] Optimize draw calls.
- [ ] Optimize shader performance.
- [ ] Optimize shadow rendering.
- [ ] Optimize physics updates.
- [ ] Implement fixed-timestep physics simulation.
- [ ] Implement efficient collision detection.
- [ ] Implement object frustum culling.
- [ ] Profile CPU performance.
- [ ] Profile GPU performance.
- [ ] Test different world sizes.
- [ ] Test vehicle collisions across different terrain types.
- [ ] Test day/night transitions.
- [ ] Test randomized weather.
- [ ] Test AI racing behavior.
- [ ] Fix rendering and physics bugs.

**Final Milestone:** A polished, playable procedural driving simulator with convincing visuals, physics, and two gameplay modes.

---

# 4. Core Gameplay Requirements

The following requirements define what the finished project must achieve.

| Feature | Expected Behaviour |
|---|---|
| Sports car | Detailed 3D vehicle |
| World | Procedurally generated |
| Landscape | Hills, mountains and varied terrain |
| City | Distant 3D city with inaccessible boundary |
| Roads | Procedurally generated roads |
| Lighting | Dynamic realistic lighting |
| Shadows | Dynamic environment and vehicle shadows |
| Sky | Day, sunset and night |
| Weather | Randomized rain events |
| Physics | Vehicle physics and world collisions |
| Free Drive | Freely explore accessible terrain |
| Race | Race against AI vehicles |
| AI | Basic waypoint-based driving |
| Camera | Smooth third-person follow camera |

---

# 5. Important Technical Considerations

### World Generation and Streaming

The environment should not be generated as one enormous mesh.

Use a chunk-based world system. Generate terrain in sections surrounding the player and load or unload chunks as the vehicle moves.

This will allow the world to feel considerably larger without requiring all terrain geometry to remain in memory.

### Vehicle Physics

The vehicle should use a proper physics-based controller rather than simply moving forward based on its speed.

Jolt Physics will handle the underlying simulation, but the vehicle controller will require considerable tuning to achieve the desired driving feel.

Prioritize:

- Suspension.
- Tire grip.
- Steering response.
- Acceleration and braking.
- Weight transfer.
- Vehicle stability.
- Collision response.

### Lighting

Use custom GLSL shaders throughout the rendering pipeline.

Start with directional lighting and shadow mapping before moving into more advanced techniques such as PBR, ambient occlusion, and improved reflections.

### Weather

Weather should affect more than just the appearance of the sky.

Rain should affect road appearance, vehicle grip, audio, and environmental lighting.

### Performance

The project should use:

- Frustum culling.
- Terrain LOD.
- Chunk-based rendering.
- Efficient collision shapes.
- Fixed-timestep physics.
- Asynchronous procedural generation.

---

# 6. Development Priorities

The project should be developed in this order:

1. Working OpenGL engine.
2. Basic 3D rendering and camera.
3. Procedural terrain.
4. Vehicle model and physics.
5. Roads and city environment.
6. Driving experience and camera.
7. Lighting and shadows.
8. Day/night cycle.
9. Weather system.
10. Race mode and AI.
11. UI and polish.
12. Performance optimization.

**Important:** Do not attempt to implement every feature simultaneously. Each phase should produce a working, testable version of the game before moving to the next.

---

# 7. Definition of Done

The project is considered complete when:

- [ ] A player can launch the game and select a gameplay mode.
- [ ] A sports car can be driven around a procedurally generated 3D world.
- [ ] The world contains mountains, roads, and a distant 3D city.
- [ ] The player can drive on mountain surfaces.
- [ ] The city has a collision boundary preventing entry.
- [ ] Vehicle physics feel convincing and responsive.
- [ ] The vehicle collides correctly with the environment.
- [ ] The world has realistic lighting and dynamic shadows.
- [ ] The environment transitions between day and night.
- [ ] Rain can occur randomly and affect the driving experience.
- [ ] Free Drive works.
- [ ] Race mode works.
- [ ] AI vehicles can navigate a race route and compete against the player.
- [ ] The game maintains reasonable performance while driving through the world.

---

**Project Philosophy**

Build the engine, don't build a game engine framework around the game.

The goal is not to recreate every feature of Forza Horizon. The goal is to create a convincing driving experience with a beautiful procedural world, excellent vehicle handling, and enough environmental detail to make exploration immersive.

Keep the scope focused, build each system incrementally, and prioritize the actual driving experience above everything else.