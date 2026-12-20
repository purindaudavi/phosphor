#include "dsp.h"
namespace ph {
Analyzer::Analyzer(){
    for(int i=0;i<N;++i) hann[i]=.5f-.5f*cosf(tau*i/N);
    for(int i=0;i<N/2;++i) roots[i]=std::polar(1.f,-tau*i/N);
    for(int k=-63;k<=63;++k){
        float window=.42f+.50f*cosf(pi*k/63)+.08f*cosf(tau*k/63);
        quadrature[k+63]=(k%2!=0)?2.f*window/(pi*k):0.f;
    }
    reset(48000);
}
void Analyzer::reset(int hz){
    rate=clamp(hz,8000,384000);
    director=Director{};
    for(int i=1;i<N/2;++i){
        float f=float(i)*rate/N;
        pitchClass[i]=f>=70 && f<=2100?(int(roundf(69+12*log2f(f/440)))%12):-1;
        brightness[i]=unit(log2f(f/48.f)/8);
    }
    head=0; energy={}; last=hp=filtered={}; previous.fill(0); target.fill(0);
    mean=variance=cooldown=0; hpCoeff=expf(-tau*5/rate);
}
void Analyzer::transform(){
    // Centre only the analysis window. Preserve the incoming DC in history
    // and use side energy if an inverted pair almost cancels in the mono sum.
    float mid=0,sideSum=0,midPower=0,sidePower=0;
    for(int i=0;i<N;++i){
        auto p=history[(head-N+i)&(capacity-1)];
        float side=(p.l-p.r)*.5f;
        mid+=p.mono;sideSum+=side;midPower+=p.mono*p.mono;sidePower+=side*side;
    }
    bool anti=midPower<.015f*sidePower;
    float average=(anti?sideSum:mid)/N;
    for(int i=0,j=0;i<N;++i){
        auto p=history[(head-N+i)&(capacity-1)];
        float v=anti?.5f*(p.l-p.r):p.mono;
        bins[j]={(v-average)*hann[i],0};
        int mask=N/2;
        for(;mask && (j&mask);mask>>=1) j^=mask;
        j|=mask;
    }
    for(int len=2;len<=N;len*=2){
        int h=len/2;
        for(int i=0;i<N;i+=len)for(int k=0;k<h;++k){
            auto a=bins[i+k], b=bins[i+k+h]*roots[k*N/len];
            bins[i+k]=a+b; bins[i+k+h]=a-b;
        }
    }
    float sum[4]={}, flux=0,chroma[12]={},total=0,centroid=0;
    for(int i=1;i<N/2;++i){
        float hz=float(i)*rate/N;
        if(hz>20000) break;
        int b=hz<120?0:hz<1000?1:hz<5000?2:3;
        float magnitude=std::abs(bins[i])*(4.f/N);
        sum[b]+=magnitude*magnitude;
        float weight=magnitude*sqrtf(magnitude);
        total+=weight;centroid+=weight*brightness[i];
        if(pitchClass[i]>=0)chroma[pitchClass[i]]+=weight;
        float d=std::max(0.f,magnitude-previous[i]);
        flux+=d*d; previous[i]=magnitude;
    }
    for(int b=0;b<4;++b) target[b]=unit(log1pf(sqrtf(sum[b])*(6.f+b*3.f))/2.3f);
    flux=sqrtf(flux);
    float dt=float(hop)/rate;
    float d=flux-mean;
    bool onset=flux>.014f && d>1.65f*sqrtf(variance)+.006f && cooldown<=0;
    if(onset){
        energy.beat=1; cooldown=.16f;
    }
    float k=1-expf(-dt/.55f);
    mean+=k*d; variance=(1-k)*(variance+k*d*d);
    energy.flux=std::max(energy.flux,unit(flux*4));
    float side=0,level=0;
    for(int i=0;i<hop;++i){
        auto p=past(i);side+=(p.l-p.r)*(p.l-p.r);
        level+=p.l*p.l+p.r*p.r;
    }
    director.update(dt,sum,chroma,sqrtf(side/(2*level+1e-12f)),centroid/(total+1e-12f),
                    sqrtf(level/(2*hop)),onset,flux);
}
void Analyzer::tick(const Settings& s,int n,float l,float r){
    float dt=float(n)/rate;
    for(int b=0;b<4;++b){
        float& e=energy.band[b];
        float ms=(target[b]>e?s.attack:s.release);
        e=mix(e,target[b],1-expf(-1000*dt/ms));
    }
    energy.beat*=expf(-dt/.2f); energy.flux*=expf(-dt/.085f);
    cooldown-=dt;
    float fall=expf(-dt/.28f);
    energy.peakL=std::max(energy.peakL*fall,l);
    energy.peakR=std::max(energy.peakR*fall,r);
}
void Analyzer::push(const Sample* samples,int n,const Settings& s){
    if(acLast!=s.ac){hp=last=filtered={};acLast=s.ac;}
    int j=0; float l=0,r=0;
    for(int i=0;i<n;++i){
        Sample raw=samples?samples[i]:Sample{};
        Point p={clean(raw.l),clean(raw.r)};
        if(s.ac){hp=(hp+p-last)*hpCoeff;last=p;p=hp;}
        filtered=filtered*s.smoothing+p*(1-s.smoothing);
        Sample v=Sample::stereo(filtered.x*s.gain,filtered.y*s.gain);
        if(s.mono) v=Sample::stereo(v.mono,v.mono);
        history[head++&(capacity-1)]=v;
        l=std::max(l,fabsf(v.l));r=std::max(r,fabsf(v.r));++j;
        if(head%hop==0){
            tick(s,j,l,r);j=0;l=r=0;
            if(head>=N) transform();
        }
    }
    if(j) tick(s,j,l,r);
}
float Analyzer::channel(float ago,bool right)const{
    int i=int(ago);
    Sample a=past(i),b=past(i+1);
    return right?mix(a.r,b.r,ago-i):mix(a.l,b.l,ago-i);
}
Point Analyzer::xy(float ago,const Settings& s)const{
    float delay=s.delayMs*.001f*rate;
    float l=ago+std::max(-delay,0.f),r=ago+std::max(delay,0.f);
    if(fabsf(s.phase)<.001f) return {channel(l,false),channel(r,true)};
    float q=0,angle=s.phase*pi/180;
    for(int i=0;i<127;i+=2) q+=quadrature[i]*channel(r+i,true);
    return {channel(l+63,false),channel(r+63,true)*cosf(angle)+q*sinf(angle)};
}
// A silent-to-speakers calibration source for testing L/R and beat response.
Sample testTone(double t){
    double a=t*6.283185307179586;
    double pulse=exp(-8*fmod(t,.5)), u=a*41;
    double r=.31+.105*cos(7*u+.79*t)+.038*pulse;
    double x=r*cos(3*u)+.065*cos(11*u+t);
    double y=r*sin(3*u)+.065*sin(11*u+t);
    double h=.017*sin(a*6123)*pulse+.022*cos(a*2110)*pulse;
    return Sample::stereo(float(x+h),float(y+h));
}
}
