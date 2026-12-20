#include "geometry.h"
namespace ph {
void Geometry::field(const Settings& s,const Energy& e,float t,float power){
    const int n=3;
    for(int i=0;i<9;++i){
        int x=i%n-1,y=i/n-1;float f=.48f*i;
        Point origin={x*.568f,y*.562f};
        float scale=.347f+.034f*s.depth*(e.beat+e.band[i%4]);
        float a=.11f*sinf(.72f*t+f)+.17f*e.flux*s.depth*(i%2?1:-1);
        float c=cosf(a),z=sinf(a);
        working.clear();
        for(size_t j=0;j<snow.size();j+=3){
            Point p=snow[j];
            working.push_back(map(origin+Point{p.x*c-p.y*z,p.x*z+p.y*c}*scale,s));
        }
        emit(s,working,power*(.69f+.26f*sinf(3*t+f)),true,t*.74f+f);
        if(i==0)outputPath=working;
    }
}
void Geometry::compose(int scene,int folds,const Settings& s,const Analyzer& a,
                       const Energy& e,float t,float power,float aspect){
    if(scene==Wings || scene==Saturn || scene==Helix){
        figure(scene,folds,s,e,t,power);return;
    }
    Settings c=s;c.detail=float(folds);
    if(scene==Lattice){field(s,e,t,power);return;}
    if(scene==Crystal || scene==Halo || scene==Prism){
        c.pattern=scene==Crystal?Snow:scene==Halo?Orbit:Lissajous;
        curve(c,e,t,power);return;
    }
    if(scene==Tides || scene==Contour){
        c.sweep=scene==Tides?3:2;
        c.traces=scene==Tides?float(4+2*(folds%3)):float(folds+10);
        c.modulation=scene==Tides?.84f:.78f;
        sweep(c,a,t,power,aspect);return;
    }
    float sub=s.depth*e.band[0],mid=s.depth*e.band[1],hi=s.depth*e.band[2],air=s.depth*e.band[3];
    const Music& song=a.director.state;
    float accent=s.depth*(.62f*e.beat+.38f*e.flux);
    int petals=clamp(folds+int(s.detail)-5,3,15);
    float pulse=1+.085f*sub+.065f*accent;
    // Closely spaced laps form a ribbon of distinct, continuous filaments.
    int laps=scene==Pulse?9:scene==Silk?8:scene==Petals?6:5;
    int count=scene==Pulse?480:1104;
    for(int lap=0;lap<laps;++lap){
        working.clear();
        float v=float(lap)/(laps-1), w=v-.5f;
        float phase=t*.52f+(.4f+.26f*mid)*w;
        for(int i=0;i<count;++i){
            float u=tau*i/count,b=u*petals;
            float radius=0,angle=0;
            float sparkle=.011f*air*sinf(6*b+phase*5)+.009f*hi*cosf(4*b-phase);
            if(scene==Flora){
                radius=.52f+.235f*cosf(b+phase)+(.074f+.037f*mid)*cosf(2*b-phase)
                       +.072f*w+.038f*hi*sinf(3*b+t)+sparkle;
                angle=u+.26f*sinf(b+phase)+.155f*w*cosf(b-phase)+.083f*t;
            }else if(scene==Petals){
                radius=.47f+.29f*cosf(b+phase)+.064f*sinf((petals+1)*u+phase)
                       +.10f*w+.045f*mid*cosf(2*b)+sparkle;
                angle=2*u+.26f*sinf(b-t*.2f)+.25f*w+.09f*t;
            }else if(scene==Pulse){
                radius=.16f+.58f*v+.044f*sinf(b-2.6f*t-5*v)+.034f*cosf((petals-1)*u+7*v+t)
                       +.054f*accent*cosf(2*b+t-5*v)+.04f*mid*sinf(b+v*6)+sparkle;
                angle=u+.08f*t;
            }else{
                radius=.59f+.17f*cosf(b+phase)+.07f*sinf(2*b+t)+.155f*w+sparkle;
                angle=u+.31f*sinf(3*u+phase)+.27f*w+.12f*t;
            }
            radius*=pulse;
            Point p={radius*cosf(angle),radius*sinf(angle)};
            if(scene==Silk){
                p.x+=.20f*sinf(3*u+t+w)+.165f*song.width*cosf(b);
                p.y=.72f*p.y+.20f*cosf(4*u-t*.4f+w*2)+.08f*hi*sinf(2*u+t);
            }
            working.push_back(map(p,c));
        }
        float weight=.29f+.39f*(1-fabsf(2*w));
        if(lap==0 || lap==laps-1)weight=.89f;
        emit(c,working,power*weight,true,lap==0?t*.24f:-1.f);
    }
}
}
