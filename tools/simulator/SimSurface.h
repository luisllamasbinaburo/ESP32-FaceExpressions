// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: Apache-2.0
#pragma once
#include <Face3.h>
#include <algorithm>
#include <stdexcept>
#include <vector>
#include <cstdio>

class SimSurface : public face3::Surface {
    int16_t w_,h_;
public:
    std::vector<uint16_t> pixels;
    SimSurface(int16_t w,int16_t h) : w_(w),h_(h),pixels(size_t(w)*h) {}
    int16_t width() const override { return w_; }
    int16_t height() const override { return h_; }
    void clear(uint16_t color) override { std::fill(pixels.begin(),pixels.end(),color); }
    uint16_t pixel(int16_t x,int16_t y) const override {
        if(x<0 || y<0 || x>=w_ || y>=h_) throw std::runtime_error("read outside surface");
        return pixels[size_t(y)*w_+x];
    }
    void span(int16_t x,int16_t y,int16_t length,uint16_t color) override {
        if(x<0 || y<0 || x+length>w_ || y>=h_ || length<0) throw std::runtime_error("span outside surface");
        std::fill_n(pixels.begin()+size_t(y)*w_+x,length,color);
    }
    static uint32_t rgb888(uint16_t color) {
        return ((color>>11)*255/31<<16) | (((color>>5)&63)*255/63<<8) | ((color&31)*255/31);
    }
    bool savePpm(const char* path) const {
        FILE* file=fopen(path,"wb"); if(!file) return false;
        fprintf(file,"P6\n%d %d\n255\n",w_,h_);
        for(uint16_t c:pixels) {
            const uint32_t rgb=rgb888(c); const uint8_t bytes[]={uint8_t(rgb>>16),uint8_t(rgb>>8),uint8_t(rgb)};
            if(fwrite(bytes,1,3,file)!=3) { fclose(file); return false; }
        }
        return fclose(file)==0;
    }
};
