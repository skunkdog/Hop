# hop

A small 3D platformer written in C with OpenGL 3.3.

## Requirements

- C11 compiler, make, pkg-config
- GLFW 3.3+ and cglm development headers
- OpenGL 3.3 capable GPU/driver

## Build and run

    make
    ./build/hop

Headless smoke test (no window, no GL context):

    ./build/hop --headless --frames 600

Unit tests:

    make test

## Controls

    W A S D       move
    Space / Ctrl  up / down
    Shift         sprint
    Mouse         look
    Tab           release / capture cursor
    Esc           quit

## Layout

    src/core      logging, timing, input state, RNG
    src/gfx       shaders, meshes, textures, camera, renderer, text
    src/platform  GLFW window and event wiring
    src/game      gameplay (fixed 60 Hz simulation)

Coordinates are Y-up, right-handed, one unit per meter. Levels are plain-text
files under `assets/levels`.

## License

MIT. Single-header libraries in `third_party/` are public domain (stb).
