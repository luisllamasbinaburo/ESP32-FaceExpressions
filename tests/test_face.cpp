// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: Apache-2.0
#include <Face3.h>
#include "../tools/simulator/SimSurface.h"
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>

static void check(bool condition,const char* message) {
    if(!condition) { std::cerr<<"FAIL: "<<message<<'\n'; std::exit(1); }
}
static void near(float a,float b,float tolerance,const char* message) { check(std::fabs(a-b)<tolerance,message); }
static void samePose(const face3::Pose& a,const face3::Pose& b,float tolerance) {
    for(int e=0;e<2;++e) {
        near(a.eyes[e].x,b.eyes[e].x,tolerance,"eye X cadence invariance");
        near(a.eyes[e].y,b.eyes[e].y,tolerance,"eye Y cadence invariance");
        near(a.eyes[e].width,b.eyes[e].width,tolerance,"eye width cadence invariance");
        near(a.eyes[e].height,b.eyes[e].height,tolerance,"eye height cadence invariance");
        near(a.eyes[e].highlight,b.eyes[e].highlight,tolerance,"highlight cadence invariance");
        near(a.brows[e].y,b.brows[e].y,tolerance,"brow position cadence invariance");
        near(a.brows[e].tilt,b.brows[e].tilt,tolerance,"brow tilt cadence invariance");
        near(a.brows[e].arch,b.brows[e].arch,tolerance,"brow arch cadence invariance");
        near(a.brows[e].opacity,b.brows[e].opacity,tolerance,"brow opacity cadence invariance");
        for(int i=0;i<face3::EyePoints;++i) {
            near(a.eyes[e].outline[i].x,b.eyes[e].outline[i].x,tolerance,"outline X cadence invariance");
            near(a.eyes[e].outline[i].y,b.eyes[e].outline[i].y,tolerance,"outline Y cadence invariance");
        }
    }
    near(a.mouth.open,b.mouth.open,tolerance,"mouth cadence invariance");
    near(a.mouth.x,b.mouth.x,tolerance,"mouth X cadence invariance");
    near(a.mouth.y,b.mouth.y,tolerance,"mouth Y cadence invariance");
    near(a.mouth.width,b.mouth.width,tolerance,"mouth width cadence invariance");
    near(a.mouth.curve,b.mouth.curve,tolerance,"mouth curve cadence invariance");
    near(a.mouth.cat,b.mouth.cat,tolerance,"cat mouth cadence invariance");
    near(a.mouth.round,b.mouth.round,tolerance,"round mouth cadence invariance");
    near(a.mouth.tongue,b.mouth.tongue,tolerance,"tongue cadence invariance");
    near(a.mouth.tooth,b.mouth.tooth,tolerance,"tooth cadence invariance");
    near(a.roll,b.roll,tolerance,"roll cadence invariance");
    near(a.tears,b.tears,tolerance,"tears cadence invariance");
    near(a.blush,b.blush,tolerance,"blush cadence invariance");
    near(a.sweat,b.sweat,tolerance,"sweat cadence invariance");
    near(a.sparkles,b.sparkles,tolerance,"sparkles cadence invariance");
    near(a.x,b.x,tolerance,"face X cadence invariance");
    near(a.y,b.y,tolerance,"face Y cadence invariance");
    near(a.scale,b.scale,tolerance,"scale cadence invariance");
    near(a.breath,b.breath,tolerance,"breath cadence invariance");
    near(a.bounce,b.bounce,tolerance,"bounce cadence invariance");
    near(a.shake,b.shake,tolerance,"shake cadence invariance");
}
int main() {
    using namespace face3;
    Face a,b; a.setAutoBlink(false); b.setAutoBlink(false);
    a.update(0); b.update(0); a.express(Emotion::Laugh,650); b.express(Emotion::Laugh,650);
    for(uint32_t t=10;t<=300;t+=10) a.update(t);
    b.update(17); b.update(59); b.update(141); b.update(300);
    samePose(a.pose(),b.pose(),0.0001f);

    // An interrupted transition must keep both position and its derivative.
    const Pose before=a.pose();
    a.express(Emotion::Sad,650);
    samePose(before,a.pose(),0.000001f);
    b.update(301); a.update(301);
    const float va=a.pose().mouth.open-before.mouth.open;
    const float vb=b.pose().mouth.open-before.mouth.open;
    // At 1 ms the new acceleration contributes about 0.0015 units; a reset
    // of velocity would lose about 0.04 units of forward movement instead.
    near(va,vb,0.002f,"retarget preserves velocity at interruption");
    check(va>0,"an interrupted opening mouth initially keeps moving forward");
    a.update(30301);
    samePose(a.pose(),a.target(),0.00001f);
    near(a.pose().mouth.open,a.target().mouth.open,0.00001f,"stable after a long pause");
    check(std::isfinite(a.pose().eyes[0].height),"long pause must remain finite");

    Face rollover,normal; rollover.setAutoBlink(false); normal.setAutoBlink(false);
    uint32_t start=std::numeric_limits<uint32_t>::max()-200;
    rollover.update(start); normal.update(0);
    rollover.express(Emotion::Cry); normal.express(Emotion::Cry);
    rollover.update(start+uint32_t(400)); normal.update(400);
    samePose(rollover.pose(),normal.pose(),0.00001f);
    rollover.blink(); check(rollover.blinkAmount()==0,"blink starts without a jump");
    rollover.update(start+uint32_t(475)); check(rollover.blinkAmount()>0.99f,"blink closes");
    rollover.update(start+uint32_t(580)); near(rollover.blinkAmount(),0,0.00001f,"blink reopens");

    // Every preset and all pairwise morphs, including heavily clipped tiny screens.
    for(int w : {1,64,128,240,640}) {
        const int h=w==640?360:(w==1?1:w*135/240);
        SimSurface canvas{int16_t(w),int16_t(h)};
        Face face; face.setAutoBlink(false); face.update(0); uint32_t now=0;
        for(int from=0;from<int(Emotion::Count);++from) for(int to=0;to<int(Emotion::Count);++to) {
            face.snapTo(Pose::preset(Emotion(from)));
            face.express(Emotion(to));
            face.update(now+=173);
            face.lookAt(1,-1);
            face.render(canvas,Theme::paper(),w!=64);
        }
    }
    // Identical states must produce identical buffers, independent of previous frames.
    Face still; still.setIdle(false); still.setAutoBlink(false);
    still.snapTo(Pose::preset(Emotion::Love));
    SimSurface first(240,135),second(240,135);
    still.render(first); still.render(second);
    check(first.pixels==second.pixels,"deterministic rendering");
    auto p=Pose::preset(Emotion::Neutral); p.x=-500; p.roll=91; p.scale=3;
    still.snapTo(p); still.render(first);
    check(first.pixels.size()==240*135,"offscreen pose safely clipped");
    std::cout<<"Native sizeof(Face): "<<sizeof(Face)<<" bytes; sizeof(Pose): "<<sizeof(Pose)<<" bytes.\n";
    std::cout<<"Passed: cadence, interrupted velocity, long pauses, rollover, blink, 1280 pairwise renders, clipping, determinism.\n";
}
