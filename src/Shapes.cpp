// Copyright (c) 2026 Luis Llamas. Licensed under the Apache License, Version 2.0.
// Contour construction: every shape becomes a closed outline with a fixed number
// of points, clockwise, starting at the same "place". That shared sampling is
// what lets any shape morph smoothly into any other one.
#include "detail/Geometry.h"

namespace faces {
namespace detail {

namespace {
Vec2 sub(Vec2 a, Vec2 b) { return {a.x - b.x, a.y - b.y}; }
float length(Vec2 v) { return sqrtf(v.x * v.x + v.y * v.y); }
Vec2 along(Vec2 c, Vec2 n, Vec2 t, float r, float cn, float ct) {
    return {c.x + r * (cn * n.x + ct * t.x), c.y + r * (cn * n.y + ct * t.y)};
}
constexpr int CapPoints = 9;
} // namespace

void ribbon(Loop& out, const Vec2* c, const float* upper, const float* lower, int count) {
    out.n = 0;
    if (count < 2 || count > 128) return;
    static Vec2 normal[128], tangent[128]; // static: keep the ESP32 loop() stack small
    Vec2 last = {1, 0};
    for (int i = 0; i < count; ++i) {
        const Vec2 d = sub(c[i + 1 < count ? i + 1 : i], c[i > 0 ? i - 1 : 0]);
        const float len = length(d);
        if (len > 1e-5f) last = {d.x / len, d.y / len};
        tangent[i] = last;
        normal[i] = {last.y, -last.x}; // left of travel: "up" when going right
    }
    // Shift the caps so their centres sit between both sides.
    const float r0 = (upper[0] + lower[0]) * 0.5f, s0 = (upper[0] - lower[0]) * 0.5f;
    const Vec2 c0 = {c[0].x + normal[0].x * s0, c[0].y + normal[0].y * s0};
    const int e = count - 1;
    const float r1 = (upper[e] + lower[e]) * 0.5f, s1 = (upper[e] - lower[e]) * 0.5f;
    const Vec2 c1 = {c[e].x + normal[e].x * s1, c[e].y + normal[e].y * s1};

    // Start cap, from its outer middle (point 0) to the upper side.
    for (int j = 0; j < CapPoints; ++j) {
        const float a = Pi * 0.5f + Pi * 0.5f * j / CapPoints;
        out.add(along(c0, normal[0], tangent[0], r0, -cosf(a), -sinf(a)));
    }
    for (int i = 0; i < count; ++i)
        out.add(c[i].x + normal[i].x * upper[i], c[i].y + normal[i].y * upper[i]);
    for (int j = 1; j < 2 * CapPoints; ++j) {
        const float a = Pi * j / (2 * CapPoints);
        out.add(along(c1, normal[e], tangent[e], r1, cosf(a), sinf(a)));
    }
    for (int i = e; i >= 0; --i)
        out.add(c[i].x - normal[i].x * lower[i], c[i].y - normal[i].y * lower[i]);
    for (int j = 1; j < CapPoints; ++j) {
        const float a = Pi * 0.5f * j / CapPoints;
        out.add(along(c0, normal[0], tangent[0], r0, -cosf(a), -sinf(a)));
    }
}

void stroke(Loop& out, const Vec2* centre, int count, float thickness) {
    float half[128];
    if (count > 128) count = 128;
    for (int i = 0; i < count; ++i) half[i] = thickness * 0.5f;
    ribbon(out, centre, half, half, count);
}

float signedArea(const Vec2* p, int n) {
    float area = 0;
    for (int i = 0, j = n - 1; i < n; j = i++) area += p[j].x * p[i].y - p[i].x * p[j].y;
    return area * 0.5f;
}

void bounds(const Vec2* p, int n, Vec2& lo, Vec2& hi) {
    lo = hi = n > 0 ? p[0] : Vec2{0, 0};
    for (int i = 1; i < n; ++i) {
        if (p[i].x < lo.x) lo.x = p[i].x;
        if (p[i].y < lo.y) lo.y = p[i].y;
        if (p[i].x > hi.x) hi.x = p[i].x;
        if (p[i].y > hi.y) hi.y = p[i].y;
    }
}

void alignTo(const Vec2* ref, Vec2* pts, int n) {
    if (n <= 1 || n > 128) return;
    Vec2 a = {0, 0}, b = {0, 0};
    for (int i = 0; i < n; ++i) { a.x += ref[i].x; a.y += ref[i].y; b.x += pts[i].x; b.y += pts[i].y; }
    a.x /= n; a.y /= n; b.x /= n; b.y /= n;
    int best = 0; float bestCost = 1e30f;
    for (int k = 0; k < n; ++k) {
        float cost = 0;
        for (int i = 0; i < n && cost < bestCost; ++i) {
            const Vec2 q = pts[(i + k) % n];
            const float dx = (q.x - b.x) - (ref[i].x - a.x), dy = (q.y - b.y) - (ref[i].y - a.y);
            cost += dx * dx + dy * dy;
        }
        if (cost < bestCost) { bestCost = cost; best = k; }
    }
    if (best == 0) return;
    Vec2 copy[128];
    for (int i = 0; i < n; ++i) copy[i] = pts[i];
    for (int i = 0; i < n; ++i) pts[i] = copy[(i + best) % n];
}

static void reverseKeepingStart(Loop& loop) {
    for (int i = 1, j = loop.n - 1; i < j; ++i, --j) {
        const Vec2 t = loop.p[i]; loop.p[i] = loop.p[j]; loop.p[j] = t;
    }
}

void normalize(Loop& loop) {
    if (loop.n < 3) return;
    if (signedArea(loop.p, loop.n) < 0) reverseKeepingStart(loop);
    Vec2 lo, hi; bounds(loop.p, loop.n, lo, hi);
    const float midY = (lo.y + hi.y) * 0.5f;
    int start = 0; float best = 1e30f;
    for (int i = 0; i < loop.n; ++i) {
        const float score = loop.p[i].x * 64 + fabsf(loop.p[i].y - midY);
        if (score < best) { best = score; start = i; }
    }
    // Rotate in place: three reversals, no copy.
    const auto flip = [&](int a, int b) { for (--b; a < b; ++a, --b) { const Vec2 t = loop.p[a]; loop.p[a] = loop.p[b]; loop.p[b] = t; } };
    flip(0, start); flip(start, loop.n); flip(0, loop.n);
}

void resample(const Loop& loop, Vec2* out, int count) {
    const int n = loop.n;
    if (n == 0) { for (int i = 0; i < count; ++i) out[i] = {0, 0}; return; }
    float total = 0;
    for (int i = 0; i < n; ++i) total += length(sub(loop.p[(i + 1) % n], loop.p[i]));
    if (total < 1e-5f) { for (int i = 0; i < count; ++i) out[i] = loop.p[0]; return; }
    const float stepLength = total / count;
    int seg = 0;
    float segStart = 0, segLen = length(sub(loop.p[1 % n], loop.p[0]));
    for (int j = 0; j < count; ++j) {
        const float d = j * stepLength;
        while (segStart + segLen < d && seg < n - 1) {
            segStart += segLen; ++seg;
            segLen = length(sub(loop.p[(seg + 1) % n], loop.p[seg]));
        }
        const float t = segLen > 1e-6f ? clampf((d - segStart) / segLen, 0, 1) : 0;
        const Vec2 a = loop.p[seg], b = loop.p[(seg + 1) % n];
        out[j] = {mixf(a.x, b.x, t), mixf(a.y, b.y, t)};
    }
}

// Two rounds of corner cutting: soft corners for polygons like stars.
static void chaikin(Loop& loop) {
    for (int pass = 0; pass < 2 && loop.n <= 64; ++pass) {
        Vec2 in[64];
        const int n = loop.n;
        for (int i = 0; i < n; ++i) in[i] = loop.p[i];
        loop.n = 0;
        for (int i = 0; i < n; ++i) {
            const Vec2 a = in[i], b = in[(i + 1) % n];
            loop.add(mixf(a.x, b.x, 0.25f), mixf(a.y, b.y, 0.25f));
            loop.add(mixf(a.x, b.x, 0.75f), mixf(a.y, b.y, 0.75f));
        }
    }
}

static void eyeOutline(Loop& loop, EyeShape shape, float w, float h, float t) {
    const int k = RibbonSamples;
    Vec2 c[k]; float up[k], lo[k];
    loop.n = 0;
    switch (shape) {
    case EyeShape::Round:
        for (int i = 0; i < k; ++i) {
            const float u = -cosf(Pi * i / (k - 1));
            c[i] = {u * w * 0.5f, 0};
            up[i] = lo[i] = h * 0.5f * sqrtf(fmaxf(0, 1 - u * u));
        }
        ribbon(loop, c, up, lo, k);
        break;
    case EyeShape::Arc:
    case EyeShape::Closed: {
        const float sign = shape == EyeShape::Arc ? 1.0f : -1.0f;
        const float rise = fmaxf(0, h - t);
        for (int i = 0; i < k; ++i) {
            const float u = -cosf(Pi * i / (k - 1));
            c[i] = {u * (w - t) * 0.5f, sign * rise * (0.5f - powf(fmaxf(0, 1 - u * u), 0.7f))};
        }
        stroke(loop, c, k, t);
        break;
    }
    case EyeShape::Line:
        for (int i = 0; i < k; ++i) c[i] = {(float(i) / (k - 1) - 0.5f) * (w - t), 0};
        stroke(loop, c, k, t);
        break;
    case EyeShape::Chevron: {
        const float norm = softAbs(1, 0.35f);
        for (int i = 0; i < k; ++i) {
            const float v = 2.0f * i / (k - 1) - 1;
            c[i] = {(w - t) * (0.5f - softAbs(v, 0.35f) / norm), v * (h - t) * 0.5f};
        }
        stroke(loop, c, k, t);
        break;
    }
    case EyeShape::Cross: {
        // A plus sign with rounded arms, turned 45 degrees.
        const float arm = fmaxf(t, fminf(w, h) * 0.5f) - t * 0.5f, half = t * 0.5f;
        for (int a = 0; a < 4; ++a) {
            const float ang = a * Pi * 0.5f;
            const Vec2 u = {cosf(ang), sinf(ang)}, v = {-u.y, u.x};
            loop.add(u.x * half - v.x * half, u.y * half - v.y * half);
            for (int j = 0; j <= 8; ++j) {
                const float phi = -Pi * 0.5f + Pi * j / 8;
                loop.add(u.x * arm + half * (cosf(phi) * u.x + sinf(phi) * v.x),
                         u.y * arm + half * (cosf(phi) * u.y + sinf(phi) * v.y));
            }
        }
        for (int i = 0; i < loop.n; ++i) loop.p[i] = rotate(loop.p[i], 45);
        normalize(loop);
        break;
    }
    case EyeShape::Heart: {
        for (int i = 0; i < 120; ++i) {
            const float a = 2 * Pi * i / 120, s = sinf(a);
            loop.add(16 * s * s * s, -(13 * cosf(a) - 5 * cosf(2 * a) - 2 * cosf(3 * a) - cosf(4 * a)));
        }
        Vec2 lo2, hi2; bounds(loop.p, loop.n, lo2, hi2);
        for (int i = 0; i < loop.n; ++i)
            loop.p[i] = {(loop.p[i].x - (lo2.x + hi2.x) * 0.5f) * w / (hi2.x - lo2.x),
                         (loop.p[i].y - (lo2.y + hi2.y) * 0.5f) * h / (hi2.y - lo2.y)};
        normalize(loop);
        break;
    }
    case EyeShape::Star: {
        for (int i = 0; i < 10; ++i) {
            const float a = -Pi * 0.5f + i * Pi / 5, r = (i & 1) ? 0.5f : 1.12f;
            loop.add(cosf(a) * r * w * 0.5f, sinf(a) * r * h * 0.5f + h * 0.05f);
        }
        chaikin(loop);
        normalize(loop);
        break;
    }
    case EyeShape::Spiral: {
        // 1.85 turns from the outside in; it needs more samples than the others.
        Vec2 sc[96];
        for (int i = 0; i < 96; ++i) {
            const float f = float(i) / 95;
            const float a = Pi + f * 3.7f * Pi, r = 1 - 0.8f * f;
            sc[i] = {cosf(a) * r * (w - t) * 0.5f, sinf(a) * r * (h - t) * 0.5f};
        }
        stroke(loop, sc, 96, t);
        break;
    }
    }
}

void buildEye(const EyeDesign& e, bool mirror, Vec2* out) {
    const float w = fmaxf(2, e.width), h = fmaxf(2, e.height), t = fmaxf(1, e.thickness);
    static Loop loop;
    eyeOutline(loop, e.shape, w, h, t);
    if (e.lidTop > 0 || e.lidBottom > 0) {
        const float hw = w * 0.5f;
        for (int i = 0; i < loop.n; ++i) {
            Vec2& p = loop.p[i];
            const float u = clampf(p.x / hw, -1, 1);
            const float top = -h * 0.5f + clampf(e.lidTop, 0, 1) * h + e.lidTilt * u * h * 0.5f;
            const float bottom = h * 0.5f - clampf(e.lidBottom, 0, 1) * h * (1 - 0.6f * u * u);
            if (p.y < top) p.y = top;
            if (p.y > bottom) p.y = fmaxf(bottom, top + 1.5f);
        }
    }
    for (int i = 0; i < loop.n; ++i) {
        const Vec2 r = rotate(loop.p[i], e.tilt);
        loop.p[i] = {-e.x + r.x, e.y + r.y};
        if (mirror) loop.p[i].x = -loop.p[i].x;
    }
    if (mirror) reverseKeepingStart(loop);
    resample(loop, out, EyePoints);
}

void buildClosedEye(float cx, float cy, float width, float thickness, bool mirror, Vec2* out) {
    static Loop loop;
    eyeOutline(loop, EyeShape::Closed, fmaxf(4, width), fmaxf(thickness + 1, width * 0.22f), thickness);
    for (int i = 0; i < loop.n; ++i) {
        if (mirror) loop.p[i].x = -loop.p[i].x;
        loop.p[i].x += cx; loop.p[i].y += cy;
    }
    if (mirror) reverseKeepingStart(loop);
    resample(loop, out, EyePoints);
}

void buildMouth(const MouthDesign& m, Vec2* out) {
    const int k = RibbonSamples;
    const float w = fmaxf(2, m.width), h = fmaxf(0, m.height), t = fmaxf(1, m.thickness);
    Vec2 c[k]; float up[k], lo[k];
    static Loop loop;
    for (int i = 0; i < k; ++i) up[i] = lo[i] = t * 0.5f;
    switch (m.shape) {
    case MouthShape::Line:
    case MouthShape::Wavy:
        for (int i = 0; i < k; ++i) {
            const float u = 2.0f * i / (k - 1) - 1;
            float y = m.curve * (1 - u * u) - m.skew * u;
            if (m.shape == MouthShape::Wavy) y += h * sinf(u * Pi * 1.5f);
            c[i] = {m.x + u * (w - t) * 0.5f, m.y + y};
        }
        break;
    case MouthShape::Open:
    case MouthShape::Triangle:
        for (int i = 0; i < k; ++i) {
            const float u = -cosf(Pi * i / (k - 1));
            c[i] = {m.x + u * (w - t) * 0.5f, m.y + m.curve * 0.35f * (1 - u * u) - m.skew * u};
            const float drop = m.shape == MouthShape::Open
                ? powf(fmaxf(0, 1 - u * u), 0.6f)
                : 1 - softAbs(u, 0.18f) / softAbs(1, 0.18f);
            // A frowning open mouth opens upwards: flat bottom, arched top.
            if (m.curve < 0 && m.shape == MouthShape::Open) up[i] = t * 0.5f + h * drop;
            else lo[i] = t * 0.5f + h * drop;
        }
        break;
    case MouthShape::Round:
        for (int i = 0; i < k; ++i) {
            const float u = -cosf(Pi * i / (k - 1));
            c[i] = {m.x + u * w * 0.5f, m.y + h * 0.5f};
            up[i] = lo[i] = t * 0.5f + h * 0.5f * sqrtf(fmaxf(0, 1 - u * u));
        }
        break;
    case MouthShape::Cat: {
        const float norm = softAbs(1, 0.3f);
        for (int i = 0; i < k; ++i) {
            const float u = 2.0f * i / (k - 1) - 1;
            const float bump = softAbs(sinf(Pi * u), 0.3f) / norm;
            c[i] = {m.x + u * (w - t) * 0.5f, m.y + h * (bump - 0.5f) + m.curve * 0.2f * (1 - u * u)};
        }
        break;
    }
    case MouthShape::Kiss: {
        const float norm = softAbs(1, 0.3f);
        for (int i = 0; i < k; ++i) {
            const float v = 2.0f * i / (k - 1) - 1;
            const float bump = softAbs(sinf(Pi * v), 0.3f) / norm;
            c[i] = {m.x + (w - t) * (bump - 0.5f), m.y + v * (h - t) * 0.5f};
        }
        break;
    }
    }
    ribbon(loop, c, up, lo, k);
    resample(loop, out, MouthPoints);
}

void buildBrow(const BrowDesign& b, bool mirror, Loop& out) {
    constexpr int k = 16;
    Vec2 c[k];
    for (int i = 0; i < k; ++i) {
        const float u = 2.0f * i / (k - 1) - 1;
        const Vec2 r = rotate({u * b.length * 0.5f, -b.arch * (1 - u * u)}, b.tilt);
        c[mirror ? k - 1 - i : i] = {mirror ? b.x - r.x : -b.x + r.x, b.y + r.y};
    }
    stroke(out, c, k, fmaxf(1, b.thickness));
}

} // namespace detail

// ---- Names -------------------------------------------------------------------

static const char* const Names[] = {
    "Neutral", "Happy", "Joy", "Love", "Shy", "Wink", "Surprised", "Sad",
    "Cry", "Angry", "Suspicious", "Sleepy", "Kiss", "Playful", "Starstruck", "Scared",
    "Dizzy", "Dead", "Smug", "Content", "Cat", "Confused", "Flustered", "Bored"};
static_assert(sizeof(Names) / sizeof(Names[0]) == int(Expression::Count), "one name per expression");

const char* expressionName(Expression e) {
    return uint8_t(e) < uint8_t(Expression::Count) ? Names[uint8_t(e)] : "Neutral";
}

bool expressionFromName(const char* name, Expression& expression) {
    if (!name) return false;
    for (int i = 0; i < int(Expression::Count); ++i) {
        const char* a = Names[i]; const char* b = name;
        while (*a && *b) {
            const char ca = (*a >= 'A' && *a <= 'Z') ? char(*a + 32) : *a;
            const char cb = (*b >= 'A' && *b <= 'Z') ? char(*b + 32) : *b;
            if (ca != cb) break;
            ++a; ++b;
        }
        if (!*a && !*b) { expression = Expression(i); return true; }
    }
    return false;
}

// ---- Themes ------------------------------------------------------------------

Theme Theme::paper() {
    return {rgb(255, 251, 244), rgb(43, 40, 52), rgb(255, 255, 255), rgb(255, 170, 190), rgb(240, 104, 122),
            rgb(96, 188, 240), rgb(255, 86, 130), rgb(236, 66, 66), rgb(255, 190, 40)};
}
Theme Theme::night() {
    return {rgb(15, 21, 38), rgb(238, 244, 255), rgb(15, 21, 38), rgb(255, 120, 160), rgb(255, 110, 135),
            rgb(110, 190, 255), rgb(255, 96, 150), rgb(255, 80, 80), rgb(255, 210, 70)};
}
Theme Theme::neon() {
    return {rgb(0, 0, 0), rgb(40, 228, 255), rgb(0, 40, 52), rgb(255, 70, 160), rgb(255, 90, 140),
            rgb(70, 150, 255), rgb(255, 70, 150), rgb(255, 60, 60), rgb(255, 230, 70)};
}
Theme Theme::candy() {
    return {rgb(255, 228, 238), rgb(78, 40, 78), rgb(255, 255, 255), rgb(255, 140, 172), rgb(232, 88, 120),
            rgb(108, 178, 240), rgb(240, 60, 110), rgb(220, 56, 80), rgb(255, 176, 40)};
}

// ---- Presets -----------------------------------------------------------------

static EyeDesign eyeOf(EyeShape shape, float w, float h, float thickness = 6.5f) {
    EyeDesign e = {shape, 52, -8, w, h, 0, thickness, 0, 0, 0, shape == EyeShape::Round ? 1.0f : 0.0f};
    return e;
}

// Ready-made shapes at their natural size.
static EyeDesign roundEye() { return eyeOf(EyeShape::Round, 36, 44); }
static EyeDesign arcEye() { return eyeOf(EyeShape::Arc, 40, 18); }
static EyeDesign closedEye() { return eyeOf(EyeShape::Closed, 38, 13, 6); }
static EyeDesign chevronEye() { return eyeOf(EyeShape::Chevron, 30, 34); }

Design Design::preset(Expression expression) {
    Design d = {};
    d.setEyes(roundEye());
    d.setBrows({52, -45, 24, 0, 3, 5, 0});
    d.mouth = {MouthShape::Line, 0, 32, 30, 0, 5, 0, 5.5f, 0};
    d.effects.blush = 0.6f;
    d.motion.scale = 1;
    d.motion.breath = 0.6f;

    EyeDesign& L = d.eyes[0];
    EyeDesign& R = d.eyes[1];
    BrowDesign& BL = d.brows[0];
    BrowDesign& BR = d.brows[1];
    MouthDesign& m = d.mouth;
    Effects& fx = d.effects;
    Motion& mo = d.motion;

    switch (expression) {
    case Expression::Neutral:
        break;
    case Expression::Happy:
        d.setEyes(arcEye());
        m = {MouthShape::Open, 0, 26, 32, 16, 3, 0, 5.5f, 0.55f};
        fx.blush = 0.9f; mo.bounce = 0.4f;
        break;
    case Expression::Joy:
        d.setEyes(chevronEye());
        m = {MouthShape::Open, 0, 22, 38, 24, 4, 0, 5.5f, 0.8f};
        fx.blush = 1; fx.sparkles = 0.5f; mo.bounce = 1;
        break;
    case Expression::Love:
        d.setEyes(eyeOf(EyeShape::Heart, 50, 46));
        m = {MouthShape::Cat, 0, 32, 30, 8, 0, 0, 5, 0};
        fx.blush = 1; fx.hearts = 1; mo.breath = 1.2f;
        break;
    case Expression::Shy:
        L.lidBottom = R.lidBottom = 0.22f; L.y = R.y = -5;
        d.setBrows({52, -42, 22, -10, 2, 4.5f, 0.7f});
        m = {MouthShape::Wavy, 0, 33, 26, 2.5f, 0, 0, 5, 0};
        fx.blush = 1; fx.blushLines = 1; mo.roll = 5; mo.gazeX = -0.5f; mo.gazeY = 0.6f;
        break;
    case Expression::Wink:
        R = arcEye(); R.y = -6;
        m = {MouthShape::Open, 4, 28, 26, 10, 5, -2, 5.5f, 0.4f};
        fx.blush = 0.9f; fx.sparkles = 0.6f; mo.roll = -5;
        break;
    case Expression::Surprised:
        d.setEyes(eyeOf(EyeShape::Round, 34, 50));
        d.setBrows({52, -56, 24, 0, 5, 5, 1});
        m = {MouthShape::Round, 0, 27, 14, 18, 0, 0, 5.5f, 0};
        fx.blush = 0.3f;
        break;
    case Expression::Sad:
        L.lidTop = R.lidTop = 0.28f; L.lidTilt = R.lidTilt = -0.5f; L.y = R.y = -5;
        d.setBrows({50, -43, 24, -16, 1, 5, 1});
        m = {MouthShape::Line, 0, 36, 30, 0, -7, 0, 5.5f, 0};
        fx.blush = 0.3f; fx.tears = 0.7f; mo.y = 2; mo.gazeY = 0.4f; mo.breath = 0.3f;
        break;
    case Expression::Cry:
        d.setEyes(closedEye());
        L.tilt = R.tilt = -10;
        d.setBrows({50, -40, 24, -18, 1, 5, 1});
        m = {MouthShape::Open, 0, 38, 36, 16, -4, 0, 5.5f, 0.5f};
        fx.blush = 0.5f; fx.streams = 1; mo.shake = 0.35f;
        break;
    case Expression::Angry:
        L.lidTop = R.lidTop = 0.4f; L.lidTilt = R.lidTilt = 0.6f;
        d.setBrows({48, -38, 28, 22, -1, 6, 1});
        m = {MouthShape::Line, 0, 35, 30, 0, -6, 0, 5.5f, 0};
        fx.blush = 0.5f; fx.anger = 1; mo.shake = 0.25f; mo.breath = 1;
        break;
    case Expression::Suspicious:
        L.lidTop = 0.5f; L.lidBottom = 0.2f; L.lidTilt = 0.1f;
        R.lidTop = 0.36f; R.lidBottom = 0.15f;
        BL = {52, -36, 24, 6, 0, 5, 1};
        BR = {52, -50, 24, -4, 4, 5, 1};
        m = {MouthShape::Line, 6, 34, 28, 0, 0, 2, 5.5f, 0};
        fx.blush = 0.2f; mo.gazeX = 0.75f; mo.roll = -3;
        break;
    case Expression::Sleepy:
        d.setEyes(closedEye());
        L.y = R.y = -4;
        m = {MouthShape::Round, 0, 30, 11, 10, 0, 0, 5, 0};
        fx.blush = 0.5f; fx.sleep = 1; mo.roll = 6; mo.breath = 1.6f;
        break;
    case Expression::Kiss:
        d.setEyes(closedEye());
        m = {MouthShape::Kiss, 4, 31, 11, 22, 0, 0, 5, 0};
        fx.blush = 1; fx.hearts = 0.6f; mo.roll = -6;
        break;
    case Expression::Playful:
        R = chevronEye();
        m = {MouthShape::Line, 0, 29, 32, 0, 8, 0, 5.5f, 1};
        fx.blush = 0.9f; mo.roll = 4; mo.bounce = 0.4f;
        break;
    case Expression::Starstruck:
        d.setEyes(eyeOf(EyeShape::Star, 54, 54));
        m = {MouthShape::Open, 0, 26, 34, 20, 3, 0, 5.5f, 0.6f};
        fx.blush = 1; fx.sparkles = 1; mo.bounce = 0.8f;
        break;
    case Expression::Scared:
        d.setEyes(eyeOf(EyeShape::Round, 22, 28));
        d.setBrows({50, -48, 24, -18, 2, 5, 1});
        m = {MouthShape::Wavy, 0, 33, 34, 3.5f, 0, 0, 5, 0};
        fx.blush = 0; fx.sweat = 1; fx.gloom = 1; mo.shake = 0.7f; mo.y = 3;
        break;
    case Expression::Dizzy:
        d.setEyes(eyeOf(EyeShape::Spiral, 46, 46, 5));
        m = {MouthShape::Wavy, 0, 33, 32, 3.5f, 0, 0, 5, 0};
        fx.blush = 0.4f; fx.sweat = 0.5f; mo.sway = 1;
        break;
    case Expression::Dead:
        d.setEyes(eyeOf(EyeShape::Cross, 32, 32));
        m = {MouthShape::Line, 0, 33, 28, 0, -1, 0, 5.5f, 0.8f};
        fx.blush = 0; mo.roll = -4; mo.breath = 0;
        break;
    case Expression::Smug:
        L.lidTop = R.lidTop = 0.48f; L.lidBottom = R.lidBottom = 0.15f; L.lidTilt = R.lidTilt = -0.2f;
        d.setBrows({52, -42, 24, -6, 3, 5, 0.8f});
        m = {MouthShape::Line, 6, 32, 34, 0, 4, 4, 5.5f, 0};
        fx.blush = 0.7f; mo.roll = -4; mo.gazeX = -0.4f;
        break;
    case Expression::Content:
        d.setEyes(closedEye());
        m = {MouthShape::Line, 0, 31, 30, 0, 7, 0, 5.5f, 0};
        fx.blush = 0.9f; mo.breath = 1.3f; mo.roll = 3;
        break;
    case Expression::Cat:
        d.setEyes(eyeOf(EyeShape::Closed, 34, 22, 6.5f));
        L.y = R.y = -6;
        m = {MouthShape::Cat, 0, 30, 34, 9, 0, 0, 5.5f, 0};
        fx.blush = 1; mo.bounce = 0.3f;
        break;
    case Expression::Confused:
        R.width = 28; R.height = 36; R.lidTop = 0.15f;
        BL = {52, -52, 24, -10, 4, 5, 1};
        BR = {52, -40, 24, 10, 0, 5, 1};
        m = {MouthShape::Wavy, 4, 34, 28, 3, 0, 2, 5, 0};
        fx.blush = 0.4f; fx.question = 1; mo.roll = 8; mo.gazeX = 0.4f; mo.gazeY = -0.5f;
        break;
    case Expression::Flustered:
        d.setEyes(chevronEye());
        m = {MouthShape::Wavy, 0, 32, 32, 3.5f, 0, 0, 5, 0};
        fx.blush = 1; fx.blushLines = 1; fx.sweat = 1; mo.shake = 0.3f;
        break;
    case Expression::Bored:
        d.setEyes(eyeOf(EyeShape::Line, 38, 6));
        L.y = R.y = -4;
        m = {MouthShape::Line, 0, 33, 32, 0, 0, 0, 5.5f, 0};
        fx.blush = 0.2f; mo.breath = 0.4f; mo.y = 2;
        break;
    default:
        break;
    }
    return d;
}

void Pose::set(const Design& d) {
    Pose& p = *this;
    for (int i = 0; i < 2; ++i) {
        const EyeDesign& e = d.eyes[i];
        detail::buildEye(e, i == 1, p.eyes[i].points);
        p.eyes[i].highlight = e.shape == EyeShape::Round ? detail::clampf(e.highlight, 0, 1) : 0;
        p.eyes[i].blinkable = e.shape == EyeShape::Round ? 1.0f
            : (e.shape == EyeShape::Heart || e.shape == EyeShape::Star) ? 0.6f : 0.0f;
        p.eyes[i].heart = e.shape == EyeShape::Heart ? 1.0f : 0.0f;
        p.eyes[i].star = e.shape == EyeShape::Star ? 1.0f : 0.0f;
        p.eyes[i].spin = e.shape == EyeShape::Spiral ? 1.0f : 0.0f;
        p.brows[i] = d.brows[i];
    }
    detail::buildMouth(d.mouth, p.mouth.points);
    const MouthShape s = d.mouth.shape;
    p.mouth.inside = (s == MouthShape::Open || s == MouthShape::Round || s == MouthShape::Triangle) ? 1.0f : 0.0f;
    p.mouth.tongue = detail::clampf(d.mouth.tongue, 0, 1);
    p.effects = d.effects;
    p.motion = d.motion;
    p.squash = 0;
}

} // namespace faces
