# FaceExpressions

Cute, animated faces for your robots. Eyes, brows, mouth and little effects melt from one expression into another with fluid, springy motion.

<p align="center"><img src="docs/images/demo.gif" width="504" alt="FaceExpressions on an M5StickC Plus, changing expressions"></p>

<p align="center">
<img src="https://img.shields.io/badge/platform-ESP32-blue" alt="ESP32">
<img src="https://img.shields.io/badge/device-M5StickC%20Plus-orange" alt="M5StickC Plus">
<img src="https://img.shields.io/badge/framework-Arduino-00979D" alt="Arduino">
<img src="https://img.shields.io/badge/core-C%2B%2B11-lightgrey" alt="C++11">
<img src="https://img.shields.io/badge/license-Apache--2.0-green" alt="Apache 2.0">
</p>

A face says a lot more than a pair of eyes. FaceExpressions draws whole kawaii faces: round shiny eyes, `^ ^`, `> <`, hearts, stars, spirals, `x x`, open smiles, `ω` cat mouths, kisses, blush, tears, sweat drops, sleepy `z`... The point is the animation: any expression can turn into any other one, at any moment, without a single jump.

## Expressions

<p align="center"><img src="docs/images/expressions.png" alt="The 24 built-in expressions"></p>

Neutral · Happy · Joy · Love · Shy · Wink · Surprised · Sad · Cry · Angry · Suspicious · Sleepy · Kiss · Playful · Starstruck · Scared · Dizzy · Dead · Smug · Content · Cat · Confused · Flustered · Bored

## Features

- **24 expressions**, each one a plain `Design` struct you can copy and edit.
- **Morphs anything into anything**: a round eye squashes into `^`, folds into `>`, swells into a heart.
- **Interrupt at any time**: a new expression keeps the current position and speed of every point.
- **Alive when idle**: blinks (sometimes double), glances around, breathes, bounces, sways or trembles.
- **Effects**: blush, blush lines, tears, tear streams, sweat, anger mark, `z z z`, floating hearts, sparkles, gloom lines, a rocking `?`.
- **Frame-rate independent**: exact springs, so 20 fps and 70 fps follow the same path.
- **Antialiased** renderer that writes straight into an RGB565 buffer. Any screen size, any aspect ratio.
- **Smooth on M5Stack**: double-buffered DMA output, the CPU draws a frame while the previous one is being sent.
- **Portable core**: C++11, no Arduino, no heap, no display library. 4 themes included.

<p align="center"><img src="docs/images/themes.png" alt="Paper, night, neon and candy themes"></p>

## How it works

<p align="center"><img src="docs/images/morph.gif" width="480" alt="Expressions interrupted every 350 ms, without jumps"></p>

*A new expression every 350 ms: most of them never arrive, and nothing jumps.*

**Everything is a contour with the same sampling.** Each eye is a closed outline of 72 points and the mouth one of 64, always clockwise. Line shapes (`^`, `>`, `-`, spirals, smiles) are built as a ribbon around a centre line, and filled shapes (round eyes, open mouths) as the same ribbon with a variable width. So "round eye" and "happy eye" are the same kind of object, and morphing is just moving each point to its new place. When a new shape is set, its points are rotated around the outline to the order that travels the least, so even unrelated shapes (a cross and a star) take the shortest path.

**Every number is a spring.** Points, highlights, brow angles, blush, tongue, effects and body motion are all damped springs. They are solved exactly over each frame time (a 2x2 matrix per group), so the result does not depend on the frame rate. Springs are slightly underdamped: shapes overshoot a little and settle, which reads as squishy and cute. Parts have different stiffness: the eyes lead, the mouth follows, the body comes last, and every change gives a small squash-and-stretch "pop".

**Life on top.** Blinks morph the eye towards a closed `u` (fast close, slow open), the gaze jumps between random points like real saccades, and the whole face moves a little in parallax (eyes more than mouth) when it looks around. Oscillations (breathing, bounce, tears, sparkles) are periodic functions of time, so they never jump either.

