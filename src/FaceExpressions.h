/***************************************************
Copyright (c) 2026 Luis Llamas
(www.luisllamas.es)

Licensed under the Apache License, Version 2.0 (the "License"); you may not use this file except in compliance with the License.
You may obtain a copy of the License at http://www.apache.org/licenses/LICENSE-2.0

Unless required by applicable law or agreed to in writing, software distributed under the License is distributed on an "AS IS" BASIS,
WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied. See the License for the specific language governing permissions and limitations under the License
****************************************************/

// FaceExpressions: cute, animated faces for robots.
//
// Every eye, mouth and brow is a closed contour with the same number of points,
// sampled the same way. Changing expression springs each point to its new place,
// so a round eye can melt into "^", ">", a heart or a spiral without any jump.
//
// The core is plain C++11: no Arduino, no heap, no display library. It renders
// RGB565 pixels into a buffer you own (see FaceExpressionsM5.h for M5GFX).
#pragma once

#include <stdint.h>

namespace faces {

constexpr int EyePoints = 72;
constexpr int MouthPoints = 64;

struct Vec2 { float x, y; };

enum class Expression : uint8_t {
    Neutral, Happy, Joy, Love, Shy, Wink, Surprised, Sad,
    Cry, Angry, Suspicious, Sleepy, Kiss, Playful, Starstruck, Scared,
    Dizzy, Dead, Smug, Content, Cat, Confused, Flustered, Bored,
    Count
};
const char* expressionName(Expression expression);
// Case-insensitive lookup ("happy", "Happy"...). Returns false if unknown.
bool expressionFromName(const char* name, Expression& expression);

// Eye shapes. Shapes are designed for the LEFT eye; the right eye is mirrored.
enum class EyeShape : uint8_t {
    Round,    // filled oval with highlights
    Arc,      // ^  happy
    Closed,   // u  content / sleeping
    Line,     // -  bored
    Chevron,  // >  squeezed, points to the nose
    Cross,    // x  knocked out
    Heart,
    Star,
    Spiral
};

enum class MouthShape : uint8_t {
    Line,     // smile (curve > 0), frown (curve < 0) or flat
    Open,     // D shaped open smile
    Round,    // o
    Triangle, // open "v"
    Cat,      // w
    Kiss,     // 3
    Wavy      // ~
};

// ---- Design: what an expression looks like --------------------------------
// Units are pixels of a 240 x 135 face (the M5StickC Plus screen in landscape),
// centred at (0, 0), Y down. The face scales to any screen size.
// Eye and brow values are given for the left eye in "inner" coordinates:
// x is the distance from the centre and +tilt / +lidTilt lower the nose side.

struct EyeDesign {
    EyeShape shape;
    float x, y;            // x: distance from the face centre
    float width, height;
    float tilt;            // degrees, + lowers the nose side
    float thickness;       // stroke width of line shapes
    float lidTop;          // 0..1, how much the upper lid covers (Round)
    float lidTilt;         // -1..1, + lowers the nose side of the lid (angry)
    float lidBottom;       // 0..1, lower lid pushing up (smiling eyes)
    float highlight;       // 0..1
};

struct BrowDesign {
    float x, y, length;
    float tilt;            // degrees, + lowers the nose side (angry), - raises it (sad)
    float arch;
    float thickness;
    float opacity;         // 0 hides the brow
};

struct MouthDesign {
    MouthShape shape;
    float x, y;
    float width, height;   // height: opening, bump or wave amplitude
    float curve;           // + smile, - frown
    float skew;            // raises one corner: smirks
    float thickness;
    float tongue;          // 0..1, inside open mouths, sticking out otherwise
};

// Decorations, 0..1 each (they fade in and out).
struct Effects {
    float blush, blushLines, tears, streams, sweat, anger;
    float sleep, hearts, sparkles, gloom, question;
};

// Whole-face motion. The oscillating ones are amplitudes, 0..1.
struct Motion {
    float x, y, roll, scale;
    float bounce, sway, shake, breath;
    float gazeX, gazeY;    // bias added to lookAt(), -1..1
};

struct Design {
    EyeDesign eyes[2];     // [0] left, [1] right (mirrored)
    BrowDesign brows[2];
    MouthDesign mouth;
    Effects effects;
    Motion motion;

    static Design preset(Expression expression);
    void setEyes(const EyeDesign& eye) { eyes[0] = eyes[1] = eye; }
    void setBrows(const BrowDesign& brow) { brows[0] = brows[1] = brow; }
};

// ---- Pose: the animated state (all floats, all springs) ---------------------

struct EyeState {
    Vec2 points[EyePoints]; // final contour, face coordinates
    float highlight, blinkable, heart, star, spin;
};
struct MouthState {
    Vec2 points[MouthPoints];
    float inside, tongue;
};
struct Pose {
    EyeState eyes[2];
    BrowDesign brows[2];
    MouthState mouth;
    Effects effects;
    Motion motion;
    float squash;

    void set(const Design& design); // builds the contours of a design
};

// ---- Drawing -----------------------------------------------------------------

struct Theme {
    uint16_t background, ink, highlight, blush, tongue, water, heart, anger, sparkle;

    static constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
        return uint16_t(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
    }
    static Theme paper();  // dark ink on warm white, like a sticker
    static Theme night();  // white face on navy
    static Theme neon();   // cyan robot face on black
    static Theme candy();  // plum ink on pink
};

// An RGB565 frame. swapBytes = true for M5GFX / LovyanGFX / TFT_eSPI sprites,
// which keep their pixels big-endian.
struct FrameBuffer {
    uint16_t* pixels;
    int16_t width, height;
    bool swapBytes;
};

// ---- Face --------------------------------------------------------------------

class Face {
public:
    Face();

    // durationMs: roughly how long the change takes. A new expression keeps the
    // current position AND velocity of every point, so it can interrupt any time.
    void setExpression(Expression expression, uint16_t durationMs = 450);
    void setDesign(const Design& design, uint16_t durationMs = 450);
    void snapTo(Expression expression);
    void snapTo(const Design& design);
    Expression expression() const { return expression_; }

    // Gaze, -1..1 (Y down). lookAt() turns off lookAround().
    void lookAt(float x, float y);
    void setLookAround(bool enabled) { lookAround_ = enabled; }
    void blink();
    void setAutoBlink(bool enabled) { autoBlink_ = enabled; }
    void setIdle(bool enabled) { idle_ = enabled; }   // breathing, bounce, sway...
    void seed(uint32_t value) { random_ = value ? value : 1; }

    // Call once per frame with a monotonic clock (millis() or micros() rollover is fine).
    void update(uint32_t nowMs);
    void updateMicros(uint32_t nowUs);

    void render(FrameBuffer& frame, const Theme& theme = Theme::paper()) const;

    const Pose& pose() const { return current_; }
    const Pose& target() const { return target_; }
    float blinkAmount() const;

private:
    Pose current_, target_, velocity_;
    Vec2 gaze_, gazeTarget_, gazeVelocity_;
    float speed_;
    float blinkTime_, nextBlink_, nextLook_, spinAngle_;
    double time_;
    uint32_t previousUs_, random_;
    Expression expression_;
    bool started_, autoBlink_, lookAround_, idle_, doubleBlink_;

    void step(float dt);
    float randomUnit();
};

} // namespace faces
