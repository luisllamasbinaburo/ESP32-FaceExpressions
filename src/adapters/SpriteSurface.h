// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: Apache-2.0
#pragma once
#include "../Face3.h"

namespace face3 {
// M5Canvas, LGFX_Sprite and TFT_eSprite expose this small common API.
// The caller owns allocation, color depth and pushSprite().
template<class Sprite> class SpriteSurface : public Surface {
    Sprite& sprite_;
public:
    explicit SpriteSurface(Sprite& sprite) : sprite_(sprite) {}
    int16_t width() const override { return int16_t(sprite_.width()); }
    int16_t height() const override { return int16_t(sprite_.height()); }
    void clear(uint16_t color) override { sprite_.fillSprite(color); }
    uint16_t pixel(int16_t x,int16_t y) const override { return uint16_t(sprite_.readPixel(x,y)); }
    void span(int16_t x,int16_t y,int16_t length,uint16_t color) override { sprite_.fillRect(x,y,length,1,color); }
};
} // namespace face3
