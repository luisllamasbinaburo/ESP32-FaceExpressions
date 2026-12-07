// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: Apache-2.0
#include "Face3.h"
#include <math.h>
#include <algorithm>

namespace face3 {
namespace {
const float Pi = 3.14159265358979323846f;
float clamp(float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }
float mix(float a, float b, float t) { return a + (b - a) * t; }
float smooth(float t) { t = clamp(t, 0, 1); return t*t*t*(t*(t*6-15)+10); }
uint16_t rgb(int r, int g, int b) { return uint16_t(((r & 248)<<8) | ((g & 252)<<3) | (b>>3)); }

// The closed-form critically damped spring is stable at irregular frame times.
// Its semigroup property makes one 32 ms update equal two 16 ms updates.
void spring(float& x, float& v, float goal, float dt, float omega, float decay) {
    const float d = x - goal, c = v + omega*d;
    x = goal + (d + c*dt)*decay;
    v = (v - omega*c*dt)*decay;
}
void animate(Pose& p, Pose& v, const Pose& t, float dt, float w) {
    const float e = expf(-w*dt);
    const auto step = [=](float& x, float& velocity, float goal) { spring(x,velocity,goal,dt,w,e); };
    for (int eye=0; eye<2; ++eye) {
        EyePose& a=p.eyes[eye]; EyePose& b=v.eyes[eye]; const EyePose& c=t.eyes[eye];
        for (int i=0;i<EyePoints;++i) {
            step(a.outline[i].x,b.outline[i].x,c.outline[i].x);
            step(a.outline[i].y,b.outline[i].y,c.outline[i].y);
        }
        step(a.x,b.x,c.x); step(a.y,b.y,c.y);
        step(a.width,b.width,c.width); step(a.height,b.height,c.height); step(a.highlight,b.highlight,c.highlight);
        step(p.brows[eye].y,v.brows[eye].y,t.brows[eye].y);
        step(p.brows[eye].tilt,v.brows[eye].tilt,t.brows[eye].tilt);
        step(p.brows[eye].arch,v.brows[eye].arch,t.brows[eye].arch);
        step(p.brows[eye].opacity,v.brows[eye].opacity,t.brows[eye].opacity);
    }
    step(p.mouth.x,v.mouth.x,t.mouth.x); step(p.mouth.y,v.mouth.y,t.mouth.y);
    step(p.mouth.width,v.mouth.width,t.mouth.width); step(p.mouth.curve,v.mouth.curve,t.mouth.curve);
    step(p.mouth.open,v.mouth.open,t.mouth.open); step(p.mouth.cat,v.mouth.cat,t.mouth.cat);
    step(p.mouth.tongue,v.mouth.tongue,t.mouth.tongue); step(p.mouth.tooth,v.mouth.tooth,t.mouth.tooth);
    step(p.mouth.round,v.mouth.round,t.mouth.round);
    step(p.blush,v.blush,t.blush); step(p.tears,v.tears,t.tears);
    step(p.sweat,v.sweat,t.sweat); step(p.sparkles,v.sparkles,t.sparkles);
    step(p.x,v.x,t.x); step(p.y,v.y,t.y); step(p.roll,v.roll,t.roll); step(p.scale,v.scale,t.scale);
    step(p.breath,v.breath,t.breath); step(p.bounce,v.bounce,t.bounce); step(p.shake,v.shake,t.shake);
}
}

const char* emotionName(Emotion e) {
    static const char* const names[] = {"Neutral","Happy","Laugh","Love","Shy","Wink","Surprised","Sad",
        "Cry","Angry","Suspicious","Sleepy","Kiss","Playful","Excited","Scared"};
    return uint8_t(e)<uint8_t(Emotion::Count) ? names[uint8_t(e)] : "Neutral";
}

void Pose::shape(EyePose& eye, EyeShape s) {
    for (int i=0; i<EyePoints; ++i) {
        const float a=2*Pi*i/EyePoints, x=sinf(a), y=-cosf(a);
        Vec2 p={x,y};
        switch (s) {
        case EyeShape::Happy: p.y=-0.65f*(1-x*x)+y*0.095f; break;
        case EyeShape::Closed: p.y=0.28f*(1-x*x)+y*0.085f; break;
        case EyeShape::Heart:
            p.x=x*x*x;
            p.y=-(13*cosf(a)-5*cosf(2*a)-2*cosf(3*a)-cosf(4*a))/17;
            break;
        case EyeShape::Star: {
            const float r=0.58f+0.42f*cosf(4*a);
            p.x*=r; p.y*=r; break;
        }
        case EyeShape::Squeezed: p.y=0.82f*fabsf(x)-0.40f+y*0.11f; break;
        default: break;
        }
        eye.outline[i]=p;
    }
}

Pose Pose::preset(Emotion emotion) {
    Pose p={};
    p.scale=1; p.breath=0.65f; p.blush=0.32f;
    for (int i=0;i<2;++i) {
        p.eyes[i].x=i ? 43.0f : -43.0f; p.eyes[i].y=-10;
        p.eyes[i].width=18; p.eyes[i].height=22; p.eyes[i].highlight=1;
        shape(p.eyes[i],EyeShape::Round);
        p.brows[i]={-41,0,-4,0.65f};
    }
    p.mouth={0,27,15,7,0,0,0,0,0};
    const auto both=[&](EyeShape s) { for(int i=0;i<2;++i) { shape(p.eyes[i],s); p.eyes[i].highlight=0; } };
    const auto slant=[&](float amount) {
        for(int i=0;i<2;++i) for(int j=0;j<EyePoints;++j)
            p.eyes[i].outline[j].y+=amount*p.eyes[i].outline[j].x*(i ? -1 : 1);
    };
    switch (emotion) {
    case Emotion::Happy:
        both(EyeShape::Happy); p.mouth={0,24,20,6,13,0,0.5f,0,0}; p.blush=0.8f; p.bounce=0.6f; break;
    case Emotion::Laugh:
        both(EyeShape::Squeezed); p.mouth={0,20,24,3,28,0,0.75f,0,0}; p.blush=1; p.bounce=2; p.roll=-3; break;
    case Emotion::Love:
        both(EyeShape::Heart); p.blush=1; p.mouth={0,26,13,8,2,1,0,0,0};
        p.breath=1.3f; p.sparkles=0.7f; break;
    case Emotion::Shy:
        slant(-0.2f); p.eyes[0].height=18; p.eyes[1].height=18;
        p.brows[0].tilt=-5; p.brows[1].tilt=5;
        p.mouth={4,30,9,5,0,0,0,0,0}; p.blush=1; p.roll=6; break;
    case Emotion::Wink:
        shape(p.eyes[1],EyeShape::Happy); p.eyes[1].highlight=0;
        p.brows[1].opacity=0; p.mouth={3,26,17,8,5,0,0,0,0}; p.blush=0.8f; p.roll=-5; break;
    case Emotion::Surprised:
        p.eyes[0].height=p.eyes[1].height=25;
        p.brows[0].y=p.brows[1].y=-48; p.brows[0].arch=p.brows[1].arch=-7;
        p.mouth={0,30,8,0,23,0,0,0,1}; p.blush=0.2f; break;
    case Emotion::Sad:
        slant(-0.35f); p.eyes[0].height=p.eyes[1].height=17;
        p.brows[0].tilt=-8; p.brows[1].tilt=8;
        p.mouth={0,36,14,-7,0,0,0,0,0}; p.blush=0.2f; p.y=3; break;
    case Emotion::Cry:
        both(EyeShape::Closed); p.brows[0].tilt=-8; p.brows[1].tilt=8;
        p.mouth={0,35,16,-7,11,0,0,0,0}; p.tears=1; p.blush=0.45f; p.shake=0.5f; break;
    case Emotion::Angry:
        slant(0.5f); p.eyes[0].height=p.eyes[1].height=12;
        p.eyes[0].highlight=p.eyes[1].highlight=0.5f;
        p.brows[0]={-29,9,0,1}; p.brows[1]={-29,-9,0,1};
        p.mouth={0,34,13,-5,0,0,0,0,0}; p.blush=0.65f; p.shake=0.2f; break;
    case Emotion::Suspicious:
        p.eyes[0].height=11; p.eyes[1].height=18;
        p.brows[0]={-30,0,-1,0.8f}; p.brows[1]={-43,-6,-5,1};
        p.mouth={5,30,11,-1,0,0,0,0,0}; p.roll=-4; p.blush=0.1f; break;
    case Emotion::Sleepy:
        both(EyeShape::Closed); p.brows[0].opacity=p.brows[1].opacity=0.25f;
        p.mouth={0,31,7,0,9,0,0,0,1}; p.roll=5; p.breath=1.5f; break;
    case Emotion::Kiss:
        both(EyeShape::Closed); p.mouth={0,28,7,5,2,1,0,0,0}; p.blush=1; p.roll=-5; break;
    case Emotion::Playful:
        shape(p.eyes[1],EyeShape::Squeezed); p.eyes[1].highlight=0;
        p.mouth={0,24,19,4,10,1,1,0.7f,0}; p.blush=0.9f; p.roll=4; p.bounce=0.5f; break;
    case Emotion::Excited:
        both(EyeShape::Star); p.eyes[0].width=p.eyes[1].width=24;
        p.eyes[0].height=p.eyes[1].height=26;
        p.mouth={0,24,19,4,19,0,0.6f,0,0}; p.sparkles=1; p.blush=1; p.bounce=1.5f; break;
    case Emotion::Scared:
        p.eyes[0].width=p.eyes[1].width=15; p.eyes[0].height=p.eyes[1].height=25;
        p.brows[0]={-46,-7,-4,1}; p.brows[1]={-46,7,-4,1};
        p.mouth={0,30,11,-3,19,0,0,0,0.75f}; p.sweat=1; p.blush=0; p.shake=1; break;
    default: break;
    }
    return p;
}

Theme Theme::midnight() { return {rgb(14,22,37),rgb(235,247,247),rgb(248,119,155),rgb(106,212,237),rgb(251,145,174),rgb(14,22,37)}; }
Theme Theme::paper() { return {rgb(255,249,240),rgb(37,44,55),rgb(248,145,170),rgb(73,165,203),rgb(233,104,144),rgb(255,249,240)}; }
Theme Theme::mint() { return {rgb(9,28,28),rgb(136,243,210),rgb(244,135,174),rgb(123,201,255),rgb(244,135,174),rgb(9,28,28)}; }

Face::Face() : current_(Pose::preset(Emotion::Neutral)), target_(current_), velocity_(),
    gaze_(),gazeTarget_(),gazeVelocity_(),omega_(6.64f/0.45f),blinkAge_(10),blinkDuration_(0.18f),nextBlink_(2.4f),
    time_(0),previousMs_(0),random_(0xFACE3u),started_(false),autoBlink_(true),idle_(true) {}
void Face::express(Emotion e,uint16_t responseMs) { transitionTo(Pose::preset(e),responseMs); }
void Face::transitionTo(const Pose& p,uint16_t responseMs) {
    target_=p; omega_=6.64f/(clamp(float(responseMs),40,10000)*0.001f);
}
void Face::snapTo(const Pose& p) { current_=target_=p; velocity_=Pose{}; }
void Face::lookAt(float x,float y) { gazeTarget_={clamp(x,-1,1),clamp(y,-1,1)}; }
void Face::blink(uint16_t durationMs) {
    if(blinkAge_<blinkDuration_) return;
    blinkDuration_=clamp(float(durationMs),80,1000)*0.001f; blinkAge_=0;
}
float Face::randomUnit() {
    random_^=random_<<13; random_^=random_>>17; random_^=random_<<5;
    return float(random_ & 0xFFFFFFu)/16777216.0f;
}
void Face::update(uint32_t nowMs) {
    if(!started_) { previousMs_=nowMs; started_=true; return; }
    const float dt=float(uint32_t(nowMs-previousMs_))*0.001f;
    previousMs_=nowMs; time_+=dt;
    animate(current_,velocity_,target_,dt,omega_);
    const float w=24,e=expf(-w*dt);
    spring(gaze_.x,gazeVelocity_.x,gazeTarget_.x,dt,w,e);
    spring(gaze_.y,gazeVelocity_.y,gazeTarget_.y,dt,w,e);
    blinkAge_+=dt;
    if(autoBlink_) {
        nextBlink_-=dt;
        if(nextBlink_<=0) { blink(); nextBlink_=2.5f+randomUnit()*3.5f; }
    }
}
float Face::blinkAmount() const {
    if(blinkAge_>=blinkDuration_) return 0;
    const float u=blinkAge_/blinkDuration_;
    return u<0.42f ? smooth(u/0.42f) : 1-smooth((u-0.42f)/0.58f);
}

namespace {
// A scanline rasterizer with exact horizontal coverage and two vertical samples.
// Only 128 bytes of coverage scratch; wide screens are processed in tiles.
class Painter {
    Surface& s_; bool aa_;
    float scale_,cs_,sn_,cx_,cy_;
public:
    Painter(Surface& s,bool aa,float scale,float roll,float x,float y) : s_(s),aa_(aa) {
        scale_=std::min(s.width()/240.0f,s.height()/135.0f)*scale;
        cs_=cosf(roll*Pi/180); sn_=sinf(roll*Pi/180);
        cx_=s.width()*0.5f+x*scale_; cy_=s.height()*0.5f+y*scale_;
    }
    Vec2 transform(Vec2 p) const { return {cx_+scale_*(p.x*cs_-p.y*sn_),cy_+scale_*(p.x*sn_+p.y*cs_)}; }
    static uint16_t blend(uint16_t a,uint16_t b,float alpha) {
        alpha=clamp(alpha,0,1);
        int r=int(mix(float((a>>11)&31),float((b>>11)&31),alpha)+0.5f);
        int g=int(mix(float((a>>5)&63),float((b>>5)&63),alpha)+0.5f);
        int bl=int(mix(float(a&31),float(b&31),alpha)+0.5f);
        return uint16_t((r<<11)|(g<<5)|bl);
    }
    void polygon(const Vec2* points,int count,uint16_t color,float opacity=1) {
        if(opacity<=0.002f || count<3 || count>64) return;
        opacity=clamp(opacity,0,1);
        Vec2 p[64]; float minY=1e9f,maxY=-1e9f,minX=1e9f,maxX=-1e9f;
        for(int i=0;i<count;++i) { p[i]=transform(points[i]); minY=std::min(minY,p[i].y); maxY=std::max(maxY,p[i].y);
            minX=std::min(minX,p[i].x); maxX=std::max(maxX,p[i].x); }
        const int y0=int(clamp(floorf(minY),0,float(s_.height()))),y1=int(clamp(ceilf(maxY),0,float(s_.height())));
        const int x0=int(clamp(floorf(minX),0,float(s_.width()))),x1=int(clamp(ceilf(maxX),0,float(s_.width())));
        const int samples=aa_ ? 2 : 1;
        for(int y=y0;y<y1;++y) {
            float intersections[2][64]; int counts[2]={0,0};
            for(int sample=0;sample<samples;++sample) {
                const float sy=y+(sample+0.5f)/samples;
                for(int i=0,j=count-1;i<count;j=i++) {
                    if((p[i].y<=sy && p[j].y>sy)||(p[j].y<=sy && p[i].y>sy))
                        intersections[sample][counts[sample]++]=p[i].x+(sy-p[i].y)*(p[j].x-p[i].x)/(p[j].y-p[i].y);
                }
                std::sort(intersections[sample],intersections[sample]+counts[sample]);
            }
            for(int tile=x0;tile<x1;tile+=64) {
                uint16_t coverage[64]={}; const int end=std::min(tile+64,x1);
                for(int sample=0;sample<samples;++sample) for(int i=0;i+1<counts[sample];i+=2) {
                    float a=clamp(intersections[sample][i],float(tile),float(end));
                    float b=clamp(intersections[sample][i+1],float(tile),float(end));
                    if(b<=a) continue;
                    for(int x=int(floorf(a));x<int(ceilf(b));++x) {
                        float c=aa_ ? std::max(0.0f,std::min(b,float(x+1))-std::max(a,float(x))) : ((x+0.5f>=a && x+0.5f<b)?1.0f:0.0f);
                        if(x>=tile && x<end) coverage[x-tile]+=uint16_t(c*256+0.5f);
                    }
                }
                for(int x=tile;x<end;) {
                    float alpha=opacity*coverage[x-tile]/float(256*samples);
                    if(alpha>=0.999f) {
                        int run=x+1; while(run<end && coverage[run-tile]>=256*samples) ++run;
                        s_.span(int16_t(x),int16_t(y),int16_t(run-x),color); x=run;
                    } else {
                        if(alpha>0.002f) s_.span(int16_t(x),int16_t(y),1,blend(s_.pixel(int16_t(x),int16_t(y)),color,alpha));
                        ++x;
                    }
                }
            }
        }
    }
    void ellipse(float x,float y,float rx,float ry,uint16_t color,float opacity=1) {
        Vec2 p[32]; for(int i=0;i<32;++i) { float a=i*2*Pi/32; p[i]={x+rx*cosf(a),y+ry*sinf(a)}; }
        polygon(p,32,color,opacity);
    }
    void stroke(const Vec2* p,int count,float thickness,uint16_t color,float opacity=1) {
        if(count<2 || count>24) return;
        Vec2 poly[64];
        for(int i=0;i<count;++i) {
            const Vec2 a=p[i?i-1:0], b=p[i+1<count?i+1:i];
            const float dx=b.x-a.x,dy=b.y-a.y,len=sqrtf(dx*dx+dy*dy);
            const float nx=len>0.0001f ? -dy/len*thickness*0.5f : 0;
            const float ny=len>0.0001f ? dx/len*thickness*0.5f : thickness*0.5f;
            poly[i]={p[i].x+nx,p[i].y+ny}; poly[2*count+6-i]={p[i].x-nx,p[i].y-ny};
        }
        for(int end=0;end<2;++end) {
            const int index=end ? 0 : count-1,neighbor=end ? 1 : count-2;
            const float dx=p[index].x-p[neighbor].x,dy=p[index].y-p[neighbor].y;
            const float len=sqrtf(dx*dx+dy*dy),ux=len>0.0001f?dx/len:1,uy=len>0.0001f?dy/len:0;
            for(int j=1;j<8;++j) {
                const float a=j*Pi/8,nx=-uy*cosf(a)+ux*sinf(a),ny=ux*cosf(a)+uy*sinf(a);
                poly[(end ? 2*count+7 : count)+j-1]={p[index].x+nx*thickness*0.5f,p[index].y+ny*thickness*0.5f};
            }
        }
        polygon(poly,2*count+14,color,opacity);
    }
    void drop(float x,float y,float amount,uint16_t color) {
        if(amount<=0.002f) return;
        Vec2 p[24]; for(int i=0;i<24;++i) {
            const float a=i*2*Pi/24;
            p[i]={x+3.7f*sinf(a)*(0.65f-0.35f*cosf(a)),y-6*cosf(a)};
        }
        polygon(p,24,color,amount);
    }
};
}

void Face::render(Surface& surface,const Theme& theme,bool antialias) const {
    if(surface.width()<=0 || surface.height()<=0) return;
    surface.clear(theme.background);
    const Pose& p=current_;
    // Keep each oscillator continuous even after hours of operation.
    const auto wave=[&](double rate,double phase) { return float(sin(time_*rate+phase)); };
    const float idle=idle_ ? 1.0f : 0.0f;
    const float breath=idle*p.breath*wave(2*Pi/3.6,0);
    const float bounce=idle*p.bounce*wave(2*Pi*2.2,0);
    Painter g(surface,antialias,std::max(0.05f,p.scale)*(1+breath*0.008f),p.roll+idle*p.shake*wave(29,0),
        p.x+idle*p.shake*wave(37,0),p.y+breath*0.7f+bounce);
    const float blinkScale=1-0.95f*blinkAmount();
    for(int i=0;i<2;++i) {
        const float side=i?1.0f:-1.0f;
        g.ellipse(side*64,18,11,4.7f,theme.blush,clamp(p.blush,0,1)*0.65f);
        if(p.blush>0.65f) for(int j=0;j<3;++j) {
            Vec2 line[2]={{side*64-5+j*5.0f,15},{side*64-7+j*5.0f,21}};
            g.stroke(line,2,1.3f,theme.blush,(p.blush-0.65f)*2);
        }
        const EyePose& eye=p.eyes[i];
        const float ex=eye.x+gaze_.x*4,ey=eye.y+gaze_.y*2.5f;
        const float w=std::max(0.1f,eye.width),h=std::max(0.1f,eye.height)*blinkScale;
        Vec2 contour[EyePoints];
        for(int j=0;j<EyePoints;++j) contour[j]={ex+eye.outline[j].x*w,ey+eye.outline[j].y*h};
        const uint16_t eyeColor=Painter::blend(theme.ink,theme.blush,clamp(p.sparkles*0.15f+clamp(p.mouth.cat,0,1)*p.blush*0.3f,0,0.3f));
        g.polygon(contour,EyePoints,eyeColor);
        // Highlights are kept well inside the round eye presets and fade for symbolic eyes.
        const float shine=clamp(eye.highlight,0,1)*smooth((blinkScale-0.4f)/0.6f);
        if(shine>0.002f) {
            g.ellipse(ex-w*0.23f+gaze_.x,ey-h*0.25f+gaze_.y,w*0.31f,h*0.25f,theme.shine,shine);
            g.ellipse(ex+w*0.34f,ey+h*0.35f,w*0.105f,h*0.095f,theme.shine,shine*0.85f);
        }
        const BrowPose& b=p.brows[i]; Vec2 brow[13];
        for(int j=0;j<13;++j) { float u=j/6.0f-1; brow[j]={eye.x+u*17,b.y+b.tilt*u+b.arch*(1-u*u)}; }
        g.stroke(brow,13,2.7f,theme.ink,clamp(b.opacity,0,1));
        if(p.tears>0.002f) {
            g.drop(ex+side*7,ey+21+7*wave(2*Pi*1.1,i*0.7),p.tears,theme.accent);
            g.drop(ex+side*9,ey+37+5*wave(2*Pi*1.1,i*0.7+Pi/2),p.tears*0.65f,theme.accent);
        }
    }
    const MouthPose& m=p.mouth; Vec2 mouth[34]; const float mw=std::max(0.1f,m.width),mo=std::max(0.0f,m.open);
    const auto lip=[&](float u) { return m.curve*mix(1-u*u,sinf(Pi*fabsf(u)),clamp(m.cat,0,1)); };
    // One fixed contour for smiles, frowns, O mouths and cat mouths: no mode switch.
    for(int j=0;j<17;++j) {
        const float u=j/8.0f-1,bulge=sqrtf(std::max(0.0f,1-u*u));
        const float round=clamp(m.round,0,1);
        const float top=m.y+lip(u)-(1.4f+mo*0.5f*round)*bulge;
        const float bottom=m.y+lip(u)+(1.4f+mo*(1-0.5f*round))*bulge;
        mouth[j]={m.x+u*mw,top}; mouth[33-j]={m.x+u*mw,bottom};
    }
    g.polygon(mouth,34,theme.ink);
    const float tongue=clamp(m.tongue,0,1);
    if(tongue>0.002f) {
        // The tongue grows through the lower lip and can protrude for Playful.
        const float h=mo*(0.2f+0.25f*tongue),y=m.y+lip(0)+mo*0.8f;
        g.ellipse(m.x,y,mw*0.55f*tongue,std::max(0.1f,h),theme.tongue,tongue);
        Vec2 crease[2]={{m.x,y-1},{m.x,y+h*0.65f}};
        g.stroke(crease,2,1,theme.ink,tongue*0.28f);
    }
    if(m.tooth>0.002f) {
        Vec2 tooth[3]={{m.x+mw*0.25f,m.y+lip(0.25f)},{m.x+mw*0.65f,m.y+lip(0.65f)},
            {m.x+mw*0.4f,m.y+lip(0.4f)+7}};
        g.polygon(tooth,3,theme.shine,clamp(m.tooth,0,1));
    }
    g.drop(81,-32+idle*2*wave(3,0),clamp(p.sweat,0,1),theme.accent);
    if(p.sparkles>0.002f) for(int i=0;i<4;++i) {
        const float pulse=0.65f+0.35f*wave(4,i*1.8),x=(i&1?1.0f:-1.0f)*(i<2?79.0f:88.0f),y=i<2?-37.0f:7.0f;
        const float r=(i<2?6.0f:4.0f)*pulse; Vec2 star[8];
        for(int j=0;j<8;++j) { const float a=j*Pi/4,rr=j&1?r*0.22f:r; star[j]={x+sinf(a)*rr,y-cosf(a)*rr}; }
        g.polygon(star,8,theme.accent,clamp(p.sparkles,0,1)*pulse);
    }
}
} // namespace face3
