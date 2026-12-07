# Face3

Cute, animated **whole faces** for robots: expressive eyes, brows, mouths, blush and little emotional details.

<p align="center"><img src="docs/images/demo.gif" width="720" alt="Face3 changing expressions with continuous whole-face animation"></p>

![C++11](https://img.shields.io/badge/core-C%2B%2B11-blue)
![Arduino](https://img.shields.io/badge/framework-Arduino-00979D)
![License](https://img.shields.io/badge/license-Apache--2.0-green)

Face3 is a new library, with its own API and renderer. It takes inspiration from kawaii faces and the earlier eye-focused experiments, then animates the entire expression together. All artwork is generated from geometry. No bitmap collection, sprite sheet or stock image is needed.

## Expressions

![Sixteen full-face presets](docs/images/expressions.png)

Neutral · Happy · Laugh · Love · Shy · Wink · Surprised · Sad · Cry · Angry · Suspicious · Sleepy · Kiss · Playful · Excited · Scared

- **Continuous transitions:** each contour point and facial parameter has a critically damped spring. A new target preserves both position and velocity.
- **Independent animation layers:** expression, gaze, blink, breathing, bounce and shake coexist.
- **Whole-face control:** two editable eye contours, asymmetric brows, a morphing mouth, tongue, tooth, blush, tears, sweat and sparkles.
- **Small, portable core:** C++11, no Arduino dependency, no heap allocation in the animation or renderer.
- **Display-independent drawing:** RGB565 spans into a RAM buffer, with an included sprite adapter.
- **Smooth edges:** horizontal area coverage and two vertical samples, with an optional faster hard-edge mode.
- **Deterministic simulator:** generates these images using the actual library. A live Windows preview also runs the actual library.

## Try it on your PC

Build with CMake and a C++ compiler. On Windows, Visual Studio 2022 with the Desktop development with C++ workload is enough:

```powershell
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
.\build\tools\simulator\Release\face3_preview.exe
```

| Control | Action |
|---|---|
| Left / right arrows | Previous / next expression, stop the automatic gallery |
| Mouse | Look toward the pointer |
| Space | Blink |
| A | Toggle automatic expression changes |
| T | Cycle Midnight, Paper and Mint themes |
| Q | Toggle antialiasing |
| Escape | Close |

The preview draws a 480 × 270 face and requests a frame every 16 ms. It is a real-time desktop preview, not an ESP32 performance measurement.

## Arduino installation

1. Copy this folder into your sketchbook's `libraries/Face3` directory, then restart Arduino IDE. This version is local and is not published in Library Manager.
2. Install the **esp32 by Espressif Systems** board package. The examples are verified against core **4.0.0**. Its Board Manager URL is `https://espressif.github.io/arduino-esp32/package_esp32_index.json`.
3. Install **M5Unified 0.3.1** and **M5GFX 0.3.1**, the versions used for verification. The Face3 core itself has no library dependencies.
4. Choose **M5StickCPlus** in Tools → Board, then open **File → Examples → Face3 → Minimal**.
5. Upload. Button A changes to Love; button B blinks.

The example source is in [examples/Minimal](examples/Minimal/Minimal.ino). Its complete loop stays responsive while the expression changes:

```cpp
// Inside the frame scheduler in the Minimal example:
face.update(millis());
face.render(surface);
buffer.pushSprite(0, 0);
```

Keep the 16-bit sprite allocated between frames. The examples check allocation failure before drawing.

| Example | Purpose | Buttons |
|---|---|---|
| [Minimal](examples/Minimal/Minimal.ino) | A small integration with M5Unified | A: Love, B: blink |
| [ExpressionGallery](examples/ExpressionGallery/ExpressionGallery.ino) | All expressions, animated gaze, serial FPS and worst frame cost | A: next, B: toggle auto and blink |
| [CustomFace](examples/CustomFace/CustomFace.ino) | An asymmetric custom expression and the Paper theme | A: custom / neutral, B: slow blink |

## Animation model

For each coordinate or parameter, Face3 stores a value, a velocity and a target. It evaluates a critically damped spring in closed form:

```text
d = value - target
c = velocity + omega * d
value(t + dt)    = target + (d + c * dt) * exp(-omega * dt)
velocity(t + dt) = (velocity - omega * c * dt) * exp(-omega * dt)
```

This gives consistent expression motion at different update rates. Retargeting changes the target and response speed while keeping the ongoing motion. `responseMs` is approximately the time for a stationary step to settle 99%, rather than an animation deadline. An interrupted spring can briefly continue in its previous direction.

Both eyes always have 32 corresponding contour points. The mouth always has the same upper and lower contour topology: `curve`, `open`, `cat` and `round` continuously turn it into smiles, frowns, open mouths, cat mouths and O shapes. Features do not swap between discrete images. Tears and sparkles fade in as their weights increase.

Blinking uses a separate smooth closing/opening envelope. Gaze has its own spring. Idle phases continue through expression changes. `update()` and `render()` are separate, so your robot's control loop can update animation without sending a frame every iteration.

### Rapid interruption demo

![An expression target changes every 200 ms, before the previous transition finishes](docs/images/interruptions.gif)

The target changes every **200 ms**, with a **700 ms** response. The face keeps moving through intermediate expressions, then settles to Neutral before the clip repeats.

### Blink and gaze

![Independent blink and gaze animation](docs/images/blink.gif)

## API

All public types are in namespace `face3`. Include `<Face3.h>`.

| Method | Behavior |
|---|---|
| `express(Emotion, uint16_t responseMs = 450)` | Retarget the complete face to a preset |
| `transitionTo(const Pose&, uint16_t responseMs = 450)` | Retarget to a custom pose; clamp response to 40–10000 ms |
| `snapTo(const Pose&)` | Set a pose immediately and clear expression velocities; gaze and blinking are independent |
| `lookAt(float x, float y)` | Set a gaze target in −1…1; positive Y looks down |
| `blink(uint16_t durationMs = 180)` | Start a blink; ignore a request while already blinking; clamp to 80–1000 ms |
| `setAutoBlink(bool)` | Enable / disable future automatic blinks; an active blink finishes |
| `setIdle(bool)` | Enable / disable breathing, bounce and shake |
| `seed(uint32_t)` | Seed the automatic blink interval generator |
| `update(uint32_t nowMs)` | Advance from a monotonic millisecond clock, including uint32 rollover |
| `render(Surface&, const Theme& = Theme::midnight(), bool antialias = true)` | Clear and draw one frame into the supplied buffer |
| `pose()` / `target()` | Read the current animated / target pose |

Call `update()` once to establish the clock. Later calls advance by the unsigned difference between timestamps. Call it at least once per full uint32 clock cycle. A long pause settles expression springs rather than requiring catch-up frames. Idle and blink visuals are sampled at the caller's frame rate.

### Make your own expression

Start with a preset, edit it and send it as a new target. For example, [CustomFace](examples/CustomFace/CustomFace.ino) changes the two eyes independently and combines a cat mouth, tongue and sparkles.

| Pose field | Units / useful range |
|---|---|
| `eyes[0]`, `eyes[1]` | Screen-left / screen-right; no implicit mirroring |
| Eye `outline[32]` | Normalized contour, generally −1…1; keep point order for clean morphs |
| Eye `x`, `y`, `width`, `height` | Design coordinates; width / height are half extents |
| Eye `highlight` | 0…1; fade it out for custom symbolic eye shapes |
| Brow `y`, `tilt`, `arch`, `opacity` | Vertical position, endpoint tilt, center curvature, 0…1 opacity |
| Mouth `x`, `y`, `width` | Position and half-width |
| Mouth `curve` | Positive smile, negative frown |
| Mouth `open` | Opening height, 0 for closed |
| Mouth `cat`, `round` | 0…1, cat curvature / symmetric round opening |
| Mouth `tongue`, `tooth` | 0…1 |
| `blush`, `tears`, `sweat`, `sparkles` | 0…1 |
| `x`, `y`, `roll`, `scale` | Whole-face offset, degrees and scale |
| `breath`, `bounce`, `shake` | Idle motion amplitudes; disable these layers with `setIdle(false)` |

`Pose::shape(EyePose&, EyeShape)` fills the contour with Round, Happy, Closed, Heart, Star or Squeezed geometry. It leaves the eye's position, size and highlight weight unchanged. Custom poses should contain finite values and sensible dimensions.

Design coordinates use a **240 × 135** canvas, centered at (0, 0), with positive Y downward. Rendering preserves aspect ratio and centers the design on the available display. It can also draw at 128 × 64:

![Full face at 128 by 64 pixels, enlarged three times](docs/images/small.png)

### Themes and surfaces

`Theme::midnight()`, `Theme::paper()` and `Theme::mint()` return editable RGB565 palettes: `background`, `ink`, `blush`, `accent`, `tongue`, `shine`. The last color is used for eye glints and the tooth detail.

`adapters/SpriteSurface.h` wraps `M5Canvas`, or a sprite with the same `width`, `height`, `fillSprite`, `readPixel` and `fillRect` API. Only M5Canvas has been checked with an embedded build. Call the sprite's `pushSprite()` yourself after rendering.

For another graphics library, implement [Surface](src/Face3.h): `width()`, `height()`, `clear()`, `pixel()` and `span()`. All colors are RGB565. The renderer clips writes and uses readback for edge and opacity blending. Use a RAM surface; physical display reads can be very slow. Present once after the frame is complete.

## Fluid animation on hardware

The examples request **60 FPS** with a non-blocking scheduler. They do not use `delay()` to run an animation. Actual FPS depends on the CPU, screen dimensions, SPI bus and transfer path. A desktop GIF cannot establish the ESP32's frame rate.

- A 240 × 135 RGB565 sprite needs **64,800 bytes**. At 320 × 240, it needs **153,600 bytes**, plus graphics-library overhead.
- The core allocates no heap memory per frame. The application owns the display buffer. The rasterizer uses fixed stack scratch and sends opaque runs as spans.
- The native build uses **2,056 bytes per Face** and **664 bytes per Pose**. Layout can vary by target; allow several KB of stack for rendering as well as the separate framebuffer.
- The renderer does not synchronize with the panel's vertical blanking. Drawing offscreen and transferring once avoids visible clearing and intermediate feature updates; hardware tearing can still depend on the display driver.
- Check the real device with **ExpressionGallery** at 115200 baud. It reports achieved FPS and worst update + render + transfer time every two seconds.
- If a frame exceeds the 16.67 ms budget, try `face.render(surface, theme, false)`, a smaller buffer, or an appropriate faster transfer configuration in your display driver. Avoid adding delays or replaying a backlog of frames.
- The core's runtime state and stack use make an ESP32-class board a practical target. An AVR with 2 KB SRAM is too small for this full-face implementation and framebuffer.

## Verification and hardware status

| Target | Status |
|---|---|
| Windows / MSVC 19.44, C++11 core | Native library, simulator, tests and preview compiled |
| M5StickC Plus, core 4.0.0, M5Unified / M5GFX 0.3.1 | All three examples compiled. Not tested on hardware |
| Other M5Stack displays | Resolution-independent design; builds and hardware not checked |
| Real robot / real display | No hardware run or hardware FPS measurement yet |

Tests cover different update cadences, velocity continuity on interruption, long pauses, uint32 clock rollover, blink closure and reopening, 1280 pairwise transition renders at five display sizes, deterministic output and offscreen clipping. [Verification notes](docs/verification.md) record the exact checks and limits.

## Regenerate the visuals

Install ImageMagick, then run:

```powershell
.\tools\simulator\make_images.ps1
```

This builds the native code, runs tests, renders actual Face3 frames and generates the PNG/GIF files in `docs/images`. Intermediates and timing measurements stay under the ignored `build/frames` directory. See [the simulator guide](tools/simulator/README.md) for other platforms and recording details.

## Structure

```text
src/                  Animation, presets, rasterizer and sprite adapter
examples/             Three complete Arduino sketches
tests/                Native behavior and rendering checks
tools/simulator/      Offline recorder, live Windows preview and image script
docs/images/          Generated original artwork
```

## License

[Apache-2.0](LICENSE). Copyright © 2026 Luis Llamas.

Made by [Luis Llamas](https://www.luisllamas.es).
