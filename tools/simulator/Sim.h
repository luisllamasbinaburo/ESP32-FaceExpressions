// Copyright (c) 2026 Luis Llamas. Licensed under the Apache License, Version 2.0.
// Small helpers for the PC simulator: RGB565 frames, an RGB image to compose
// them (with an M5StickC Plus drawn around), and PPM output for ImageMagick.
#pragma once
#include <FaceExpressions.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

struct Frame565 {
    std::vector<uint16_t> pixels;
    faces::FrameBuffer buffer;
    Frame565(int w, int h) : pixels(size_t(w) * h), buffer{nullptr, int16_t(w), int16_t(h), false} { buffer.pixels = pixels.data(); }
};

inline uint32_t rgb565to888(uint16_t c) {
    return ((c >> 11) * 255 / 31) << 16 | (((c >> 5) & 63) * 255 / 63) << 8 | ((c & 31) * 255 / 31);
}

struct Image {
    int w, h;
    std::vector<uint32_t> rgb;
    Image(int width, int height, uint32_t color) : w(width), h(height), rgb(size_t(width) * height, color) {}

    void blend(int x, int y, uint32_t c, float a) {
        if (x < 0 || y < 0 || x >= w || y >= h || a <= 0) return;
        uint32_t& d = rgb[size_t(y) * w + x];
        if (a >= 1) { d = c; return; }
        auto ch = [&](int s) { return uint32_t(((d >> s) & 255) * (1 - a) + ((c >> s) & 255) * a + 0.5f) << s; };
        d = ch(16) | ch(8) | ch(0);
    }
    // Antialiased rounded rectangle from its signed distance.
    void roundRect(float x0, float y0, float x1, float y1, float r, uint32_t c) {
        for (int y = int(y0) - 1; y <= int(y1) + 1; ++y)
            for (int x = int(x0) - 1; x <= int(x1) + 1; ++x) {
                const float px = x + 0.5f, py = y + 0.5f;
                const float qx = std::fabs(px - (x0 + x1) / 2) - ((x1 - x0) / 2 - r);
                const float qy = std::fabs(py - (y0 + y1) / 2) - ((y1 - y0) / 2 - r);
                const float d = std::hypot(std::max(qx, 0.0f), std::max(qy, 0.0f)) + std::min(std::max(qx, qy), 0.0f) - r;
                blend(x, y, c, std::min(1.0f, std::max(0.0f, 0.5f - d)));
            }
    }
    void blit(const Frame565& f, int ox, int oy) {
        for (int y = 0; y < f.buffer.height; ++y)
            for (int x = 0; x < f.buffer.width; ++x)
                blend(ox + x, oy + y, rgb565to888(f.pixels[size_t(y) * f.buffer.width + x]), 1);
    }
    bool savePpm(const std::string& path) const {
        FILE* file = fopen(path.c_str(), "wb");
        if (!file) return false;
        fprintf(file, "P6\n%d %d\n255\n", w, h);
        std::vector<uint8_t> bytes(rgb.size() * 3);
        for (size_t i = 0; i < rgb.size(); ++i) {
            bytes[i * 3] = uint8_t(rgb[i] >> 16); bytes[i * 3 + 1] = uint8_t(rgb[i] >> 8); bytes[i * 3 + 2] = uint8_t(rgb[i]);
        }
        const bool ok = fwrite(bytes.data(), 1, bytes.size(), file) == bytes.size();
        return fclose(file) == 0 && ok;
    }
};

// An M5StickC Plus lying on its side, screen 240 x 135, button A on the right.
constexpr int DeviceW = 336, DeviceH = 190, ScreenX = 26, ScreenY = 28;
inline Image deviceAround(const Frame565& screen, uint32_t background) {
    Image img(DeviceW, DeviceH, background);
    img.roundRect(5, 6, DeviceW - 5, DeviceH - 4, 26, 0xB8411Eu);   // shadow side
    img.roundRect(4, 4, DeviceW - 6, DeviceH - 8, 26, 0xF05A28u);   // orange body
    img.roundRect(ScreenX - 9, ScreenY - 9, ScreenX + 240 + 9, ScreenY + 135 + 9, 10, 0x1B1B1Fu); // bezel
    img.blit(screen, ScreenX, ScreenY);
    img.roundRect(ScreenX + 240 + 22, 62, ScreenX + 240 + 46, 122, 11, 0xE9E4DCu); // button A
    return img;
}

inline Image plain(const Frame565& f) {
    Image img(f.buffer.width, f.buffer.height, 0);
    img.blit(f, 0, 0);
    return img;
}
