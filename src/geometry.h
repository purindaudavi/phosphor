#pragma once
#include "dsp.h"
namespace ph {
// Loops do not repeat their last point. The closing segment is implicit.
Loop uniformLoop(const Loop& input,int count);
class Geometry {
    Loop snow,hilbert,gosper,working;
    float cs=1,sn=0;
    Point map(Point p,const Settings& s)const;
    void emit(const Settings&,const Loop&,float power,bool closed,float runner=-1);
    void curve(const Settings&,const Energy&,float t,float power);
    void field(const Settings&,const Energy&,float t,float power);
    void figure(int,int,const Settings&,const Energy&,float,float);
    void compose(int scene,int folds,const Settings&,const Analyzer&,const Energy&,float t,float power,float aspect);
    void sweep(const Settings&,const Analyzer&,float t,float power,float aspect);
    void imported(const Settings&,const Energy&,const Art&,float t,float power);
    void direct(const Settings&,const Analyzer&,int samples);
    Energy before{};
public:
    vector<Segment> lines;
    Loop outputPath;
    Geometry();
    void build(const Settings&,const Analyzer&,const Art&,int newSamples,
               double position,float dt,float aspect);
};
}
