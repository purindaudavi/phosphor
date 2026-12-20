#pragma once
#include "audio.h"
#include "geometry.h"
#include "renderer.h"
#include <map>
namespace ph {
enum class Act {
    None,Mode,Source,Refresh,Exclusive,Pattern,Sweep,Import,Save,Load,Defaults,
    OutDevice,OutSignal,OutExclusive,Arm,Stop,Freeze,Photo,Panel,Fullscreen,Overlay,Scene,
    Minimize,Maximize,Close,Help,Page,Toggle,Slider,Color,Grid,LockScene,NextScene
};
struct Box{
    float x=0,y=0,w=0,h=0;
    bool has(float a,float b)const{return a>=x && a<x+w && b>=y && b<y+h;}
    D2D1_RECT_F rect()const{return {x,y,x+w,y+h};}
};
struct Hit {
    Box box;
    Act act=Act::None;
    int index=0;
    wstring tip;
    float* value=nullptr;
    bool* toggle=nullptr;
    float lo=0,hi=0,reset=0;
    bool rounded=false;
    void slide(float x)const;
    void adjust(float amount)const;
};
struct Model {
    Settings s;
    Art art;
    Device source;
    Route route;
    StreamInfo input,output;
    float level=.02f,hz=40,fps=0;
    bool exclusive=false,armed=false;
    bool panel=true,freeze=false,fullscreen=false,overlay=false,locked=false,help=false;
    bool hud=true,warp=false,maximized=false;
    int page=0;
    float scroll=0;
    wstring notice;
    double expire=0;
    void message(const wstring& text,double timeout=3){notice=text;expire=seconds()+timeout;}
    bool clean()const{return fullscreen||overlay;}
};
struct Layout{
    float scale=1,w=0,h=0,side=0,header=0,footer=0,scope=0;
    int pxW=0,pxH=0,top=0;
    void resize(int width,int height,float dpi,const Model&);
};
class Interface {
    ID2D1DeviceContext5* dc=nullptr;
    ComPtr<IDWriteFactory> type;
    ComPtr<ID2D1SolidColorBrush> brush;
    std::map<int,ComPtr<IDWriteTextFormat>> formats;
    vector<Hit> hits;
    float mx=-1,my=-1;
    float clipStart=0,clipEnd=0,contentX=0,contentY=0,inner=0;
    ID2D1SolidColorBrush* ink(unsigned color,float alpha=1);
    void fill(Box,unsigned,float r=0,float alpha=1);
    void border(Box,unsigned,float r=0,float size=1);
    void line(float,float,float,float,unsigned,float width=1,float alpha=1);
    void dot(float,float,float,unsigned,float alpha=1);
    void label(const wstring&,Box,float size,unsigned color,int weight=0,int align=0,bool mono=false);
    void icon(const wchar_t*,Box,unsigned color,float size=16);
    bool over(Box)const;
    void add(Hit);
    void button(Box,Act,const wchar_t* glyph,const wchar_t* tip,bool active=false,int i=0);
    void textButton(Box,Act,const wstring&,bool primary=false,int i=0);
    void drop(Box,Act,const wstring&,const wchar_t* glyph=nullptr);
    void section(const wstring&);
    void slider(const wchar_t* label,float& value,float lo,float hi,float initial,const wchar_t* unit=L"",int precision=2,bool integer=false);
    void toggle(const wchar_t*,bool&,Act action=Act::Toggle);
    void logo(float,float);
    void header(Model&);
    void footer(Model&,const Analyzer&);
    void controlPanel(Model&,const Analyzer&);
    void signal(Model&,const Analyzer&);
    void phosphor(Model&);
    void audio(Model&);
    void help();
public:
    Layout layout;
    float maxScroll=0;
    void init(ID2D1DeviceContext5*);
    void mouse(float x,float y){mx=x;my=y;}
    Hit at(float,float)const;
    void draw(Model&,const Analyzer&,const wstring& tip=L"");
};
}
