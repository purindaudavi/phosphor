#include "ui.h"
namespace ph {
namespace {
constexpr unsigned shell=0x101516,panel=0x13191b,raised=0x1b2427,rule=0x2a3638,
                   soft=0x8b9da0,text=0xe5eeee,light=0xbbcbcc,mint=0x61efcc,danger=0xff806f;
wstring db(float v){
    if(v<.001f)return L"−∞";
    wchar_t t[32];swprintf_s(t,L"%.1f",20*log10f(v));return t;
}
}
void Interface::signal(Model& m,const Analyzer& a){
    auto& s=m.s;
    float x=contentX;
    if(s.mode==Auto){
        section(L"AUTOMATIC COMPOSITION");
        float y=contentY;
        fill({x,y,inner,44},raised,6);
        label(scenes[a.director.state.scene],{x+12,y,inner-96,44},15,text,1);
        icon(L"\xE70D",{x+inner-103,y,20,44},soft,10);
        add({{x,y,inner-82,44},Act::Scene,0,L"Choose a design"});
        button({x+inner-79,y+4,35,36},Act::LockScene,m.locked?L"\xE72E":L"\xE785",
               m.locked?L"Allow automatic changes   ·   L":L"Keep this design   ·   L",m.locked);
        button({x+inner-40,y+4,35,36},Act::NextScene,L"\xE893",L"Next design   ·   N");
        contentY+=58;
    }
    if(s.mode==Curves || s.mode==Sweep){
        bool c=s.mode==Curves;
        section(c?L"VECTOR GENERATOR":L"SWEEP GENERATOR");
        drop({x,contentY,inner,36},c?Act::Pattern:Act::Sweep,c?patterns[s.pattern]:sweeps[s.sweep]);
        contentY+=51;
    }
    if(s.mode==Svg){
        section(L"CUSTOM PATH");
        textButton({x,contentY,inner,38},Act::Import,L"Import SVG…",true);
        contentY+=42;
        label(m.art.loops.empty()?L"Drop an SVG onto the scope":m.art.name,{x,contentY,inner,24},12,soft);
        contentY+=32;
    }
    if(s.mode==XY)section(L"STEREO DEFLECTION");
    slider(L"Input gain",s.gain,.05f,12,1.65f,L" ×");
    if(s.mode!=XY)slider(L"Reactivity",s.depth,0,1.5f,.65f);
    if(s.mode==Curves || s.mode==Auto || s.mode==Sweep || s.mode==Svg)
        slider(L"Motion speed",s.speed,0,2,.55f,L" ×");
    if(s.mode==Curves && s.pattern<=Rosette)
        slider(L"Complexity",s.detail,1,12,5,L"",0,true);
    if(s.mode==Sweep){
        slider(L"Traces",s.traces,1,32,16,L"",0,true);
        slider(L"Time span",s.timeMs,2,100,30,L" ms",1);
        slider(L"Modulation",s.modulation,0,1.5f,.63f);
        toggle(L"Zero-crossing trigger",s.trigger);
    }
    if(s.mode==XY){
        slider(L"Y phase",s.phase,-180,180,0,L"°",1);
        slider(L"Y delay",s.delayMs,-10,10,0,L" ms");
        toggle(L"DC blocker  ·  5 Hz",s.ac);
    }
    slider(L"Zoom",s.zoom,.2f,3,1,L" ×");
    slider(L"Rotation",s.rotation,-180,180,0,L"°",1);
    if(s.mode==Auto)
        slider(L"Complexity bias",s.detail,1,12,5,L"",0,true);
    contentY+=3;
    section(L"AXIS CALIBRATION");
    slider(L"X trim",s.trimX,-2,2,1,L" ×");
    slider(L"Y trim",s.trimY,-2,2,1,L" ×");
    slider(L"X offset",s.offsetX,-1,1,0);
    slider(L"Y offset",s.offsetY,-1,1,0);
    slider(L"Blank jumps above",s.blank,0,1,0,s.blank==0?L"  OFF":L"");
}
void Interface::phosphor(Model& m){
    auto& s=m.s;float x=contentX;
    section(L"PHOSPHOR COLOR");
    for(int i=0;i<6;++i){
        float w=inner/6;Box b{x+i*w,contentY,w,35};
        if(s.color==i || over(b))dc->DrawEllipse({{b.x+.5f*w,b.y+17},14,14},ink(s.color==i?rgb[i]:soft),1.5f);
        dot(b.x+.5f*w,b.y+17,10,rgb[i]);
        add({b,Act::Color,i,colors[i]});
    }
    contentY+=36;
    label(s.mode==Auto && s.spectrumTint?L"Adaptive color":colors[s.color],{x,contentY,inner,21},12,light,0,1);contentY+=26;
    if(s.mode==Auto){toggle(L"Change color with design",s.spectrumTint);contentY+=7;}
    slider(L"Beam width",s.beam,.45f,5,1.45f,L" px");
    slider(L"Brightness",s.exposure,.1f,4,1);
    slider(L"Persistence",s.persistence,8,1200,128,L" ms",0);
    slider(L"Decay tail",s.tail,0,1,.32f);
    slider(L"Bloom",s.bloom,0,2.5f,1);
    section(L"TUBE & GLASS");
    toggle(L"Velocity & dwell",s.dwell);toggle(L"Graticule",s.grid);
    toggle(L"Scanlines",s.scanlines);toggle(L"Aperture grille",s.grille);
    toggle(L"Barrel curvature",s.curvature);toggle(L"Vignette",s.vignette);
    toggle(L"Glass reflection",s.glass);
}
void Interface::audio(Model& m){
    auto& s=m.s;float x=contentX;
    section(L"CAPTURE");
    label(m.input.running?m.input.name:m.input.state,{x,contentY,inner,23},13,m.input.running?text:danger);
    add({{x,contentY,inner,23},Act::None,0,m.input.running?m.input.name:m.input.state});
    contentY+=24;
    wchar_t note[128];swprintf_s(note,L"%s   %d Hz   %d ch   %.1f ms",m.input.running?m.input.state.c_str():L"Offline",
        m.input.rate,m.input.channels,m.input.periodMs);
    label(note,{x,contentY,inner,23},12.5f,soft,0,0,true);contentY+=27;
    if(m.source.kind==Source::Input)toggle(L"Exclusive input",m.exclusive,Act::Exclusive);
    toggle(L"Mono mix",s.mono);toggle(L"DC blocker  ·  5 Hz",s.ac);
    contentY+=8;
    slider(L"Sample smoothing",s.smoothing,0,.95f,0);
    slider(L"Attack",s.attack,1,200,16,L" ms",0);
    slider(L"Release",s.release,15,1500,220,L" ms",0);
    section(L"EXTERNAL SCOPE OUTPUT");
    drop({x,contentY,inner,36},Act::OutDevice,m.route.device.id.empty()?L"Choose output…":m.route.device.name);
    contentY+=44;
    drop({x,contentY,inner,36},Act::OutSignal,m.route.usePath?L"Curve / SVG  ·  first path":L"Circle  ·  test signal");
    contentY+=41;
    toggle(L"Exclusive output",m.route.exclusive,Act::OutExclusive);
    contentY+=8;
    slider(L"Output level",m.level,0,.2f,.02f,L" FS",3);
    slider(L"Loop frequency",m.hz,15,100,40,L" Hz",0,true);
    textButton({x,contentY,inner,37},m.armed?Act::Stop:Act::Arm,m.armed?L"Stop output   ·   Esc":L"Enable output…",m.armed);
    contentY+=42;
    label(m.output.state.empty()?L"Hardware routing is off":m.output.state,{x,contentY,inner,22},12,m.armed?mint:soft);
    add({{x,contentY,inner,22},Act::None,0,m.output.state});contentY+=26;
}
void Interface::controlPanel(Model& m,const Analyzer& a){
    float h=layout.h,w=layout.side,b=layout.scope,x=b+22;
    contentX=x;inner=w-44;
    fill({b,58,w+1,h-58},panel);
    line(b+.5f,58,b+.5f,h,rule);
    label(L"AUDIO SOURCE",{x,73,inner-60,22},11.5f,soft,1);
    button({x+inner-26,70,26,26},Act::Refresh,L"\xE72C",L"Refresh devices and reconnect");
    wstring name=m.source.kind==Source::Default?L"System audio  ·  Default":m.source.name;
    if(m.source.kind==Source::Input)name=L"In  ·  "+name;
    drop({x,103,inner,38},Act::Source,name,m.source.kind==Source::Input?L"\xE720":L"\xE767");
    for(int j=0;j<2;++j){
        float v=j?a.energy.peakR:a.energy.peakL,fillLevel=unit((20*log10f(std::max(.001f,v))+60)/60);
        float y=151+17.f*j;
        label(j?L"R":L"L",{x,y,16,16},12,soft,1,0,true);
        int n=36;float dx=(inner-69)/n;
        for(int k=0;k<n;++k){
            unsigned color=k>=35?danger:k>=31?0xfcc877:mint;
            fill({x+18+dx*k,y+5,dx-1.4f,6},k<fillLevel*n?color:rule,1);
        }
        label(db(v),{x+inner-52,y,52,16},12,v>1?danger:light,0,2,true);
    }
    const wchar_t* pages[]={L"Signal",L"Phosphor",L"Audio I/O"};
    line(b,232,b+w,232,rule);
    for(int i=0;i<3;++i){
        float unitWidth=inner/3;
        Box box{x+unitWidth*i,195,unitWidth,37};
        label(pages[i],box,13.5f,m.page==i?mint:over(box)?text:soft,1,1);
        if(m.page==i)fill({box.x,230.5f,unitWidth,2},mint,1);
        add({box,Act::Page,i});
    }
    clipStart=233;clipEnd=h-70;
    dc->PushAxisAlignedClip({b,clipStart,b+w,clipEnd},D2D1_ANTIALIAS_MODE_ALIASED);
    contentY=clipStart+12-m.scroll;
    if(m.page==0)signal(m,a);
    if(m.page==1)phosphor(m);
    if(m.page==2)audio(m);
    maxScroll=std::max(0.f,contentY+16+m.scroll-clipEnd);
    m.scroll=clamp(m.scroll,0.f,maxScroll);
    dc->PopAxisAlignedClip();
    if(maxScroll>0){
        float span=clipEnd-clipStart,bar=std::max(30.f,span*span/(span+maxScroll));
        fill({layout.w-6,clipStart+(span-bar)*m.scroll/maxScroll,3,bar},0x435153,1.5f);
    }
    clipEnd=clipStart=0;
    line(b,h-69,b+w,h-69,rule);
    float half=(inner-50)/2;
    textButton({x,h-52,half,36},Act::Load,L"Load preset");
    textButton({x+half+8,h-52,half,36},Act::Save,L"Save preset",true);
    button({x+inner-36,h-52,36,36},Act::Defaults,L"\xE777",L"Reset settings");
}
void Interface::help(){
    float x=(layout.w-450)/2,y=(layout.h-424)/2;
    fill({0,0,layout.w,layout.h},0x020505,0,.64f);hits.clear();
    add({{0,0,layout.w,layout.h},Act::Help});
    fill({x,y,450,424},panel,14);border({x,y,450,424},rule,14);
    label(L"Keyboard shortcuts",{x+26,y+15,343,38},20,text,1);
    icon(L"\xE8BB",{x+397,y+15,36,36},soft,13);
    const wchar_t* keys[]={L"1 – 5",L"L  /  N",L"Space",L"G  /  C",L"Tab",L"F11  /  B",L"Ctrl + O / S",L"Ctrl + I",L"F8",L"Esc",L"F1"};
    const wchar_t* descriptions[]={L"Auto, X–Y, Curves, Sweep, SVG",L"Lock design / Next design",L"Freeze or resume the screen",
        L"Grid / Next phosphor",L"Collapse or restore controls",L"Fullscreen / Borderless overlay",L"Load / Save preset",
        L"Import SVG",L"Save PNG snapshot",L"Stop output or leave clean view",L"Toggle shortcuts"};
    for(int i=0;i<11;++i){
        label(keys[i],{x+27,y+65+i*30.f,119,25},13,mint,0,0,true);
        label(descriptions[i],{x+154,y+65+i*30.f,277,25},13.5f,light);
    }
}
void Interface::draw(Model& m,const Analyzer& a,const wstring& tip){
    hits.clear();if(m.clean() && !m.hud && !m.help && !m.armed)return;
    dc->BeginDraw();dc->SetTransform(D2D1::Matrix3x2F::Scale(layout.scale,layout.scale));
    float w=layout.scope;auto& s=m.s;
    if(!m.clean()){
        header(m);footer(m,a);
        if(layout.side>0)controlPanel(m,a);
        bool live=m.input.running && std::max(a.energy.peakL,a.energy.peakR)>.00025f;
        const wchar_t* state=m.freeze?L"FROZEN":!m.input.running?L"OFFLINE":m.source.kind==Source::Test?L"TEST":live?L"LIVE":L"IDLE";
        unsigned stateColor=live?mint:soft;
        if(m.freeze || !m.input.running)stateColor=0xffc678;
        dot(26,87,3.5f,stateColor);dot(26,87,7,stateColor,.10f);
        wstring title=s.mode==Auto?scenes[a.director.state.scene]:s.mode==XY?L"Stereo X–Y":s.mode==Curves?patterns[s.pattern]:
                      s.mode==Sweep?sweeps[s.sweep]:m.art.name;
        label(state,{37,75,64,23},11.5f,stateColor,1);
        float pos=wcslen(state)>4?109.f:85.f;
        line(pos-8,80,pos-8,94,rule);
        label(title,{pos+5,74,w-pos-162,25},13.5f,light,1);
        button({w-136,70,35,35},Act::Freeze,m.freeze?L"\xE768":L"\xE769",L"Freeze   ·   Space",m.freeze);
        button({w-96,70,35,35},Act::Grid,L"\xE80A",L"Graticule   ·   G",m.s.grid);
        button({w-56,70,35,35},Act::Photo,L"\xE722",L"Save PNG   ·   F8");
        if(s.mode==XY){
            label(s.ac?L"AC   /   5 Hz":L"DC   /   PASS",{22,layout.h-105,166,26},12,soft,0,0,true);
            label(s.mono?L"X  M     Y  M":L"X  L     Y  R",{w-180,layout.h-105,158,26},12,soft,0,2,true);
        }
        if(s.mode==Svg && m.art.loops.empty())
            textButton({w*.5f-104,layout.h*.5f-22,208,44},Act::Import,L"Choose an SVG path…",true);
        if(!m.input.running && m.input.state!=L"Connecting")
            label(m.input.state,{22,105,w-48,25},12,danger);
    }else if(m.hud){
        fill({w*.5f-124,16,248,42},shell,9,.96f);
        label(L"Esc  ·  Back to controls",{w*.5f-114,16,172,42},13,light,1,1);
        button({w*.5f+71,19,36,36},m.fullscreen?Act::Fullscreen:Act::Overlay,L"\xE73F",L"Leave clean view");
    }
    if(m.armed)textButton({w*.5f-93,layout.header+14,186,35},Act::Stop,L"Stop output   ·   Esc",true);
    bool notice=m.expire>seconds();
    if((!m.clean() || m.hud) && !m.help && (notice || !tip.empty())){
        auto& msg=notice?m.notice:tip;
        float size=std::min(w-40,40+7.6f*float(msg.size())),y=layout.h-layout.footer-57;
        Box box{(w-size)*.5f,y,size,34};fill(box,raised,7,.97f);border(box,rule,7);
        label(msg,box,12.5f,notice?mint:text,1,1);
    }
    if(m.help)help();
    check(dc->EndDraw(),"Finish UI");
}
}
