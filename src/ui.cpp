#include "ui.h"
namespace ph {
namespace {
constexpr unsigned shell=0x101516,panel=0x13191b,raised=0x1b2427,overBg=0x243235,rule=0x2a3638,
                   soft=0x8b9da0,text=0xe5eeee,light=0xbbcbcc,mint=0x61efcc,darkMint=0x173b34,danger=0xff806f;
wstring num(float x,int precision){
    wchar_t t[64];swprintf_s(t,L"%.*f",precision,double(x));return t;
}
}
void Hit::slide(float x)const{
    if(!value)return;
    float v=mix(lo,hi,unit((x-box.x)/box.w));
    if(lo<0 && hi==-lo && fabsf(v)<.012f*hi)v=0;
    *value=rounded?roundf(v):v;
}
void Hit::adjust(float amount)const{
    if(value)*value=clamp(*value+amount*(rounded?1.f:(hi-lo)*.01f),lo,hi);
}
void Layout::resize(int width,int height,float dpi,const Model& m){
    scale=clamp(std::min({dpi,width/830.f,height/500.f}),.55f,4.f);
    w=width/scale;h=height/scale;
    side=(!m.clean() && m.panel)?(w>1120?332.f:302.f):0.f;
    header=m.clean()?0.f:58.f;footer=m.clean()?0.f:64.f;
    top=int(roundf(header*scale));pxW=width-int(roundf(side*scale));pxH=height-top-int(roundf(footer*scale));
    scope=pxW/scale;
}
void Interface::init(ID2D1DeviceContext5* d){
    dc=d;brush.Reset();
    check(dc->CreateSolidColorBrush(D2D1::ColorF(0xffffff),&brush),"UI brush");
    if(!type)check(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),
        reinterpret_cast<IUnknown**>(type.GetAddressOf())),"DirectWrite");
}
ID2D1SolidColorBrush* Interface::ink(unsigned color,float alpha){
    brush->SetColor(D2D1::ColorF(color,alpha));return brush.Get();
}
void Interface::fill(Box b,unsigned c,float r,float alpha){
    if(r)dc->FillRoundedRectangle({b.rect(),r,r},ink(c,alpha));
    else dc->FillRectangle(b.rect(),ink(c,alpha));
}
void Interface::border(Box b,unsigned c,float r,float stroke){
    dc->DrawRoundedRectangle({b.rect(),r,r},ink(c),stroke);
}
void Interface::line(float x,float y,float x2,float y2,unsigned c,float width,float alpha){
    dc->DrawLine({x,y},{x2,y2},ink(c,alpha),width);
}
void Interface::dot(float x,float y,float r,unsigned c,float alpha){
    dc->FillEllipse({{x,y},r,r},ink(c,alpha));
}
void Interface::label(const wstring& s,Box b,float size,unsigned c,int weight,int align,bool mono){
    if(s.empty() || b.w<=0)return;
    int id=int(size*10)+1000*weight+10000*align+100000*mono;
    auto& font=formats[id];
    if(!font){
        auto family=weight==3?L"Segoe MDL2 Assets":mono?L"Consolas":L"Segoe UI";
        auto bold=weight==2?DWRITE_FONT_WEIGHT_BOLD:weight==1?DWRITE_FONT_WEIGHT_SEMI_BOLD:DWRITE_FONT_WEIGHT_NORMAL;
        check(type->CreateTextFormat(family,nullptr,bold,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,
                                     size,L"en-us",&font),"Text format");
        font->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        font->SetTextAlignment(align==1?DWRITE_TEXT_ALIGNMENT_CENTER:align==2?DWRITE_TEXT_ALIGNMENT_TRAILING:DWRITE_TEXT_ALIGNMENT_LEADING);
        font->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        DWRITE_TRIMMING trim{DWRITE_TRIMMING_GRANULARITY_CHARACTER,0,0};
        ComPtr<IDWriteInlineObject> ellipsis;
        if(weight!=3 && SUCCEEDED(type->CreateEllipsisTrimmingSign(font.Get(),&ellipsis)))
            font->SetTrimming(&trim,ellipsis.Get());
    }
    dc->DrawTextW(s.c_str(),UINT32(s.size()),font.Get(),b.rect(),ink(c),D2D1_DRAW_TEXT_OPTIONS_CLIP);
}
void Interface::icon(const wchar_t* glyph,Box b,unsigned c,float size){label(glyph,b,size,c,3,1);}
bool Interface::over(Box b)const{
    return b.has(mx,my) && (!clipEnd || (my>=clipStart && my<clipEnd));
}
void Interface::add(Hit h){
    if(clipEnd){
        float end=std::min(h.box.y+h.box.h,clipEnd);
        h.box.y=std::max(h.box.y,clipStart);h.box.h=end-h.box.y;
    }
    if(h.box.h>0)hits.push_back(std::move(h));
}
Hit Interface::at(float x,float y)const{
    for(auto it=hits.rbegin();it!=hits.rend();++it)if(it->box.has(x,y))return *it;
    return {};
}
void Interface::button(Box b,Act a,const wchar_t* glyph,const wchar_t* tip,bool active,int i){
    if(active || over(b))fill(b,over(b)?(a==Act::Close?0xb4383c:overBg):darkMint,5);
    icon(glyph,b,active?mint:over(b)?text:light,(a==Act::Close||a==Act::Maximize||a==Act::Minimize)?11.f:15.f);
    add({b,a,i,tip});
}
void Interface::textButton(Box b,Act a,const wstring& s,bool primary,int i){
    fill(b,primary?(over(b)?0x94f7dd:mint):(over(b)?overBg:raised),6);
    if(!primary)border(b,rule,6);
    label(s,b,13,primary?0x09221c:text,1,1);
    add({b,a,i});
}
void Interface::drop(Box b,Act a,const wstring& s,const wchar_t* glyph){
    fill(b,over(b)?overBg:raised,6);border(b,over(b)?0x435254:rule,6);
    if(glyph)icon(glyph,{b.x+7,b.y,24,b.h},mint,15);
    float k=glyph?38.f:12.f;
    label(s,{b.x+k,b.y,b.w-k-31,b.h},13.5f,text,1);
    icon(L"\xE70D",{b.x+b.w-31,b.y,27,b.h},soft,11);
    add({b,a,0,s});
}
void Interface::section(const wstring& name){
    label(name,{contentX,contentY,inner,28},11.5f,soft,1);
    contentY+=32;
}
void Interface::slider(const wchar_t* title,float& value,float lo,float hi,float initial,const wchar_t* suffix,int precision,bool integer){
    float x=contentX,y=contentY;
    Box b={x,y,inner,43};bool hot=over(b);
    label(title,{x,y,inner-90,21},13.5f,hot?text:light,0);
    label(num(value,precision)+suffix,{x+inner-104,y,104,21},13,mint,0,2,true);
    float p=x+inner*unit((value-lo)/(hi-lo)),start=lo<0?x+inner*.5f:x;
    fill({x,y+31,inner,3},0x324143,1.5f);
    fill({std::min(start,p),y+31,std::max(.01f,fabsf(start-p)),3},mint,1.5f);
    if(lo<0)line(start,y+28,start,y+37,soft);
    if(hot)dot(p,y+32.5f,9,mint,.14f);
    dot(p,y+32.5f,hot?5.8f:4.7f,hot?text:mint);
    Hit hit{b,Act::Slider,0,L"Drag to adjust   ·   Right-click to reset"};
    hit.value=&value;hit.lo=lo;hit.hi=hi;hit.reset=initial;hit.rounded=integer;
    add(std::move(hit));contentY+=49;
}
void Interface::toggle(const wchar_t* title,bool& value,Act action){
    Box b{contentX,contentY,inner,32};float x=b.x+inner-32;
    label(title,{b.x,b.y,b.w-42,b.h},13.5f,over(b)?text:light);
    fill({x,b.y+7,32,18},value?mint:0x374649,9);
    dot(x+(value?23:9),b.y+16,6,value?0x102421:light);
    Hit hit{b,action};hit.toggle=&value;add(std::move(hit));contentY+=33;
}
void Interface::logo(float x,float y){
    for(int i=0;i<3;++i){
        float angle=(i-1)*.76f;
        float c=cosf(angle),s=sinf(angle);Point prev;
        for(int k=0;k<=36;++k){
            float a=tau*k/36;
            Point p={x+15*c*cosf(a)-5*s*sinf(a),y+15*s*cosf(a)+5*c*sinf(a)};
            if(k)line(prev.x,prev.y,p.x,p.y,mint,1.5f,.97f);
            prev=p;
        }
    }
}
void Interface::header(Model& m){
    float w=layout.w;fill({0,0,w,58},shell);line(0,57.5f,w,57.5f,rule);
    logo(33,29);label(L"Phosphor",{57,0,111,56},20,text,1);
    bool compact=w<1050;
    float x=compact?160.f:193.f;
    const wchar_t* names[]={L"Auto",L"X–Y",L"Curves",L"Sweep",L"SVG"};
    int modes[]={Auto,XY,Curves,Sweep,Svg};
    float widths[]={85,75,96,96,73};
    for(int i=0;i<5;++i){
        float size=compact?67.f:widths[i];Box b{x,11,size,36};
        bool active=m.s.mode==modes[i];
        if(active || over(b))fill(b,active?darkMint:raised,7);
        unsigned c=active?mint:over(b)?text:soft;
        if(!compact){
            Point prev{};float cx=x+20;
            if(i==0){
                for(int k=0;k<4;++k){
                    float angle=k*pi*.5f;
                    line(cx+2*cosf(angle),29+2*sinf(angle),cx+7*cosf(angle),29+7*sinf(angle),c,1.8f);
                    line(cx+2*cosf(angle+.78f),29+2*sinf(angle+.78f),cx+5*cosf(angle+.78f),29+5*sinf(angle+.78f),c,1.2f);
                }
            }else if(i==4)icon(L"\xE8B9",{cx-9,11,18,36},c,14);
            else for(int j=0;j<=72;++j){
                float f=j/72.f,u=tau*f;
                Point p=i==1?Point{cx+7*sinf(2*u),29+6*sinf(u)}:
                        i==2?Point{cx+7*cosf(u)*cosf(3*u),29+7*sinf(u)*cosf(3*u)}:
                        Point{cx-8+16*f,29-5*sinf(u*1.5f)};
                if(j)line(prev.x,prev.y,p.x,p.y,c,1.5f);prev=p;
            }
        }
        label(names[i],compact?b:Box{x+33,11,size-35,36},14,c,1,compact?1:0);
        add({b,Act::Mode,modes[i],wstring(names[i])+L"   ·   "+std::to_wstring(i+1)});
        x+=size+3;
    }
    float r=w-124;
    button({r,10,40,38},Act::Minimize,L"\xE921",L"Minimize");
    button({r+40,10,40,38},Act::Maximize,m.maximized?L"\xE923":L"\xE922",m.maximized?L"Restore":L"Maximize");
    button({r+80,10,40,38},Act::Close,L"\xE8BB",L"Close");
    r-=12;line(r,18,r,40,rule);r-=44;
    button({r,11,36,36},Act::Panel,L"\xE8A0",L"Show or hide controls   ·   Tab",m.panel);r-=39;
    button({r,11,36,36},Act::Fullscreen,L"\xE740",L"Fullscreen   ·   F11");r-=39;
    button({r,11,36,36},Act::Overlay,L"\xE8A7",L"Borderless overlay   ·   B");r-=39;
    if(r>x)button({r,11,36,36},Act::Help,L"\xE897",L"Keyboard shortcuts   ·   F1");
}
void Interface::footer(Model& m,const Analyzer& a){
    float y=layout.h-64,w=layout.scope;
    fill({0,y,w,64},shell);line(0,y+.5f,w,y+.5f,rule);
    auto& e=a.energy;float x=21;
    float bandWidth=(w-(w>710?268:175))/4;
    const wchar_t* names[]={L"SUB",L"LOW MID",L"HIGH MID",L"TREBLE"};
    for(int i=0;i<4;++i){
        label(names[i],{x,y+10,bandWidth-5,22},11,soft,1);
        fill({x,y+38,bandWidth-16,4},rule,2);
        if(e.band[i]>.001f)fill({x,y+38,(bandWidth-16)*unit(e.band[i]*1.3f),4},mint,2);
        x+=bandWidth;
    }
    line(x+1,y+17,x+1,y+47,rule);
    float pulse=e.beat;
    dot(x+24,y+32,6+6*pulse,mint,.05f+.18f*pulse);
    dot(x+24,y+32,3.5,mint,.28f+.72f*pulse);
    label(L"BEAT",{x+36,y,52,64},11.5f,soft,1);
    if(w>710){
        line(x+88,y+17,x+88,y+47,rule);
        label(num(m.input.rate/1000.f,m.input.rate%1000?1:0)+L" kHz",{x+95,y,83,64},13,light,0,1,true);
    }
    label(m.warp?L"WARP":m.fps<.5f?L"— FPS":num(m.fps,0)+L" FPS",{w-87,y,68,64},13,light,0,2,true);
}
}
