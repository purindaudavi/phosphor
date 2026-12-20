#include "geometry.h"
namespace ph {
namespace {
Point cubic(Point a,Point b,Point c,Point d,float t){
    float r=1-t;
    return a*(r*r*r)+b*(3*t*r*r)+c*(3*t*t*r)+d*(t*t*t);
}
Point rotateBy(Point p,float a){
    return {p.x*cosf(a)-p.y*sinf(a),p.x*sinf(a)+p.y*cosf(a)};
}
}
void Geometry::figure(int scene,int folds,const Settings& s,const Energy& e,float t,float power){
    float bass=e.band[0]*s.depth,body=e.band[1]*s.depth,high=e.band[2]*s.depth,air=e.band[3]*s.depth;
    float hit=e.beat*s.depth,fizz=e.flux*s.depth;
    if(scene==Wings){
        float flap=.92f+.09f*sinf(t*1.64f)+.13f*hit+.04f*bass;
        for(float hand:{-1.f,1.f}){
            for(int j=0;j<6;++j){
                float v=j/5.f;
                working.clear();
                for(int i=0;i<=680;++i){
                    float u=i/680.f;
                    int interval=std::min(4,int(u*5));float a=5*u-interval;
                    Point p{};
                    Point cp[]={{.013f,.04f},{.15f,.44f},{.65f,.76f},{.84f,.71f},
                               {.91f,.5f},{.74f,.12f},{.49f,.01f},
                               {.79f,-.06f},{.52f,-.47f},{.395f,-.55f},
                               {.28f,-.67f},{.19f,-.38f},{.12f,-.235f},
                               {.073f,-.16f},{.022f,-.11f},{.013f,.04f}};
                    int k=interval*3;
                    p=cubic(cp[k],cp[k+1],cp[k+2],cp[k+3],a);
                    float grain=sinf((6+folds)*tau*u+t)*(.012f+.024f*air);
                    float bend=(.055f+.06f*body)*sinf(t+2*tau*u+1.2f*v);
                    p=rotateBy(p*(1-.38f*v+.027f*high*cosf(8*tau*u)+grain),bend+.18f*v*sinf(tau*u));
                    p.x*=hand*flap;p.y=p.y*(1+.07f*hit)+.045f*sinf(.68f*t);
                    working.push_back(map(p,s));
                }
                emit(s,working,power*(j==0?1.f:.43f),true,j==0?t*.23f:-1.f);
            }
            working.clear();
            for(int i=0;i<=128;++i){
                float f=i/128.f;
                Point p=cubic({0,-.23f},{.016f,.14f},{.04f,.26f},{.135f,.36f},f);
                p.x*=hand;p.y+=.045f*sinf(.68f*t);
                working.push_back(map(p,s));
            }
            emit(s,working,power*.59f,false);
        }
    }else if(scene==Saturn){
        float tilt=.26f+.18f*sinf(.62f*t)+.08f*body;
        float r=.438f*(1+.125f*bass+.095f*hit);
        for(int j=0;j<13;++j){
            float f=j/12.f;
            working.clear();
            for(int i=0;i<420;++i){
                float a=tau*i/420;
                Point p;
                if(j==0)p={r*cosf(a),r*sinf(a)};
                else if(j<=6){
                    float v=(j-3.5f)/3.5f;
                    p={r*sqrtf(1-v*v)*cosf(a),r*(v+.11f*sinf(a)*sqrtf(1-v*v))};
                }else{
                    float w=cosf(pi*(j-7)/6.f+t*.19f);
                    p={r*w*cosf(a),r*sinf(a)};
                }
                working.push_back(map(rotateBy(p,tilt),s));
            }
            emit(s,working,power*(j==0?1.1f:.19f+.07f*f),true);
        }
        for(int j=0;j<6;++j){
            working.clear();
            for(int i=0;i<=680;++i){
                float a=tau*i/680;
                float rr=.65f+j*.045f+.025f*body*sinf(folds*a+.63f*t+j*.3f)+.04f*fizz;
                Point p={rr*cosf(a),rr*(.24f+.085f*sinf(.41f*t))*sinf(a)+.025f*high*cosf(6*a+t)};
                if(sinf(a)>0 && p.length()<r){
                    if(!working.empty()){emit(s,working,power*.51f,false);working.clear();}
                    continue;
                }
                working.push_back(map(rotateBy(p,tilt),s));
            }
            emit(s,working,power*(j==5?1.f:.46f),false);
        }
    }else{
        float phase=t*1.6f+.44f*body;
        auto wave=[&](float u,float side,float shift){
            float a=(1.16f+folds*.092f)*tau*u+phase+shift;
            float radius=.32f+.09f*bass+.057f*hit+.04f*sinf(tau*u*3+t);
            Point p={1.67f*(u-.5f)+.042f*cosf(a)*side,radius*sinf(a)*side+.18f*sinf(tau*u-.44f*t)};
            p.y+=.018f*air*cosf(6*a);
            return rotateBy(p,.34f+.14f*sinf(t*.29f));
        };
        for(float hand:{-1.f,1.f})for(int j=-2;j<=2;++j){
            working.clear();
            for(int i=0;i<=720;++i){
                float u=i/720.f;
                working.push_back(map(wave(u,hand,j*(.065f+high*.047f)),s));
            }
            emit(s,working,power*(j==0?1.12f:.46f),false);
        }
        int n=folds*4+16;
        for(int k=1;k<n;++k){
            float u=float(k)/n;
            Point p=wave(u,-1,0),q=wave(u,1,0);
            working.clear();
            for(int j=0;j<=48;++j)working.push_back(map(p+(q-p)*(j/48.f),s));
            emit(s,working,power*(.20f+.32f*high),false);
        }
    }
}
}
