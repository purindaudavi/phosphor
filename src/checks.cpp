#include "app.h"
#include <fstream>
#include <set>
#include <numeric>

namespace ph {
namespace {
void require(bool ok,const char* what){
    if(!ok)throw std::runtime_error(what);
}
float tone(double t,double hz){return float(sin(t*hz*6.283185307179586));}
void testDsp(std::ofstream& out){
    require(testFormats(),"Sample conversions failed");
    require(clean(NAN)==0 && clean(INFINITY)==0,"Nonfinite sample guard");
    auto ring=std::make_unique<SampleRing>();
    vector<Sample> p(70000),dest(4096);
    for(int i=0;i<70000;++i)p[i]=Sample::stereo(i*.0001f,0);
    require(ring->put(p.data(),p.size())==4464,"Ring overflow");
    require(ring->take(dest.data(),dest.size())==4096 && dest.back().l==p.back().l &&
            dest.front().l==p[p.size()-dest.size()].l,"Recent ring samples");
    for(int i=0;i<35;++i){
        ring->put(p.data(),4000);
        require(ring->take(dest.data(),dest.size())==4000 && dest[3900].l==p[3900].l,"Ring wrap");
    }
    out<<"PASS PCM 8/16/24/32 and float, invalid samples, ring wrap and overflow\n";
    auto a=std::make_unique<Analyzer>();Settings s;s.gain=1;s.mode=XY;
    Geometry g;
    a->push(nullptr,65000,s);g.build(s,*a,{},400,0,.01f,1);
    require(g.lines.empty() && a->energy.beat==0 && a->energy.flux==0,"Silence");
    std::fill(p.begin(),p.end(),Sample::stereo(.32f,-.18f));
    a->push(p.data(),48000,s);
    require(fabsf(a->past(0).mono-.07f)<1.e-6f && fabsf(a->xy(0,s).x-.32f)<1e-6f,"DC preservation");
    s.ac=true;a->push(p.data(),48000,s);
    require(fabsf(a->past(0).l)<.0001f,"DC blocker");
    s.ac=false;a->reset(48000);
    for(int i=0;i<48000;++i)p[i]=Sample::stereo(tone(i/48000.,1000),tone(i/48000.,1000));
    a->push(p.data(),48000,s);
    s.phase=90;double cross=0,meanR=0;
    for(int i=0;i<4800;++i){
        auto q=a->xy(float(i),s);cross+=q.x*q.y;meanR+=q.y*q.y;
    }
    require(fabs(cross/4800)<.005 && meanR/4800>.48,"Hilbert quadrature");
    s.phase=0;s.delayMs=.03125f;
    require(fabsf(a->xy(0,s).y-.5f*(a->past(1).r+a->past(2).r))<1e-6f,"Fractional delay");
    s.delayMs=0;
    s.blank=.01f;g.build(s,*a,{},500,0,.01f,1);
    require(g.lines.size()<200,"Z blanking");
    s.blank=0;g.build(s,*a,{},500,0,.01f,1);
    require(g.lines.size()==500,"Packet geometry");
    out<<"PASS silence, DC pass / high-pass, mono, quadrature, fractional delay, velocity blanking\n";
    int freqs[]={70,441,2400,9200};
    std::set<int> variations;
    for(int b=0;b<4;++b){
        int rate=b==1?44100:48000;a->reset(rate);
        for(int i=0;i<rate;++i)p[i]=Sample::stereo(.32f*tone(double(i)/rate,freqs[b]),.27f*tone(double(i)/rate,freqs[b]));
        bool hit=false;
        for(int j=0;j<3;++j){
            for(int i=0;i<rate;i+=512){
                a->push(p.data()+i,std::min(512,rate-i),s);
                if(a->energy.beat>.75f)hit=true;
            }
        }
        auto* bands=a->energy.band;
        require(std::max_element(bands,bands+4)==bands+b && bands[b]>.3f,"FFT bands");
        require(hit,"Onset");
        auto& music=a->director.state;
        variations.insert(music.scene);
        out<<"  "<<freqs[b]<<" Hz -> scene "<<music.scene<<" / "<<music.folds<<" folds\n";
        a->push(nullptr,rate*3,s);
        require(bands[b]<.001f && a->energy.beat<.001f,"Release to silence");
    }
    require(variations.size()>=3,"Automatic scene diversity");
    a->reset(48000);
    for(int i=0;i<48000;++i){
        float x=.22f*tone(i/48000.,800);p[i]=Sample::stereo(x,-x);
    }
    a->push(p.data(),48000,s);
    require(a->energy.band[1]>.3f && a->past(0).mono==0,"Inverted stereo analysis");
    a->director.locked=true;a->director.select(Saturn);
    for(int i=0;i<8;++i)a->push(p.data(),48000,s);
    require(a->director.state.scene==Saturn,"Design lock");
    out<<"PASS 4 FFT bands, attack / release, onsets, automatic compositions\n";
    auto circle=scopeWave({},.25,0);
    require(fabsf(circle.x)<1e-5f && fabsf(circle.y-1)<1e-5f,"Output circle");
    Loop square={{0,0},{1,0},{1,1},{0,1}};
    auto path=uniformLoop(square,100);
    for(int i=0;i<100;++i)
        require(fabsf((path[i]-path[(i+1)%100]).length()-.04f)<.00001f,"Spatial resampling");
    auto v=scopeWave(path,.125,0);
    require(fabsf(v.x-.5f)<.00001f && v.y==0,"Output path lookup");
    out<<"PASS arc-length resampling and output synthesis (memory only)\n";
}
void testFiles(Renderer& r,const Path& root,std::ofstream& log){
    auto svg=root/L"test.svg";
    std::ofstream(svg)<<R"SVG(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 200 200">
      <g transform="translate(5,5) scale(0.95)">
        <path d="M 100 160 C 25 105 12 50 63 40 S 100 70 100 70 Q 153 3 169 67 A 60 54 0 0 1 151 111 Z"/>
        <path d="M 81 96 l 12 -9 h 14 v 18"/>
      </g></svg>)SVG";
    auto art=loadSvg(r.canvas(),svg);
    require(art.loops.size()==2 && art.loops[0].size()>2000,"SVG contours");
    Settings s;s.mode=Svg;s.smoothing=.62f;s.ac=true;s.grille=true;s.color=3;s.pattern=Gosper;
    s.lockedScene=Wings;s.folds=6;
    savePreset(root/L"roundtrip.json",s,art);
    Art fresh;Settings z;loadPreset(root/L"roundtrip.json",z,fresh);
    require(fresh.name==art.name && fresh.loops.size()==2 && fresh.loops[0].size()==art.loops[0].size() &&
            fresh.loops[1][66].x==art.loops[1][66].x && z.ac && z.grille && z.color==3 &&
            z.smoothing==s.smoothing && z.mode==s.mode && z.pattern==s.pattern &&
            z.lockedScene==Wings && z.folds==6,"Preset roundtrip");
    std::ofstream(root/L"invalid.json")<<R"({"phosphor":1,"gain":"oops"})";
    bool rejected=false;
    try{loadPreset(root/L"invalid.json",z,fresh);}catch(...){rejected=true;}
    require(rejected && z.color==3 && z.mode==Svg && fresh.loops.size()==2,"Transactional loading");
    std::ofstream(root/L"limits.json")<<R"({"phosphor":1,"gain":1e24,"attack":-1,"mode":555,"sweep":800})";
    Settings bounded;Art empty;loadPreset(root/L"limits.json",bounded,empty);
    require(bounded.gain==12 && bounded.attack==1 && bounded.mode==Auto && bounded.sweep==3,"Range checks");
    log<<"PASS SVG curves, arcs, groups, subpaths, self-contained JSON, validation and rejected loads\n";
}
void testAudio(std::ofstream& log){
    auto d=devices();log<<"Endpoints available: "<<d.size()-2<<"\n";
    Audio capture;capture.start({},false);
    Sample data[4096];StreamInfo status;
    for(int i=0;i<90;++i){
        Sleep(15);capture.read(data,4096,status);
        if(i==12 && status.running && !status.received)
            log<<"  Silent clock test "<<(clockSilentEndpoint()?"submitted":"skipped")<<"\n";
        if(status.running && status.received>5000)break;
    }
    capture.stop();
    if(status.running){
        log<<"PASS WASAPI default open "<<status.rate<<" Hz, "<<status.channels<<" channels, period "
           <<status.periodMs<<" ms, "<<status.received<<" frames; no captured data saved\n";
    }else log<<"SKIP default loopback, no accessible endpoint\n";
}
int greenCount(Renderer& r){
    auto pixels=r.pixels();int count=0;
    for(size_t k=1;k<pixels.size();k+=4)if(pixels[k]>105)++count;
    return count;
}
void testRender(Renderer& r,const Path& root,std::ofstream& log,bool quick){
    Interface ui;ui.init(r.canvas());Model m;m.source={Source::Test,L"",L"Test signal  ·  internal"};
    m.input={L"Internal",L"Test",48000,2,5,true};
    auto a=std::make_unique<Analyzer>();Geometry g;Settings& s=m.s;
    vector<Sample> p(48000);
    for(int i=0;i<48000;++i)p[i]=testTone(i/48000.);
    a->push(p.data(),48000,s);
    int W=quick?900:1344,H=quick?600:852;
    auto& l=ui.layout;
    l.resize(W,H,1,m);
    r.resize(W,H,l.pxW,l.pxH);
    for(int k=0;k<8;++k){
        g.build(s,*a,m.art,400,1.,1.f/60,l.pxW/float(l.pxH));
        r.draw(s,g.lines,1.f/60,l.scale,false,float(l.top));
    }
    require(greenCount(r)>800,"No visible trace");
    r.png(root/L"scope.png",true);
    ui.draw(m,*a);r.png(root/L"window.png");
    require(ui.at(222,24).act==Act::Mode && ui.at(l.scope+80,119).act==Act::Source,"Control hit targets");
    if(!quick){
        for(int i=0;i<4;++i){
            W=i==0?864:i==1?1200:i==2?1520:1152;H=i==0?526:i==1?745:i==2?890:768;
            m.page=i%3;m.scroll=i==2?280.f:0.f;s.mode=i;
            if(i==3)m.art=loadSvg(r.canvas(),root/L"test.svg");
            s.pattern=6;s.sweep=3;s.traces=6;
            l.resize(W,H,i==2?1.5f:1.f,m);r.resize(W,H,l.pxW,l.pxH);
            for(int n=0;n<8;++n){
                g.build(s,*a,m.art,1200,.5+n*.016,1.f/60,l.pxW/float(l.pxH));
                r.draw(s,g.lines,1.f/60,l.scale,false,float(l.top));
            }
            ui.draw(m,*a);r.png(root/(L"page"+std::to_wstring(i)+L".png"));
        }
    }
    s=Settings{};s.mode=Auto;m.panel=false;m.fullscreen=true;
    int w=quick?480:900,h=quick?360:660;
    r.resize(w,h,w,h);
    for(int scene=0;scene<SceneCount;++scene){
        a->director.state.scene=scene;a->director.state.blend=1;
        r.clear();
        for(int k=0;k<(quick?1:10);++k){
            a->director.state.motion=2+k*.016;
            g.build(s,*a,{},0,k*.016,1.f/60,float(w)/h);
            require(!g.lines.empty(),"Empty auto composition");
            r.draw(s,g.lines,1.f/60,1,false);
        }
        require(greenCount(r)>60,"Scene invisible");
        if(!quick)r.png(root/(L"scene"+std::to_wstring(scene)+L".png"));
    }
    s.mode=Curves;
    for(int i=0;i<7;++i){
        s.pattern=i;g.build(s,*a,{},400,1,.01f,1);
        require(g.lines.size()>100 && g.outputPath.size()>100,"Curve");
        for(auto line:g.lines)require(std::isfinite(line.a.x+line.b.y+line.energy),"Nonfinite geometry");
    }
    s.mode=Sweep;
    for(int i=0;i<4;++i){
        s.sweep=i;g.build(s,*a,{},400,1,.01f,1);require(g.lines.size()>500,"Sweep");
    }
    int old=greenCount(r);
    r.draw(s,{},.4f,1,true);require(greenCount(r)==old,"Freeze changed pixels");
    for(int i=0;i<6;++i)r.draw(s,{},.25f,1,false);
    require(greenCount(r)==0,"Persistence did not decay");
    log<<"PASS GPU frames, freeze, decay, resize, UI, "<<SceneCount<<" automatic scenes, 7 generators and 4 sweeps\n";
    if(quick)return;
    s=Settings{};m.panel=true;m.fullscreen=false;m.page=0;m.scroll=0;
    W=1344;H=852;
    l.resize(W,H,1,m);r.resize(W,H,l.pxW,l.pxH);
    a->reset(48000);
    double start=seconds();
    constexpr int frames=200;
    for(int k=0;k<frames;++k){
        a->push(p.data()+(k%120)*400,400,s);
        g.build(s,*a,m.art,400,k*.00833,1.f/120,l.pxW/float(l.pxH));
        r.draw(s,g.lines,1.f/120,l.scale,false,float(l.top));ui.draw(m,*a);
    }
    auto readback=r.pixels();double elapsed=seconds()-start;
    log<<frames<<" frames (1344x852 offscreen, Auto + UI + FFT, includes final readback) in "
       <<elapsed<<" s = "<<frames/elapsed<<" fps; excludes Present\n";
    m.fps=float(frames/elapsed);
    ui.draw(m,*a);r.png(root/L"preview.png");
}
void testExamples(Renderer& r,const Path& root,std::ofstream& log){
    wchar_t exe[32768]={};
    GetModuleFileNameW(nullptr,exe,DWORD(std::size(exe)));
    Path base=Path(exe).parent_path();
    if(base.filename()==L"bin")base=base.parent_path();
    if(!std::filesystem::is_directory(base/L"examples") ||
       !std::filesystem::is_directory(base/L"presets")){
        log<<"SKIP optional package assets in standalone run\n";return;
    }
    int count=0;
    r.resize(720,540,720,540);
    auto a=std::make_unique<Analyzer>();Geometry g;
    for(auto dir:{L"examples",L"presets"}){
        for(auto& entry:std::filesystem::directory_iterator(base/dir)){
            Settings s;Art art;
            if(entry.path().extension()==L".svg"){
                art=loadSvg(r.canvas(),entry.path());s.mode=Svg;
            }else if(entry.path().extension()==L".json")loadPreset(entry.path(),s,art);
            else continue;
            a->reset(48000);r.clear();
            if(s.lockedScene>=0){
                a->director.state.scene=s.lockedScene;a->director.state.folds=s.folds;a->director.locked=true;
            }
            Sample p[800];double position=0;
            for(int k=0;k<18;++k){
                for(int j=0;j<800;++j)p[j]=testTone((k*800+j)/48000.);
                a->push(p,800,s);position+=s.speed/60;
                g.build(s,*a,art,800,position,1.f/60,4.f/3);
                r.draw(s,g.lines,1.f/60,1,false,0,&a->director.state);
            }
            require(greenCount(r)>100,"Packaged example invisible");
            r.png(root/(L"asset-"+entry.path().stem().wstring()+L".png"));++count;
        }
    }
    log<<"PASS "<<count<<" example files opened and rendered\n";
}
void movieFile(Renderer&,const Path&,std::ofstream&);
}
int verify(const Path& root,bool warp,bool movie){
    std::ofstream log(root/L"checks.txt");log<<std::unitbuf;
    if(!movie)testDsp(log);
    Renderer r;r.init(nullptr,warp);
    char adapter[1024]{};
    WideCharToMultiByte(CP_UTF8,0,r.adapter.c_str(),-1,adapter,sizeof(adapter),nullptr,nullptr);
    log<<"Adapter: "<<adapter<<"\n";
    if(movie){movieFile(r,root,log);return 0;}
    testFiles(r,root,log);
    testRender(r,root,log,warp);
    if(!warp){testExamples(r,root,log);testAudio(log);}
    log<<"Done\n";return 0;
}
namespace {
// An original, deterministic four-section stereo study. No audio device or
// song file is used in movie mode. Render the actual Auto path at a fixed dt.
Sample study(double time){
    int bar=int(time/2);
    double t=fmod(time,2.),beat=fmod(time,.5),eighth=fmod(time,.25);
    int section=int(time/6.);
    constexpr double bass[]={65.40639,49,55,43.65353,49,55,65.40639,82.40689,73.416,55,49,65.40639};
    double root=bass[bar%12];
    constexpr double scale[]={1,1.5,2,2.378414,3,2.378414,2,1.5};
    double chord=root*scale[int(t*4)%8];
    float env=float(exp(-eighth*11)*(1-exp(-eighth*150))*(1-exp((eighth-.25)*100)));
    float key=float(exp(-beat*7)*(1-exp(-beat*90))*(1-exp((beat-.5)*90)));
    float pluck=env*(tone(eighth,4*chord)+.23f*tone(eighth,8*chord)+.11f*tone(eighth,12*chord));
    float pad=float(pow(sin(t*pi*.5),.55))*(tone(t,4*root)+.46f*tone(t,6*root)+.33f*tone(t,7.5*root));
    float low=key*(tone(beat,root)+.21f*tone(beat,root*2));
    float kick=float(exp(-beat*23)*sin(6.2831853*(beat*53+.86*(1-exp(-beat*51)))));
    float side=env*(tone(eighth,4.012*chord)+.5f*tone(eighth,6*chord));
    float cymbal=float(exp(-eighth*55))*(tone(eighth,6363)+tone(eighth,7472)+tone(eighth,8421));
    float shimmer=key*(tone(beat,chord*12)+.52f*tone(beat,chord*18)+.24f*tone(beat,chord*24));
    float mid=0,pan=0;
    if(section==0){mid=.20f*pluck+.105f*pad+.035f*low;pan=.028f*side;}
    if(section==1){mid=.37f*low+.23f*kick+.064f*pluck+.018f*cymbal;pan=.014f*side;}
    if(section==2){mid=.145f*shimmer+.051f*cymbal+.058f*pluck+.025f*pad;pan=.029f*side;}
    if(section==3){mid=.087f*pad+.07f*pluck+.032f*kick;pan=.16f*side+.062f*shimmer;}
    float gain=unit(float((24-time)*1.8))*unit(float(time*8));
    return Sample::stereo((mid+pan)*gain,(mid-pan)*gain);
}
void movieFile(Renderer& r,const Path& root,std::ofstream& log){
    constexpr int W=1152,H=768,fps=60,N=48000/fps,frames=24*fps;
    std::ofstream raw(root/L"video.bgra",std::ios::binary),sound(root/L"audio.f32",std::ios::binary);
    if(!raw || !sound)throw std::runtime_error("Cannot create preview streams");
    auto a=std::make_unique<Analyzer>();Geometry g;Settings s;
    s.spectrumTint=true;
    r.resize(W,H,W,H);Sample samples[N];int last=-1;
    for(int i=0;i<frames;++i){
        for(int j=0;j<N;++j){
            auto p=study((i*N+j)/48000.);samples[j]=p;
            sound.write(reinterpret_cast<const char*>(&p.l),sizeof(float));
            sound.write(reinterpret_cast<const char*>(&p.r),sizeof(float));
        }
        a->push(samples,N,s);
        auto& m=a->director.state;
        if(m.scene!=last){
            log<<"Auto at "<<i/double(fps)<<" s: "<<m.scene<<" / "<<m.folds<<" folds\n";last=m.scene;
        }
        g.build(s,*a,{},N,s.speed*i/fps,1.f/fps,float(W)/H);
        r.draw(s,g.lines,1.f/fps,1,false,0,&m);
        auto bytes=r.pixels();
        raw.write(reinterpret_cast<char*>(bytes.data()),bytes.size());
        if(!raw || !sound)throw std::runtime_error("Not enough space for preview");
    }
    log<<"Complete 1152x768 BGRA 60 fps, stereo 48000 Hz f32le\n";
}
}
}
