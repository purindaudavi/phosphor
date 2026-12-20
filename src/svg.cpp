#include "renderer.h"
#include "geometry.h"
#include <shlwapi.h>
#include <fstream>

namespace ph {
namespace {
// The native SVG parser handles relative commands, curves, smooth segments and arcs.
// Flatten in transformed coordinates. A move starts a new, separately blanked loop.
struct Sink final : ID2D1SimplifiedGeometrySink {
    vector<Loop> figures;
    bool bad=false;size_t points=0;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** dst)override{
        if(!dst)return E_POINTER;
        if(id==__uuidof(IUnknown)||id==__uuidof(ID2D1SimplifiedGeometrySink)){
            *dst=static_cast<ID2D1SimplifiedGeometrySink*>(this);AddRef();return S_OK;
        }
        *dst=nullptr;return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef()override{return 2;}
    ULONG STDMETHODCALLTYPE Release()override{return 1;}
    void STDMETHODCALLTYPE SetFillMode(D2D1_FILL_MODE)override{}
    void STDMETHODCALLTYPE SetSegmentFlags(D2D1_PATH_SEGMENT)override{}
    void STDMETHODCALLTYPE BeginFigure(D2D1_POINT_2F p,D2D1_FIGURE_BEGIN)override{
        if(figures.size()>=128){bad=true;return;}
        figures.emplace_back();AddLines(&p,1);
    }
    void STDMETHODCALLTYPE AddLines(const D2D1_POINT_2F* p,UINT32 n)override{
        if(bad || figures.empty() || points+n>180000){bad=true;return;}
        for(UINT32 i=0;i<n;++i){
            if(!(fabsf(p[i].x)<1e8f && fabsf(p[i].y)<1e8f)){bad=true;return;}
            figures.back().push_back({p[i].x,-p[i].y});
        }
        points+=n;
    }
    void STDMETHODCALLTYPE AddBeziers(const D2D1_BEZIER_SEGMENT*,UINT32)override{bad=true;}
    void STDMETHODCALLTYPE EndFigure(D2D1_FIGURE_END end)override{
        if(bad || figures.empty())return;
        Loop& loop=figures.back();
        if(loop.size()<2){figures.pop_back();return;}
        // Retrace open strokes without a visible jump from the end to the start.
        if(end==D2D1_FIGURE_END_OPEN && (loop.front()-loop.back()).length()>1.e-6f){
            for(int i=int(loop.size())-2;i>0;--i)loop.push_back(loop[i]);
        }
    }
    HRESULT STDMETHODCALLTYPE Close()override{return bad?E_FAIL:S_OK;}
};
void collect(ID2D1SvgElement* el,D2D1::Matrix3x2F parent,Sink& sink,int depth,unsigned& nodes){
    if(!el || ++nodes>12000 || depth>64 || el->GetTagNameLength()>128)
        throw std::runtime_error("SVG is too complex");
    wchar_t tag[130]={};check(el->GetTagName(tag,130),"SVG tag");
    if(wcscmp(tag,L"defs")==0 || wcscmp(tag,L"clipPath")==0 || wcscmp(tag,L"mask")==0)return;
    D2D1::Matrix3x2F transform=D2D1::Matrix3x2F::Identity();
    if(el->IsAttributeSpecified(L"transform"))
        check(el->GetAttributeValue(L"transform",&transform),"SVG transform");
    auto matrix=transform*parent;
    if(wcscmp(tag,L"path")==0 && el->IsAttributeSpecified(L"d")){
        ComPtr<ID2D1SvgPathData> data;
        check(el->GetAttributeValue(L"d",data.GetAddressOf()),"SVG d attribute");
        if(data && data->GetCommandsCount()){
            ComPtr<ID2D1PathGeometry1> geometry;
            check(data->CreatePathGeometry(D2D1_FILL_MODE_WINDING,&geometry),"SVG geometry");
            D2D1_RECT_F bounds{};
            check(geometry->GetBounds(&matrix,&bounds),"SVG bounds");
            float error=std::max(.00001f,std::max(bounds.right-bounds.left,bounds.bottom-bounds.top)/5000);
            check(geometry->Simplify(D2D1_GEOMETRY_SIMPLIFICATION_OPTION_LINES,&matrix,error,&sink),"Flatten SVG");
        }
    }
    ComPtr<ID2D1SvgElement> child;el->GetFirstChild(&child);
    while(child){
        collect(child.Get(),matrix,sink,depth+1,nodes);
        ComPtr<ID2D1SvgElement> next;
        check(el->GetNextChild(child.Get(),&next),"SVG child");
        child=std::move(next);
    }
}
}
Art loadSvg(ID2D1DeviceContext5* dc,const Path& path){
    std::ifstream f(path,std::ios::binary|std::ios::ate);
    if(!f || f.tellg()<=0 || f.tellg()>2*1024*1024)
        throw std::runtime_error("Choose an SVG under 2 MB");
    std::string bytes(size_t(f.tellg()),0);f.seekg(0);
    if(!f.read(bytes.data(),bytes.size()) || bytes.find('\0')!=std::string::npos ||
       bytes.find("<!DOCTYPE")!=std::string::npos || bytes.find("<!ENTITY")!=std::string::npos)
        throw std::runtime_error("Use a UTF-8 SVG without a DTD");
    ComPtr<IStream> input;
    input.Attach(SHCreateMemStream(reinterpret_cast<BYTE*>(bytes.data()),UINT(bytes.size())));
    if(!input)throw std::runtime_error("Cannot read SVG");
    ComPtr<ID2D1SvgDocument> doc;
    check(dc->CreateSvgDocument(input.Get(),D2D1::SizeF(1024,1024),&doc),"Read SVG");
    ComPtr<ID2D1SvgElement> root;doc->GetRoot(&root);
    Sink sink;unsigned nodes=0;
    collect(root.Get(),D2D1::Matrix3x2F::Identity(),sink,0,nodes);
    check(sink.Close(),"SVG point limit");
    Point lo{1e8f,1e8f},hi{-1e8f,-1e8f};
    for(auto& p:sink.figures)for(auto v:p){
        lo={std::min(lo.x,v.x),std::min(lo.y,v.y)};
        hi={std::max(hi.x,v.x),std::max(hi.y,v.y)};
    }
    float size=std::max(hi.x-lo.x,hi.y-lo.y);
    if(size<1.e-7f) throw std::runtime_error("SVG needs a visible path. Convert shapes to paths first.");
    vector<float> length;float sum=0;
    for(auto& p:sink.figures){
        for(auto& v:p)v=(v-(lo+hi)*.5f)*(1.58f/size);
        float n=0;for(size_t i=0;i<p.size();++i)n+=(p[(i+1)%p.size()]-p[i]).length();
        length.push_back(n);sum+=n;
    }
    Art art;art.name=path.filename().wstring().substr(0,240);
    for(size_t i=0;i<length.size();++i){
        if(length[i]<1e-6f)continue;
        auto p=uniformLoop(sink.figures[i],32+int(6000*length[i]/sum));
        if(!p.empty())art.loops.push_back(std::move(p));
    }
    if(art.loops.empty())throw std::runtime_error("SVG contains no usable path");
    return art;
}
}
