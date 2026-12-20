#include "dsp.h"
namespace ph {
void Director::select(int scene){
    state.from=state.scene; state.oldFolds=state.folds;
    state.scene=clamp(scene,0,int(SceneCount)-1);state.blend=0;
    beats=0;age=contrast=0;++state.changes;
}
void Director::update(float dt,const float* power,const float* chroma,float width,float centroid,
                      float level,bool onset,float flux){
    Music& m=state;
    m.blend=unit(m.blend+dt/1.08f);
    bool sound=level>.00022f;
    float fast=1-expf(-dt/.18f);
    m.drive=mix(m.drive,unit(sqrtf(level*2.2f)),fast);
    m.motion+=dt*(.19+1.26*m.drive+.38*m.activity+.66*std::min(flux,1.f));
    if(!sound){
        quiet+=dt;
        if(quiet>1.45f){
            waiting=true;listen=age=contrast=density=0;beats=phrase=0;
            balance.fill(0);notes.fill(0);m.activity=0;
        }
        return;
    }
    quiet=0;listen+=dt;age+=dt;
    float k=1-expf(-dt/(waiting?.42f:1.9f));
    float all=0,sumNotes=0;
    for(int i=0;i<4;++i)all+=sqrtf(power[i]);
    for(int i=0;i<12;++i)sumNotes+=chroma[i];
    for(int i=0;i<4;++i)balance[i]=mix(balance[i],sqrtf(power[i])/(all+1e-10f),k);
    for(int i=0;i<12;++i)notes[i]=mix(notes[i],chroma[i]/(sumNotes+1e-10f),k);
    m.width=mix(m.width,width,k);m.brightness=mix(m.brightness,centroid,k);
    density*=expf(-dt/2.2f);
    if(onset){++beats;density+=1.f/2.2f;}
    m.activity=unit(density*.32f);
    int tone=int(std::max_element(notes.begin(),notes.end())-notes.begin());
    float bass=balance[0], bright=m.brightness;
    float change=fabsf(lastTone-bright)*2.1f+fabsf(lastBass-bass)+
                 fabsf(lastWidth-m.width)*.75f+fabsf(lastPulse-m.activity)*.60f;
    contrast=clamp(contrast+dt*(change>.32f?1.f:-1.5f),0.f,3.f);
    bool signature=waiting && listen>=1.35f;
    bool section=!waiting && age>5 && contrast>1.45f && (onset||contrast>=2.85f);
    bool phraseEnd=!waiting && age>=8 && beats>=24 && onset;
    if(locked || !(signature || section || phraseEnd))return;
    // No random or wall-clock switching. Use different related compositions
    // for successive phrases with similar spectra, keyed by the dominant note.
    int family=0;
    if(m.width>.64f) family=5;
    else if(bright>.64f || balance[3]>.29f)family=4;
    else if(bass>.50f || bright<.17f)family=1;
    else if(balance[2]>.30f || bright>.48f)family=3;
    else if(m.activity>.55f || bass>.29f)family=2;
    constexpr int choices[][6]={
        {Flora,Petals,Silk,Halo,Saturn,Wings},{Pulse,Tides,Halo,Contour,Saturn,Helix},
        {Halo,Contour,Lattice,Pulse,Helix,Saturn},{Silk,Prism,Flora,Petals,Wings,Crystal},
        {Crystal,Lattice,Prism,Silk,Wings,Helix},{Petals,Silk,Halo,Lattice,Wings,Saturn}
    };
    int variation=(phrase+tone/6+int(m.width*2))%6;
    int next=choices[family][variation];
    if(!signature){
        // Keep a short visual memory, so a chorus does not just alternate
        // between the two most recent designs.
        for(int j=1;j<6 && (next==m.scene || next==m.from);++j)
            next=choices[family][(variation+j)%6];
    }
    int folds=4+(tone+int(7*bright)+int(4*m.width))%7;
    if(next!=m.scene || folds!=m.folds){
        m.from=m.scene;m.oldFolds=m.folds;m.scene=next;m.folds=folds;
        m.blend=0;++m.changes;
    }
    lastTone=bright;lastBass=bass;lastWidth=m.width;lastPulse=m.activity;
    ++phrase;waiting=false;age=contrast=0;beats=0;
}
}
