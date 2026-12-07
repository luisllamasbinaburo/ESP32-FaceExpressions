// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: Apache-2.0
#include <M5Unified.h>
#include <Face3.h>
#include <adapters/SpriteSurface.h>

M5Canvas buffer(&M5.Display);
face3::SpriteSurface<M5Canvas> surface(buffer);
face3::Face face;
uint32_t lastFrameUs = 0;
bool ready = false;

void setup() {
    auto config = M5.config();
    M5.begin(config);
    M5.Display.setRotation(1);
    buffer.setColorDepth(16);
    ready = buffer.createSprite(M5.Display.width(), M5.Display.height()) != nullptr;
    if (!ready) {
        Serial.begin(115200);
        Serial.println("Face3: not enough RAM for the frame buffer.");
        return;
    }
    face.express(face3::Emotion::Happy);
}

void loop() {
    M5.update();
    if (!ready) return;
    if (M5.BtnA.wasPressed()) face.express(face3::Emotion::Love, 600);
    if (M5.BtnB.wasPressed()) face.blink();
    const uint32_t now = micros();
    if (uint32_t(now - lastFrameUs) < 16667) return;
    lastFrameUs = now;
    face.update(millis());
    face.render(surface);
    buffer.pushSprite(0, 0); // One complete frame, never clear the physical display in loop().
}
