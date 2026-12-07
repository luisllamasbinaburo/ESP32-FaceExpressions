# Face3 simulator

Both executables link `src/Face3.cpp`. The simulator surface implements the same RGB565 span/readback interface used by the Arduino sprite adapter. No separate animation implementation, browser approximation or artwork mock is used.

## Build

From the repository root:

```sh
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

On Linux/macOS, the offline executable is `build/tools/simulator/face3_sim`. On Windows with Visual Studio, it is `build/tools/simulator/Release/face3_sim.exe`.

## Live Windows preview

Run `build/tools/simulator/Release/face3_preview.exe`.

Use the arrows to choose an expression, the mouse for gaze, Space to blink, A to toggle the automatic gallery, T to cycle themes, Q to toggle antialiasing, and Escape to quit. The expression name appears in the window title. Each timer tick computes a new frame from the real library.

The 16 ms Windows timer requests around 60 FPS. Timer scheduling, CPU load and scaling affect the actual rate. This tool does not emulate ESP32 CPU or SPI timing.

## Offline recording

```powershell
.\tools\simulator\make_images.ps1
```

The script requires CMake, a C++ compiler and ImageMagick's `magick` command. It accepts `-OutputDirectory` to change the final image directory. It does not delete build directories.

| Output | Content |
|---|---|
| `docs/images/demo.gif` | Seven expression stages over 14.4 seconds, 30 FPS; settles back to the initial pose |
| `docs/images/interruptions.gif` | New target every 200 ms, response 700 ms; then settles to Neutral, 6 seconds total |
| `docs/images/blink.gif` | Two blinks and independent gaze, 3 seconds |
| `docs/images/expressions.png` | All sixteen original presets |
| `docs/images/<emotion>.png` | Individual preset renders |
| `docs/images/small.png` | A 128 × 64 full face, enlarged three times |
| `build/frames/timing.csv` | PC render time in microseconds per demo frame |

The recorder first writes PPM files with exact RGB565 readback. ImageMagick handles image encoding, text labels and GIF optimization. GIF delays repeat 30, 30 and 40 ms to represent exactly 30 FPS within GIF's centisecond time base. GIF encoding and playback are separate from animation updates: a preview recorded at 30 FPS does not limit the library to 30 FPS.

To produce raw frames on another OS:

```sh
./build/tools/simulator/face3_sim build/frames
```

Use ImageMagick or another image encoder to convert those PPM files. Image generation never reads the inspiration images or the earlier Faces2 implementation.
