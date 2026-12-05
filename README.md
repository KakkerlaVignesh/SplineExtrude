# Textured geometry along a Catmull-Rom spline (C++17, OpenGL 3.3)

## Build
Needs CMake 3.16+, Git, a C++17 compiler, and internet on the first build (downloads GLFW and stb).

Windows (Visual Studio 2022):

    cmake -S . -B build
    cmake --build build --config Release
    build\Release\SplineExtrude.exe assets\points.txt assets\road.png 0.4

Linux (Ubuntu: install build-essential cmake git libgl1-mesa-dev libx11-dev
libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libxkbcommon-dev):

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build
    ./build/SplineExtrude assets/points.txt assets/road.png 0.4

## Usage
    SplineExtrude <points.txt> <texture.png|jpg> <width> [--segments N] [--wireframe] [--screenshot out.png]

Points file: one `x,y` per line. Width is in the same units as the points.

Keys: W wireframe, T texture, L centre line, P points, Up/Down width,
Left/Right segments per span, S save screenshot.png, Esc quit.

## Method
1. Uniform Catmull-Rom through all points; end neighbours are mirrored (2*P0 - P1).
2. The analytic derivative gives the tangent; rotating it 90 degrees gives the normal.
3. Each sample is offset by +/- width/2 along the normal and drawn as a triangle strip.
4. U follows arc length (keeps the texture's aspect ratio), V runs across the width.

## Limitations
- 2D (XY plane) only.
- The inner edge folds over itself when width/2 exceeds the local radius of curvature.
  For the supplied points this happens above a width of about 0.47.
- Sampling is uniform in t, so segment lengths vary with point spacing.
- Tested on Windows and Linux
## Output
![Textured](screenshots/textured.png)

![Wireframe](screenshots/wireframe.png)
