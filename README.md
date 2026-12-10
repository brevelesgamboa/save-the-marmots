# Save the Marmots

## Build and Run

Requires CMake, GLFW 3, GLM, and OpenGL 3.3+.

```sh
cmake -S . -B build
cmake --build build
./build/P3Base resources
```

## Controls

- **W/S** Accelerate / brake then reverse; **A/D** steer; **Space** handbrake/drift; **V** rocket-assisted low-gravity jump.
- **Shift** Forward boost with sparks. Release throttle to coast.
- **F** Switch driving/free camera; **T** reset car.
- Free camera: **WASD** move, **mouse** look, **Space/Ctrl** up/down, **Left Shift** faster.
- **B** Robot overview; **G** camera tour.
- **P** Pause/resume robots; **R** reset robots.
- **1/2/3** Toggle separation/alignment/leader following.
- **K** Robot sparks; hold for continuous emission.
- **C** Toggle collisions; **Q/E** move light; **M** change paint; **Esc** exit.

## Features & Notes

Textured buildings, industrial factory, concrete plazas, asphalt streets, boost arrow pads,
car, marmots, pink jetpacks, corner rockets, and seeded lunar terrain with per-pixel
Blinn-Phong lighting, plus a textured sky background.
Flat city streets, factory yards, craters, cyan boost pads, and corner rocket pads blend into rolling lunar hills
and an outer hazard border (crossing past the safe zone deals rapid damage and draws direct
meteor strikes); the car, free camera, rocks, marmots, and robots ground to the terrain triangles.
Falling meteors with blazing particle trails gradually ramp up over time and saved progress (also
striking directly across the regular city districts during the final 10 marmots), despawning when
they impact the ground or travel past the outer boundary.
Hovering jetpack marmots patrol streets, craters, and corner rockets or circle around
jumpable street rocks; nearby marmots display a consistent bright green 2D HUD icon
(expanding map-wide for the final 10 marmots).
Tag all hovering marmots (stacking up to 3 on the roof) and return them to the orange
landing pad to save them. Hitting walls, rocks, or another marmot while your roof
is full costs 5 health; leader robots (including solo rocket guards) telegraph and shoot
dodgeable eye lasers for 10 damage.
Animated robots patrol the factory yard and city streets in groups, follow a
leader, stay apart, match direction, and avoid buildings and rocks. Sparks have
different colors, fall, fade, and respawn.
Car hits destroy robots with spark bursts; **R** restores robots and marmots. Hold
**Space** while steering at speed to drift, then release it to regain grip.

## Credits

- Scene/particle starter and spark opacity texture by Z. Wood, S. Sueda, and I. Dunn.
- Honda Fit 3D model created in Blender.
- Space skybox texture from [OpenGameArt](https://opengameart.org/content/seamless-space-backgrounds).
