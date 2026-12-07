// Copyright (c) 2026 Luis Llamas. Licensed under the Apache License, Version 2.0.
// Renderer: antialiased polygon filling straight into an RGB565 buffer.
#include "detail/Geometry.h"

namespace faces {

using namespace detail;

namespace {

constexpr int Samples = 4;      // vertical sub-scanlines per pixel row
constexpr int MaxPoints = 256;
constexpr int MaxCrossings = 64;
constexpr int Tile = 128;

inline uint16_t swap16(uint16_t c) { return uint16_t((c >> 8) | (c << 8)); }

// alpha: 0..32. Works on the three channels at once.
inline uint16_t blend565(uint16_t bg, uint16_t fg, uint32_t a) {
    const uint32_t b = (bg | (uint32_t(bg) << 16)) & 0x07E0F81Fu;
    const uint32_t f = (fg | (uint32_t(fg) << 16)) & 0x07E0F81Fu;
    const uint32_t r = ((f * a + b * (32 - a)) >> 5) & 0x07E0F81Fu;
    return uint16_t(r | (r >> 16));
}

inline uint16_t mixColor(uint16_t a, uint16_t b, float t) {
    return blend565(a, b, uint32_t(clampf(t, 0, 1) * 32 + 0.5f));
}

inline float frac(double x) { return float(x - floor(x)); }

// Active-edge scanline converter. Edges are sorted by their top once, then each
// sub-scanline only looks at the few edges that cross it: no per-row division.
class Scanner {
public:
    void begin(const Vec2* p, int n) {
        count_ = 0; next_ = 0; active_ = 0;
        for (int i = 0, j = n - 1; i < n; j = i++) {
            const Vec2 a = p[j], b = p[i];
            if (a.y == b.y) continue;
            Edge& e = edges_[count_++];
            const bool down = b.y > a.y;
            const Vec2 top = down ? a : b, bottom = down ? b : a;
            e.slope = (bottom.x - top.x) / (bottom.y - top.y);
            e.x0 = top.x; e.y0 = top.y; e.y1 = bottom.y; e.dir = down ? 1 : -1;
        }
        // Insertion sort by top: outlines are nearly sorted in pieces, n is small.
        for (int i = 1; i < count_; ++i) {
            const Edge e = edges_[i]; int k = i;
            while (k > 0 && edges_[k - 1].y0 > e.y0) { edges_[k] = edges_[k - 1]; --k; }
            edges_[k] = e;
        }
    }

    // Inside spans of one sub-scanline (calls must go top to bottom), non-zero
    // winding rule: shapes stay solid even when a morphing outline folds.
    int scan(float sy, float* out) {
        while (next_ < count_ && edges_[next_].y0 <= sy) list_[active_++] = next_++;
        float xs[MaxCrossings]; int8_t dir[MaxCrossings]; int c = 0, kept = 0;
        for (int i = 0; i < active_; ++i) {
            const Edge& e = edges_[list_[i]];
            if (e.y1 <= sy) continue; // finished: drop it
            list_[kept++] = list_[i];
            if (c >= MaxCrossings) continue;
            const float x = e.x0 + (sy - e.y0) * e.slope;
            int k = c++;
            while (k > 0 && xs[k - 1] > x) { xs[k] = xs[k - 1]; dir[k] = dir[k - 1]; --k; }
            xs[k] = x; dir[k] = e.dir;
        }
        active_ = kept;
        int winding = 0, spans = 0;
        for (int i = 0; i < c; ++i) {
            const int before = winding;
            winding += dir[i];
            if ((before == 0) != (winding == 0)) out[spans++] = xs[i];
        }
        return spans & ~1;
    }

private:
    struct Edge { float x0, y0, y1, slope; int8_t dir; };
    Edge edges_[MaxPoints];
    int16_t list_[MaxPoints];
    int count_ = 0, next_ = 0, active_ = 0;
};

class Painter {
public:
    explicit Painter(FrameBuffer& frame) : f_(frame) {}

    void clear(uint16_t color) {
        const uint16_t c = f_.swapBytes ? swap16(color) : color;
        const int32_t n = int32_t(f_.width) * f_.height;
        for (int32_t i = 0; i < n; ++i) f_.pixels[i] = c;
    }

