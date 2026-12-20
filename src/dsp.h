#pragma once
#include "core.h"
#include <complex>

namespace ph {
// A slow profile chooses the composition. Instantaneous envelopes shape the beam.
class Director {
    std::array<float,4> balance{};
    std::array<float,12> notes{};
    float quiet=0,listen=0,age=0,contrast=0,density=0;
    float lastTone=0,lastBass=0,lastWidth=0,lastPulse=0;
    int beats=0,phrase=0;
    bool waiting=true;
public:
    Music state;
    bool locked=false;
    void select(int scene);
    void update(float dt,const float* power,const float* chroma,float width,float centroid,
                float level,bool onset,float flux);
};
class Analyzer {
    static constexpr int N=2048, hop=N/4, capacity=32768;
    std::array<Sample,capacity> history{};
    std::array<std::complex<float>,N> bins{};
    std::array<std::complex<float>,N/2> roots{};
    std::array<float,N> hann{};
    std::array<float,N/2> previous{};
    std::array<int,N/2> pitchClass{};
    std::array<float,N/2> brightness{};
    std::array<float,4> target{};
    std::array<float,127> quadrature{};
    uint64_t head=0;
    float mean=0, variance=0, cooldown=0, hpCoeff=0;
    bool acLast=false;
    Point last{}, hp{}, filtered{};
    void transform();
    void tick(const Settings&,int count,float peakL,float peakR);
    float channel(float ago,bool right)const;
public:
    Energy energy;
    Director director;
    int rate=48000;
    Analyzer();
    void reset(int hz);
    Sample past(int ago)const{
        if(ago<0 || ago>=capacity || uint64_t(ago)>=head) return {};
        return history[(head-1-ago)&(capacity-1)];
    }
    uint64_t count()const{return head;}
    void push(const Sample*,int count,const Settings&);
    // Positive relative delay retards the right channel. A symmetric FIR
    // group delay is applied to both channels only for quadrature rotation.
    Point xy(float ago,const Settings&)const;
};
}
