# ULTIMATE RACING WORLD — Enhanced Edition

Native C++20 3D racing prototype using raylib. The current upgrade adds more responsive steering, selectable handling presets, drift/handbrake behavior, nitro boost, road-surface grip, off-road drag, car-to-car impact response, damage feedback, dust and tire-smoke particles, a minimap, and a larger scenic circuit with mountains, trees, a lake, trackside structures, barriers, and lighting props.

## Controls
- W / Up: accelerate
- S / Down: brake / reverse
- A / Left and D / Right: steer
- Space: handbrake / drift
- Left Shift: nitro boost
- C: switch chase / cockpit / overhead camera
- M: toggle minimap
- R: restart race
- Escape: pause / resume

## Handling presets
Choose Arcade, Balanced, or Simulation on the title screen with keys 1, 2, or 3.

## Build
`cmake -S . -B build` then `cmake --build build --config Release`.

A GitHub Actions workflow builds a Windows x64 executable and packages it as a downloadable artifact.