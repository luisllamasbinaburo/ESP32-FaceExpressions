// Copyright (c) 2026 Luis Llamas. Licensed under the Apache License, Version 2.0.
// Offline simulator: runs the real library and writes PPM frames that
// make_images.ps1 turns into the GIFs and PNGs of the README.
#include "Sim.h"
#include <chrono>
#include <filesystem>
#include <iostream>

namespace fs = std::filesystem;
using namespace faces;

static void save(const Image& img, const fs::path& path) {
    if (!img.savePpm(path.string())) throw std::runtime_error("Cannot write " + path.string());
}
static fs::path frameName(const fs::path& folder, int frame) {
    char name[32]; snprintf(name, sizeof(name), "%04d.ppm", frame);
    return folder / name;
}

int main(int argc, char** argv) {
    try {
        const fs::path out = argc > 1 ? argv[1] : "frames";
        for (const char* sub : {"gallery", "demo", "morph", "themes"}) fs::create_directories(out / sub);
        constexpr int Fps = 30;

        // 1. Every preset, still, on the M5StickC Plus resolution.
        Frame565 screen(240, 135);
        for (int i = 0; i < int(Expression::Count); ++i) {
            Face f; f.setIdle(false); f.setAutoBlink(false); f.setLookAround(false);
            f.snapTo(Expression(i)); f.update(0);
            f.render(screen.buffer);
            save(plain(screen), out / "gallery" / (std::string(expressionName(Expression(i))) + ".ppm"));
        }

        // 2. Demo inside the device: a tour of expressions with idle life on.
        const Expression tour[] = {Expression::Neutral, Expression::Happy, Expression::Love, Expression::Surprised,
            Expression::Wink, Expression::Sad, Expression::Cry, Expression::Angry, Expression::Dizzy,
            Expression::Starstruck, Expression::Sleepy, Expression::Cat, Expression::Neutral};
        constexpr int Hold = 48; // frames per expression (1.6 s)
        const int demoFrames = int(sizeof(tour) / sizeof(tour[0])) * Hold;
        Face demo; demo.seed(7); demo.update(0);
        double totalUs = 0, worstUs = 0;
        for (int frame = 0; frame < demoFrames; ++frame) {
            const uint32_t now = uint32_t(frame * 1000 / Fps);
            if (frame % Hold == 0) demo.setExpression(tour[frame / Hold]);
            demo.update(now);
            const auto start = std::chrono::steady_clock::now();
            demo.render(screen.buffer);
            const double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count();
            totalUs += us; worstUs = std::max(worstUs, us);
            save(deviceAround(screen, 0xFFFFFFu), frameName(out / "demo", frame));
        }

        // 3. Interruptions: a new expression every 350 ms, most never arrive,
        //    and nothing jumps because position and velocity carry over.
        Frame565 big(480, 270);
        const Expression rapid[] = {Expression::Happy, Expression::Surprised, Expression::Joy, Expression::Love,
            Expression::Dead, Expression::Flustered, Expression::Starstruck, Expression::Kiss, Expression::Scared,
            Expression::Playful, Expression::Neutral};
        Face morph; morph.seed(3); morph.setLookAround(false); morph.setAutoBlink(false); morph.update(0);
        const int morphFrames = int(sizeof(rapid) / sizeof(rapid[0])) * 11 + 30;
        for (int frame = 0; frame < morphFrames; ++frame) {
            if (frame % 11 == 0 && frame / 11 < int(sizeof(rapid) / sizeof(rapid[0]))) morph.setExpression(rapid[frame / 11], 500);
            morph.update(uint32_t(frame * 1000 / Fps));
            morph.render(big.buffer, Theme::night());
            save(plain(big), frameName(out / "morph", frame));
        }

        // 4. Themes.
        const Theme themes[] = {Theme::paper(), Theme::night(), Theme::neon(), Theme::candy()};
        const char* themeNames[] = {"paper", "night", "neon", "candy"};
        for (int i = 0; i < 4; ++i) {
            Face f; f.setIdle(false); f.setAutoBlink(false); f.setLookAround(false);
            f.snapTo(i == 2 ? Expression::Joy : (i == 3 ? Expression::Love : Expression::Happy)); f.update(0);
            f.render(screen.buffer, themes[i]);
            save(plain(screen), out / "themes" / (std::string(themeNames[i]) + ".ppm"));
        }

        std::cout << "Frames written to " << fs::absolute(out).string() << "\n"
                  << "Render 240x135 on this PC: " << totalUs / demoFrames << " us average, " << worstUs << " us worst\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
