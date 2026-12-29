# ULTIMATE RACING WORLD

This repository is now being used for the ULTIMATE RACING WORLD native Windows racing-game project, as requested.

The game is a C++20 3D driving prototype built with raylib and CMake. It features a procedural circuit, chase and cockpit cameras, AI rivals, driving physics, collision response, a race menu, and a Windows release workflow.

## Build locally

Install CMake 3.24+ and a C++20 compiler, then:

```powershell
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

## Controls

- W / Up: accelerate
- S / Down: brake / reverse
- A / Left, D / Right: steer
- Space: handbrake
- C: switch camera
- R: reset car
- Escape: pause / menu

GitHub Actions builds a Windows release package on pushes to `main`.

This is an indie game prototype under active development, not a commercial AAA game.