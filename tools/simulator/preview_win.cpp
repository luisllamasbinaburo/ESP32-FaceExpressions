// Copyright (c) 2026 Luis Llamas. Licensed under the Apache License, Version 2.0.
// Live Windows preview: every frame runs the real library at 480 x 270.
#include <windows.h>
#include <windowsx.h>
#include "Sim.h"
#include <chrono>
#include <string>
#include <cmath>

static faces::Face face;
static Frame565 surface(480,270);
static faces::Theme theme=faces::Theme::paper();
static uint8_t expression=0,themeIndex=0;
static bool automatic=true;
static uint32_t lastChange=0;
static std::vector<uint32_t> dib(480*270);
static const auto origin=std::chrono::steady_clock::now();
static uint32_t nowMs() {
    return uint32_t(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-origin).count());
}
static void setExpression(HWND window,int delta) {
    expression=uint8_t((expression+int(faces::Expression::Count)+delta)%int(faces::Expression::Count));
    face.setExpression(faces::Expression(expression)); lastChange=nowMs();
    std::wstring name; const char* text=faces::expressionName(faces::Expression(expression)); while(*text) name+=wchar_t(*text++);
    const std::wstring title=L"FaceExpressions | "+name+L" | arrows: expression | Space: blink | A: auto | T: theme | L: look around | mouse drag: gaze";
    SetWindowTextW(window,title.c_str());
}
static LRESULT CALLBACK windowProc(HWND window,UINT message,WPARAM key,LPARAM data) {
    switch(message) {
    case WM_TIMER: {
        const uint32_t now=nowMs();
        if(automatic && uint32_t(now-lastChange)>2600) setExpression(window,1);
        face.update(now); face.render(surface.buffer,theme);
        for(size_t i=0;i<dib.size();++i) dib[i]=rgb565to888(surface.pixels[i]);
        InvalidateRect(window,nullptr,FALSE); return 0;
    }
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT paint; HDC dc=BeginPaint(window,&paint); RECT rect; GetClientRect(window,&rect);
        BITMAPINFO info={}; info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER); info.bmiHeader.biWidth=480;
        info.bmiHeader.biHeight=-270; info.bmiHeader.biPlanes=1; info.bmiHeader.biBitCount=32; info.bmiHeader.biCompression=BI_RGB;
        SetStretchBltMode(dc,COLORONCOLOR);
        StretchDIBits(dc,0,0,rect.right,rect.bottom,0,0,480,270,dib.data(),&info,DIB_RGB_COLORS,SRCCOPY);
        EndPaint(window,&paint); return 0;
    }
    case WM_MOUSEMOVE: {
        if(!(key & MK_LBUTTON)) return 0;
        RECT rect; GetClientRect(window,&rect);
        face.lookAt(2.0f*GET_X_LPARAM(data)/std::max(1L,rect.right)-1,2.0f*GET_Y_LPARAM(data)/std::max(1L,rect.bottom)-1);
        return 0;
    }
    case WM_KEYDOWN:
        if(key==VK_RIGHT || key==VK_DOWN) { automatic=false; setExpression(window,1); }
        if(key==VK_LEFT || key==VK_UP) { automatic=false; setExpression(window,-1); }
        if(key==VK_SPACE) face.blink();
        if(key=='A') automatic=!automatic;
        if(key=='L') face.setLookAround(true);
        if(key=='T') {
            themeIndex=(themeIndex+1)%4;
            const faces::Theme themes[]={faces::Theme::paper(),faces::Theme::night(),faces::Theme::neon(),faces::Theme::candy()};
            theme=themes[themeIndex];
        }
        if(key==VK_ESCAPE) DestroyWindow(window);
        return 0;
    case WM_DESTROY: KillTimer(window,1); PostQuitMessage(0); return 0;
    default: return DefWindowProcW(window,message,key,data);
    }
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR,int show) {
    SetProcessDPIAware();
    WNDCLASSW cls={}; cls.lpfnWndProc=windowProc; cls.hInstance=instance; cls.lpszClassName=L"FaceExpressionPreview";
    cls.hCursor=LoadCursor(nullptr,IDC_ARROW);
    if(!RegisterClassW(&cls)) return 1;
    RECT rect={0,0,960,540}; AdjustWindowRect(&rect,WS_OVERLAPPEDWINDOW,FALSE);
    HWND window=CreateWindowW(cls.lpszClassName,L"FaceExpressions",WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,
        rect.right-rect.left,rect.bottom-rect.top,nullptr,nullptr,instance,nullptr);
    if(!window) return 1;
    face.update(nowMs()); setExpression(window,0); SetTimer(window,1,16,nullptr);
    ShowWindow(window,show); UpdateWindow(window);
    MSG message;
    while(GetMessageW(&message,nullptr,0,0)>0) { TranslateMessage(&message); DispatchMessageW(&message); }
    return int(message.wParam);
}
