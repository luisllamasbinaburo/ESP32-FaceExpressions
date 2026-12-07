// Copyright (c) 2026 Luis Llamas. Licensed under the Apache License, Version 2.0.
// Animation: every float of the Pose is a damped spring.
#include "detail/Geometry.h"

namespace faces {

using detail::clampf;
using detail::Pi;

namespace {

// Exact solution of a damped spring over dt, written as a 2x2 matrix that is
// shared by all the springs of a group. Exact means frame-rate independent:
// one 33 ms step lands exactly where two 16.5 ms steps do.
struct SpringStep {
    float xx, xv, vx, vv;
    SpringStep(float omega, float zeta, float dt) {
        zeta = clampf(zeta, 0.05f, 0.98f);
        const float wd = omega * sqrtf(1 - zeta * zeta);
        const float e = expf(-zeta * omega * dt), c = cosf(wd * dt), s = sinf(wd * dt);
        xx = e * (c + zeta * omega / wd * s);
        xv = e * s / wd;
        vx = -e * s * omega * omega / wd;
        vv = e * (c - zeta * omega / wd * s);
    }
    void apply(float* x, float* v, const float* goal, int count) const {
        for (int i = 0; i < count; ++i) {
            const float d = x[i] - goal[i], u = v[i];
            x[i] = goal[i] + xx * d + xv * u;
            v[i] = vx * d + vv * u;
        }
    }
};

template <class T> float* floats(T& value) { return reinterpret_cast<float*>(&value); }
template <class T> const float* floats(const T& value) { return reinterpret_cast<const float*>(&value); }
template <class T> constexpr int floatCount() { return int(sizeof(T) / sizeof(float)); }

static_assert(sizeof(EyeState) % sizeof(float) == 0, "EyeState must be made of floats");
static_assert(sizeof(MouthState) % sizeof(float) == 0, "MouthState must be made of floats");
static_assert(sizeof(Pose) % sizeof(float) == 0, "Pose must be made of floats");

// Each part has its own stiffness and damping. The small delays between them
// (eyes lead, mouth follows, body last) are what makes a change feel alive.
// zeta < 1 gives a little overshoot: shapes "pop" into place.
struct Group { float speed, zeta; };
constexpr Group EyesGroup = {1.00f, 0.72f};
constexpr Group BrowsGroup = {0.90f, 0.62f};
constexpr Group MouthGroup = {0.82f, 0.70f};
constexpr Group EffectsGroup = {0.65f, 0.95f};
constexpr Group MotionGroup = {0.55f, 0.60f};
constexpr Group SquashGroup = {1.40f, 0.30f};

} // namespace

Face::Face()
    : gaze_(), gazeTarget_(), gazeVelocity_(), speed_(1), blinkTime_(10), nextBlink_(1.8f), nextLook_(1.2f),
      spinAngle_(0), time_(0), previousUs_(0), random_(0xFACEu), expression_(Expression::Neutral),
      started_(false), autoBlink_(true), lookAround_(true), idle_(true), doubleBlink_(false) {
    snapTo(Expression::Neutral);
}

void Face::setExpression(Expression expression, uint16_t durationMs) {
    if (uint8_t(expression) >= uint8_t(Expression::Count)) expression = Expression::Neutral;
    if (expression != expression_) velocity_.squash += 1.6f; // little "pop" on every change
    expression_ = expression;
    setDesign(Design::preset(expression), durationMs);
}

void Face::setDesign(const Design& design, uint16_t durationMs) {
    target_.set(design);
    for (int i = 0; i < 2; ++i) detail::alignTo(current_.eyes[i].points, target_.eyes[i].points, EyePoints);
    detail::alignTo(current_.mouth.points, target_.mouth.points, MouthPoints);
    // Base angular frequency: about 5/omega seconds to settle.
    speed_ = 5.0f / (clampf(float(durationMs), 60, 5000) * 0.001f);
}

void Face::snapTo(Expression expression) {
    expression_ = expression;
    snapTo(Design::preset(expression));
}

void Face::snapTo(const Design& design) {
    target_.set(design);
    current_ = target_;
    for (int i = 0; i < floatCount<Pose>(); ++i) floats(velocity_)[i] = 0;
}

void Face::lookAt(float x, float y) {
    lookAround_ = false;
    gazeTarget_ = {clampf(x, -1, 1), clampf(y, -1, 1)};
}

void Face::blink() {
    if (blinkTime_ > 0.12f) blinkTime_ = 0;
}

float Face::randomUnit() {
    random_ ^= random_ << 13; random_ ^= random_ >> 17; random_ ^= random_ << 5;
    return float(random_ & 0xFFFFFFu) / 16777216.0f;
}

void Face::update(uint32_t nowMs) { updateMicros(nowMs * 1000u); }

void Face::updateMicros(uint32_t nowUs) {
    if (!started_) { previousUs_ = nowUs; started_ = true; return; }
    float dt = float(uint32_t(nowUs - previousUs_)) * 1e-6f;
    previousUs_ = nowUs;
    if (dt <= 0) return;
    // After a long pause, settle in a few exact steps instead of one huge one.
    if (dt > 1.0f) dt = 1.0f;
    while (dt > 0) {
        const float h = dt > 0.05f ? 0.05f : dt;
        step(h);
        dt -= h;
    }
}

void Face::step(float dt) {
    time_ += dt;

    const auto animate = [&](float* x, float* v, const float* goal, int count, Group g) {
        SpringStep(speed_ * g.speed * 1.5f, g.zeta, dt).apply(x, v, goal, count);
    };
    for (int i = 0; i < 2; ++i) {
        animate(floats(current_.eyes[i]), floats(velocity_.eyes[i]), floats(target_.eyes[i]),
                floatCount<EyeState>(), EyesGroup);
        animate(floats(current_.brows[i]), floats(velocity_.brows[i]), floats(target_.brows[i]),
                floatCount<BrowDesign>(), BrowsGroup);
    }
    animate(floats(current_.mouth), floats(velocity_.mouth), floats(target_.mouth), floatCount<MouthState>(), MouthGroup);
    animate(floats(current_.effects), floats(velocity_.effects), floats(target_.effects), floatCount<Effects>(), EffectsGroup);
    animate(floats(current_.motion), floats(velocity_.motion), floats(target_.motion), floatCount<Motion>(), MotionGroup);
    // The squash spring is independent of the expression speed: always bouncy.
    SpringStep(16, SquashGroup.zeta, dt).apply(&current_.squash, &velocity_.squash, &target_.squash, 1);

    // Gaze: fast, nearly critically damped, like a real saccade.
    const SpringStep gaze(26, 0.85f, dt);
    gaze.apply(&gaze_.x, &gazeVelocity_.x, &gazeTarget_.x, 1);
    gaze.apply(&gaze_.y, &gazeVelocity_.y, &gazeTarget_.y, 1);
    if (lookAround_) {
        nextLook_ -= dt;
        if (nextLook_ <= 0) {
            const bool centre = randomUnit() < 0.35f;
            gazeTarget_ = centre ? Vec2{0, 0} : Vec2{(randomUnit() * 2 - 1) * 0.8f, (randomUnit() * 2 - 1) * 0.45f};
            nextLook_ = 0.8f + randomUnit() * 2.6f;
        }
    }

    blinkTime_ += dt;
    if (autoBlink_) {
        nextBlink_ -= dt;
        if (nextBlink_ <= 0) {
            blink();
            if (doubleBlink_) { doubleBlink_ = false; nextBlink_ = 2.2f + randomUnit() * 3.8f; }
            else if (randomUnit() < 0.2f) { doubleBlink_ = true; nextBlink_ = 0.32f; }
            else nextBlink_ = 2.2f + randomUnit() * 3.8f;
        }
    }

    // Spiral eyes keep turning while they are spirals, then wind back to upright.
    const float spin = (current_.eyes[0].spin + current_.eyes[1].spin) * 0.5f;
    spinAngle_ += spin * 300 * dt;
    if (spin < 0.4f) {
        const float rest = 360.0f * floorf(spinAngle_ / 360.0f + 0.5f);
        spinAngle_ += (rest - spinAngle_) * (1 - expf(-6 * dt));
    }
    if (spinAngle_ > 36000) spinAngle_ -= 36000;
}

// Fast close, short hold, slower open: reads as a natural blink.
float Face::blinkAmount() const {
    const float t = blinkTime_;
    if (t < 0.07f) return detail::smoothstep(t / 0.07f);
    if (t < 0.10f) return 1;
    if (t < 0.24f) return 1 - detail::smoothstep((t - 0.10f) / 0.14f);
    return 0;
}

} // namespace faces
