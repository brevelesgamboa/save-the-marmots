# Save the Marmots

## Build and Run

Requires CMake, GLFW 3, GLM, and OpenGL 3.3+.

```sh
cmake -S . -B build
cmake --build build
./build/P3Base resources
```

## Controls

- **W/S** Drive; **A/D** steer; **Shift** boost with sparks.
- **F** Switch driving/free camera; **T** reset car.
- Free camera: **WASD** move, **mouse** look, **Space/Ctrl** up/down, **Left Shift** faster.
- **B** Robot overview; **G** camera tour.
- **P** Pause/resume robots; **R** reset robots.
- **1/2/3** Toggle separation/alignment/leader following.
- **K** Robot sparks; hold for continuous emission.
- **C** Toggle collisions; **Q/E** move light; **M** change paint; **Esc** exit.

## Features & Notes

Textured car and marmot with robot flocking. Robots follow a leader, stay apart,
match direction, and avoid four rocks. Sparks have different colors, fall, fade,
and respawn.

## Planned Next

Car/robot hit detection, then procedural terrain, bounce pads, and meteor waves.

## Credits

- Scene/particle starter and spark opacity texture by Z. Wood, S. Sueda, and I. Dunn.
- Honda Fit 3D model created in Blender.
- Space skybox texture from [OpenGameArt](https://opengameart.org/content/seamless-space-backgrounds).
