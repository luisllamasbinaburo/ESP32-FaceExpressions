/***************************************************
Copyright (c) 2026 Luis Llamas
(www.luisllamas.es)

Licensed under the Apache License, Version 2.0 (the "License"); you may not use this file except in compliance with the License.
You may obtain a copy of the License at http://www.apache.org/licenses/LICENSE-2.0

Unless required by applicable law or agreed to in writing, software distributed under the License is distributed on an "AS IS" BASIS,
WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied. See the License for the specific language governing permissions and limitations under the License
****************************************************/

// Smooth output on M5Stack devices (M5Unified / M5GFX).
//
// Two full-screen frame buffers: while DMA sends one frame to the display, the
// CPU draws the next one. The frame rate is then limited by the slower of the
// two, not by their sum. Falls back to a single buffer if RAM is short.
#pragma once

#include <M5GFX.h>
#include "FaceExpressions.h"

namespace faces {

class M5Screen {
public:
    explicit M5Screen(M5GFX& display) : display_(display), a_(&display), b_(&display) {}

    bool begin() {
        width_ = display_.width();
        height_ = display_.height();
        M5Canvas* canvases[2] = {&a_, &b_};
        for (M5Canvas* c : canvases) {
            c->setColorDepth(16);
            c->setPsram(false); // DMA needs internal RAM
        }
        if (!a_.createSprite(width_, height_)) return false;
        double_ = b_.createSprite(width_, height_) != nullptr;
        display_.startWrite(); // keep the bus: DMA transfers back to back
        lastSecond_ = millis();
        return true;
    }

    bool isDoubleBuffered() const { return double_; }

    // The canvas being drawn. Draw text or icons here after render(), before present().
    M5Canvas& canvas() { return current_ ? b_ : a_; }

    void render(const Face& face, const Theme& theme = Theme::paper()) {
        if (!double_) display_.waitDMA(); // single buffer: wait until it is free
        FrameBuffer frame = {static_cast<uint16_t*>(canvas().getBuffer()), int16_t(width_), int16_t(height_), true};
        face.render(frame, theme);
    }

    void present() {
        display_.waitDMA();
        display_.pushImageDMA(0, 0, width_, height_, static_cast<const lgfx::swap565_t*>(canvas().getBuffer()));
        if (double_) current_ ^= 1;
        ++frames_;
        const uint32_t now = millis();
        if (now - lastSecond_ >= 1000) {
            fps_ = frames_ * 1000.0f / float(now - lastSecond_);
            frames_ = 0;
            lastSecond_ = now;
        }
    }

    void draw(const Face& face, const Theme& theme = Theme::paper()) {
        render(face, theme);
        present();
    }

    float fps() const { return fps_; }

private:
    M5GFX& display_;
    M5Canvas a_, b_;
    int32_t width_ = 0, height_ = 0;
    uint8_t current_ = 0;
    bool double_ = false;
    uint32_t frames_ = 0, lastSecond_ = 0;
    float fps_ = 0;
};

} // namespace faces
