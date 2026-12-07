// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: Apache-2.0
#include <M5Unified.h>
#include <Face3.h>
#include <adapters/SpriteSurface.h>

M5Canvas buffer(&M5.Display);
face3::SpriteSurface<M5Canvas> surface(buffer);
face3::Face face;
uint8_t emotion = 0;
uint32_t lastFrameUs = 0, lastChangeMs = 0, lastReportMs = 0;
uint32_t frameCount = 0, worstFrameUs = 0;
bool automatic = true, ready = false;

void nextExpression() {
    emotion = (emotion + 1) % uint8_t(face3::Emotion::Count);
    face.express(static_cast<face3::Emotion>(emotion), 550);
    lastChangeMs = millis();
    Serial.println(face3::emotionName(static_cast<face3::Emotion>(emotion)));
}

void setup() {
    auto config = M5.config();
    M5.begin(config);
    Serial.begin(115200);
    M5.Display.setRotation(1);
    buffer.setColorDepth(16);
    ready = buffer.createSprite(M5.Display.width(), M5.Display.height()) != nullptr;
    if (!ready) Serial.println("Face3: frame buffer allocation failed.");
}

void loop() {
    M5.update();
    if (!ready) return;
    const uint32_t nowMs = millis();
    if (M5.BtnA.wasPressed()) nextExpression();
    if (M5.BtnB.wasPressed()) { automatic = !automatic; face.blink(); }
    if (automatic && uint32_t(nowMs - lastChangeMs) >= 2800) nextExpression();
    // Independent gaze, with no delay() or animation queue.
    face.lookAt(sinf(nowMs * 0.0007f) * 0.65f, sinf(nowMs * 0.00043f) * 0.35f);
    const uint32_t nowUs = micros();
    if (uint32_t(nowUs - lastFrameUs) < 16667) return;
    lastFrameUs = nowUs;
    face.update(nowMs);
    face.render(surface);
    buffer.pushSprite(0, 0);
    const uint32_t cost = uint32_t(micros() - nowUs);
    if (cost > worstFrameUs) worstFrameUs = cost;
    ++frameCount;
    if (uint32_t(nowMs - lastReportMs) >= 2000) {
        Serial.printf("%.1f FPS, worst update+render+transfer %lu us\n",
            frameCount * 1000.0f / uint32_t(nowMs - lastReportMs), (unsigned long)worstFrameUs);
        lastReportMs = nowMs; frameCount = 0; worstFrameUs = 0;
    }
}
