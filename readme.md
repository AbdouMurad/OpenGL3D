# OpenGL3D Engine — Overview and Setup

This repository contains a  3D engine implemented with OpenGL and a component system. It includes a renderer, an asset manager, scene serialization, and a simple physics system. The instructions below describe how to build and run the engine and identify key locations in the codebase.

Prerequisites

- Visual Studio 2022 with C++ workload
- CMake 3.25 or later
- vcpkg (optional) for dependency management

Build and run

1. If you use vcpkg, install and bootstrap it and integrate with Visual Studio.
2. Open the project folder in Visual Studio: File -> Open -> Folder.
3. Choose the `x64` configuration and build the project (Ctrl+Shift+B).
4. Run the application with F5 or Ctrl+F5.

If CMake configuration fails, delete the build output folder and reopen the project so CMake can reconfigure.

Repository layout

- `src/` — engine implementation and demo games
  - `Core/` — engine loop, scene management, serialization, timing
  - `Components/` — transform, camera, mesh renderer, lights, game object definitions
  - `Physics/` — `PhysicsWorld`, collision detection and response, shapes, rigid bodies
  - `Render/` — renderer, debug renderer, GPU utilities, shaders
  - `Events/` — event bus and event types
- `assets/` — shaders, models, textures, example level JSON files

Important systems

- Scene
  - `Scene` holds `GameObject` instances and runs their update methods. `Scene::Start()` gathers physics bodies and colliders.

- Physics
  - Broad phase: constructs AABBs per collider and generates candidate pairs.
  - Narrow phase: per-shape collision tests. Current supported shapes: box and sphere. Box-box uses SAT with manifold generation.
  - Solver: sequential impulse per contact, with positional correction. Solver parameters are in `PhysicsWorld.cpp`: `solverIterations`, positional correction `percent` and `slop`. Tuning these affects stack stability.

- Rendering
  - Forward renderer submitting `RenderFrame` with lights and draw calls.
  - PBR shader provided in `assets/shaders/pbr.frag` and a default shader in `assets/shaders/default.frag`.
  - `DebugRenderer` draws wireframes for colliders and debug visuals.

- Assets and serialization
  - `AssetManager` loads models and shaders.
  - `SceneSerializer` loads scene data from JSON files under `assets/level`.

Debugging and tuning

- Use the debug renderer to draw colliders and contact points.
- Common adjustments for physics stability:
  - Increase `solverIterations` to improve contact convergence for stacks.
  - Lower positional correction `percent` and increase `slop` to avoid tiny corrective pushes.
  - Add small linear damping and sleeping thresholds in `Integrate` to remove micro velocities.
  - For the most stable stacks implement persistent contact caching and warm-starting.

Where to change things

- `Core/Scene.cpp` and `Core/Scene.h` — scene lifecycle and where physics is run
- `Physics/PhysicsWorld.cpp` — integration, collision detection, and solver
- `Render/Renderer.cpp` and `Render/` — rendering and shader use
- `Components/` — add or modify components (camera, light, mesh, rigid body, collider)

Extending the engine

- Add new components by deriving from `Component` and attaching them to `GameObject` instances.
- Add new collision shapes: extend `Shape.h`, add a broadphase AABB function and a narrowphase test, then register in `Collision::init()`.
- Modify or add shaders in `assets/shaders/` and update the renderer to set uniforms as needed.

Performance baseline (before broad phase partitioning)

Measured with the built-in profiler while the broad phase still compares every collider pair every step. Use it as the "before" number when implementing spatial partitioning.

Setup

- Scene: `BallDisplay` in `src/main.cpp`: 2000 spheres (radius 0.5, restitution 1.0, friction 0) in a 15 x 15 m box. Spawn positions come from `std::random_device`, so every run differs slightly; use a fixed seed (`std::mt19937 gen(12345);`) for exact comparisons.
- Build: Release preset, started without the debugger (Ctrl+F5), windowed 1280x720. Rendering is a small part of this frame, so fullscreen gives about the same physics numbers.
- Physics: fixed 1/120 s steps, at most 4 steps per frame (`Scene::Update`).
- Hardware: Intel Core i5-13600KF, NVIDIA GeForce RTX 4060.
- Date: 2026-11-18, branch `main` at 570e61f plus local changes.

How to measure