    // Face coordinates -> screen: squash around pivotY, roll, offset, scale.
    void setTransform(float unit, float sx, float sy, float roll, float ox, float oy, float pivotY) {
        unit_ = unit; sx_ = sx; sy_ = sy; ox_ = ox; oy_ = oy; pivot_ = pivotY;
        cos_ = cosf(roll * Pi / 180); sin_ = sinf(roll * Pi / 180);
        cx_ = f_.width * 0.5f; cy_ = f_.height * 0.5f;
    }

    Vec2 map(Vec2 p) const {
        const float x = p.x * sx_, y = pivot_ + (p.y - pivot_) * sy_;
        return {cx_ + unit_ * (x * cos_ - y * sin_ + ox_), cy_ + unit_ * (x * sin_ + y * cos_ + oy_)};
    }

    void fill(const Vec2* pts, int n, uint16_t color, float alpha, const Vec2* mask = nullptr, int maskCount = 0) {
        alpha = clampf(alpha, 0, 1);
        if (alpha < 0.01f || n < 3 || n > MaxPoints || f_.width <= 0 || f_.height <= 0) return;
        static Vec2 poly[MaxPoints], clip[MaxPoints];
        Vec2 lo, hi;
        for (int i = 0; i < n; ++i) poly[i] = map(pts[i]);
        bounds(poly, n, lo, hi);
        const bool masked = mask && maskCount >= 3 && maskCount <= MaxPoints;
        if (masked) {
            Vec2 mlo, mhi;
            for (int i = 0; i < maskCount; ++i) clip[i] = map(mask[i]);
            bounds(clip, maskCount, mlo, mhi);
            lo.x = fmaxf(lo.x, mlo.x); lo.y = fmaxf(lo.y, mlo.y);
            hi.x = fminf(hi.x, mhi.x); hi.y = fminf(hi.y, mhi.y);
        }
        const int x0 = int(clampf(floorf(lo.x), 0, f_.width)), x1 = int(clampf(ceilf(hi.x), 0, f_.width));
        const int y0 = int(clampf(floorf(lo.y), 0, f_.height)), y1 = int(clampf(ceilf(hi.y), 0, f_.height));
        if (x0 >= x1 || y0 >= y1) return;

        const uint16_t stored = f_.swapBytes ? swap16(color) : color;
        static Scanner shape, maskShape;
        static float spans[Samples][MaxCrossings], maskSpans[Samples][MaxCrossings];
        static float cover[Tile], maskCover[Tile];
        int count[Samples], maskCountRow[Samples];
        const float weight = 1.0f / Samples;
        shape.begin(poly, n);
        if (masked) maskShape.begin(clip, maskCount);

        for (int y = y0; y < y1; ++y) {
            bool any = false;
            float left = 1e30f, right = -1e30f;
            for (int s = 0; s < Samples; ++s) {
                count[s] = shape.scan(y + (s + 0.5f) * weight, spans[s]);
                if (count[s]) { any = true; left = fminf(left, spans[s][0]); right = fmaxf(right, spans[s][count[s] - 1]); }
            }
            if (!any) continue;
            if (masked) {
                bool inside = false;
                for (int s = 0; s < Samples; ++s) {
                    maskCountRow[s] = maskShape.scan(y + (s + 0.5f) * weight, maskSpans[s]);
                    inside |= maskCountRow[s] > 0;
                }
                if (!inside) continue;
            }
            const int rx0 = int(clampf(floorf(left), float(x0), float(x1))), rx1 = int(clampf(ceilf(right), float(x0), float(x1)));
            uint16_t* row = f_.pixels + int32_t(y) * f_.width;
            for (int tx = rx0; tx < rx1; tx += Tile) {
                const int te = tx + Tile < rx1 ? tx + Tile : rx1;
                for (int i = 0; i < te - tx; ++i) cover[i] = 0;
                for (int s = 0; s < Samples; ++s)
                    for (int i = 0; i < count[s]; i += 2) accumulate(cover, tx, te, spans[s][i], spans[s][i + 1], weight);
                if (masked) {
                    for (int i = 0; i < te - tx; ++i) maskCover[i] = 0;
                    for (int s = 0; s < Samples; ++s)
                        for (int i = 0; i < maskCountRow[s]; i += 2)
                            accumulate(maskCover, tx, te, maskSpans[s][i], maskSpans[s][i + 1], weight);
                    for (int i = 0; i < te - tx; ++i) cover[i] *= maskCover[i];
                }
                for (int x = tx; x < te; ++x) {
                    const float a = cover[x - tx] * alpha;
                    if (a >= 0.985f) row[x] = stored;
                    else if (a > 0.015f) {
                        const uint32_t a32 = uint32_t(a * 32 + 0.5f);
                        if (f_.swapBytes) row[x] = swap16(blend565(swap16(row[x]), color, a32));
                        else row[x] = blend565(row[x], color, a32);
                    }
                }
            }
        }
    }

