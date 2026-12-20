#include "app.h"
#include <commdlg.h>
#include <shellapi.h>

namespace ph {
void App::connect(){
    stopOutput();
    input.start(model.source,model.exclusive && model.source.kind==Source::Input);
    model.input={};model.input.state=L"Connecting";prevAudio=seconds();
    resetSignal();
}
void App::resetSignal(bool clear){
    Music old=analyzer.director.state;
    analyzer.reset(model.input.rate?model.input.rate:48000);
    if(model.locked){analyzer.director.state=old;analyzer.director.locked=true;}
    if(clear && gpu)gpu->clear();
    model.freeze=false;
}
void App::stopOutput(){
    if(model.armed || output.armed)output.stop();
    model.armed=false;model.output={};
}
void App::route(){
    const auto& r=model.route;
    if(r.device.id.empty()){model.message(L"Choose a dedicated output device first.");return;}
    if(r.usePath && !(model.s.mode==Curves || (model.s.mode==Svg && !model.art.loops.empty()))){
        model.message(L"Select Curves or import an SVG first.");return;
    }
    wstring what=r.usePath?L"the current curve":L"a continuous X/Y circle signal";
    wstring msg=L"Send "+what+L" to channels 1 and 2 of\n\n"+r.device.name+
        L"\n\nUse a dedicated line output connected to an appropriate scope input. "
        L"Disconnect headphones and speakers from this output first. "
        L"Start with the hardware level down. The signal can contain DC."
        L"\n\nEsc stops output. Continue?";
    if(MessageBoxW(hwnd,msg.c_str(),L"Enable external X–Y output?",MB_YESNO|MB_DEFBUTTON2|MB_ICONWARNING)==IDYES){
        output.level=model.level;output.hz=model.hz;
        output.start(r);model.armed=true;
    }
}
void App::setMode(int mode){
    if(model.s.mode!=mode)stopOutput();
    model.s.mode=mode;model.page=0;model.scroll=0;model.freeze=false;gpu->clear();
    if(mode==Svg && model.art.loops.empty())dialog(Act::Import);
}
int App::choose(const vector<wstring>& items,int current){
    HMENU menu=CreatePopupMenu();
    for(size_t i=0;i<items.size();++i){
        wstring name;
        for(wchar_t ch:items[i]){name+=ch;if(ch==L'&')name+=ch;}
        AppendMenuW(menu,MF_STRING|(int(i)==current?MF_CHECKED:0),i+1,name.c_str());
    }
    POINT p;GetCursorPos(&p);
    int id=TrackPopupMenuEx(menu,TPM_RETURNCMD|TPM_NONOTIFY|TPM_RIGHTBUTTON|TPM_LEFTALIGN,p.x,p.y,hwnd,nullptr);
    DestroyMenu(menu);last=seconds();return id-1;
}
void App::load(const Path& path){
    try{
        stopOutput();
        if(_wcsicmp(path.extension().c_str(),L".svg")==0){
            auto art=loadSvg(gpu->canvas(),path);model.art=std::move(art);
            model.s.mode=Svg;model.s.zoom=1;model.s.rotation=0;
            model.message(L"Loaded "+model.art.name);
        }else{
            loadPreset(path,model.s,model.art);
            model.message(L"Preset loaded");
        }
        model.page=0;model.scroll=0;model.locked=false;resetSignal();
        if(model.s.mode==Auto && model.s.lockedScene>=0){
            model.locked=true;analyzer.director.locked=true;
            analyzer.director.state.scene=model.s.lockedScene;
            analyzer.director.state.folds=model.s.folds;
        }
    }catch(const std::exception& ex){model.message(reason(ex),6);}
}
void App::dialog(Act type){
    wchar_t path[32768]={};
    bool save=type==Act::Save||type==Act::Photo;
    if(type==Act::Photo)wcscpy_s(path,L"Phosphor.png");
    if(type==Act::Save)wcscpy_s(path,L"Phosphor.json");
    OPENFILENAMEW of={sizeof(of)};of.hwndOwner=hwnd;
    Path browseFolder;
    if(!save){
        wchar_t module[32768]={};
        GetModuleFileNameW(nullptr,module,DWORD(std::size(module)));
        auto base=Path(module).parent_path();
        if(base.filename()==L"bin")base=base.parent_path();
        browseFolder=base/(type==Act::Import?L"examples":L"presets");
        std::error_code ec;
        if(std::filesystem::is_directory(browseFolder,ec))of.lpstrInitialDir=browseFolder.c_str();
    }
    of.lpstrFilter=type==Act::Import?L"SVG paths (*.svg)\0*.svg\0\0":
                   type==Act::Photo?L"PNG image (*.png)\0*.png\0\0":L"Phosphor preset (*.json)\0*.json\0\0";
    of.lpstrFile=path;of.nMaxFile=DWORD(std::size(path));
    of.lpstrDefExt=type==Act::Import?L"svg":type==Act::Photo?L"png":L"json";
    of.Flags=OFN_EXPLORER|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_DONTADDTORECENT|
            (save?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
    if(save?GetSaveFileNameW(&of):GetOpenFileNameW(&of)){
        try{
            if(type==Act::Save){
                if(model.s.mode==Svg && model.art.loops.empty())throw std::runtime_error("Import an SVG before saving");
                Settings savedView=model.s;
                savedView.lockedScene=model.locked?analyzer.director.state.scene:-1;
                savedView.folds=analyzer.director.state.folds;
                savePreset(path,savedView,model.art);model.message(L"Preset saved");
            }else if(type==Act::Photo)photo=path;
            else load(path);
        }catch(const std::exception& e){model.message(reason(e),6);}
    }
    last=seconds();
}
void App::action(Hit hit){
    using enum Act;
    auto& m=model;auto& s=m.s;
    int idx=-1;
    switch(hit.act){
    case Mode:setMode(hit.index);break;
    case Page:m.page=hit.index;m.scroll=0;break;
    case Color:s.color=hit.index;s.spectrumTint=false;break;
    case Grid:s.grid=!s.grid;break;
    case Defaults:
        stopOutput();m.s=Settings{};m.locked=false;m.scroll=0;m.page=0;resetSignal();m.message(L"Default settings restored");break;
    case Toggle:
        if(hit.toggle){
            *hit.toggle=!*hit.toggle;
            if(hit.toggle==&s.ac || hit.toggle==&s.mono)resetSignal();
        }break;
    case Refresh:endpoints=devices();connect();m.message(L"Reconnecting audio…");break;
    case Source:{
        endpoints=devices();vector<wstring> names;int current=0;
        for(auto& d:endpoints){
            if(d.kind==m.source.kind && d.id==m.source.id)current=int(names.size());
            names.push_back(d.kind==ph::Source::Default?L"System audio  ·  Follow Windows default":
                d.kind==ph::Source::Loopback?L"Loopback  ·  "+d.name:d.kind==ph::Source::Input?L"Input  ·  "+d.name:d.name);
        }
        if((idx=choose(names,current))>=0){
            m.source=endpoints[idx];m.exclusive=false;connect();m.scroll=0;
        }
        break;}
    case Exclusive:m.exclusive=!m.exclusive;connect();break;
    case OutDevice:{
        endpoints=devices();vector<wstring> names;vector<Device> outs;
        for(auto& d:endpoints)if(d.kind==ph::Source::Loopback){names.push_back(d.name);outs.push_back(d);}
        if(names.empty()){m.message(L"No active render devices found");break;}
        if((idx=choose(names))>=0){stopOutput();m.route.device=outs[idx];}break;}
    case OutSignal:
        if((idx=choose({L"Circle  ·  test signal",L"Curve / SVG  ·  first path"},m.route.usePath))>=0){
            stopOutput();m.route.usePath=idx==1;
        }break;
    case OutExclusive:stopOutput();m.route.exclusive=!m.route.exclusive;break;
    case Arm:route();break;
    case Stop:stopOutput();m.message(L"Output stopped");break;
    case Pattern:
        if((idx=choose({std::begin(patterns),std::end(patterns)},s.pattern))>=0){
            stopOutput();s.pattern=idx;m.freeze=false;gpu->clear();
        }break;
    case Sweep:
        if((idx=choose({std::begin(sweeps),std::end(sweeps)},s.sweep))>=0){
            s.sweep=idx;s.traces=idx==3?6.f:idx==0?2.f:16.f;
            m.freeze=false;gpu->clear();
        }break;
    case Scene:
        if((idx=choose({std::begin(scenes),std::end(scenes)},analyzer.director.state.scene))>=0){
            analyzer.director.select(idx);m.freeze=false;
        }break;
    case LockScene:m.locked=!m.locked;analyzer.director.locked=m.locked;
        m.message(m.locked?L"Design locked  ·  still reacts to music":L"Automatic designs enabled");break;
    case NextScene:analyzer.director.select((analyzer.director.state.scene+1)%SceneCount);m.freeze=false;break;
    case Freeze:m.freeze=!m.freeze;break;
    case Panel:
        if(m.clean())cleanView(false,false);
        else {m.panel=!m.panel;m.freeze=false;resize();}
        break;
    case Overlay:cleanView(false,!m.overlay);break;
    case Fullscreen:cleanView(!m.fullscreen,false);break;
    case Maximize:ShowWindow(hwnd,IsZoomed(hwnd)?SW_RESTORE:SW_MAXIMIZE);break;
    case Minimize:ShowWindow(hwnd,SW_MINIMIZE);break;
    case Close:PostMessageW(hwnd,WM_CLOSE,0,0);break;
    case Help:m.help=!m.help;break;
    case Import:case Load:case Save:case Photo:dialog(hit.act);break;
    default:break;
    }
}
void App::key(int k){
    bool ctrl=(GetKeyState(VK_CONTROL)&0x8000)!=0;
    auto run=[&](Act a){action({{},a});};
    if(k==VK_ESCAPE){
        if(model.armed)run(Act::Stop);
        else if(model.help)run(Act::Help);
        else if(model.clean())cleanView(false,false);
        else if(!model.panel)run(Act::Panel);
        return;
    }
    if(k==VK_F1){run(Act::Help);return;}
    if(model.help)return;
    if(ctrl){
        if(k=='O')run(Act::Load);
        if(k=='I')run(Act::Import);
        if(k=='S')run(Act::Save);
        return;
    }
    if(k>='1' && k<='5'){
        int modes[]={Auto,XY,Curves,Sweep,Svg};setMode(modes[k-'1']);return;
    }
    switch(k){
    case VK_HOME:model.scroll=0;break;
    case VK_END:model.scroll=ui.maxScroll;break;
    case VK_PRIOR:model.scroll=std::max(0.f,model.scroll-180);break;
    case VK_NEXT:model.scroll=std::min(ui.maxScroll,model.scroll+180);break;
    case VK_SPACE:run(Act::Freeze);break;
    case VK_TAB:run(Act::Panel);break;
    case VK_F11:run(Act::Fullscreen);break;
    case VK_F8:run(Act::Photo);break;
    case 'B':run(Act::Overlay);break;
    case 'C':model.s.spectrumTint=false;model.s.color=(model.s.color+1)%int(std::size(colors));break;
    case 'G':run(Act::Grid);break;
    case 'N':if(model.s.mode==Auto)run(Act::NextScene);break;
    case 'L':if(model.s.mode==Auto)run(Act::LockScene);break;
    }
}
}
