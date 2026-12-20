#pragma once
#include "core.h"
namespace ph {
enum class Source { Default,Loopback,Input,Test };
struct Device {Source kind=Source::Default;wstring id,name=L"Windows default";};
vector<Device> devices();
struct StreamInfo {
    wstring name,state;
    int rate=0,channels=0;
    float periodMs=0;
    bool running=false,exclusive=false;
    unsigned epoch=0;
    uint64_t received=0,overruns=0;
};
class SampleRing {
    static constexpr size_t size=65536;
    vector<Sample> ring=vector<Sample>(size);
    size_t head=0,ready=0;
public:
    size_t put(const Sample*,size_t);
    size_t take(Sample*,size_t);
    void clear(){head=ready=0;}
};
class Audio {
    SampleRing fifo;
    std::thread thread;
    std::mutex gate;
    std::atomic<bool> quit=false;
    StreamInfo status;
    void worker(Device,bool);
    void write(const Sample*,size_t,bool gap=false);
public:
    ~Audio(){stop();}
    void start(Device,bool exclusive);
    void stop();
    int read(Sample*,size_t,StreamInfo&);
};
struct Route {
    Device device;
    bool exclusive=false,usePath=false;
};
class ScopeOut {
    std::thread thread;
    std::mutex gate;
    std::atomic<bool> quit=false;
    Loop latest;
    double stamp=0;
    StreamInfo status;
    void worker(Route);
public:
    std::atomic<float> level=.02f,hz=40;
    std::atomic<bool> armed=false;
    ~ScopeOut(){stop();}
    void start(const Route&);
    void stop();
    void publish(const Loop&);
    StreamInfo info();
};
Point scopeWave(const Loop&,double phase,double step);
bool testFormats();
bool clockSilentEndpoint();
}
