#include "geometry.h"
namespace ph {
namespace {
Point rotate(Point p,float a){
    float c=cosf(a),s=sinf(a);
    return {c*p.x-s*p.y,s*p.x+c*p.y};
}
Loop motif(){
    // One fork, repeated about a 6-fold axis. Two corner cuts retain the
    // straight facets while softening the change in direction at the tips.
    Loop p;
    for(int k=0;k<6;++k){
        Point arm[]={{0,.685f},{.119f,.804f},{.222f,.701f},{.079f,.558f},
                     {.079f,.402f},{.168f,.479f},{.221f,.408f},{.08f,.273f},
                     {.08f,.21f},{.103f,.1784f}};
        for(int i=0;i<10;++i)p.push_back(rotate(arm[i],-k*pi/3));
        for(int i=8;i>0;--i)p.push_back(rotate({-arm[i].x,arm[i].y},-(k+1)*pi/3));
    }
    for(int r=0;r<3;++r){
        Loop n;
        for(size_t i=0;i<p.size();++i){
            Point a=p[i],b=p[(i+1)%p.size()];
            n.push_back(a*.86f+b*.14f);n.push_back(a*.14f+b*.86f);
        }
        p.swap(n);
    }
    return uniformLoop(p,1800);
}
Loop makeHilbert(){
    Loop p; constexpr int n=16;
    for(int i=0;i<n*n;++i){
        int x=0,y=0,d=i;
        for(int s=1;s<n;s*=2){
            int rx=(d/2)&1,ry=(d^rx)&1;
            if(!ry){
                if(rx){x=s-1-x;y=s-1-y;}
                std::swap(x,y);
            }
            x+=s*rx;y+=s*ry;d/=4;
        }
        p.push_back({1.4f*(x/(n-1.f)-.5f),1.4f*(y/(n-1.f)-.5f)});
    }
    return p;
}
Loop makeGosper(){
    std::string word="A";
    for(int k=0;k<3;++k){
        std::string next;
        for(char c:word){
            if(c=='A') next+="A-B--B+A++AA+B-";
            else if(c=='B')next+="+A-BB--B-A++A+B";
            else next+=c;
        }
        word.swap(next);
    }
    Loop p={{0,0}};int a=0;
    Point lo{},hi{};
    for(char c:word){
        if(c=='+')++a;
        else if(c=='-')--a;
        else {
            Point q=p.back()+rotate({1,0},a*pi/3);p.push_back(q);
            lo={std::min(lo.x,q.x),std::min(lo.y,q.y)};
            hi={std::max(hi.x,q.x),std::max(hi.y,q.y)};
        }
    }
    float scale=1.58f/std::max(hi.x-lo.x,hi.y-lo.y);
    for(auto& q:p)q=(q-(lo+hi)*.5f)*scale;
    return p;
}
float bandAt(const Energy& e,float f){
    float x=unit(f)*3;int i=std::min(2,int(x));return mix(e.band[i],e.band[i+1],x-i);
}
}
Loop uniformLoop(const Loop& in,int count){
    if(in.size()<2 || count<2)return {};
    vector<double> d(in.size()+1);
    for(size_t i=0;i<in.size();++i)d[i+1]=d[i]+(in[(i+1)%in.size()]-in[i]).length();
    if(!std::isfinite(d.back()) || d.back()<1.e-7)return {};
    Loop result;result.reserve(count);size_t k=0;
    for(int i=0;i<count;++i){
        double x=d.back()*i/count;
        while(k+1<in.size() && d[k+1]<=x) ++k;
        float frac=float((x-d[k])/std::max(1.e-12,d[k+1]-d[k]));
        result.push_back(in[k]+(in[(k+1)%in.size()]-in[k])*frac);
    }
    return result;
}
Geometry::Geometry():snow(motif()),hilbert(makeHilbert()),gosper(makeGosper()){
    lines.reserve(45000);working.reserve(4096);outputPath.reserve(4096);
}
Point Geometry::map(Point p,const Settings& s)const{
    float x=p.x*s.trimX,y=p.y*s.trimY;
    return {cs*x-sn*y+s.offsetX,sn*x+cs*y+s.offsetY};
}
void Geometry::emit(const Settings& s,const Loop& path,float power,bool closed,float runner){
    int n=int(path.size());if(n<2)return;
    Point a=path[0],prev=closed?a-path.back():Point{};
    for(int i=1;i<n+int(closed);++i){
        Point b=path[i%n],d=b-a;
        float len=d.length(), v=power;
        if(s.dwell){
            float bend=unit(.5f-.5f*(prev.x*d.x+prev.y*d.y)/std::max(1e-10f,prev.length()*len));
            v*=clamp(sqrtf(.012f/(.001f+len)),.56f,1.5f)*(1+1.35f*bend);
        }
        if(runner>=0){
            float phase=runner-float(i)/n;
            phase-=floorf(phase);
            float crest=expf(-phase*6.f)*unit((1-phase)*50.f);
            v*=.23f+4.4f*crest;
        }
        if(len>.000001f && (s.blank==0 || len<=s.blank))
            lines.push_back({a,b,v});
        a=b;prev=d;
    }
}
void Geometry::direct(const Settings& s,const Analyzer& analyzer,int frames){
    int n=std::min(16384,frames);
    if(n<1)return;
    Point prev=analyzer.xy(float(n),s),a=map(prev,s),last{};
    for(int i=n-1;i>=0;--i){
        Point p=analyzer.xy(float(i),s),b=map(p,s),d=b-a;
        float len=d.length();
        if((prev.length()>.000003f || p.length()>.000003f) && (s.blank==0 || len<=s.blank)){
            float power=.56f*48000/analyzer.rate;
            if(s.dwell){
                float bend=unit(.5f-.5f*(d.x*last.x+d.y*last.y)/std::max(.00000001f,len*last.length()));
                power*=clamp(sqrtf(.022f/(.002f+len)),.2f,2.4f)*(1+.6f*bend);
            }
            // Samples arrive in packets. Age each segment within its packet.
            power*=expf(-1000.f*i/(analyzer.rate*s.persistence));
            lines.push_back({a,b,power});
        }
        last=d;prev=p;a=b;
    }
}
void Geometry::curve(const Settings& s,const Energy& e,float t,float power){
    if(s.pattern==6){field(s,e,t,power);return;}
    working.clear();
    float sub=s.depth*e.band[0],mid=s.depth*e.band[1],hi=s.depth*e.band[2],air=s.depth*e.band[3];
    float hit=s.depth*e.beat,edge=s.depth*e.flux;
    float pulse=1+.105f*sub+.065f*hit;
    int k=int(s.detail);
    bool closed=true;
    if(s.pattern==Snow || s.pattern>=Hilbert){
        const Loop& src=s.pattern==Snow?snow:s.pattern==Hilbert?hilbert:gosper;
        closed=s.pattern==Snow;
        float turn=closed?.085f*sinf(.63f*t):.14f*sinf(.5f*t);
        for(auto p:src){
            float theta=atan2f(p.y,p.x);
            float warp=.05f*mid*sinf(6*theta+t)+.03f*hi*cosf(12*theta-t)
                       +.014f*air*sinf((k+1)*6*theta+2*t)+.018f*edge*cosf(18*theta);
            float radius=p.length();
            Point q=rotate(p*(pulse+warp),turn+.16f*sub*(radius-.48f)+.05f*hit*sinf(6*theta));
            working.push_back(map(q,s));
        }
    }else{
        constexpr int N=3072;
        for(int i=0;i<N;++i){
            float a=tau*i/N, phase=.62f*sinf(.7f*t)+.33f*mid+.16f*hit;
            Point q;
            if(s.pattern==Orbit){
                float b=(4*k+3)*a;
                float rr=.57f+(.205f+.045f*hi)*cosf(b+t*.55f)+.04f*sinf(2*b-t+mid);
                float th=k*a+.19f*sinf(b+phase)+.21f*t;
                q={rr*cosf(th),rr*sinf(th)};
            }else if(s.pattern==Lissajous){
                q={.74f*sinf(k*a+phase+t*.37f),.74f*sinf((k+1)*a+.39f*hi)};
            }else{
                float b=(2*k+3)*a;
                q={.47f*cosf(3*a)+.3f*cosf(b+t*.7f),.47f*sinf(3*a)-.3f*sinf(b+t*.7f)};
                q=q+rotate({.057f+.035f*hi,0},-(k+1)*a+phase);
            }
            q=q*(pulse+.03f*air*sinf((k*9+1)*a+t)+.025f*edge*cosf(15*a+t));
            working.push_back(map(q,s));
        }
    }
    emit(s,working,power,closed,s.pattern==Snow?t*.82f:-1.f);
    outputPath=working;
    if(!closed)for(int i=int(working.size())-2;i>0;--i) outputPath.push_back(working[i]);
}
void Geometry::imported(const Settings& s,const Energy& e,const Art& art,float t,float power){
    bool first=true;
    for(auto& path:art.loops){
        working.clear();int n=int(path.size());
        for(int i=0;i<n;++i){
            float a=tau*i/n;
            float scale=1+s.depth*(.1f*e.band[0]+.06f*e.beat+.042f*e.band[1]*sinf(3*a+t)
                    +.026f*e.band[2]*cosf(8*a-t)+.013f*e.band[3]*sinf(21*a+t));
            Point p=rotate(path[i]*scale,s.depth*.032f*e.flux*sinf(7*a+t));
            working.push_back(map(p,s));
        }
        emit(s,working,power,true);
        if(first){outputPath=working;first=false;}
    }
}
void Geometry::sweep(const Settings& s,const Analyzer& a,float t,float power,float aspect){
    int n=int(s.traces),count=clamp(int(670*aspect),384,1440);
    float samples=std::min(23500.f,s.timeMs*a.rate*.001f);
    int start=0;
    if(s.trigger){
        int maxSearch=std::min(int(samples*.5f),a.rate/50);
        for(int i=0;i<maxSearch;++i){
            int k=int(samples)+i;
            if(a.past(k+1).mono<=0 && a.past(k).mono>0){start=i;break;}
        }
    }
    float spread=std::max(aspect,1.f), height=std::max(1.f,1.f/aspect);
    for(int j=0;j<n;++j){
        working.clear();
        float v=n>1?float(j)/(n-1):.5f;
        float b=bandAt(a.energy,v)*s.depth, beat=a.energy.beat*s.depth;
        for(int i=0;i<=count;++i){
            float u=float(i)/count, x=2*u-1;
            float ago=start+samples*(1-u)+v*.21f*samples*(n!=1);
            Sample p=a.past(int(ago)),q=a.past(int(ago)+1);
            float wave=mix(mix(p.l,p.r,v),mix(q.l,q.r,v),ago-floorf(ago));
            if(n==1)wave=mix(p.mono,q.mono,ago-floorf(ago));
            float envelope=expf(-x*x*3.5f), base=(.5f-v)*1.48f, y=0;
            float carrier=tau*(2.6f*x+.74f*v)-t*1.6f;
            if(s.sweep==0)y=wave*(.82f/n+.014f)*(.85f+s.modulation*b);
            if(s.sweep==1){
                float fm=carrier+s.modulation*(.45f+3*b)*sinf(2.3f*carrier+4*v+t);
                y=(.38f/n+.021f)*(.52f+1.7f*b+.3f*beat)*sinf(fm)
                   *(1+.55f*s.modulation*cosf(4*pi*x-t+v))+.42f*wave/n;
            }
            if(s.sweep==2){
                float w=sinf(1.36f*carrier-8*v+2.2f*sinf(4*x+5*v+t*.65f)+b)
                       +.33f*sinf(3.13f*carrier+9*v+t)+wave*.45f;
                y=envelope*(.066f+.145f*b+.033f*beat)*s.modulation*w;
            }
            if(s.sweep==3){
                float f=1.6f*x+.52f*v+.12f*t;
                float crest=x-.38f*sinf(.72f*t+7*v);
                float ridge=expf(-crest*crest*(10+12*v));
                y=s.modulation*(.058f*sinf(tau*f)+.024f*cosf(2*tau*f+t)
                   +ridge*(.12f+.36f*b+.09f*beat)*sinf(5*v+.4f*t)+.03f*wave);
            }
            working.push_back(map({.90f*spread*x,height*(base+y)},s));
        }
        if(s.sweep==3 && j%2 && s.blank==0 && !lines.empty())
            lines.push_back({lines.back().b,working.back(),power*.68f});
        emit(s,working,power*(.69f+.38f*b),false);
    }
}
void Geometry::build(const Settings& s,const Analyzer& a,const Art& art,int frames,
                     double position,float dt,float aspect){
    lines.clear();outputPath.clear();
    cs=s.zoom*cosf(s.rotation*pi/180);sn=s.zoom*sinf(s.rotation*pi/180);
    if(s.mode==XY){direct(s,a,frames);before=a.energy;return;}
    // Integrate procedural motion at sub-frame times on lower refresh screens.
    int steps=clamp(int(ceilf(dt*115)),1,s.mode==Curves?4:2);
    float duration=std::min(.05f,dt);
    float power=1.95f*(1-expf(-duration*1000.f/s.persistence))/steps;
    for(int i=1;i<=steps;++i){
        float f=float(i)/steps;
        Energy e=a.energy;
        for(int b=0;b<4;++b) e.band[b]=mix(before.band[b],e.band[b],f);
        e.beat=mix(before.beat,e.beat,f);e.flux=mix(before.flux,e.flux,f);
        float t=float(position)-(1-f)*duration*s.speed;
        if(s.mode==Curves)curve(s,e,t,power);
        if(s.mode==Svg)imported(s,e,art,t,power);
        if(s.mode==Sweep)sweep(s,a,t,power,std::max(.1f,aspect));
        if(s.mode==Auto){
            const Music& m=a.director.state;
            float u=m.blend*m.blend*(3-2*m.blend);
            float mt=float(m.motion*s.speed)-(1-f)*duration*s.speed*(.19f+1.26f*m.drive);
            float light=power*(.89f+s.depth*(.25f*e.beat+.32f*e.flux+.22f*m.drive));
            if(u<1)compose(m.from,m.oldFolds,s,a,e,mt,light*(1-u),aspect);
            if(u>0)compose(m.scene,m.folds,s,a,e,mt,light*u,aspect);
        }
    }
    before=a.energy;
}
}
