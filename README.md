# ULTIMATE RACING WORLD

Native Windows 3D racing game prototype in C++20 using raylib and CMake.

## Controls
- W / Up: accelerate
- S / Down: brake / reverse
- A / Left and D / Right: steer
- Space: handbrake
- C: switch chase, cockpit, and overhead cameras
- R: reset race
- Escape: pause / resume

Choose Arcade, Balanced, or Simulation handling on the title screen (1, 2, 3). Press Enter to race.

## Build
Run `cmake -S . -B build` then `cmake --build build --config Release`.

GitHub Actions builds a Windows x64 executable and packages it as a downloadable workflow artifact.