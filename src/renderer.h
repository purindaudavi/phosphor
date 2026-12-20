#pragma once
#include "platform.h"
#include <d3d11.h>
#include <dxgi1_3.h>
#include <d2d1_3.h>
#include <dwrite.h>
#include <wincodec.h>

namespace ph {
class Renderer {
    struct Target {
        UINT width=0,height=0;
        ComPtr<ID3D11Texture2D> tex;
        ComPtr<ID3D11RenderTargetView> view;
        ComPtr<ID3D11ShaderResourceView> read;
    };
    struct Controls{
        float width,height,sigma,decay,dx,dy,exposure,bloom;
        float red,green,blue,tail,scan,grille,bend,vignette,glass,grid,spread,pad;
    } data{};
    ComPtr<ID3D11Device> dev;
    ComPtr<ID3D11DeviceContext> ctx;
    ComPtr<IDXGISwapChain1> swap;
    ComPtr<ID2D1Factory3> factory;
    ComPtr<ID2D1Device> d2dev;
    ComPtr<ID2D1DeviceContext5> d2;
    ComPtr<ID2D1Bitmap1> bitmap;
    ComPtr<ID3D11VertexShader> screen,beam;
    ComPtr<ID3D11PixelShader> fade,deposit,blur,finish;
    ComPtr<ID3D11InputLayout> layout;
    ComPtr<ID3D11SamplerState> sampler;
    ComPtr<ID3D11RasterizerState> raster;
    ComPtr<ID3D11BlendState> additive;
    ComPtr<ID3D11Buffer> constants,instances;
    Target back,acc[2],nearX,nearY,farX,farY;
    int current=0;
    float originY=0;
    void make(Target&,UINT,UINT,bool display=false);
    void setTarget(Target&);
    void fullscreen(ID3D11PixelShader*,Target&,Target&,float dx=0,float dy=0,bool composite=false);
    void update();
public:
    bool software=false;
    wstring adapter;
    ID2D1DeviceContext5* canvas()const{return d2.Get();}
    int width()const{return int(back.width);}
    int height()const{return int(back.height);}
    void init(HWND window,bool forceWarp=false);
    void resize(int w,int h,int cw,int ch);
    void clear();
    void draw(const Settings&,const vector<Segment>&,float dt,float scale,bool freeze,float top=0,const Music* music=nullptr);
    void present(bool vsync=true);
    vector<uint8_t> pixels();
    void png(const Path&,bool scopeOnly=false);
};
Art loadSvg(ID2D1DeviceContext5*,const Path&);
}
