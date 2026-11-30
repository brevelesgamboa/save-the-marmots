# CSC-4710 Lab 10

## Build and Run

```sh
cmake -S . -B build
cmake --build build
./build/P3Base resources
```

## Controls

- **W / S** Move camera forward / backward
- **A / D** Strafe left / right
- **Space / Left Ctrl** Fly upward / downward
- **Left Shift** Increase camera speed
- **Mouse** Look around
- **B** Toggle boid overview / free camera
- **P** Pause / resume robots
- **R** Reset robots
- **1 / 2 / 3** Toggle separation / alignment / leader following
- **G** Toggle cinematic camera tour
- **C** Toggle camera collision detection
- **Q / E** Move point light left / right
- **M** Toggle car paint shade
- **Esc** Exit

## Features & Notes

- **Boids**: One gold leader and 17 teal followers with animated arms and legs.
- **Collision Detection**: AABB checks for the camera and predictive sphere checks for robots.
- **Scene**: Moon surface, city buildings, factory yard, four rock obstacles, and a parked car.
- Car movement, procedural terrain, bounce pads, meteor waves, and particles are planned.

## Credits

- Course starter by Z. Wood, S. Sueda, and I. Dunn.
- Honda Fit 3D model created in Blender.
- Space skybox texture from [OpenGameArt](https://opengameart.org/content/seamless-space-backgrounds).
