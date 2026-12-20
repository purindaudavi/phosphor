#include "renderer.h"
#include "beamVS.h"
#include "screenVS.h"
#include "beamPS.h"
#include "fadePS.h"
#include "blurPS.h"
#include "finishPS.h"
namespace ph {
namespace {
constexpr UINT maxInstances=65536;
}
void Renderer::init(HWND hwnd,bool forceWarp){
    auto create=[&](D3D_DRIVER_TYPE driver){
        D3D_FEATURE_LEVEL levels[]={D3D_FEATURE_LEVEL_11_1,D3D_FEATURE_LEVEL_11_0};
        return D3D11CreateDevice(nullptr,driver,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,
            levels,2,D3D11_SDK_VERSION,&dev,nullptr,&ctx);
    };
    if(forceWarp || FAILED(create(D3D_DRIVER_TYPE_HARDWARE))){
        check(create(D3D_DRIVER_TYPE_WARP),"Direct3D software device");software=true;
    }
    ComPtr<IDXGIDevice1> dx;
    check(dev.As(&dx),"DXGI device");dx->SetMaximumFrameLatency(1);
    ComPtr<IDXGIAdapter> gpu;
    check(dx->GetAdapter(&gpu),"Display adapter");
    DXGI_ADAPTER_DESC desc{};gpu->GetDesc(&desc);adapter=desc.Description;
    if(hwnd){
        ComPtr<IDXGIFactory2> f;
        check(gpu->GetParent(IID_PPV_ARGS(&f)),"DXGI factory");
        DXGI_SWAP_CHAIN_DESC1 sc{};
        sc.Width=8;sc.Height=8;sc.Format=DXGI_FORMAT_B8G8R8A8_UNORM;
        sc.SampleDesc.Count=1;sc.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;
        sc.BufferCount=2;sc.SwapEffect=DXGI_SWAP_EFFECT_FLIP_DISCARD;
        sc.AlphaMode=DXGI_ALPHA_MODE_IGNORE;
        check(f->CreateSwapChainForHwnd(dev.Get(),hwnd,&sc,nullptr,nullptr,&swap),"Flip swap chain");
        f->MakeWindowAssociation(hwnd,DXGI_MWA_NO_ALT_ENTER);
    }
    check(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,factory.GetAddressOf()),"Direct2D");
    check(static_cast<ID2D1Factory1*>(factory.Get())->CreateDevice(dx.Get(),&d2dev),"D2D device");
    ComPtr<ID2D1DeviceContext> dc;
    check(d2dev->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE,&dc),"D2D context");
    check(dc.As(&d2),"Direct2D SVG support");
    d2->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    check(dev->CreateVertexShader(screenVS,sizeof(screenVS),nullptr,&screen),"Screen shader");
    check(dev->CreateVertexShader(beamVS,sizeof(beamVS),nullptr,&beam),"Beam shader");
    check(dev->CreatePixelShader(beamPS,sizeof(beamPS),nullptr,&deposit),"Beam deposit");
    check(dev->CreatePixelShader(fadePS,sizeof(fadePS),nullptr,&fade),"Decay shader");
    check(dev->CreatePixelShader(blurPS,sizeof(blurPS),nullptr,&blur),"Bloom shader");
    check(dev->CreatePixelShader(finishPS,sizeof(finishPS),nullptr,&finish),"Optics shader");
    static_assert(sizeof(Segment)==20);
    D3D11_INPUT_ELEMENT_DESC attributes[]={
        {"START",0,DXGI_FORMAT_R32G32_FLOAT,0,0,D3D11_INPUT_PER_INSTANCE_DATA,1},
        {"END",0,DXGI_FORMAT_R32G32_FLOAT,0,8,D3D11_INPUT_PER_INSTANCE_DATA,1},
        {"POWER",0,DXGI_FORMAT_R32_FLOAT,0,16,D3D11_INPUT_PER_INSTANCE_DATA,1}};
    check(dev->CreateInputLayout(attributes,3,beamVS,sizeof(beamVS),&layout),"Line layout");
    D3D11_BUFFER_DESC b{};b.Usage=D3D11_USAGE_DYNAMIC;b.CPUAccessFlags=D3D11_CPU_ACCESS_WRITE;
    b.ByteWidth=sizeof(Controls);b.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
    check(dev->CreateBuffer(&b,nullptr,&constants),"Shader parameters");
    b.ByteWidth=sizeof(Segment)*maxInstances;b.BindFlags=D3D11_BIND_VERTEX_BUFFER;
    check(dev->CreateBuffer(&b,nullptr,&instances),"Line buffer");
    D3D11_SAMPLER_DESC sm{};sm.Filter=D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT;
    sm.AddressU=sm.AddressV=sm.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;
    sm.ComparisonFunc=D3D11_COMPARISON_NEVER;
    check(dev->CreateSamplerState(&sm,&sampler),"Sampler");
    D3D11_RASTERIZER_DESC rs{};rs.FillMode=D3D11_FILL_SOLID;
    rs.CullMode=D3D11_CULL_NONE;rs.DepthClipEnable=TRUE;
    check(dev->CreateRasterizerState(&rs,&raster),"Rasterizer");
    D3D11_BLEND_DESC blend{};
    auto& rt=blend.RenderTarget[0];rt.BlendEnable=TRUE;
    rt.SrcBlend=rt.DestBlend=rt.SrcBlendAlpha=rt.DestBlendAlpha=D3D11_BLEND_ONE;
    rt.BlendOp=rt.BlendOpAlpha=D3D11_BLEND_OP_ADD;rt.RenderTargetWriteMask=D3D11_COLOR_WRITE_ENABLE_ALL;
    check(dev->CreateBlendState(&blend,&additive),"Additive blend");
}
void Renderer::make(Target& t,UINT w,UINT h,bool display){
    t={};t.width=w;t.height=h;
    if(swap && display){
        check(swap->ResizeBuffers(0,w,h,DXGI_FORMAT_UNKNOWN,0),"Resize window");
        check(swap->GetBuffer(0,IID_PPV_ARGS(&t.tex)),"Back buffer");
    }else{
        D3D11_TEXTURE2D_DESC d{};d.Width=w;d.Height=h;d.MipLevels=d.ArraySize=d.SampleDesc.Count=1;
        d.Format=display?DXGI_FORMAT_B8G8R8A8_UNORM:DXGI_FORMAT_R16_FLOAT;
        d.BindFlags=D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE;
        check(dev->CreateTexture2D(&d,nullptr,&t.tex),"Phosphor texture");
    }
    check(dev->CreateRenderTargetView(t.tex.Get(),nullptr,&t.view),"Target view");
    if(!display)check(dev->CreateShaderResourceView(t.tex.Get(),nullptr,&t.read),"Phosphor view");
}
void Renderer::resize(int w,int h,int cw,int ch){
    if(w!=width() || h!=height()){
        d2->SetTarget(nullptr);bitmap.Reset();ctx->ClearState();back={};
        make(back,w,h,true);
        ComPtr<IDXGISurface> surface;check(back.tex.As(&surface),"DXGI UI surface");
        D2D1_BITMAP_PROPERTIES1 props=D2D1::BitmapProperties1(
            D2D1_BITMAP_OPTIONS_TARGET|D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_IGNORE),96,96);
        check(d2->CreateBitmapFromDxgiSurface(surface.Get(),&props,&bitmap),"UI bitmap");
        d2->SetTarget(bitmap.Get());
    }
    if(cw==int(acc[0].width) && ch==int(acc[0].height))return;
    for(auto& t:acc)make(t,cw,ch);
    for(auto* t:{&nearX,&nearY})make(*t,(cw+1)/2,(ch+1)/2);
    for(auto* t:{&farX,&farY})make(*t,(cw+7)/8,(ch+7)/8);
    clear();
}
void Renderer::clear(){
    const float zero[4]={};
    for(auto& a:acc)if(a.view)ctx->ClearRenderTargetView(a.view.Get(),zero);
}
void Renderer::update(){
    D3D11_MAPPED_SUBRESOURCE buffer{};
    check(ctx->Map(constants.Get(),0,D3D11_MAP_WRITE_DISCARD,0,&buffer),"Upload parameters");
    memcpy(buffer.pData,&data,sizeof(data));ctx->Unmap(constants.Get(),0);
}
void Renderer::setTarget(Target& t){
    ctx->OMSetRenderTargets(1,t.view.GetAddressOf(),nullptr);
    D3D11_VIEWPORT v={0,0,float(t.width),float(t.height),0,1};
    if(&t==&back){v.Width=data.width;v.Height=data.height;v.TopLeftY=originY;}
    ctx->RSSetViewports(1,&v);
}
void Renderer::fullscreen(ID3D11PixelShader* ps,Target& src,Target& dst,float dx,float dy,bool composite){
    setTarget(dst);data.dx=dx;data.dy=dy;update();
    ID3D11ShaderResourceView* inputs[]={src.read.Get(),composite?nearY.read.Get():nullptr,composite?farY.read.Get():nullptr};
    ctx->PSSetShaderResources(0,3,inputs);
    ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ctx->IASetInputLayout(nullptr);ctx->VSSetShader(screen.Get(),nullptr,0);
    ctx->PSSetShader(ps,nullptr,0);ctx->Draw(3,0);
    ID3D11ShaderResourceView* zero[3]={};ctx->PSSetShaderResources(0,3,zero);
}
void Renderer::draw(const Settings& s,const vector<Segment>& lines,float dt,float scale,bool freeze,float top,const Music* music){
    originY=top;
    float w=float(acc[0].width),h=float(acc[0].height);
    unsigned tint=rgb[s.color];
    if(s.spectrumTint && s.mode==Auto && music){
        constexpr unsigned hues[]={0x2bffe1,0x65c3ff,0xab86ff,0x42ffef,0x47eaff,0x70ffaa,
                                   0x49d9ff,0xff86bf,0xc78afe,0xffad42,0xff8cc9,0xffc15e,0x5de4f1};
        static_assert(std::size(hues)==SceneCount);
        float k=music->blend*music->blend*(3-2*music->blend);
        unsigned prev=hues[music->from],next=hues[music->scene];
        auto colorChannel=[&](int shift){
            float base=mix(float((prev>>shift)&255),float((next>>shift)&255),k);
            return unsigned(mix(base,255,.18f*music->brightness))<<shift;
        };
        tint=colorChannel(0)|colorChannel(8)|colorChannel(16);
    }
    data={w,h,std::max(.41f,s.beam*scale*.56f),expf(-dt*1000/s.persistence),0,0,s.exposure,s.bloom,
        (tint>>16)/255.f,((tint>>8)&255)/255.f,(tint&255)/255.f,s.tail,
        float(s.scanlines),float(s.grille),float(s.curvature),float(s.vignette),float(s.glass),float(s.grid),scale,0};
    ctx->RSSetState(raster.Get());
    ctx->VSSetConstantBuffers(0,1,constants.GetAddressOf());
    ctx->PSSetConstantBuffers(0,1,constants.GetAddressOf());
    ctx->PSSetSamplers(0,1,sampler.GetAddressOf());
    ctx->OMSetBlendState(nullptr,nullptr,0xffffffff);
    if(!freeze){
        fullscreen(fade.Get(),acc[current],acc[1-current]);current=1-current;
        ctx->OMSetBlendState(additive.Get(),nullptr,0xffffffff);
        ctx->IASetInputLayout(layout.Get());
        ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
        ctx->VSSetShader(beam.Get(),nullptr,0);ctx->PSSetShader(deposit.Get(),nullptr,0);
        UINT stride=sizeof(Segment),offset=0;
        ctx->IASetVertexBuffers(0,1,instances.GetAddressOf(),&stride,&offset);
        for(size_t i=0;i<lines.size();i+=maxInstances){
            UINT count=UINT(std::min<size_t>(maxInstances,lines.size()-i));
            D3D11_MAPPED_SUBRESOURCE buf{};
            check(ctx->Map(instances.Get(),0,D3D11_MAP_WRITE_DISCARD,0,&buf),"Upload geometry");
            memcpy(buf.pData,lines.data()+i,count*sizeof(Segment));ctx->Unmap(instances.Get(),0);
            ctx->DrawInstanced(4,count,0,0);
        }
        ctx->OMSetBlendState(nullptr,nullptr,0xffffffff);
    }
    float radius=std::max(1.f,scale);
    fullscreen(blur.Get(),acc[current],nearX,1.7f*radius/w,0);
    fullscreen(blur.Get(),nearX,nearY,0,1.9f*radius/h);
    fullscreen(blur.Get(),nearY,farX,6.8f*radius/w,0);
    fullscreen(blur.Get(),farX,farY,0,8*radius/h);
    fullscreen(blur.Get(),farY,farX,10*radius/w,0);
    fullscreen(blur.Get(),farX,farY,0,10*radius/h);
    fullscreen(finish.Get(),acc[current],back,0,0,true);
    ctx->OMSetRenderTargets(0,nullptr,nullptr);
}
void Renderer::present(bool vsync){
    if(swap){
        HRESULT result=swap->Present(vsync?1:0,0);
        check(result,"Present");
        if(vsync && result==DXGI_STATUS_OCCLUDED)Sleep(50);
    }
}
vector<uint8_t> Renderer::pixels(){
    D3D11_TEXTURE2D_DESC d;back.tex->GetDesc(&d);
    d.Usage=D3D11_USAGE_STAGING;d.BindFlags=0;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;d.MiscFlags=0;
    ComPtr<ID3D11Texture2D> staging;
    check(dev->CreateTexture2D(&d,nullptr,&staging),"Snapshot texture");
    vector<uint8_t> out(size_t(d.Width)*d.Height*4);
    ctx->CopyResource(staging.Get(),back.tex.Get());
    D3D11_MAPPED_SUBRESOURCE b{};
    check(ctx->Map(staging.Get(),0,D3D11_MAP_READ,0,&b),"Read snapshot");
    for(UINT y=0;y<d.Height;++y){
        auto row=out.data()+size_t(y)*d.Width*4;
        memcpy(row,static_cast<uint8_t*>(b.pData)+size_t(y)*b.RowPitch,d.Width*4);
        for(UINT x=3;x<d.Width*4;x+=4)row[x]=255;
    }
    ctx->Unmap(staging.Get(),0);return out;
}
void Renderer::png(const Path& filename,bool scopeOnly){
    auto bytes=pixels();
    UINT outW=scopeOnly?UINT(data.width):width(),outH=scopeOnly?UINT(data.height):height();
    UINT offset=scopeOnly?UINT(originY)*width()*4:0;
    ComPtr<IWICImagingFactory> f;
    check(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&f)),"WIC");
    ComPtr<IWICStream> stream;check(f->CreateStream(&stream),"File stream");
    check(stream->InitializeFromFilename(filename.c_str(),GENERIC_WRITE),"Open PNG");
    ComPtr<IWICBitmapEncoder> encoder;
    check(f->CreateEncoder(GUID_ContainerFormatPng,nullptr,&encoder),"PNG encoder");
    check(encoder->Initialize(stream.Get(),WICBitmapEncoderNoCache),"Initialize PNG");
    ComPtr<IWICBitmapFrameEncode> frame;
    check(encoder->CreateNewFrame(&frame,nullptr),"Create PNG");
    check(frame->Initialize(nullptr),"PNG parameters");check(frame->SetSize(outW,outH),"PNG size");
    WICPixelFormatGUID format=GUID_WICPixelFormat32bppBGRA;
    check(frame->SetPixelFormat(&format),"PNG format");
    check(frame->WritePixels(outH,width()*4,UINT(bytes.size())-offset,bytes.data()+offset),"PNG pixels");
    check(frame->Commit(),"PNG frame");check(encoder->Commit(),"Save PNG");
}
}
