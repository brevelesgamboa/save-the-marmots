# Save the Marmots

CS 4710 final project. Drive around two cities and surrounding hills, pick up flying marmots (up to 3 on your roof), and deliver them to the orange pad while dodging robot lasers and meteors.

## Build and Run

Requires CMake, GLFW 3, GLM, and OpenGL 3.3+.

```sh
cmake -S . -B build
cmake --build build
./build/P3Base resources
```

## Controls

- `WASD` drive / reverse / steer
- `Shift` boost, `Space` drift, `V` jump
- `Mouse / Arrows` move camera (`Right-Click` to reset)
- `1 / 2 / 3` Normal, Hard, or Very Hard on the start menu (`Enter` / `Space` to play, `H` toggle help)
- `R` retry seed, `N` new terrain seed, `T` reset car, `U` mute music, `Esc` quit
- `F1` dev mode (`9` camera lab, `Tab`/`[`/`]`/`-`/`=`/`Backspace` camera tuner, `0` final stretch, `F`/`B`/`G` cameras, `C` collision, `P` pause bots)

## Credits

- Starter framework and spark texture by Z. Wood, S. Sueda, and I. Dunn.
- Car model and marmot model created in Blender.
- Space skybox texture from [OpenGameArt](https://opengameart.org/content/seamless-space-backgrounds).
- Audio playback via [miniaudio](https://miniaud.io) (MIT-0 / public domain).
