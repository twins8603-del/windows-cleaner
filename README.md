# ULTIMATE RACING WORLD — Enhanced Edition

Native C++20 3D racing prototype using raylib. This upgrade adds keyboard and controller input, speed-sensitive steering, drift/handbrake behavior, nitro, surface-aware grip and drag, impact response and damage, tire smoke and dust, a minimap, and a scenic circuit with mountains, forest, lake, stands, barriers, and trackside lighting.

## Keyboard
- W / Up: accelerate
- S / Down: brake / reverse
- A / Left and D / Right: steer
- Space: handbrake / drift
- Left Shift: nitro boost
- C: switch chase / cockpit / overhead camera
- M: toggle minimap
- R: restart race
- Escape: pause / resume

## Controller
- Left stick: steer
- Right trigger: accelerate
- Left trigger: brake
- South face button: handbrake
- East face button: nitro
- Menu button: pause

## Handling presets
Choose Arcade, Balanced, or Simulation on the title screen with keys 1, 2, or 3.

## Build
`cmake -S . -B build` then `cmake --build build --config Release`.

GitHub Actions builds a Windows x64 executable and packages it as an artifact.