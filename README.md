# CSC-4710 Lab 10

## Build and Run

```sh
cmake -S . -B build
cmake --build build
./build/P3Base resources
```

## Controls

- **W / S** Drive forward / reverse (move camera in free-camera mode)
- **A / D** Steer while moving (strafe in free-camera mode)
- **F** Toggle driving / free camera
- **T** Reset car
- **Space / Left Ctrl** Fly upward / downward in free-camera mode
- **Left Shift** Increase free-camera speed
- **Mouse** Look around in free-camera mode
- **B** Toggle boid overview / previous camera
- **P** Pause / resume robots
- **R** Reset robots
- **1 / 2 / 3** Toggle separation / alignment / leader following
- **G** Toggle cinematic camera tour
- **C** Toggle car / camera collision detection
- **Q / E** Move point light left / right
- **M** Toggle car paint shade
- **Esc** Exit

## Features & Notes

- **Boids**: One gold leader and 17 teal followers with animated arms and legs.
- **Collision Detection**: AABB checks for the camera and predictive sphere checks for robots.
- **Driving**: Basic forward/reverse movement and steering with a fixed chase camera. Starts in driving mode.
- **Scene**: Moon surface, city buildings, factory yard, and four rock obstacles.
- Procedural terrain, bounce pads, meteor waves, and particles are planned.

## Credits

- Course starter by Z. Wood, S. Sueda, and I. Dunn.
- Honda Fit 3D model created in Blender.
- Space skybox texture from [OpenGameArt](https://opengameart.org/content/seamless-space-backgrounds).