    void fill(const Loop& loop, uint16_t color, float alpha) { fill(loop.p, loop.n, color, alpha); }

    void ellipse(float x, float y, float rx, float ry, uint16_t color, float alpha,
                 const Vec2* mask = nullptr, int maskCount = 0) {
        if (rx <= 0.05f || ry <= 0.05f) return;
        Vec2 p[28];
        for (int i = 0; i < 28; ++i) {
            const float a = Pi + 2 * Pi * i / 28;
            p[i] = {x + rx * cosf(a), y + ry * sinf(a)};
        }
        fill(p, 28, color, alpha, mask, maskCount);
    }

    void line(const Vec2* centre, int count, float thickness, uint16_t color, float alpha) {
        if (alpha < 0.01f) return;
        static Loop loop;
        stroke(loop, centre, count, thickness);
        fill(loop, color, alpha);
    }

    void segment(Vec2 a, Vec2 b, float thickness, uint16_t color, float alpha) {
        const Vec2 c[2] = {a, b};
        line(c, 2, thickness, color, alpha);
    }

private:
    FrameBuffer& f_;
    float unit_ = 1, sx_ = 1, sy_ = 1, ox_ = 0, oy_ = 0, pivot_ = 0, cos_ = 1, sin_ = 0, cx_ = 0, cy_ = 0;