1. Build the Release preset and start with Ctrl+F5.
2. Let it run about 8-10 seconds (press P for a live report every second).
3. Close normally (Esc or the window's X). The summary prints to the console window. Stopping from Visual Studio skips it.
4. Profiled sections are the `PROFILE_SCOPE` blocks in `PhysicsWorld::Step` (`Physics/PhysicsWorld.cpp`); the profiler is `Core/Profiler.h/.cpp`.

Result (2000 balls)

```
=========================== PROFILE SUMMARY ===========================
run time 7.7 s | 87 frames
average  11.2 fps | 88.94 ms per frame
best     84.76 ms (12 fps) | worst 95.50 ms (10 fps)

  section                          total ms   ms/frame  % frame  ms per call  calls/frame
  Physics: integrate                  107.3      1.233     1.4%        0.308         4.00
  Physics: broad phase               7299.1     83.898    94.3%       20.974         4.00
  Physics: narrow phase               139.5      1.604     1.8%        0.401         4.00
  Physics: solver                      44.0      0.506     0.6%        0.126         4.00
  Physics: correction + sleep           3.9      0.045     0.1%        0.011         4.00
=======================================================================
```

- The broad phase takes about 21 ms per physics step, 94% of the frame. One step has a budget of 8.33 ms at 120 steps per second.
- `calls/frame` 4.00 means physics is at the steps-per-frame cap: it can't keep up, so the simulation runs in slow motion.
- Earlier measurement at 1500 balls (standalone physics test, no rendering): 14.55 ms per step, broad phase 13.01 ms. It checked 1,133,265 pairs per step and found 3,841 actually overlapping.

Goals for the new broad phase

- Broad phase well under 1 ms per call at 2000 balls.
- `calls/frame` below 4 (physics keeps up with real time again).
- Same pairs as the brute force version (compare the two on the same step; a missing pair means objects pass through each other).

Broad phase comparison: brute force vs sweep and prune

The sweep and prune broad phase sorts colliders by AABB min x, then only compares each one with the colliders that start before it ends on x.

Setup: same scene, build flags and hardware as the baseline above, with two differences: balls have radius 0.25 (as in the current `BallDisplay`) and spawn from a fixed seed (12345). Measured 2026-12-25 from a separate benchmark copy of the project. The ball count was set per run; `BallDisplay` itself currently spawns 1000.

"First version" is the initial sweep, whose z test in `checkOverlapYZ` compared y twice by mistake. "Current" is the code now in `PhysicsWorld::BroadPhase`, with that test corrected and colliders on the same object skipped.

Full game, 2000 balls, windowed 1280x720, one 10 s run each

| | Brute force | Sweep and prune (first version) | Sweep and prune (current) |
|---|---|---|---|
| Average fps | 11.2 | 259.2 | 394.7 |
| Average frame | 89.09 ms | 3.86 ms | 2.53 ms |
| Worst frame | 96.16 ms | 18.38 ms | 7.40 ms |
| Broad phase per step | 21.02 ms | 1.15 ms | 1.32 ms |
| Narrow phase per step | 0.40 ms | 3.15 ms | 0.32 ms |
| Physics steps per frame | 4.00 (capped, slow motion) | 0.46 | 0.30 |

Physics only (no rendering), average of 3 runs of 300 steps

| Balls | Version | Broad phase | Narrow phase | Whole step |
|---|---|---|---|---|
| 500 | Brute force | 1.39 ms | 0.04 ms | 1.51 ms |
| 500 | Sweep (first version) | 0.12 ms | 0.29 ms | 0.50 ms |
| 500 | Sweep (current) | 0.13 ms | 0.03 ms | 0.25 ms |
| 1000 | Brute force | 5.43 ms | 0.12 ms | 5.74 ms |
| 1000 | Sweep (first version) | 0.35 ms | 0.96 ms | 1.50 ms |
| 1000 | Sweep (current) | 0.41 ms | 0.10 ms | 0.70 ms |
| 2000 | Brute force | 21.08 ms | 0.39 ms | 21.92 ms |
| 2000 | Sweep (first version) | 1.15 ms | 3.08 ms | 4.67 ms |
| 2000 | Sweep (current) | 1.35 ms | 0.33 ms | 2.13 ms |

Pairs per step at 2000 balls (all versions run on the same 600 steps)

| | Brute force | Sweep (first version) | Sweep (current) |
|---|---|---|---|
| Pairs compared | 2,011,015 | 144,279 | 144,279 |
| Pairs sent to the narrow phase | 1,221 | 15,166 | 1,221 |

- At 2000 balls the current broad phase is about 16x faster than brute force, and the whole physics step about 10x faster.
- The current version finds exactly the same pairs as brute force (checked on 600 steps each at 500, 1000 and 2000 balls).
- The first version missed no pairs, but sent about 12x too many to the narrow phase, which cost about 2.7 ms per step.
- Goals: physics keeps up with real time again and the pairs match. Still open: broad phase under 1 ms per call at 2000 balls (now about 1.35 ms).

Contributing

Follow the existing coding patterns. Keep changes minimal and run the project to verify there are no regressions. If making physics changes, test stacks and resting contacts and tune solver parameters accordingly.

License

Check for a license file in the repository root before reuse.