**Rendering.** A scanline rasterizer with 4 sub-scanlines and exact horizontal coverage antialiases every edge, using the non-zero rule so a contour that folds while morphing stays solid. Highlights and tongues are clipped by the eye and mouth contours, so blinks and lids crop them for free. On a PC it takes about 0.17 ms per 240 x 135 frame.

## Hardware

| Device | Status |
|---|---|
| M5StickC Plus | 🟡 all examples compile (esp32 4.0.0, M5Unified 0.3.1), not tested on hardware yet |
| Other M5Stack devices (M5Unified) | should work, not compiled or tested |
| Any other display | use the core with your own buffer (see [Other displays](#other-displays)) |

The face is designed for 240 x 135 (the M5StickC Plus in landscape) and scales to any screen, keeping its proportions.

## Getting started (Arduino IDE)

1. Install the ESP32 boards: *File → Preferences → Additional boards manager URLs*: `https://espressif.github.io/arduino-esp32/package_esp32_index.json`, then *Tools → Board → Boards Manager* and install **esp32 by Espressif Systems** (compiled with 4.0.0).
2. Install **M5Unified** from the Library Manager (compiled with 0.3.1; it brings **M5GFX** 0.3.1).
3. Download this repository (*Code → Download ZIP*) and add it with *Sketch → Include Library → Add .ZIP Library*, or clone it into your `Arduino/libraries` folder.
4. Select *Tools → Board → esp32 → M5StickCPlus*.
5. Open *File → Examples → FaceExpressions → Basic* and upload.

Or from the command line, inside this folder:

```sh
arduino-cli compile -b esp32:esp32:m5stack_stickc_plus --library . examples/Basic
```

## Usage

```cpp
#include <M5Unified.h>
#include <FaceExpressions.h>
#include <FaceExpressionsM5.h>

faces::Face face;
faces::M5Screen screen(M5.Display);

void setup() {
    M5.begin();
    M5.Display.setRotation(1);
    screen.begin();
    face.setExpression(faces::Expression::Happy);
}

void loop() {
    M5.update();
    if (M5.BtnA.wasPressed()) face.setExpression(faces::Expression::Love);
    face.updateMicros(micros());
    screen.draw(face);
}
```

There is no `delay()` and no animation queue: call `setExpression()` whenever you want, the face takes care of the rest.

| Method | What it does |
|---|---|
| `setExpression(e, ms = 450)` | Morph to a preset in about `ms` milliseconds |
| `setDesign(design, ms)` | Morph to your own design |
| `snapTo(e)` | Jump without animation |
| `lookAt(x, y)` | Look somewhere, -1..1 (turns off look-around) |
| `setLookAround(bool)` | Random glances on its own (default on) |
| `blink()` / `setAutoBlink(bool)` | Blink now / blink on its own (default on) |
| `setIdle(bool)` | Breathing, bounce, sway and shake (default on) |
| `update(ms)` / `updateMicros(us)` | Advance the animation, once per frame |
| `render(frame, theme)` | Draw into an RGB565 `FrameBuffer` |
| `expressionName(e)` / `expressionFromName(text, e)` | Names, case-insensitive |

`M5Screen` has `begin()`, `draw(face, theme)`, and for overlays `render()`, `canvas()` (an `M5Canvas` to draw text on) and `present()`. `fps()` reports the real frame rate.

### Your own expressions

A `Design` holds two eyes, two brows, a mouth, effects and motion, in pixels of a 240 x 135 face centred at (0, 0). Eyes and brows are described for the left side and mirrored, so `x` is the distance from the centre.

```cpp
faces::Design d = faces::Design::preset(faces::Expression::Happy);
d.eyes[1].shape = faces::EyeShape::Star;       // a star in the right eye
d.eyes[1].width = d.eyes[1].height = 44;
d.brows[0] = {52, -44, 24, 18, 0, 5, 1};       // x, y, length, tilt, arch, thickness, opacity
d.mouth.shape = faces::MouthShape::Cat;
d.effects.sparkles = 0.8f;
d.motion.roll = -8;
face.setDesign(d, 600);
```

| | Options |
|---|---|
| `EyeShape` | `Round`, `Arc` (^), `Closed` (u), `Line` (-), `Chevron` (>), `Cross` (x), `Heart`, `Star`, `Spiral` |
| `MouthShape` | `Line` (smile / frown with `curve`), `Open` (D; opens upwards with negative `curve`), `Round` (o), `Triangle`, `Cat` (ω), `Kiss` (3), `Wavy` (~) |
| Round eyes | `lidTop`, `lidTilt`, `lidBottom` for angry, sad, sleepy or smiling eyes; `highlight` |
| `Effects` | `blush`, `blushLines`, `tears`, `streams`, `sweat`, `anger`, `sleep`, `hearts`, `sparkles`, `gloom`, `question` (0..1) |
| `Motion` | `x`, `y`, `roll`, `scale`, `bounce`, `sway`, `shake`, `breath`, `gazeX`, `gazeY` |

### Themes

`Theme::paper()` (default), `Theme::night()`, `Theme::neon()`, `Theme::candy()`, or your own `Theme` with RGB565 colours (`Theme::rgb(r, g, b)` helps).

### Other displays

The core only needs an RGB565 buffer:

```cpp
uint16_t pixels[240 * 135];
faces::FrameBuffer frame = {pixels, 240, 135, false}; // true for big-endian sprite buffers
face.render(frame);
// ...send pixels to your display
```

`TFT_eSprite`, `LGFX_Sprite` and `M5Canvas` buffers work directly with `swapBytes = true` (`sprite.getPointer()` or `getBuffer()`).

## Examples

| Example | |
|---|---|
| [Basic](examples/Basic/Basic.ino) | A living face. A: next expression, B: blink |
| [Gallery](examples/Gallery/Gallery.ino) | Tour of all expressions with their name; prints fps and render time over Serial. A: next, B: themes |
| [SerialControl](examples/SerialControl/SerialControl.ino) | Drive it from a PC: `happy`, `look 0.5 -0.2`, `blink`, `list` |
| [CustomDesign](examples/CustomDesign/CustomDesign.ino) | Build your own expression |
| [TiltReactions](examples/TiltReactions/TiltReactions.ino) | Looks where you tilt it, dizzy when shaken, sleepy when left alone |

## Memory and speed

- On the M5StickC Plus the *Basic* example uses 528 KB of flash and 69 KB of static RAM, M5Unified included. The library itself takes about 39 KB of static RAM: the `Face` (5.6 KB of springs) and the renderer's scratch buffers. No heap.
- `M5Screen` allocates two 240 x 135 frames (2 x 64.8 KB) in DMA memory at `begin()`, or one if there is not enough RAM. About 259 KB are free before that.
- Use the *Gallery* example to see the real frame rate and render time on your device.

## Simulator

The images of this README come from the real library running on a PC. It needs CMake, a C++17 compiler (Visual Studio 2022 works) and ImageMagick:

```powershell
powershell -ExecutionPolicy Bypass -File tools/simulator/make_images.ps1
```

It builds the library, runs the tests in [tests](tests/test_face.cpp) (frame-rate independence, rollover, interruptions, buffer bounds...) and regenerates `docs/images`. There is also a live preview window on Windows, the best way to judge the motion:

```powershell
.\build\tools\simulator\Release\faceexpressions_preview.exe
```

Arrows: expression · Space: blink · T: theme · A: automatic tour · drag the mouse: gaze · L: look around again.

## Project structure

```
src/
  FaceExpressions.h      public API
  FaceExpressionsM5.h    double-buffered DMA output for M5GFX
  Shapes.cpp            contours, presets, themes
  Face.cpp              springs, blinks, gaze
  Render.cpp            rasterizer and effects
examples/               Arduino sketches
tests/                  native tests
tools/simulator/        PC simulator, live preview and image script
```

## License

Apache License 2.0. Made by [Luis Llamas](https://www.luisllamas.es). The faces are drawn from geometry by the library; no images are included or needed.
