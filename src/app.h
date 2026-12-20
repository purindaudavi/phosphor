#pragma once
#include "ui.h"

namespace ph {
class App {
    HWND hwnd=nullptr;
    Interface ui;
    Model model;
    Analyzer analyzer;
    Geometry geometry;
    std::unique_ptr<Renderer> gpu;
    Audio input;
    ScopeOut output;
    vector<Sample> packet=vector<Sample>(16384);
    vector<Device> endpoints;
    int width=0,height=0,mouseX=-1,mouseY=-1;
    float scale=1;
    double last=0,prevAudio=0,mouseTime=-10,clock=0,fpsClock=0;
    int frames=0;
    bool running=true,paused=false,cursorHidden=false,smoke=false;
    WINDOWPLACEMENT saved{sizeof(WINDOWPLACEMENT)};
    Hit dragging;
    Path photo;
    void createWindow(HINSTANCE);
    void resize();
    void connect();
    void frame();
    void route();
    void stopOutput();
    void setMode(int);
    void cleanView(bool,bool);
    void key(int);
    void action(Hit);
    void load(const Path&);
    void dialog(Act);
    int choose(const vector<wstring>&,int current=-1);
    void resetSignal(bool clear=true);
    LRESULT event(UINT,WPARAM,LPARAM);
    static LRESULT CALLBACK proc(HWND,UINT,WPARAM,LPARAM);
public:
    int run(HINSTANCE,const Path&,bool hiddenTest=false);
};
int verify(const Path& root,bool warp,bool movie);
}