    static void accumulate(float* cover, int tx, int te, float a, float b, float w) {
        if (b <= tx || a >= te) return;
        if (a < tx) a = float(tx);
        if (b > te) b = float(te);
        const int ia = int(a), ib = int(b);
        if (ia == ib) { cover[ia - tx] += (b - a) * w; return; }
        cover[ia - tx] += (ia + 1 - a) * w;
        for (int i = ia + 1; i < ib; ++i) cover[i - tx] += w;
        if (ib < te) cover[ib - tx] += (b - ib) * w;
    }
};

void heartShape(Vec2* out, int count, float x, float y, float size) {
    for (int i = 0; i < count; ++i) {
        const float a = Pi * 1.5f + 2 * Pi * i / count, s = sinf(a);
        out[i] = {x + size * s * s * s, y - size / 16 * (13 * cosf(a) - 5 * cosf(2 * a) - 2 * cosf(3 * a) - cosf(4 * a)) - size * 0.2f};
    }
}

void drop(Painter& g, float x, float y, float size, uint16_t color, float alpha) {
    if (alpha < 0.01f || size <= 0.1f) return;
    Vec2 p[24];
    for (int i = 0; i < 24; ++i) {
        const float a = Pi + 2 * Pi * i / 24;
        const float r = size * (0.62f + 0.38f * sinf(a)); // pointed top, round bottom
        p[i] = {x + r * cosf(a) * 0.8f, y + size * 0.9f * sinf(a)};
    }
    g.fill(p, 24, color, alpha);
}

void sparkle(Painter& g, float x, float y, float r, uint16_t color, float alpha) {
    if (alpha < 0.01f || r < 0.3f) return;
    Vec2 p[8];
    for (int i = 0; i < 8; ++i) {
        const float a = Pi + i * Pi / 4, rr = (i & 1) ? r * 0.28f : r;
        p[i] = {x + rr * cosf(a), y + rr * sinf(a)};
    }
    g.fill(p, 8, color, alpha);
}

} // namespace

void Face::render(FrameBuffer& frame, const Theme& theme) const {
    if (!frame.pixels || frame.width <= 0 || frame.height <= 0) return;
    Painter g(frame);
    g.clear(theme.background);

    const Pose& p = current_;
    const Effects& fx = p.effects;
    const Motion& mo = p.motion;
    const double t = time_;
    const float idle = idle_ ? 1.0f : 0.0f;
    const auto wave = [&](float period, float phase) { return sinf(2 * Pi * frac(t / period) + phase); };

    // Body motion: all oscillators are periodic functions of time, so they never jump.
    const float breath = idle * mo.breath * wave(3.4f, 0);
    const float hop = idle * mo.bounce * fabsf(wave(1.0f, 0));
    const float sway = idle * mo.sway * wave(2.4f, 0);
    const float shake = idle * mo.shake;
    const float roll = mo.roll + sway * 7 + shake * 2.2f * wave(0.17f, 0);
    const float ox = mo.x + sway * 5 + shake * 1.6f * wave(0.11f, 1);
    const float oy = mo.y - hop * 5 + breath * 1.2f;
    const float scale = fmaxf(0.1f, mo.scale);
    const float squash = clampf(p.squash, -0.4f, 0.4f) + breath * 0.012f;
    const float unit = fminf(frame.width / 240.0f, frame.height / 135.0f);
    g.setTransform(unit, scale * (1 - squash * 0.6f), scale * (1 + squash), roll, ox, oy, 24);

    const float gx = clampf(gaze_.x + mo.gazeX, -1, 1), gy = clampf(gaze_.y + mo.gazeY, -1, 1);
    const float blinkNow = blinkAmount();

    // ---- Cheeks ----
    for (int side = -1; side <= 1; side += 2) {
        const float bx = side * 76 + gx * 3, by = 21 + gy * 2;
        g.ellipse(bx, by, 16, 8, theme.blush, clampf(fx.blush, 0, 1) * 0.85f);
        const uint16_t lineColor = mixColor(theme.blush, theme.ink, 0.35f);
        for (int j = -1; j <= 1; ++j)
            g.segment({bx + j * 6 + 2.0f, by - 4.5f}, {bx + j * 6 - 2.0f, by + 4.5f}, 2.2f, lineColor, clampf(fx.blushLines, 0, 1));
    }

    // ---- Eyes (contours already in face coordinates) ----
    static Vec2 eye[2][EyePoints], closed[EyePoints];
    Vec2 eyeLo[2], eyeHi[2];
    for (int i = 0; i < 2; ++i) {
        const EyeState& e = p.eyes[i];
        for (int j = 0; j < EyePoints; ++j) eye[i][j] = {e.points[j].x + gx * 7, e.points[j].y + gy * 5};
        Vec2 lo, hi; bounds(eye[i], EyePoints, lo, hi);
        const float angle = spinAngle_ * (i ? -1.0f : 1.0f);
        if (fabsf(fmodf(angle, 360.0f)) > 0.05f) {
            const Vec2 c = {(lo.x + hi.x) * 0.5f, (lo.y + hi.y) * 0.5f};
            for (int j = 0; j < EyePoints; ++j) {
                const Vec2 r = rotate({eye[i][j].x - c.x, eye[i][j].y - c.y}, angle);
                eye[i][j] = {c.x + r.x, c.y + r.y};
            }
        }
        const float b = blinkNow * clampf(e.blinkable, 0, 1);
        if (b > 0.001f) {
            const float h = hi.y - lo.y;
            buildClosedEye((lo.x + hi.x) * 0.5f, (lo.y + hi.y) * 0.5f + h * 0.18f, hi.x - lo.x, 5.5f, i == 1, closed);
            alignTo(eye[i], closed, EyePoints);
            for (int j = 0; j < EyePoints; ++j)
                eye[i][j] = {mixf(eye[i][j].x, closed[j].x, b), mixf(eye[i][j].y, closed[j].y, b)};
        }
        bounds(eye[i], EyePoints, eyeLo[i], eyeHi[i]);
    }

    // Tear streams start under the eyes, so they go first.
    if (fx.streams > 0.01f) {
        for (int i = 0; i < 2; ++i) {
            const float side = i ? 1.0f : -1.0f;
            const float x0 = (eyeLo[i].x + eyeHi[i].x) * 0.5f + side * 4, y0 = eyeHi[i].y - 3;
            const float length = (80 - y0) * clampf(fx.streams, 0, 1);
            Vec2 c[20]; float half[20];
            for (int j = 0; j < 20; ++j) {
                const float f = j / 19.0f, y = y0 + f * length;
                c[j] = {x0 + side * f * 6 + 1.5f * sinf(y * 0.18f - float(frac(t / 0.6)) * 2 * Pi), y};
                half[j] = 3.2f + f * 2.5f + 1.2f * sinf(y * 0.25f - float(frac(t / 0.45)) * 2 * Pi + i);
            }
            static Loop loop;
            ribbon(loop, c, half, half, 20);
            g.fill(loop, theme.water, clampf(fx.streams, 0, 1) * 0.9f);
        }
    }

    // Gloom lines over the eyes.
    for (int i = 0; i < 2 && fx.gloom > 0.01f; ++i) {
        const float side = i ? 1.0f : -1.0f;
        for (int j = 0; j < 4; ++j) {
            const float x = side * 52 + (j - 1.5f) * 9, len = 10 + (j & 1) * 5 + 2 * wave(1.3f, j);
            g.segment({x, -68}, {x, -68 + len}, 2.4f, mixColor(theme.water, theme.ink, 0.45f), clampf(fx.gloom, 0, 1) * 0.7f);
        }
    }

    // ---- Brows ----
    for (int i = 0; i < 2; ++i) {
        BrowDesign b = p.brows[i];
        if (b.opacity < 0.01f) continue;
        b.x += (i ? gx : -gx) * 5; b.y += gy * 4;
        static Loop loop;
        buildBrow(b, i == 1, loop);
        g.fill(loop, theme.ink, clampf(b.opacity, 0, 1));
    }

    for (int i = 0; i < 2; ++i) {
        const EyeState& e = p.eyes[i];
        uint16_t color = mixColor(theme.ink, theme.heart, e.heart);
        color = mixColor(color, theme.sparkle, e.star);
        g.fill(eye[i], EyePoints, color, 1);
        // Highlights live inside the eye: the eye contour is their mask, so lids
        // and blinks crop them for free.
        const float shine = clampf(e.highlight, 0, 1);
        if (shine > 0.01f) {
            const float w = eyeHi[i].x - eyeLo[i].x, h = eyeHi[i].y - eyeLo[i].y;
            const float cx = (eyeLo[i].x + eyeHi[i].x) * 0.5f, cy = (eyeLo[i].y + eyeHi[i].y) * 0.5f;
            const float r = fminf(w, h) * 0.5f;
            g.ellipse(cx - w * 0.16f, cy - h * 0.14f, r * 0.4f, r * 0.4f, theme.highlight, shine, eye[i], EyePoints);
            g.ellipse(cx + w * 0.19f, cy + h * 0.2f, r * 0.16f, r * 0.16f, theme.highlight, shine, eye[i], EyePoints);
        }
    }

    // Falling tear drops.
    if (fx.tears > 0.01f) {
        for (int i = 0; i < 2; ++i) {
            const float side = i ? 1.0f : -1.0f;
            const float f = frac(t / 1.5 + i * 0.5);
            const float x = (eyeLo[i].x + eyeHi[i].x) * 0.5f + side * (eyeHi[i].x - eyeLo[i].x) * 0.32f;
            drop(g, x, eyeHi[i].y + 2 + f * 26, 4.2f, theme.water, fx.tears * smoothstep(f * 6) * (1 - f * f));
        }
    }

    // ---- Mouth ----
    static Vec2 mouth[MouthPoints];
    for (int j = 0; j < MouthPoints; ++j) mouth[j] = {p.mouth.points[j].x + gx * 4, p.mouth.points[j].y + gy * 2};
    Vec2 mlo, mhi; bounds(mouth, MouthPoints, mlo, mhi);
    const float mcx = (mlo.x + mhi.x) * 0.5f, mw = mhi.x - mlo.x, mh = mhi.y - mlo.y;
    const float tongue = clampf(p.mouth.tongue, 0, 1), inside = clampf(p.mouth.inside, 0, 1);
    const float tongueOut = tongue * (1 - inside);
    if (tongueOut > 0.01f) {
        // A little tongue sticking out under the lips.
        const float ty = mhi.y - 1 + 4 * tongueOut;
        g.ellipse(mcx + 2, ty, 6.5f * tongueOut + 0.5f, 7 * tongueOut + 0.5f, theme.tongue, 1);
        g.segment({mcx + 2, ty - 3}, {mcx + 2, ty + 2 * tongueOut}, 1.6f, mixColor(theme.tongue, theme.ink, 0.35f), tongueOut);
    }
    g.fill(mouth, MouthPoints, theme.ink, 1);
    if (tongue * inside > 0.01f)
        g.ellipse(mcx, mhi.y - mh * 0.12f, mw * 0.3f, mh * 0.32f, theme.tongue, tongue * inside, mouth, MouthPoints);

    // ---- Decorations ----
    if (fx.sweat > 0.01f) {
        const float f = frac(t / 1.8);
        drop(g, 94 - gx * 2, -44 + 6 * smoothstep(f * 1.4f), 7, theme.water, fx.sweat * (1 - smoothstep((f - 0.75f) * 4)));
    }

    if (fx.anger > 0.01f) {
        // The little "vein" mark: four arcs around a corner of the forehead.
        const float pulse = 1 + 0.18f * fabsf(wave(0.7f, 0));
        const Vec2 c0 = {-94, -44};
        for (int k = 0; k < 4; ++k) {
            const float a = (45 + 90 * k) * Pi / 180;
            const Vec2 c = {c0.x + cosf(a) * 12 * pulse, c0.y + sinf(a) * 12 * pulse};
            Vec2 arc[8];
            for (int j = 0; j < 8; ++j) {
                const float b = a + Pi + (j / 7.0f - 0.5f) * Pi * 0.55f;
                arc[j] = {c.x + cosf(b) * 8 * pulse, c.y + sinf(b) * 8 * pulse};
            }
            g.line(arc, 8, 3.8f, theme.anger, clampf(fx.anger, 0, 1));
        }
    }

    if (fx.sleep > 0.01f) {
        for (int j = 0; j < 3; ++j) {
            const float f = frac(t / 2.7 + j / 3.0);
            const float s = 3 + f * 4, x = 72 + f * 22 + 3 * wave(1.9f, j), y = -26 - f * 34;
            const float a = clampf(fx.sleep, 0, 1) * sinf(Pi * f);
            g.segment({x - s, y - s}, {x + s, y - s}, 2.4f, theme.ink, a);
            g.segment({x + s, y - s}, {x - s, y + s}, 2.4f, theme.ink, a);
            g.segment({x - s, y + s}, {x + s, y + s}, 2.4f, theme.ink, a);
        }
    }

    if (fx.hearts > 0.01f) {
        for (int j = 0; j < 3; ++j) {
            const float f = frac(t / 2.4 + j / 3.0);
            const float x = (j == 1 ? -96.0f : 96.0f) + (j == 2 ? -8.0f : 0.0f) + 4 * wave(1.2f, j * 2.0f);
            Vec2 h[32];
            heartShape(h, 32, x, 34 - f * 80, 4 + f * 3);
            g.fill(h, 32, theme.heart, clampf(fx.hearts, 0, 1) * sinf(Pi * f));
        }
    }

    if (fx.sparkles > 0.01f) {
        static const Vec2 spots[4] = {{-96, -42}, {98, -30}, {-104, 4}, {90, 10}};
        for (int j = 0; j < 4; ++j) {
            const float twinkle = 0.35f + 0.65f * fabsf(wave(1.3f, j * 1.7f));
            sparkle(g, spots[j].x, spots[j].y, (j < 2 ? 9.0f : 6.0f) * twinkle, theme.sparkle, clampf(fx.sparkles, 0, 1));
        }
    }

    if (fx.question > 0.01f) {
        // A rocking "?", drawn with one stroke and a dot.
        const float rock = 10 * wave(1.6f, 0), a = clampf(fx.question, 0, 1);
        const Vec2 o = {96, -36};
        Vec2 hook[16];
        for (int j = 0; j < 12; ++j) {
            const float b = Pi + j / 11.0f * Pi * 1.45f;
            hook[j] = rotate({cosf(b) * 7, -7 + sinf(b) * 7}, rock);
        }
        hook[12] = rotate({0.6f, 3}, rock);
        hook[13] = rotate({0, 7}, rock);
        for (int j = 0; j < 14; ++j) hook[j] = {o.x + hook[j].x, o.y + hook[j].y};
        g.line(hook, 14, 3.6f, theme.ink, a);
        const Vec2 dot = rotate({0, 14}, rock);
        g.ellipse(o.x + dot.x, o.y + dot.y, 2.4f, 2.4f, theme.ink, a);
    }
}

} // namespace faces
