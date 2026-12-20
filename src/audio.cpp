#include "platform.h"
#include "audio.h"
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <functiondiscoverykeys_devpkey.h>
#include <avrt.h>
#include <ksmedia.h>
namespace ph {
namespace {
template<class T> using TaskMem=std::unique_ptr<T,decltype(&CoTaskMemFree)>;
struct Apartment {
    HRESULT hr=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    ~Apartment(){if(SUCCEEDED(hr))CoUninitialize();}
};
struct Priority {
    DWORD index=0;
    HANDLE handle=AvSetMmThreadCharacteristicsW(L"Pro Audio",&index);
    ~Priority(){if(handle)AvRevertMmThreadCharacteristics(handle);}
};
ComPtr<IMMDeviceEnumerator> enumerator(){
    ComPtr<IMMDeviceEnumerator> e;
    check(CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_ALL,IID_PPV_ARGS(&e)),"Windows audio");
    return e;
}
Device identify(IMMDevice* d,Source kind){
    Device r;r.kind=kind;
    LPWSTR id=nullptr;check(d->GetId(&id),"Endpoint ID");
    TaskMem<wchar_t> autoId(id,CoTaskMemFree); r.id=id;
    ComPtr<IPropertyStore> properties;
    PROPVARIANT v;PropVariantInit(&v);
    if(SUCCEEDED(d->OpenPropertyStore(STGM_READ,&properties)) &&
       SUCCEEDED(properties->GetValue(PKEY_Device_FriendlyName,&v)) && v.vt==VT_LPWSTR)
        r.name=v.pwszVal;
    else r.name=r.id;
    PropVariantClear(&v);return r;
}
bool isDefault(IMMDeviceEnumerator* e,const wstring& id){
    ComPtr<IMMDevice> d;
    if(FAILED(e->GetDefaultAudioEndpoint(eRender,eConsole,&d)))return false;
    LPWSTR cur=nullptr;if(FAILED(d->GetId(&cur)))return false;
    bool match=id==cur;CoTaskMemFree(cur);return match;
}
struct Codec {
    int bytes=0,channels=0,rate=0,validBits=0;
    bool floating=false;
    bool set(const WAVEFORMATEX& f){
        bytes=f.wBitsPerSample/8;channels=f.nChannels;rate=f.nSamplesPerSec;
        validBits=f.wBitsPerSample;
        floating=f.wFormatTag==WAVE_FORMAT_IEEE_FLOAT;
        bool pcm=f.wFormatTag==WAVE_FORMAT_PCM;
        if(f.wFormatTag==WAVE_FORMAT_EXTENSIBLE && f.cbSize>=22){
            auto& ex=reinterpret_cast<const WAVEFORMATEXTENSIBLE&>(f);
            floating=ex.SubFormat==KSDATAFORMAT_SUBTYPE_IEEE_FLOAT;
            pcm=ex.SubFormat==KSDATAFORMAT_SUBTYPE_PCM;
            if(ex.Samples.wValidBitsPerSample)validBits=ex.Samples.wValidBitsPerSample;
        }
        return channels>0 && rate>=8000 && rate<=384000 && f.nBlockAlign==channels*bytes &&
               validBits>0 && validBits<=bytes*8 && ((floating && bytes==4) || (pcm && bytes>=1 && bytes<=4));
    }
    float read(const BYTE* p)const{
        if(floating){float x;memcpy(&x,p,4);return clean(x);}
        if(bytes==1)return (p[0]-128)/128.f;
        int32_t v=0;memcpy(reinterpret_cast<BYTE*>(&v)+4-bytes,p,bytes);
        return v/2147483648.f;
    }
    void write(BYTE* p,float x)const{
        x=clamp(clean(x),-1.f,1.f);
        if(floating){memcpy(p,&x,4);return;}
        if(bytes==1){*p=BYTE(128+int(x*127));return;}
        uint32_t q=uint32_t(int32_t(x*2147483647.0));
        q&=0xffffffffu<<(32-validBits);
        memcpy(p,reinterpret_cast<BYTE*>(&q)+4-bytes,bytes);
    }
};
struct Endpoint {
    ComPtr<IMMDevice> dev;
    ComPtr<IAudioClient> client;
    Device selected;
    HANDLE event=CreateEventW(nullptr,FALSE,FALSE,nullptr);
    UINT32 frames=0;Codec codec;
    bool exclusive=false;
    float periodMs=0;
    ~Endpoint(){
        if(client)client->Stop();
        client.Reset();if(event)CloseHandle(event);
    }
    void activate(){
        client.Reset();
        check(dev->Activate(__uuidof(IAudioClient),CLSCTX_ALL,nullptr,
            reinterpret_cast<void**>(client.GetAddressOf())),"Open device");
    }
    void open(IMMDeviceEnumerator* e,const Device& request,bool wantExclusive,bool output){
        if(!event)throw Failure(E_FAIL,"Audio event");
        bool loopback=!output && request.kind!=Source::Input;
        exclusive=wantExclusive && !loopback;
        if(request.kind==Source::Default)
            check(e->GetDefaultAudioEndpoint(eRender,eConsole,&dev),"No default output");
        else check(e->GetDevice(request.id.c_str(),&dev),"Device unavailable");
        selected=identify(dev.Get(),request.kind);
        activate();
        WAVEFORMATEX* format=nullptr;
        check(client->GetMixFormat(&format),"Device format");
        TaskMem<WAVEFORMATEX> holder(format,CoTaskMemFree);
        WAVEFORMATEXTENSIBLE chosen{};
        auto share=exclusive?AUDCLNT_SHAREMODE_EXCLUSIVE:AUDCLNT_SHAREMODE_SHARED;
        auto compatible=[&](WAVEFORMATEX* p){
            return (!output || p->nChannels>=2) && codec.set(*p) &&
                (!exclusive || client->IsFormatSupported(share,p,nullptr)==S_OK);
        };
        if(!compatible(format)){
            if(!exclusive)throw Failure(AUDCLNT_E_UNSUPPORTED_FORMAT,"Unsupported channels or format");
            bool ok=false;
            for(int rate:{int(format->nSamplesPerSec),48000,44100,96000}){
                for(int bits:{32,24,16}){
                    for(int ext:{1,0}){
                        chosen={};auto& f=chosen.Format;
                        f.wFormatTag=ext?WAVE_FORMAT_EXTENSIBLE:WAVE_FORMAT_PCM;
                        f.nChannels=output?2:std::min<WORD>(2,format->nChannels);
                        f.nSamplesPerSec=rate; f.wBitsPerSample=WORD(bits);
                        f.nBlockAlign=f.nChannels*WORD(bits/8);
                        f.nAvgBytesPerSec=rate*f.nBlockAlign;f.cbSize=ext?22:0;
                        chosen.Samples.wValidBitsPerSample=WORD(bits);
                        chosen.dwChannelMask=f.nChannels==2?3:4;
                        chosen.SubFormat=KSDATAFORMAT_SUBTYPE_PCM;
                        if(compatible(&f)){ok=true;break;}
                    }
                    if(ok)break;
                }
                if(ok)break;
            }
            if(!ok)throw Failure(AUDCLNT_E_UNSUPPORTED_FORMAT,"Try shared mode");
            format=&chosen.Format;
        }
        REFERENCE_TIME def=0,min=0;
        check(client->GetDevicePeriod(&def,&min),"Device period");
        DWORD flags=AUDCLNT_STREAMFLAGS_EVENTCALLBACK;
        if(loopback)flags|=AUDCLNT_STREAMFLAGS_LOOPBACK;
        REFERENCE_TIME duration=exclusive?std::max<REFERENCE_TIME>(min,50000):0;
        HRESULT hr=client->Initialize(share,flags,duration,duration,format,nullptr);
        if(exclusive && hr==AUDCLNT_E_BUFFER_SIZE_NOT_ALIGNED){
            check(client->GetBufferSize(&frames),"Align buffer");
            duration=REFERENCE_TIME(10000000.*frames/codec.rate+.5);
            activate();
            hr=client->Initialize(share,flags,duration,duration,format,nullptr);
        }
        check(hr,exclusive?"Exclusive unavailable. Try shared":"Start shared stream");
        check(client->GetBufferSize(&frames),"Buffer size");
        check(client->SetEventHandle(event),"WASAPI event");
        periodMs=float(exclusive?duration:def)*.0001f;
    }
    StreamInfo info()const{
        return {selected.name,exclusive?L"Exclusive":L"Shared",codec.rate,codec.channels,periodMs,true,exclusive};
    }
};
}
vector<Device> devices(){
    vector<Device> result{{},{Source::Test,L"",L"Test signal  •  internal"}};
    try{
        auto e=enumerator();
        for(auto flow:{eRender,eCapture}){
            ComPtr<IMMDeviceCollection> collection;
            if(FAILED(e->EnumAudioEndpoints(flow,DEVICE_STATE_ACTIVE,&collection)))continue;
            UINT n=0;collection->GetCount(&n);
            for(UINT i=0;i<n;++i){
                ComPtr<IMMDevice> d;
                if(SUCCEEDED(collection->Item(i,&d)))
                    result.push_back(identify(d.Get(),flow==eRender?Source::Loopback:Source::Input));
            }
        }
    }catch(const Failure&){}
    return result;
}
size_t SampleRing::put(const Sample* data,size_t n){
    size_t lost=n+ready>size?n+ready-size:0;
    if(n>size){data+=n-size;n=size;}
    size_t first=std::min(n,size-head);
    std::copy_n(data,first,ring.begin()+head);
    std::copy_n(data+first,n-first,ring.begin());
    head=(head+n)%size;ready=std::min(size,ready+n);
    return lost;
}
size_t SampleRing::take(Sample* dest,size_t max){
    size_t n=std::min(ready,max),start=(head+size-n)%size, first=std::min(n,size-start);
    std::copy_n(ring.begin()+start,first,dest);
    std::copy_n(ring.begin(),n-first,dest+first);
    ready=0;return n;
}
void Audio::write(const Sample* samples,size_t n,bool gap){
    std::scoped_lock lock(gate);
    if(gap){fifo.clear();++status.epoch;}
    status.overruns+=fifo.put(samples,n);status.received+=n;
}
int Audio::read(Sample* samples,size_t max,StreamInfo& info){
    std::scoped_lock lock(gate);info=status;return int(fifo.take(samples,max));
}
void Audio::stop(){quit=true;if(thread.joinable())thread.join();}
void Audio::start(Device d,bool exclusive){
    stop();quit=false;
    auto epoch=status.epoch+1;status={};status.epoch=epoch;
    status.state=L"Connecting";status.name=d.name;fifo.clear();
    thread=std::thread(&Audio::worker,this,std::move(d),exclusive);
}
void Audio::worker(Device request,bool exclusive){
    Apartment apartment;
    while(!quit){
        try{
            if(request.kind==Source::Test){
                {std::scoped_lock lock(gate);
                 status={request.name,L"Internal",48000,2,5,true,false,status.epoch+1};}
                uint64_t frame=0;double start=seconds();
                Sample block[240];
                while(!quit){
                    if(seconds()-start>=frame/48000.){
                        for(auto& x:block)x=testTone(frame++/48000.);
                        write(block,240);
                    }else Sleep(1);
                }
                return;
            }
            auto e=enumerator();Endpoint ep;ep.open(e.Get(),request,exclusive,false);
            ComPtr<IAudioCaptureClient> capture;
            check(ep.client->GetService(IID_PPV_ARGS(&capture)),"Open capture");
            vector<Sample> temp(ep.frames);
            check(ep.client->Start(),"Start capture");
            {std::scoped_lock lock(gate);auto epoch=status.epoch+1;
             status=ep.info();status.epoch=epoch;fifo.clear();}
            Priority priority;
            double nextCheck=seconds()+1;
            while(!quit){
                DWORD signal=WaitForSingleObject(ep.event,35);
                if(signal==WAIT_FAILED)throw Failure(E_FAIL,"Event failed");
                if(seconds()>=nextCheck){
                    if(request.kind==Source::Default && !isDefault(e.Get(),ep.selected.id))break;
                    DWORD state=0;check(ep.dev->GetState(&state),"Device removed");
                    if(!(state&DEVICE_STATE_ACTIVE))throw Failure(AUDCLNT_E_DEVICE_INVALIDATED,"Device removed");
                    nextCheck=seconds()+1;
                }
                if(signal==WAIT_TIMEOUT && ep.exclusive)continue;
                for(;;){
                    BYTE* raw=nullptr;UINT32 n=0;DWORD flags=0;
                    HRESULT hr=capture->GetBuffer(&raw,&n,&flags,nullptr,nullptr);
                    if(hr==AUDCLNT_S_BUFFER_EMPTY)break;
                    check(hr,"Read capture");
                    if(n>temp.size()){capture->ReleaseBuffer(n);throw Failure(E_FAIL,"Oversize audio packet");}
                    bool zero=!raw || (flags&AUDCLNT_BUFFERFLAGS_SILENT);
                    auto& c=ep.codec;
                    for(UINT32 i=0;i<n;++i){
                        if(zero){temp[i]={};continue;}
                        auto p=raw+i*c.channels*c.bytes;
                        temp[i]=Sample::stereo(c.read(p),c.read(c.channels>1?p+c.bytes:p));
                    }
                    check(capture->ReleaseBuffer(n),"Release capture");
                    if(!n)break;
                    write(temp.data(),n,(flags&AUDCLNT_BUFFERFLAGS_DATA_DISCONTINUITY)!=0);
                    if(ep.exclusive || quit)break;
                }
            }
        }catch(const std::exception& ex){
            {std::scoped_lock lock(gate);status.running=false;status.state=reason(ex);}
            for(int k=0;k<40 && !quit;++k)Sleep(40);
        }
    }
}
Point scopeWave(const Loop& loop,double phase,double step){
    Point p{};
    for(int j=0;j<4;++j){
        double u=phase+step*(j+.5)/4;u-=floor(u);
        if(loop.empty())p=p+Point{cosf(float(u*tau)),sinf(float(u*tau))};
        else {
            double f=u*loop.size();size_t i=size_t(f)%loop.size();
            p=p+loop[i]+(loop[(i+1)%loop.size()]-loop[i])*float(f-floor(f));
        }
    }
    return p*.25f;
}
void ScopeOut::publish(const Loop& path){
    std::scoped_lock lock(gate);latest=path;stamp=seconds();
}
StreamInfo ScopeOut::info(){std::scoped_lock lock(gate);return status;}
void ScopeOut::start(const Route& route){
    stop();quit=false;armed=true;
    status={};status.state=L"Connecting";
    thread=std::thread(&ScopeOut::worker,this,route);
}
void ScopeOut::stop(){
    quit=true;if(thread.joinable())thread.join();armed=false;
    std::scoped_lock lock(gate);latest.clear();stamp=0;
}
void ScopeOut::worker(Route request){
    Apartment apartment;
    try{
        if(request.device.kind!=Source::Loopback || request.device.id.empty())
            throw Failure(E_INVALIDARG,"Choose a physical output");
        auto e=enumerator();Endpoint ep;ep.open(e.Get(),request.device,request.exclusive,true);
        ComPtr<IAudioRenderClient> render;
        check(ep.client->GetService(IID_PPV_ARGS(&render)),"Open output");
        BYTE* ptr=nullptr;
        check(render->GetBuffer(ep.frames,&ptr),"Output buffer");
        check(render->ReleaseBuffer(ep.frames,AUDCLNT_BUFFERFLAGS_SILENT),"Prime output");
        check(ep.client->Start(),"Start output");
        {std::scoped_lock lock(gate);status=ep.info();}
        Priority priority;Codec c=ep.codec;Loop path;path.reserve(16384);
        double phase=0;float amp=0;Point smooth{};int misses=0;
        bool stopping=false;
        while(true){
            if(WaitForSingleObject(ep.event,40)!=WAIT_OBJECT_0){
                if(quit)break;
                if(++misses>10)throw Failure(E_FAIL,"Output stopped responding");
                continue;
            }
            misses=0;UINT32 used=0;
            if(!ep.exclusive)check(ep.client->GetCurrentPadding(&used),"Output padding");
            UINT32 n=ep.frames-used;if(!n)continue;
            bool valid=false;
            {std::scoped_lock lock(gate);if(request.usePath)path=latest;
             valid=(seconds()-stamp<.35) && (!request.usePath || path.size()>1);}
            stopping=quit;
            float target=valid && !stopping?clamp(level.load(),0.f,.2f):0.f;
            double step=clamp(hz.load(),15.f,100.f)/c.rate;
            float slew=1.f/(.014f*c.rate);
            check(render->GetBuffer(n,&ptr),"Write output");
            memset(ptr,c.bytes==1?128:0,n*c.channels*c.bytes);
            for(UINT32 i=0;i<n;++i){
                amp+=clamp(target-amp,-slew,slew);
                Point p=scopeWave(path,phase,step);
                phase+=step;phase-=floor(phase);
                smooth=smooth*.38f+p*.62f;
                auto q=ptr+i*c.channels*c.bytes;
                c.write(q,amp*clamp(smooth.x,-1.f,1.f));
                c.write(q+c.bytes,amp*clamp(smooth.y,-1.f,1.f));
            }
            check(render->ReleaseBuffer(n,0),"Submit output");
            if(stopping && amp<.000001f){Sleep(DWORD(1000.*ep.frames/c.rate)+1);break;}
        }
        std::scoped_lock lock(gate);status={};
    }catch(const std::exception& ex){
        std::scoped_lock lock(gate);status={};status.state=reason(ex);
    }
    armed=false;
}
bool testFormats(){
    BYTE data[8]={};
    for(int bits:{8,16,24,32,0}){
        WAVEFORMATEX f={};f.wFormatTag=bits?WAVE_FORMAT_PCM:WAVE_FORMAT_IEEE_FLOAT;
        f.nChannels=2;f.nSamplesPerSec=48000;f.wBitsPerSample=WORD(bits?bits:32);
        f.nBlockAlign=f.wBitsPerSample/4;Codec c;if(!c.set(f))return false;
        for(float v:{-.83f,-.1f,0.f,.16f,.97f}){
            c.write(data,v);
            if(fabsf(c.read(data)-v)>(bits==8?.016f:.00005f))return false;
        }
    }
    return true;
}
// Verification only. An idle render endpoint can cease to produce loopback
// packets. Submit marked-silent shared buffers to exercise real packet delivery.
bool clockSilentEndpoint(){
    try{
        auto e=enumerator();Endpoint ep;ep.open(e.Get(),Device{},false,true);
        ComPtr<IAudioRenderClient> render;
        check(ep.client->GetService(IID_PPV_ARGS(&render)),"Silent client");
        for(int i=0;i<26;++i){
            if(i && WaitForSingleObject(ep.event,100)!=WAIT_OBJECT_0)return false;
            UINT32 used=0;check(ep.client->GetCurrentPadding(&used),"Padding");
            if(used>=ep.frames)continue;
            BYTE* buffer=nullptr;
            check(render->GetBuffer(ep.frames-used,&buffer),"Silent buffer");
            check(render->ReleaseBuffer(ep.frames-used,AUDCLNT_BUFFERFLAGS_SILENT),"Silent release");
            if(i==0)check(ep.client->Start(),"Start silent clock");
        }
        return true;
    }catch(const std::exception&){return false;}
}
}
