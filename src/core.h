#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace ph {
using std::wstring;
using std::vector;
using std::clamp;
using Path = std::filesystem::path;
using Clock = std::chrono::steady_clock;
constexpr float pi=3.14159265358979323846f, tau=2*pi;
inline float clean(float x) { return std::isfinite(x) ? clamp(x,-8.f,8.f) : 0.f; }
inline float mix(float a,float b,float t){return a+(b-a)*t;}
inline float unit(float x){return clamp(x,0.f,1.f);}
inline double seconds(){return std::chrono::duration<double>(Clock::now().time_since_epoch()).count();}
struct Point {
    float x=0, y=0;
    Point operator+(Point b)const{return {x+b.x,y+b.y};}
    Point operator-(Point b)const{return {x-b.x,y-b.y};}
    Point operator*(float v)const{return {x*v,y*v};}
    float length()const{return sqrtf(x*x+y*y);}
};
struct Sample {
    float l=0,r=0,mono=0;
    static Sample stereo(float a,float b){a=clean(a);b=clean(b);return {a,b,(a+b)*.5f};}
};
struct Segment { Point a,b; float energy; };
using Loop=vector<Point>;
struct Art {wstring name; vector<Loop> loops;};
enum Mode { XY, Curves, Sweep, Svg, Auto };
enum Scene { Flora, Halo, Silk, Crystal, Lattice, Contour, Tides, Petals, Prism, Pulse, Wings, Saturn, Helix, SceneCount };
inline constexpr const wchar_t* scenes[]={L"Night bloom",L"Orbit",L"Silk",L"Frost",L"Crystal field",L"Contours",L"Tidal lines",L"Lotus",L"Prism",L"Pulse rings",L"Butterfly",L"Saturn",L"Double helix"};
static_assert(std::size(scenes)==SceneCount);
struct Music {
    int scene=Flora,from=Flora,folds=7,oldFolds=7;
    float blend=1,width=0,brightness=0,activity=0,drive=0;
    double motion=0;
    uint64_t changes=0;
};
enum Pattern { Snow, Orbit, Lissajous, Rosette, Hilbert, Gosper };
inline constexpr const wchar_t* patterns[]={L"Snowflake",L"Harmonic orbit",L"Lissajous",L"Spirograph",L"Hilbert curve",L"Gosper curve",L"Crystal field"};
inline constexpr const wchar_t* colors[]={L"P31   Mint",L"P1   Green",L"Ice blue",L"Amber",L"Orchid",L"Silver"};
inline constexpr unsigned rgb[]={0x2bffe1,0x91ff52,0x59caff,0xffad42,0xd79aff,0xd8edf7};
inline constexpr const wchar_t* sweeps[]={L"Waveform",L"AM / FM",L"Spectral ridges",L"Tidal lines"};
// Central ranges are also the validation schema for user presets.
#define PH_VALUES(X) \
 X(gain,1.65f,.05f,12.f) X(trimX,1.f,-2.f,2.f) X(trimY,1.f,-2.f,2.f) \
 X(offsetX,0.f,-1.f,1.f) X(offsetY,0.f,-1.f,1.f) X(rotation,0.f,-180.f,180.f) \
 X(zoom,1.f,.2f,3.f) X(phase,0.f,-180.f,180.f) X(delayMs,0.f,-10.f,10.f) \
 X(depth,.65f,0.f,1.5f) X(attack,16.f,1.f,200.f) X(release,220.f,15.f,1500.f) \
 X(persistence,128.f,8.f,1200.f) X(tail,.32f,0.f,1.f) X(bloom,1.f,0.f,2.5f) \
 X(beam,1.45f,.45f,5.f) X(exposure,1.f,.1f,4.f) X(blank,0.f,0.f,1.f) \
 X(speed,.55f,0.f,2.f) X(detail,5.f,1.f,12.f) X(traces,16.f,1.f,32.f) \
 X(timeMs,30.f,2.f,100.f) X(modulation,.63f,0.f,1.5f) X(smoothing,0.f,0.f,.95f)
#define PH_FLAGS(X) \
 X(ac,false) X(grid,true) X(scanlines,true) X(grille,false) X(curvature,true) \
 X(vignette,true) X(glass,true) X(dwell,true) X(mono,false) X(trigger,true) X(spectrumTint,false)
struct Settings {
    int mode=Auto, pattern=Snow, color=0, sweep=2;
    int lockedScene=-1,folds=7;
#define FLOAT_FIELD(n,v,lo,hi) float n=v;
    PH_VALUES(FLOAT_FIELD)
#undef FLOAT_FIELD
#define BOOL_FIELD(n,v) bool n=v;
    PH_FLAGS(BOOL_FIELD)
#undef BOOL_FIELD
    void validate(){
#define LIMIT(n,v,lo,hi) n=std::isfinite(n)?clamp(n,lo,hi):v;
        PH_VALUES(LIMIT)
#undef LIMIT
        mode=clamp(mode,0,4); pattern=clamp(pattern,0,6);
        color=clamp(color,0,5); sweep=clamp(sweep,0,3);
        lockedScene=clamp(lockedScene,-1,int(SceneCount)-1);folds=clamp(folds,3,15);
        detail=roundf(detail); traces=roundf(traces);
    }
};
struct Energy {float band[4]={},flux=0,beat=0,peakL=0,peakR=0;};
void savePreset(const Path&,const Settings&,const Art&);
void loadPreset(const Path&,Settings&,Art&);
Sample testTone(double t);
} // namespace ph
