// HydroLab rapids over the Workshop's clipped river mesh. The optical
// constants, two-phase current advection, contact and foam response follow
// M_HydroLabWater.dss. Scene colour transmission replaces the lab's cameras.
// Chart is along/across in metres. The texture layout is column X, row Y.
struct RapidsNoise {
    float hash(float2 p) {
        float3 v=frac(p.xyx*float3(.1031,.1030,.0973));
        v+=dot(v,v.yzx+33.33);
        return frac((v.x+v.y)*v.z);
    }
    float n(float2 p) {
        float2 i=floor(p), f=frac(p); f=f*f*(3.-2.*f);
        return lerp(lerp(hash(i),hash(i+float2(1,0)),f.x),lerp(hash(i+float2(0,1)),hash(i+1),f.x),f.y);
    }
    float fb(float2 p) {return n(p)*.54+n(p*2.08+12)*.26+n(p*4.3)*.13+n(p*9.02)*.07;}
};
RapidsNoise N;
float2 uv=float2(.5+Chart.y*Grid.y,Chart.x*Grid.x+Grid.z);
float4 solved=Texture2DSampleLevel(HydroFlow,HydroFlowSampler,uv,0);
float contact=saturate(solved.z);
float cover=saturate(Texture2DSampleLevel(HydroFroth,HydroFrothSampler,uv,0).r);
float2 current=solved.xy;
float speed=length(current);
float energy=smoothstep(.02,1.45,speed);
float depth=max(0.,Section.x), wet=smoothstep(.0,.09,depth);
// The tide clock is never used to step the hydraulics. It advects only
// sub-grid features. Flow is local, so neighbouring tiles share the phase.
float a=frac(Clock*.83), b=frac(a+.5), blend=abs(2.*a-1.);
float2 p0=Chart-current*(a-.5)/.83;
float2 p1=Chart-current*(b-.5)/.83;
float2 scale=float2(2.2,4.6);
float turb=lerp(N.fb(p0*scale),N.fb(p1*scale),blend);
float lace=lerp(N.fb(p0*float2(9.,16.)+turb*3.8),N.fb(p1*float2(9.,16.)+turb*3.8),blend);
float core=cover*.81+contact*.62+.17*smoothstep(1.03,2.3,speed);
float foam=smoothstep(.94,1.44,core+turb*.81+lace*.59-.165);
foam=saturate(foam+smoothstep(.44,.81,lace)*smoothstep(.035,.5,cover)*.26)*wet;
// Longitudinal phase follows the integral of inverse velocity, shortening
// crests naturally in slow pools. A blocked/still reach stays at rest.
float phase=Motion.y-Clock*.52*smoothstep(.01,.06,speed);
float2 q=float2(phase,Chart.y)+float2(turb*.13,lace*.06);
float2 ripples=float2(N.fb(q*float2(3.7,6.3)+turb),N.fb(q*float2(5.8,9.1)+lace+8.1))-.5;
float2 facets=(ripples*(.34+.35*energy)+float2(turb-.5,lace-.5)*.29)*wet;
WaveNormal=normalize(float3(-facets,1.));
float ci=max(.001,saturate(abs(Eye.z+facets.x*.51)));
float ct=sqrt(saturate(1.-(1.-ci*ci)/(1.333*1.333)));
float2 rs=float2(ci-1.333*ct,ct-1.333*ci)/float2(ci+1.333*ct,ct+1.333*ci);
float fresnel=.5*dot(rs,rs);
float3 deep=float3(.004,.090,.093);
float3 absorb=float3(1.44,.59,.56);
float3 pass=exp(-absorb*depth/max(.3,ct));
float3 water=lerp(deep,float3(.063,.225,.169),pass*.56);
float3 sky=lerp(float3(.050,.142,.173),float3(.235,.412,.487),smoothstep(.22,.85,turb));
float3 col=lerp(water,sky,saturate(.06+.91*fresnel));
float3 white=float3(.69,.88,.91)*(.46+lace*.9);
Coverage=saturate(lerp(.16+.60*(1.-pass.g)+.25*fresnel,.95,foam))*wet;
SurfaceRoughness=lerp(.16+.084*turb,.58,foam);
Glow=lerp(col*(.45+.24*fresnel),white*.16,foam);
// Adjoining DCS and HydroLab tiles share the same optical boundary
// conditions as well as the same pinned reference height at a junction.
float join=smoothstep(0.,1.,Motion.x);
float3 sharedWater=float3(.025,.112,.119);
Coverage=lerp(.56*wet,Coverage,join);
Glow=lerp(sharedWater*.32,Glow,join);
SurfaceRoughness=lerp(.23,SurfaceRoughness,join);
WaveNormal=normalize(lerp(float3(0,0,1),WaveNormal,join));
return lerp(sharedWater,lerp(col,white,foam),join);
