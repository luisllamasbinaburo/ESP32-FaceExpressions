// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: Apache-2.0
#include <M5Unified.h>
#include <Face3.h>
#include <adapters/SpriteSurface.h>

M5Canvas buffer(&M5.Display);
face3::SpriteSurface<M5Canvas> surface(buffer);
face3::Face face;
uint32_t lastFrameUs = 0;
bool custom = true, ready = false;

void applyCustomPose() {
    face3::Pose pose = face3::Pose::preset(face3::Emotion::Happy);
    face3::Pose::shape(pose.eyes[0], face3::EyeShape::Heart);
    pose.eyes[0].height = 25;
    pose.eyes[1].width = 21;
    pose.mouth.cat = 1;
    pose.mouth.tongue = 0.9f;
    pose.roll = -8;
    pose.sparkles = 0.8f;
    face.transitionTo(pose, 700);
}

void setup() {
    auto config = M5.config();
    M5.begin(config);
    M5.Display.setRotation(1);
    buffer.setColorDepth(16);
    ready = buffer.createSprite(M5.Display.width(), M5.Display.height()) != nullptr;
    if (!ready) { Serial.begin(115200); Serial.println("Face3: frame buffer allocation failed."); return; }
    applyCustomPose();
}

void loop() {
    M5.update();
    if (!ready) return;
    if (M5.BtnA.wasPressed()) {
        custom = !custom;
        if (custom) applyCustomPose(); else face.express(face3::Emotion::Neutral, 700);
    }
    if (M5.BtnB.wasPressed()) face.blink(260);
    const uint32_t now = micros();
    if (uint32_t(now - lastFrameUs) < 16667) return;
    lastFrameUs = now;
    face.update(millis());
    face.render(surface, face3::Theme::paper());
    buffer.pushSprite(0, 0);
}
