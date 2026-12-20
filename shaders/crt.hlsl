// All phosphor buffers are single-channel half-float linear energy.
cbuffer Controls : register(b0) {
    float2 size;
    float sigma;
    float decay;
    float2 blurDelta;
    float exposure;
    float bloom;
    float3 tint;
    float tail;
    float scan, grille, bend, vignette;
    float glass, grid, spread, padding;
};
Texture2D phosphor : register(t0);
Texture2D nearGlow : register(t1);
Texture2D farGlow : register(t2);
SamplerState linearClamp : register(s0);
struct Quad {float4 pos:SV_Position;float2 uv:TEXCOORD0;};
Quad screenVS(uint id:SV_VertexID){
    Quad q;q.uv=float2((id<<1)&2,id&2);
    q.pos=float4(q.uv*float2(2,-2)+float2(-1,1),0,1);return q;
}
float fadePS(Quad q):SV_Target{
    float v=phosphor.Sample(linearClamp,q.uv).r;
    // Dim phosphor can keep a longer tail than the high-energy core.
    float k=lerp(decay,sqrt(decay),tail/(1+v*1.5));
    return v<.00015?0:min(14,v)*k;
}
struct Line {float2 a:START;float2 b:END;float energy:POWER;};
struct Stroke {
    float4 pos:SV_Position;
    nointerpolation float2 a:TEXCOORD0;
    nointerpolation float3 d:TEXCOORD1;
    nointerpolation float power:TEXCOORD2;
};
Stroke beamVS(Line l,uint id:SV_VertexID){
    float2 s=float2(1,-1)*.5*min(size.x,size.y);
    float2 a=size*.5+l.a*s,d=(l.b-l.a)*s;
    float len=length(d);
    float2 axis=len<.0001?float2(1,0):d/max(.0001,len);
    float2 normal=float2(-axis.y,axis.x);
    float e=(id&1)?1:0, side=(id&2)?1:-1;
    float2 p=a+d*e+(axis*(2*e-1)+normal*side)*(sigma*3.35+1);
    Stroke o;
    o.pos=float4(p/size*float2(2,-2)+float2(-1,1),0,1);
    o.a=a;o.d=float3(axis,len);
    o.power=l.energy;
    return o;
}
float beamPS(Stroke s):SV_Target{
    float2 p=s.pos.xy-s.a;
    // A longitudinal partition of unity avoids a bright dot at every joint.
    float distanceAlong=dot(p,s.d.xy);
    p-=s.d.xy*distanceAlong;
    float edge=sigma*1.85;
    float weight=smoothstep(-edge,edge,distanceAlong)-
                 smoothstep(-edge,edge,distanceAlong-max(.032,s.d.z));
    return s.power*weight*exp2(-.72134752*dot(p,p)/(sigma*sigma));
}
float blurPS(Quad q):SV_Target{
    float2 uv=q.uv,d=blurDelta;
    float r=.227027*phosphor.Sample(linearClamp,uv).r;
    r+=.316216*(phosphor.Sample(linearClamp,uv+d*1.384615).r+
                phosphor.Sample(linearClamp,uv-d*1.384615).r);
    r+=.070270*(phosphor.Sample(linearClamp,uv+d*3.230769).r+
                phosphor.Sample(linearClamp,uv-d*3.230769).r);
    return r;
}
float gridInk(float2 pixel){
    float pitch=min(size.x,size.y)/10;
    float2 cell=abs(frac(pixel/pitch+.5)-.5)*pitch;
    float2 tick=abs(frac(5*pixel/pitch+.5)-.5)*pitch*.2;
    float2 center=abs(pixel);
    float main=1-smoothstep(.1,1,min(cell.x,cell.y));
    float dotMark=1-smoothstep(.6,1.7,length(cell));
    float crosshair=1-smoothstep(.0,1,min(center.x,center.y));
    float marks=max((1-smoothstep(.0,1,tick.x))*step(center.y,3.0),
                    (1-smoothstep(.0,1,tick.y))*step(center.x,3.0));
    return .06*main+.11*dotMark+.065*crosshair+.13*marks;
}
float4 finishPS(Quad q):SV_Target{
    float2 u=q.uv*2-1;
    float radius=dot(u,u);
    float2 uv=.5+.5*u*(1+bend*.034*radius);
    float inside=saturate(1.0-max(abs(uv.x-.5),abs(uv.y-.5))*2);
    float edge=smoothstep(0,.013,inside);
    float v=phosphor.Sample(linearClamp,uv).r;
    float tight=nearGlow.Sample(linearClamp,uv).r;
    float wide=farGlow.Sample(linearClamp,uv).r;
    float core=v*exposure;
    float halo=exposure*bloom*(tight*.91+wide*1.76);
    float3 radiance=tint*(1.18*core+.86*halo)+.18*core*core/(1+.35*core);
    float3 beam=1-exp(-radiance);
    beam+=tint*.14*sqrt(saturate(halo));
    float scanPower=.93+.07*cos(q.pos.y*2.094395);
    beam*=lerp(1,scanPower,scan);
    beam*=lerp(1,.95+.05*cos(q.pos.x*2.094395+float3(0,2.094395,4.18879)),grille);
    float3 base=float3(.013,.033,.036)+tint*.024*exp(-1.55*radius);
    if(grid>.5)base+=gridInk((uv-.5)*size)*float3(.54,.81,.82);
    float3 final=base+beam*edge;
    float diagonal=abs(u.x*.73+u.y+.97);
    float reflection=.013*exp(-16*diagonal)+.019*exp(-6*dot(u+float2(.62,.85),u+float2(.62,.85)));
    final+=glass*reflection*float3(.58,.92,1);
    final*=1-vignette*.40*smoothstep(.35,1.98,radius);
    return float4(saturate(final),1);
}
