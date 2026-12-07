// Copyright (c) 2026 Luis Llamas. Licensed under the Apache License, Version 2.0.
// Internal helpers shared by the shape builder and the renderer.
#pragma once

#include "../FaceExpressions.h"
#include <math.h>

namespace faces {
namespace detail {

constexpr float Pi = 3.14159265358979323846f;
constexpr int MaxLoop = 256;      // dense outline before resampling
constexpr int RibbonSamples = 48; // centreline samples of a ribbon

inline float clampf(float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }
inline float mixf(float a, float b, float t) { return a + (b - a) * t; }
inline float smoothstep(float t) { t = clampf(t, 0, 1); return t * t * (3 - 2 * t); }
// |x| with a rounded tip: keeps stroked corners free of folds.
inline float softAbs(float x, float r) { return sqrtf(x * x + r * r) - r; }

inline Vec2 rotate(Vec2 p, float degrees) {
    const float a = degrees * Pi / 180, c = cosf(a), s = sinf(a);
    return {p.x * c - p.y * s, p.x * s + p.y * c};
}

// A closed outline under construction. Orientation is always clockwise on
// screen (left -> top -> right) and point 0 is the "start" of the shape, so two
// outlines of different shapes correspond point by point.
struct Loop {
    Vec2 p[MaxLoop];
    int n = 0;
    void add(Vec2 v) { if (n < MaxLoop) p[n++] = v; }
    void add(float x, float y) { add(Vec2{x, y}); }
};

// Outline of a thick curve. upper/lower are the distances to each side of the
// centreline (left side of the direction of travel is "upper"). Ends get round
// caps. Point 0 is the middle of the starting cap.
void ribbon(Loop& out, const Vec2* centre, const float* upper, const float* lower, int count);
// Same, with a constant thickness.
void stroke(Loop& out, const Vec2* centre, int count, float thickness);

// Makes the loop clockwise and starts it at its leftmost point.
void normalize(Loop& loop);
// Equal arc-length resampling, keeping point 0.
void resample(const Loop& loop, Vec2* out, int count);

// Rotates the order of points (same shape) so they travel the least distance
// from reference: any two shapes then morph along the shortest path.
void alignTo(const Vec2* reference, Vec2* points, int n);

float signedArea(const Vec2* p, int n);
void bounds(const Vec2* p, int n, Vec2& min, Vec2& max);

// Builders used by Pose::from and by the renderer (blinks, brows, effects).
void buildEye(const EyeDesign& eye, bool mirror, Vec2* out);
void buildClosedEye(float cx, float cy, float width, float thickness, bool mirror, Vec2* out);
void buildMouth(const MouthDesign& mouth, Vec2* out);
void buildBrow(const BrowDesign& brow, bool mirror, Loop& out);

} // namespace detail
} // namespace faces
