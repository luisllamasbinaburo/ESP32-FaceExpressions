// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: Apache-2.0
#pragma once

#include <stdint.h>

namespace face3 {

constexpr uint8_t EyePoints = 32;
struct Vec2 { float x, y; };

enum class Emotion : uint8_t {
    Neutral, Happy, Laugh, Love, Shy, Wink, Surprised, Sad,
    Cry, Angry, Suspicious, Sleepy, Kiss, Playful, Excited, Scared, Count
};
const char* emotionName(Emotion emotion);

enum class EyeShape : uint8_t { Round, Happy, Closed, Heart, Star, Squeezed };

// Design coordinates: a 240 x 135 face, centered at (0, 0), positive Y down.
// Both eyes use screen coordinates, so asymmetry is explicit.
struct EyePose {
    Vec2 outline[EyePoints];
    float x, y, width, height, highlight;
};
struct BrowPose { float y, tilt, arch, opacity; };
struct MouthPose {
    float x, y, width, curve, open, cat, tongue, tooth, round;
};
struct Pose {
    EyePose eyes[2];
    BrowPose brows[2];
    MouthPose mouth;
    float blush, tears, sweat, sparkles;
    float x, y, roll, scale, breath, bounce, shake;

    static Pose preset(Emotion emotion);
    static void shape(EyePose& eye, EyeShape shape);
};

struct Theme {
    uint16_t background, ink, blush, accent, tongue, shine;
    static Theme midnight();
    static Theme paper();
    static Theme mint();
};

// Draw into a RAM buffer. Present the completed frame once, outside render().
// Colors are RGB565; span coordinates are clipped by the renderer.
class Surface {
public:
    virtual ~Surface() {}
    virtual int16_t width() const = 0;
    virtual int16_t height() const = 0;
    virtual void clear(uint16_t color) = 0;
    virtual uint16_t pixel(int16_t x, int16_t y) const = 0;
    virtual void span(int16_t x, int16_t y, int16_t length, uint16_t color) = 0;
};

class Face {
public:
    Face();
    // responseMs is the approximate time to settle 99% of a stationary step.
    // Retargeting preserves current position AND velocity.
    void express(Emotion emotion, uint16_t responseMs = 450);
    void transitionTo(const Pose& pose, uint16_t responseMs = 450);
    void snapTo(const Pose& pose);
    const Pose& pose() const { return current_; }
    const Pose& target() const { return target_; }
    void lookAt(float x, float y); // -1..1, Y positive down
    void blink(uint16_t durationMs = 180);
    void setAutoBlink(bool enabled) { autoBlink_ = enabled; }
    void setIdle(bool enabled) { idle_ = enabled; }
    void seed(uint32_t value) { random_ = value ? value : 1; }
    void update(uint32_t nowMs); // monotonic uint32_t clock; millis() rollover supported
    void render(Surface& surface, const Theme& theme = Theme::midnight(), bool antialias = true) const;
    float blinkAmount() const;
    double timeSeconds() const { return time_; }

private:
    Pose current_, target_, velocity_;
    Vec2 gaze_, gazeTarget_, gazeVelocity_;
    float omega_, blinkAge_, blinkDuration_, nextBlink_;
    double time_;
    uint32_t previousMs_, random_;
    bool started_, autoBlink_, idle_;
    float randomUnit();
};

} // namespace face3
