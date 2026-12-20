#include "app.h"
#include <windowsx.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <fstream>

namespace ph {
namespace {
constexpr DWORD frameStyle=WS_POPUP|WS_THICKFRAME|WS_MINIMIZEBOX|WS_MAXIMIZEBOX|WS_SYSMENU;
}
void App::createWindow(HINSTANCE instance){
    WNDCLASSEXW wc{sizeof(wc)};
    wc.hInstance=instance;wc.lpfnWndProc=proc;wc.lpszClassName=L"PhosphorVectorScope";
    wc.style=CS_DBLCLKS;wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    wc.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(101));wc.hIconSm=wc.hIcon;
    if(!RegisterClassExW(&wc))throw Failure(HRESULT_FROM_WIN32(GetLastError()),"Window class");
    RECT area{};SystemParametersInfoW(SPI_GETWORKAREA,0,&area,0);
    float dpi=GetDpiForSystem()/96.f;
    int w=std::min(int(1330*dpi),int((area.right-area.left)*.91f));
    int h=std::min(int(862*dpi),int((area.bottom-area.top)*.91f));
    int x=(area.left+area.right-w)/2,y=(area.top+area.bottom-h)/2;
    hwnd=CreateWindowExW(WS_EX_APPWINDOW,wc.lpszClassName,L"Phosphor  ·  Stereo oscilloscope",frameStyle,
        x,y,w,h,nullptr,nullptr,instance,this);
    if(!hwnd)throw Failure(HRESULT_FROM_WIN32(GetLastError()),"Create window");
    BOOL dark=TRUE;DwmSetWindowAttribute(hwnd,DWMWA_USE_IMMERSIVE_DARK_MODE,&dark,sizeof(dark));
    DWORD corner=DWMWCP_DONOTROUND;
    DwmSetWindowAttribute(hwnd,DWMWA_WINDOW_CORNER_PREFERENCE,&corner,sizeof(corner));
    DragAcceptFiles(hwnd,TRUE);
    gpu=std::make_unique<Renderer>();gpu->init(hwnd);ui.init(gpu->canvas());
    model.warp=gpu->software;resize();
}
void App::resize(){
    if(!hwnd || IsIconic(hwnd))return;
    RECT rc{};GetClientRect(hwnd,&rc);
    int w=rc.right,h=rc.bottom;if(w<320 || h<220)return;
    bool changed=w!=width || h!=height;
    width=w;height=h;
    ui.layout.resize(width,height,GetDpiForWindow(hwnd)/96.f,model);
    scale=ui.layout.scale;
    if(changed)model.freeze=false;
}
void App::cleanView(bool fullscreen,bool overlay){
    bool wasFull=model.fullscreen;
    if(fullscreen && !wasFull)GetWindowPlacement(hwnd,&saved);
    model.fullscreen=fullscreen;model.overlay=overlay;model.hud=true;
    model.help=false;mouseTime=seconds();model.freeze=false;
    if(fullscreen){
        MONITORINFO mi{sizeof(mi)};
        GetMonitorInfoW(MonitorFromWindow(hwnd,MONITOR_DEFAULTTONEAREST),&mi);
        auto r=mi.rcMonitor;
        SetWindowLongPtrW(hwnd,GWL_STYLE,WS_POPUP|WS_VISIBLE);
        SetWindowPos(hwnd,HWND_TOP,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_FRAMECHANGED|SWP_SHOWWINDOW);
    }else{
        SetWindowLongPtrW(hwnd,GWL_STYLE,frameStyle|WS_VISIBLE);
        if(wasFull)SetWindowPlacement(hwnd,&saved);
        SetWindowPos(hwnd,overlay?HWND_TOPMOST:HWND_NOTOPMOST,0,0,0,0,
                     SWP_NOMOVE|SWP_NOSIZE|SWP_FRAMECHANGED|SWP_SHOWWINDOW);
        if(!overlay && !IsZoomed(hwnd)){
            float dpi=GetDpiForWindow(hwnd)/96.f;
            int w=std::max(width,int(760*dpi)),h=std::max(height,int(468*dpi));
            if(w!=width || h!=height){
                RECT old;GetWindowRect(hwnd,&old);
                MONITORINFO mi{sizeof(mi)};
                GetMonitorInfoW(MonitorFromWindow(hwnd,MONITOR_DEFAULTTONEAREST),&mi);
                auto box=mi.rcWork;
                int x=std::max(box.left,std::min(old.left,box.right-w));
                int y=std::max(box.top,std::min(old.top,box.bottom-h));
                SetWindowPos(hwnd,nullptr,x,y,w,h,SWP_NOZORDER|SWP_NOACTIVATE);
            }
        }
    }
    resize();
}
LRESULT CALLBACK App::proc(HWND win,UINT msg,WPARAM wp,LPARAM lp){
    auto* self=reinterpret_cast<App*>(GetWindowLongPtrW(win,GWLP_USERDATA));
    if(msg==WM_NCCREATE){
        self=static_cast<App*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        self->hwnd=win;
        SetWindowLongPtrW(win,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(self));
    }
    if(self){
        try{return self->event(msg,wp,lp);}
        catch(const std::exception& e){self->model.message(reason(e),6);return 0;}
    }
    return DefWindowProcW(win,msg,wp,lp);
}
LRESULT App::event(UINT msg,WPARAM wp,LPARAM lp){
    switch(msg){
    case WM_NCCALCSIZE:
        if(wp && IsZoomed(hwnd) && !model.fullscreen){
            auto* params=reinterpret_cast<NCCALCSIZE_PARAMS*>(lp);
            MONITORINFO mi{sizeof(mi)};
            GetMonitorInfoW(MonitorFromRect(&params->rgrc[0],MONITOR_DEFAULTTONEAREST),&mi);
            params->rgrc[0]=mi.rcWork;
        }
        return 0;
    case WM_GETMINMAXINFO:{
        auto* info=reinterpret_cast<MINMAXINFO*>(lp);
        float k=GetDpiForWindow(hwnd)/96.f;
        info->ptMinTrackSize={LONG((model.overlay?360:760)*k),LONG((model.overlay?260:468)*k)};
        return 0;}
    case WM_NCHITTEST:{
        POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};ScreenToClient(hwnd,&p);
        if(!model.fullscreen && !IsZoomed(hwnd)){
            int edge=std::max(5,int(5*scale));
            bool left=p.x<edge,right=p.x>=width-edge,top=p.y<edge,bottom=p.y>=height-edge;
            if(top)return left?HTTOPLEFT:right?HTTOPRIGHT:HTTOP;
            if(bottom)return left?HTBOTTOMLEFT:right?HTBOTTOMRIGHT:HTBOTTOM;
            if(left || right)return left?HTLEFT:HTRIGHT;
        }
        if(!model.fullscreen && (model.overlay || p.y<ui.layout.top) &&
           ui.at(p.x/scale,p.y/scale).act==Act::None)return HTCAPTION;
        return HTCLIENT;}
    case WM_NCMOUSEMOVE:
        if(model.overlay){mouseTime=seconds();model.hud=true;}
        break;
    case WM_ERASEBKGND:return 1;
    case WM_PAINT:{PAINTSTRUCT p{};BeginPaint(hwnd,&p);EndPaint(hwnd,&p);return 0;}
    case WM_SIZE:{
        bool restored=paused;
        paused=wp==SIZE_MINIMIZED;
        if(paused){stopOutput();input.stop();}
        else {if(restored && !smoke)connect();resize();}
        return 0;}
    case WM_DPICHANGED:{
        auto r=reinterpret_cast<RECT*>(lp);
        SetWindowPos(hwnd,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER|SWP_NOACTIVATE);
        resize();return 0;}
    case WM_MOUSEMOVE:{
        int x=GET_X_LPARAM(lp),y=GET_Y_LPARAM(lp);
        if(x!=mouseX || y!=mouseY)mouseTime=seconds();
        mouseX=x;mouseY=y;ui.mouse(x/scale,y/scale);
        if(dragging.value && (wp&MK_LBUTTON))dragging.slide(x/scale);
        TRACKMOUSEEVENT me{sizeof(me),TME_LEAVE,hwnd,0};TrackMouseEvent(&me);
        return 0;}
    case WM_MOUSELEAVE:mouseX=mouseY=-1;ui.mouse(-1,-1);return 0;
    case WM_SETCURSOR:
        if(LOWORD(lp)==HTCLIENT){
            auto hit=ui.at(mouseX/scale,mouseY/scale);
            SetCursor(cursorHidden?nullptr:LoadCursorW(nullptr,hit.act==Act::None?IDC_ARROW:IDC_HAND));
            return TRUE;
        }break;
    case WM_LBUTTONDOWN:case WM_RBUTTONDOWN:case WM_LBUTTONDBLCLK:{
        float x=GET_X_LPARAM(lp)/scale,y=GET_Y_LPARAM(lp)/scale;
        auto hit=ui.at(x,y);
        if(hit.act==Act::Slider){
            if(msg==WM_RBUTTONDOWN || msg==WM_LBUTTONDBLCLK)*hit.value=hit.reset;
            else {dragging=hit;SetCapture(hwnd);hit.slide(x);}
        }else if(msg==WM_LBUTTONDBLCLK && hit.act==Act::None)cleanView(!model.fullscreen,false);
        else if(msg==WM_LBUTTONDOWN)action(hit);
        return 0;}
    case WM_LBUTTONUP:if(GetCapture()==hwnd)ReleaseCapture();dragging={};return 0;
    case WM_CAPTURECHANGED:dragging={};return 0;
    case WM_MOUSEWHEEL:{
        POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};ScreenToClient(hwnd,&p);
        float delta=GET_WHEEL_DELTA_WPARAM(wp)/120.f;
        if(p.x/scale>=ui.layout.scope){
            auto h=ui.at(p.x/scale,p.y/scale);
            if((wp&MK_CONTROL) && h.value)h.adjust(delta);
            else model.scroll=clamp(model.scroll-delta*54,0.f,ui.maxScroll);
        }else if(!model.help)model.s.zoom=clamp(model.s.zoom*powf(1.08f,delta),.2f,3.f);
        return 0;}
    case WM_KEYDOWN:if(!(lp&(1LL<<30)))key(int(wp));return 0;
    case WM_SYSKEYDOWN:if(wp==VK_RETURN){key(VK_F11);return 0;}break;
    case WM_DROPFILES:{
        auto drop=reinterpret_cast<HDROP>(wp);
        wchar_t file[32768]={};DragQueryFileW(drop,0,file,DWORD(std::size(file)));DragFinish(drop);
        if(*file)load(file);return 0;}
    case WM_ACTIVATEAPP:
        if(!wp && model.armed && model.route.exclusive)stopOutput();
        break;
    case WM_CLOSE:DestroyWindow(hwnd);return 0;
    case WM_DESTROY:running=false;PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(hwnd,msg,wp,lp);
}
void App::frame(){
    double now=seconds();
    float dt=clamp(float(now-last),.0001f,.25f);last=now;
    auto& m=model;auto& s=m.s;auto& l=ui.layout;
    m.maximized=IsZoomed(hwnd)!=FALSE;
    m.hud=!m.clean() || now-mouseTime<1.45;
    bool hide=m.fullscreen && !m.hud && !m.help;
    if(hide!=cursorHidden){
        cursorHidden=hide;
        if(GetForegroundWindow()==hwnd)SetCursor(hide?nullptr:LoadCursorW(nullptr,IDC_ARROW));
    }
    gpu->resize(width,height,l.pxW,l.pxH);
    unsigned before=m.input.epoch;
    int count=input.read(packet.data(),packet.size(),m.input);
    if(m.input.running && (analyzer.rate!=m.input.rate || before!=m.input.epoch)){
        resetSignal(false);prevAudio=now;
    }
    if(count){
        analyzer.push(packet.data(),count,s);prevAudio=now;
    }else if(now-prevAudio>.045){
        int pad=std::min(int(packet.size()),int(dt*analyzer.rate+.5f));
        analyzer.push(nullptr,pad,s);
        count=pad;
    }
    if(!m.freeze)clock+=s.speed*dt;
    if(!m.freeze || m.armed)geometry.build(s,analyzer,m.art,count,clock,dt,float(l.pxW)/l.pxH);
    if(m.armed){
        if(!output.armed){
            m.output=output.info();m.message(m.output.state,6);m.armed=false;
        }else{
            output.level=m.level;output.hz=m.hz;
            output.publish(geometry.outputPath);m.output=output.info();
        }
    }
    gpu->draw(s,geometry.lines,dt,scale,m.freeze,float(l.top),&analyzer.director.state);
    wstring tip;
    if(now-mouseTime>.62 && now-mouseTime<4.2 && !dragging.value)
        tip=ui.at(mouseX/scale,mouseY/scale).tip;
    if(!photo.empty()){
        // Capture the scope only. Hide controls without changing the trace scale.
        try{
            gpu->png(photo,true);m.message(L"PNG saved");
        }catch(const std::exception& ex){m.message(reason(ex),5);}
        photo.clear();
    }
    ui.draw(m,analyzer,tip);
    gpu->present(!smoke);
    ++frames;
    if(now-fpsClock>=.75){
        m.fps=float(frames/(now-fpsClock));frames=0;fpsClock=now;
    }
}
int App::run(HINSTANCE instance,const Path& path,bool hiddenTest){
    smoke=hiddenTest;createWindow(instance);
    if(smoke)model.source={Source::Test,L"",L"Internal test"};
    else ShowWindow(hwnd,SW_SHOWNORMAL);
    connect();
    if(!path.empty())load(path);
    last=fpsClock=seconds();int ticks=0,retries=0;
    while(running){
        MSG msg;
        while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){
            if(msg.message==WM_QUIT){running=false;break;}
            TranslateMessage(&msg);DispatchMessageW(&msg);
        }
        if(!running)break;
        if(paused){WaitMessage();last=seconds();continue;}
        try{
            frame();
            if(smoke){
                if(++ticks==3){
                    auto& l=ui.layout;
                    action(ui.at(l.scope+154,211));
                    if(model.page!=1)throw std::runtime_error("Phosphor page hit test");
                }
                if(ticks==5){
                    action(ui.at(ui.layout.scope+52,211));
                    key('L');key('N');
                    if(model.page!=0 || !model.locked || !analyzer.director.locked)
                        throw std::runtime_error("Scene lock test");
                }
                if(ticks==8)SetWindowPos(hwnd,nullptr,0,0,1070,740,SWP_NOZORDER|SWP_NOMOVE|SWP_NOACTIVATE);
                if(ticks==10)key('2');
                if(ticks==12){
                    key('G');key('C');key(VK_SPACE);
                    if(!model.freeze || model.s.grid || model.s.color!=1)
                        throw std::runtime_error("Keyboard test");
                }
                if(ticks==16)key('3');
                if(ticks==19)key('4');
                if(ticks==20)SetWindowPos(hwnd,nullptr,0,0,1280,810,SWP_NOZORDER|SWP_NOMOVE|SWP_NOACTIVATE);
                if(ticks==24)key(VK_TAB);
                if(ticks==27)key('1');
                if(ticks==31){
                    if(!model.input.running || !model.input.received || model.s.mode!=Auto || model.panel)
                        throw std::runtime_error("Hidden window checks failed");
                    DestroyWindow(hwnd);
                }
            }else if(gpu->software || model.freeze)Sleep(12);
        }catch(const Failure& f){
            if(++retries>2 || (f.code!=DXGI_ERROR_DEVICE_REMOVED && f.code!=DXGI_ERROR_DEVICE_RESET &&
               f.code!=D2DERR_RECREATE_TARGET))throw;
            stopOutput();gpu.reset();gpu=std::make_unique<Renderer>();
            gpu->init(hwnd,retries>1);ui.init(gpu->canvas());model.warp=gpu->software;model.freeze=false;
        }
    }
    stopOutput();input.stop();
    return 0;
}
}
