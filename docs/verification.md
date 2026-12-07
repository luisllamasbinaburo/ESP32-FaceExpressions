# Verification

Date: 2026-12-07. This is a new implementation; no previous hardware test is inherited.

## Native

- Visual Studio 2022, MSVC 19.44.35228, Windows SDK 10.0.26100.0.
- Core requests C++11 in CMake and compiles with `/W4 /WX`; strict C++11 compatibility is separately verified by GCC below.
- Native regression tests pass in Release mode with explicit checks that remain active under `NDEBUG`.
- Different update intervals reach the same expression state.
- Retargeting preserves position and forward velocity while the mouth is opening.
- A long update pause remains finite and settles the expression.
- Unsigned millisecond rollover produces the same result as a normal clock.
- Blink begins at zero closure, closes, then returns to zero.
- All 16 × 16 preset pairs rendered during transitions at widths 1, 64, 128, 240 and 640, including antialiasing disabled at width 64. Surface reads and writes are bounds-checked by the simulator.
- Repeated identical state rendering produces identical pixels; a heavily offset, rotated pose clips safely.
- Native sizes: `sizeof(Face) == 2056`, `sizeof(Pose) == 664` bytes. The separately allocated RGB565 display buffer is not included.

## Embedded

Installed versions: ESP32 core 4.0.0, M5Unified 0.3.1 and M5GFX 0.3.1.

The core also compiles directly with the installed Xtensa ESP32 GCC toolchain using `-std=c++11 -Wall -Wextra -Wpedantic -Werror -fno-exceptions -fno-rtti -Os`.

All three examples compiled successfully for M5StickC Plus (`esp32:esp32:m5stack_stickc_plus`). Arduino IDE's board name is `M5StickCPlus`.

| Example | Flash bytes | Static RAM bytes |
|---|---:|---:|
| Minimal | 517,619 | 29,828 |
| ExpressionGallery | 518,527 | 29,852 |
| CustomFace | 517,747 | 29,828 |

The 64,800-byte sprite is allocated at runtime and is not included in the static RAM figures. These sizes include M5Unified and M5GFX, not only Face3.

With `arduino-cli` on the PATH, run from the library root:

```sh
arduino-cli compile --fqbn esp32:esp32:m5stack_stickc_plus --library . examples/Minimal
arduino-cli compile --fqbn esp32:esp32:m5stack_stickc_plus --library . examples/ExpressionGallery
arduino-cli compile --fqbn esp32:esp32:m5stack_stickc_plus --library . examples/CustomFace
```

## Generated visuals

- The full `tools/simulator/make_images.ps1` workflow completed successfully: native build, tests, real library frame recording, GIF encoding and PNG gallery generation.
- All linked images and local README targets exist and were visually inspected.
- Main demo: 432 frames, 14.4 seconds. It returns to settled Neutral, front gaze and open eyes before repeating.
- Interruption clip: 180 frames, 6 seconds, ending in settled Neutral. Blink clip: 90 frames, 3 seconds.
- GIF delays repeat 30/30/40 ms. All three GIFs are below 3 MB.
- All assets are original procedural Face3 output; the inspiration images are not distributed here.
- No changes were made to Faces2. No remote repository, upload or publication was created.

## Limits

No device has been flashed. No physical display, button, memory-allocation result, panel tearing behavior or sustained hardware FPS has been measured. ExpressionGallery reports actual FPS and worst complete frame cost over serial for that check.

The desktop simulator exercises the actual core and renderer, not the Arduino sketch's M5 initialization or SPI transfer. The Windows preview has been compiled; interactive controls still require a human run.
