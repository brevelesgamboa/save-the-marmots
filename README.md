# CSC-4710 Program 4

## Build and Run

```sh
cmake -S . -B build
cmake --build build
./build/P3Base resources
```

## Controls

**W / S** Move forward / backward
**A / D** Strafe left / right 
**Space / Left Ctrl** Fly upward / downward
**Left Shift** Sprint (boost camera speed) 
**Mouse** Look around  
**G** Toggle cinematic camera tour 
**C** Toggle collision detection ON / OFF 
**Q / E** Move point light left / right 
**M** Toggle car paint shade (light / dark blue) 
**Esc** Exit application 

## Features & Notes

- **Collision Detection (`C`)**: Implemented with an Axis-Aligned Bounding Box (AABB) system 
- **Scene**:
  - **Landing Site**: Spawn pad with vehicle
  - **Skyscrapers**: Buildings with jump pads and dogs to save
  - **Crater**: Impact crater placeholder 
  ## Credits
- Honda Fit 3D model created in Blender.
- Space skybox texture from [OpenGameArt](https://opengameart.org/content/seamless-space-backgrounds).
