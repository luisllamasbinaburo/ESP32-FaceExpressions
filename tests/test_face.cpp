// Copyright (c) 2026 Luis Llamas. Licensed under the Apache License, Version 2.0.
// Native regression tests for the animation and the renderer.
#include <FaceExpressions.h>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <vector>

using namespace faces;

static void check(bool condition, const char* message) {
    if (!condition) { std::cerr << "FAIL: " << message << '\n'; std::exit(1); }
}

static float maxDifference(const Pose& a, const Pose& b) {
    const float* x = reinterpret_cast<const float*>(&a);
    const float* y = reinterpret_cast<const float*>(&b);
    float worst = 0;
    for (size_t i = 0; i < sizeof(Pose) / sizeof(float); ++i) worst = std::fmax(worst, std::fabs(x[i] - y[i]));
    return worst;
}

static Face quietFace() {
    Face f; f.setAutoBlink(false); f.setLookAround(false); f.setIdle(false);
    return f;
}

int main() {
    // Frame-rate independence: 60 fps and 20 fps land on the same pose.
    {
        Face a = quietFace(), b = quietFace();
        a.update(0); b.update(0);
        a.setExpression(Expression::Love); b.setExpression(Expression::Love);
        for (uint32_t t = 0; t <= 600; t += 5) a.update(t);
        for (uint32_t t = 0; t <= 600; t += 50) b.update(t);
        check(maxDifference(a.pose(), b.pose()) < 1e-2f, "same pose at any frame rate");
    }
    // Every transition settles on its target and stays finite.
    for (int from = 0; from < int(Expression::Count); ++from) {
        Face f = quietFace();
        f.snapTo(Expression(from)); f.update(0);
        const int to = (from * 7 + 3) % int(Expression::Count);
        f.setExpression(Expression(to));
        for (uint32_t t = 0; t <= 4000; t += 16) f.update(t);
        check(maxDifference(f.pose(), f.target()) < 0.05f, "transition settles on its target");
        Pose preset; preset.set(Design::preset(Expression(to)));
        check(preset.effects.blush == f.target().effects.blush && preset.mouth.inside == f.target().mouth.inside,
              "the target is the preset");
    }
    // Interrupting keeps continuity: one frame later nothing has jumped.
    {
        Face f = quietFace();
        f.update(0); f.setExpression(Expression::Joy);
        for (uint32_t t = 0; t <= 120; t += 16) f.update(t);
        const Pose before = f.pose();
        f.setExpression(Expression::Sad);
        f.update(136);
        check(maxDifference(before, f.pose()) < 6, "retargeting does not jump");
    }
    // millis() rollover behaves like a normal clock.
    {
        Face a = quietFace(), b = quietFace();
        const uint32_t base = 0xFFFFFFFFu - 200;
        a.update(base); b.update(0);
        a.setExpression(Expression::Happy); b.setExpression(Expression::Happy);
        for (uint32_t t = 16; t <= 800; t += 16) { a.update(base + t); b.update(t); }
        check(maxDifference(a.pose(), b.pose()) < 1e-3f, "rollover-safe clock");
    }
    // Blink closes and reopens.
    {
        Face f = quietFace();
        f.update(0); f.blink();
        f.update(80); const float closed = f.blinkAmount();
        f.update(400); const float open = f.blinkAmount();
        check(closed > 0.9f && open == 0, "blink closes then opens");
    }
    // Names round-trip.
    for (int i = 0; i < int(Expression::Count); ++i) {
        Expression e;
        check(expressionFromName(expressionName(Expression(i)), e) && e == Expression(i), "names round-trip");
    }
    Expression e;
    check(expressionFromName("hApPy", e) && e == Expression::Happy, "case-insensitive names");
    check(!expressionFromName("nope", e), "unknown names are rejected");

    // Rendering stays inside the buffer at any size, mid-transition and with motion.
    const int sizes[][2] = {{1, 1}, {64, 32}, {128, 64}, {240, 135}, {135, 240}, {320, 240}, {800, 480}};
    for (auto& s : sizes) {
        const int w = s[0], h = s[1];
        std::vector<uint16_t> pixels(size_t(w) * h + 64, 0xBEEF);
        FrameBuffer frame = {pixels.data() + 32, int16_t(w), int16_t(h), true};
        Face f; f.seed(5); f.update(0);
        for (int i = 0; i < int(Expression::Count); ++i) {
            f.setExpression(Expression(i), 300);
            for (int k = 0; k < 4; ++k) { f.update(uint32_t(i * 200 + k * 40 + 40)); f.render(frame, Theme::neon()); }
        }
        for (int i = 0; i < 32; ++i) check(pixels[i] == 0xBEEF && pixels[pixels.size() - 1 - i] == 0xBEEF, "no writes outside the frame");
    }
    // Deterministic: same input, same pixels.
    {
        std::vector<uint16_t> a(240 * 135), b(240 * 135);
        FrameBuffer fa = {a.data(), 240, 135, false}, fb = {b.data(), 240, 135, false};
        Face x; x.seed(9); Face y; y.seed(9);
        for (uint32_t t = 0; t < 2000; t += 33) {
            if (t == 330) { x.setExpression(Expression::Dizzy); y.setExpression(Expression::Dizzy); }
            x.update(t); y.update(t);
        }
        x.render(fa); y.render(fb);
        check(a == b, "deterministic rendering");
    }
    std::cout << "All tests passed. sizeof(Face) = " << sizeof(Face) << " bytes\n";
    return 0;
}
