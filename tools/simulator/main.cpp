// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: Apache-2.0
// Offline simulator: the same Face and rasterizer as the microcontroller.
#include "SimSurface.h"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>
#include <cmath>

namespace fs=std::filesystem;
using namespace face3;
static void save(const SimSurface& canvas,const fs::path& path) {
    if(!canvas.savePpm(path.string().c_str())) throw std::runtime_error("Cannot write "+path.string());
}
static fs::path framePath(const fs::path& folder,int frame) {
    char name[32]; snprintf(name,sizeof(name),"%04d.ppm",frame); return folder/name;
}
int main(int argc,char** argv) {
    try {
        const fs::path out=argc>1?argv[1]:"build/frames";
        for(const char* sub:{"demo","interruptions","blink","gallery"}) fs::create_directories(out/sub);
        SimSurface canvas(240,135);
        const Emotion sequence[]={Emotion::Neutral,Emotion::Happy,Emotion::Surprised,Emotion::Love,
            Emotion::Playful,Emotion::Cry,Emotion::Neutral};
        Face face; face.setAutoBlink(false); face.seed(42); face.update(0);
        std::ofstream timing(out/"timing.csv"); timing<<"frame,time_ms,render_us\n";
        // 14.4 seconds is four whole breathing cycles. End in settled Neutral
        // with front gaze and open eyes so the GIF can loop without a pose cut.
        for(int frame=0;frame<432;++frame) {
            const uint32_t now=uint32_t(frame*1000/30);
            if(frame%60==0) face.express(sequence[std::min(frame/60,6)],650);
            if(frame==45 || frame==150 || frame==270) face.blink();
            if(frame<360) face.lookAt(std::sin(now*0.0007f)*0.7f,std::sin(now*0.00043f)*0.35f);
            else face.lookAt(0,0);
            face.update(now);
            const auto start=std::chrono::steady_clock::now();
            face.render(canvas);
            const double us=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count();
            timing<<frame<<','<<now<<','<<us<<'\n';
            save(canvas,framePath(out/"demo",frame));
        }
        Face rapid; rapid.setAutoBlink(false); rapid.setIdle(false); rapid.update(0);
        const Emotion fast[]={Emotion::Laugh,Emotion::Sad,Emotion::Love,Emotion::Scared,Emotion::Happy,Emotion::Neutral};
        for(int frame=0;frame<180;++frame) {
            // New target every 200 ms: most transitions never reach their target.
            if(frame<132 && frame%6==0) rapid.express(fast[(frame/6)%6],700);
            if(frame==132) rapid.express(Emotion::Neutral,450);
            rapid.update(uint32_t(frame*1000/30));
            rapid.render(canvas,Theme::paper());
            save(canvas,framePath(out/"interruptions",frame));
        }
        Face blinking; blinking.setAutoBlink(false); blinking.setIdle(false); blinking.update(0);
        for(int frame=0;frame<90;++frame) {
            if(frame==15 || frame==45) blinking.blink(240);
            if(frame==55) blinking.lookAt(1,-0.5f);
            if(frame==75) blinking.lookAt(0,0);
            blinking.update(uint32_t(frame*1000/30)); blinking.render(canvas,Theme::mint());
            save(canvas,framePath(out/"blink",frame));
        }
        for(int i=0;i<int(Emotion::Count);++i) {
            Face still; still.setIdle(false); still.setAutoBlink(false); still.snapTo(Pose::preset(Emotion(i)));
            still.render(canvas,Theme::paper());
            save(canvas,out/"gallery"/(std::string(emotionName(Emotion(i)))+".ppm"));
        }
        // A 128 x 64 render uses the same geometry, without a separate eye-only mode.
        SimSurface small(128,64); Face tiny; tiny.snapTo(Pose::preset(Emotion::Playful));
        tiny.render(small,Theme::mint()); save(small,out/"small.ppm");
        std::cout<<"Wrote real library frames to "<<fs::absolute(out)<<"\n";
        return 0;
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
}
