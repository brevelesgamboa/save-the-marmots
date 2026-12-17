Save the Marmots
================

CS 4710 final project. Drive around two cities and surrounding hills, pick up
flying marmots (up to 3 on your roof), and deliver them to the orange landing
pad while dodging robot lasers and meteors.

How to Compile and Run
----------------------
Requires CMake (3.10+), a C++14 compiler, GLFW 3, GLM, and OpenGL 3.3+.
On Linux, links against GL, dl, pthread, and m (handled automatically by CMake).

From the project root directory:
  cmake -S . -B build
  cmake --build build
  ./build/P3Base resources

(If run from inside build/, ./P3Base will automatically fall back to ../resources.)

Controls
--------
WASD             Drive / reverse / steer
Shift            Boost
Space            Drift
V                Jump
Mouse / Arrows   Move camera (Right-Click to reset)
1 / 2 / 3        Normal, Hard, or Very Hard on start menu
Enter / Space    Start game from menu
H                Toggle controls/help screen
R / N / T        Retry same seed / new terrain seed / reset car
U                Mute / unmute music
Esc              Quit

Dev Mode (press F1 to toggle):
9                Camera testing lab
Tab / [ ] / - =  Select and tune camera parameters (Backspace to reset)
0                Skip to final 9 marmots (meteor + fast music transition)
F / B / G        Toggle free camera / overview / spline camera tour
C / P            Toggle collision / pause robots
Q / E            Move directional light
1 / 2 / 3        Toggle boid separation / alignment / cohesion
K / M            Trigger robot sparks / toggle car paint shade

Credits
-------
- Starter framework and spark texture by Z. Wood, S. Sueda, and I. Dunn.
- Car model and marmot model created in Blender.
- Space skybox texture from OpenGameArt (seamless-space-backgrounds).
- Audio playback via miniaudio (ext/miniaudio.h, MIT-0 / public domain).
