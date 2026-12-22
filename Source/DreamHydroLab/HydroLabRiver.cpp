#include "HydroLabRiver.h"
#include "Async/ParallelFor.h"
// Creek, riparian vegetation and plunge studies adapted from WateryJS (MIT).
// Coordinates here are metres: the camera looks upstream along +X.
#include "HydroWaterfall.h"
#include "HydroRiverFlow.h"

namespace LabRiver
{
using Vec = FVector;
using Col = FLinearColor;
constexpr float Turn = 6.283185307f;

static float Sat(float X) { return FMath::Clamp(X, 0.f, 1.f); }
static float Ramp(float A, float B, float X)
{
    float U = Sat((X-A)/(B-A));
    return U*U*(3.f-2.f*U);
}
static float Bell(float X) { return FMath::Exp(-X*X); }
static float Lattice(int X, int Y)
{
    uint32 V = uint32(X)*0x8da6b343u + uint32(Y)*0xd8163841u + 6138u;
    V ^= V>>16;
    V *= 0x7feb352du;
    V ^= V>>15;
    V *= 0x846ca68bu;
    V ^= V>>16;
    return float(V>>8)*(1.f/16777216.f);
}
static float Grain(float X, float Y)
{
    int I=FMath::FloorToInt32(X), J=FMath::FloorToInt32(Y);
    float U=Ramp(0.f,1.f,X-I), V=Ramp(0.f,1.f,Y-J);
    return FMath::Lerp(FMath::Lerp(Lattice(I,J),Lattice(I+1,J),U),
                       FMath::Lerp(Lattice(I,J+1),Lattice(I+1,J+1),U),V);
}
static float Ridge(float X, float Y)
{
    return .56f*Grain(X,Y)+.29f*Grain(-2.2f*Y,2.4f*X)+.15f*Grain(6.2f*X-2.f*Y,2.f*X+6.2f*Y);
}
static Col Tint(Col C, float F, float A=1.f) { return Col(C.R*F,C.G*F,C.B*F,A); }
static Vec Axis(float R) { return Vec(FMath::Cos(R),FMath::Sin(R),0); }
static Vec Up(double H) { return Vec(0,0,H); }
static void Join(FHydroLabMesh& M, int I, int Step)
{
    M.Quad(I-Step-1,I-Step,I,I-1);
}

// +X is upstream in the study and downstream in the local DreamHydro chart.
static constexpr double SillX = 3.24;
static const FHydroWaterfall& Spillway()
{
    static const FHydroWaterfall Model(8.32,2.37,0.,1.7);
    return Model;
}
static Vec WorldPoint(Vec P)
{
    return Vec(SillX-P.X,P.Y,P.Z);
}

inline FHydroWaterfallSample Landing(float Y,float Time)
{
    const FHydroWaterfall& Fall=Spillway();
    FHydroWaterfallSample Hit=Fall.Impact(Fall.LipAt(Y),Time);
    Hit.Position=WorldPoint(Hit.Position);
    Hit.Velocity.X=-Hit.Velocity.X;
    return Hit;
}

// One placement record feeds the bank mesh and the common along/right chart.
struct FStoneSite
{
    Vec P;
    Vec Extent;
    int Sides;
    float Moss;
    float Radius;
};
static const FStoneSite MainStones[]={
    {Vec(-2.15,1.32,-.18),Vec(.9,.82,.60),45,.67f,.76f},
    {Vec(-.46,-1.48,-.07),Vec(.92,.78,.72),45,.22f,.81f},
    {Vec(2.54,1.49,-.11),Vec(1.36,1.08,.87),42,.47f,1.07f},
    {Vec(4.9,-1.12,-.22),Vec(1.14,.92,.69),38,.59f,.89f},
    {Vec(7.05,.16,-.12),Vec(.89,.75,.55),32,.42f,.70f},
    {Vec(10.2,-1.18,-.09),Vec(1.,.78,.64),26,.37f,.84f}
};

inline TArray<FHydroRiverStone> RapidsStones()
{
    TArray<FHydroRiverStone> Result;
    Result.Reserve(UE_ARRAY_COUNT(MainStones));
    for(const FStoneSite& Site:MainStones)
    {
        FHydroRiverStone& Stone=Result.AddDefaulted_GetRef();
        Stone.S=float(-Site.P.X);
        Stone.Y=float(Site.P.Y);
        Stone.Radius=Site.Radius;
    }
    return Result;
}

struct FReach
{
    FHydroLabMesh& M;
    FRandomStream Random;
    bool Lake, Falls;
    int FloorStart=0;
    static constexpr int NX=292, NY=208;
    explicit FReach(int Scene, FHydroLabMesh& Mesh) : M(Mesh), Random(6138+Scene), Lake(Scene==0), Falls(Scene==2) {}
    float Pick(float Lo=0.f,float Hi=1.f) { return Random.FRandRange(Lo,Hi); }

    float Edge(float X, float Side) const
    {
        float W = Lake ? (Side>0 ? 4.3f+1.1f*FMath::Sin(.48f*X-.3f) : 6.6f+.85f*FMath::Cos(.63f*X))
                       : (Falls ? 4.52f-.85f*Bell((X+2.f)/2.35f) : 3.45f+Side*.53f*FMath::Sin(.99f*X));
        return W + .85f*(Ridge(X*.62f,Side*29.f)-.5f);
    }
    float Bed(float X, float Y) const
    {
        float S=FMath::Abs(Y)-Edge(X,Y>0?1.f:-1.f);
        float R=Ridge(.82f*X,.94f*Y)-.5f;
        float Gravel=.245f*R+.08f*(Grain(4.f*X,4.f*Y)-.5f);
        float Channel=FMath::Abs(Y)-3.2f;
        if(Lake)
        {
            S=FMath::Max(S,FMath::Abs(X)-17.2f+1.75f*R);
            return -.83f+.76f*Ramp(-3.25f,.04f,S)+.89f*Ramp(-.59f,1.8f,S)
                +(.34f+R)*Ramp(1.3f,6.7f,S)+Gravel;
        }
        float H= -.68f+.61f*Ramp(-3.f,.05f,S)+1.27f*Ramp(-.51f,1.77f,S)
            +(1.5f+1.9f*R)*Ramp(.68f,6.f,S)+Gravel +.22f*Bell((X+1.5f)*.9f)*Bell((Y-1.7f)*.95f);
        if(Falls)
        {
            float Shelf=Ramp(3.06f,3.59f,X+.195f*R);
            H+=2.29f*Shelf+.56f*Ramp(.35f,1.3f,Channel)*Ramp(.6f,3.f,X);
            H=FMath::Lerp(H,FMath::Max(H,2.02f+.14f*R),Shelf*Bell((X-3.7f)/1.85f));
        }
        return H+(1.32f+R)*Ramp(14.f,19.f,FMath::Abs(X));
    }
    float Sunfleck(float X,float Y) const
    {
        return Ramp(.34f,.71f, .64f*Ridge(.77f*X+.32f*Y,.63f*Y)+.36f*Ridge(3.f*X,3.f*Y)
            +.09f*FMath::Sin(3.3f*X-Y*1.32f));
    }
    Col Mist(Vec P, Col C) const
    {
        float D=FMath::Sqrt(float(P.X*P.X+P.Y*P.Y));
        float U=Ramp(4.f,27.f,D);
        return FMath::Lerp(C,Lake ? Col(.41f,.156f,.272f) : Col(.39f,.56f,.60f), U*U*.85f);
    }
    void Floor()
    {
        // Concentrate samples around both waterlines, keeping a coarse outer apron.
        FloorStart=M.P.Num();
        float Heights[NY+1]={};
        for(int I=0;I<=NX;++I)
        {
            float X=I*.105f-10.f;
            if(X<-6.f) X-=.97f*(X+6.f)*(X+6.f);
            if(X>17.f) X+=.28f*(X-17.f)*(X-17.f);
            float Last=0;
            for(int J=0;J<=NY;++J)
            {
                float Y=(J-NY/2)*(Lake?.092f:.071f);
                float Outer=FMath::Max(0.f,FMath::Abs(Y)-(Lake?7.f:5.3f));
                Y+=(Y>0.f?1.f:-1.f)*2.5f*Outer*Outer;
                float H=Bed(X,Y), B=Ramp(.02f,.74f,H);
                Vec P(X,Y,H);
                float G=Ridge(X*4.f,Y*4.f);
                float Dot=Sat(.27f+3.9f*((H-Last)*.45f+(Heights[J]-H)*.7f));
                Last=H;
                Heights[J]=H;
                float Wet=.51f+.49f*Ramp(.015f,.165f,FMath::Abs(H));
                Col C;
                if (H<-.09f) C=FMath::Lerp(Col(.145f,.122f,.086f),Col(.54f,.45f,.315f),G)*(.65f+.75f*Sunfleck(X,Y));
                else if(Lake)
                {
                    Col Shade=FMath::Lerp(Col(.162f,.059f,.078f),Col(.056f,.013f,.041f),B);
                    C=(Shade+Col(.37f,.108f,.062f)*Ramp(.24f,.97f,Dot))*(.44f+1.2f*G);
                }
                else C=FMath::Lerp(Col(.45f,.32f,.181f),Col(.122f,.124f,.045f),B)*
                    ((.24f+.79f*Sunfleck(X,Y))*(.51f+1.28f*Dot)*(.38f+G));
                int K=M.V(P,Tint(Mist(P,C),Wet));
                if(I&&J) Join(M,K,NY+1);
            }
        }
    }

    // Bake the contact penumbra on the same stretched grid used for the bed.
    void Occlude(Vec P,float R)
    {
        if(R<.075f||P.X<-7||P.X>17) return;
        const int I0=FMath::Max(0,FMath::FloorToInt32((P.X+10.-1.87*R)/.105));
        const int I1=FMath::Min(NX,FMath::CeilToInt32((P.X+10.+1.87*R)/.105));
        const int J0=FMath::Max(0,NY/2+FMath::FloorToInt32((P.Y-1.87*R)/(Lake?.092:.071))-12);
        const int J1=FMath::Min(NY,NY/2+FMath::CeilToInt32((P.Y+1.87*R)/(Lake?.092:.071))+12);
        for(int I=I0;I<=I1;++I) for(int J=J0;J<=J1;++J)
        {
            const int Id=FloorStart+I*(NY+1)+J;
            Vec Offset=(M.P[Id]*.01-P)/R;
            Offset.X+=.27;
            Offset.Y-=.23;
            float Shade=Ramp(1.59f,.44f,float(Offset.SizeSquared()));
            Col& Dye=M.Colors[Id];
            Dye=Tint(Dye,1.f-.76f*Shade);
        }
    }
    // Distorted ellipsoids with flat cleavage planes, lichen, a wet collar and baked skylight.
    void Stone(Vec P, Vec Radius, int Sides, float Moss)
    {
        const float Angle=Pick(0,Turn), Salt=Pick(0,217), Tilt=Pick(-.28f,.25f);
        Vec A=Axis(Angle), B=Axis(Angle+Turn*.25f);
        float Warmth=Pick(-1,1), Tone=Pick(.56f,1.16f);
        Occlude(P,float(Radius.X));
        int Rows=Sides/2;
        for(int I=0;I<=Rows;++I)
        {
            float Elev=Turn*(.5f*I/Rows-.25f);
            float L=FMath::Cos(Elev), Z=FMath::Sin(Elev);
            for(int J=0;J<=Sides;++J)
            {
                float Phi=Turn*J/Sides;
                float X=FMath::Cos(Phi)*L, Y=FMath::Sin(Phi)*L;
                float S=Ridge(X*1.71f+Salt+.8f*Z,Y*1.63f+.63f*Z);
                float R=.963f+.286f*(S-.5f);
                float Cap=FMath::Max(0.f,X*.4f+Z*.91f-.68f);
                float Cleave=FMath::Max(0.f,-X*.53f+Y*.81f+Z*.21f-.74f);
                float Front=FMath::Max(0.f,.18f*X-.81f*Y+.47f*Z-.74f);
                float U=X-.31f*Cap+.49f*Cleave-.15f*Front;
                float V2=Y-.74f*Cleave+.72f*Front;
                float W=Z+.03f+Tilt*Y-.72f*Cap-.2f*Cleave-.39f*Front;
                Vec Q=P+(A*(U*Radius.X)+B*(V2*Radius.Y)+Up(Radius.Z*W))*R;
                Vec Face(X,Y,Z+Tilt*Y);
                if(Cap>0.f) Face=FMath::Lerp(Face,Vec(.4,0,.91),.72);
                if(Cleave>0.f) Face=FMath::Lerp(Face,Vec(-.53,.81,.21),.72);
                if(Front>0.f) Face=FMath::Lerp(Face,Vec(.18,-.81,.47),.68);
                Vec N=(A*Face.X+B*Face.Y+Up(Face.Z)).GetSafeNormal();
                float Diff=Sat(float(N.X*.39f-N.Y*.55f+.68f*N.Z)+.29f*(S-.5f));
                float V=Ridge(float(Q.X*5.3+Q.Z*7.3),float(Q.Y*6.3+Q.Z*1.4));
                Col C;
                if(Lake)
                {
                    float Rim=Ramp(.16f,.98f,float(N.X-.23f*N.Y+.27f*N.Z));
                    C=Col(.048f,.019f,.062f)+Col(.118f,.057f,.105f)*Diff+Col(.71f,.217f,.139f)*Rim;
                }
                else
                {
                    float Dapple=Sunfleck(float(Q.X),float(Q.Y));
                    Col Bare(.38f+.07f*Warmth,.297f+.035f*Warmth,.209f-.052f*Warmth);
                    Col Lichen=FMath::Lerp(Col(.019f,.032f,.008f),Col(.339f,.358f,.044f),.56f*S+.44f*V);
                    float Cover=Ramp(.605f,.706f,Moss+.23f*S+.55f*V+.37f*Z-.47f)*Ramp(.035f,.16f,float(Q.Z));
                    float Vein=FMath::Abs(float(.37*U+.29*V2+.63*W)+.14f*(S-.5f)-.12f);
                    float Layer=Ramp(.011f,.043f,Vein);
                    Bare=Tint(Bare,(.41f+.59f*Layer)*(.83f+.38f*V));
                    float Shafts=.51f+.49f*Ramp(.17f,.74f,Grain(float(4.1*Q.X+2.9*Q.Y),float(1.28*Q.Y-Q.Z*3.3)));
                    C=FMath::Lerp(Bare,Lichen,Cover)*(.062f+Diff*(.42f+1.61f*Dapple*Shafts))+
                      Col(.014f,.023f,.039f)*(.46f+.65f*Z);
                }
                float Wet=.45f+.55f*Ramp(.015f,.158f,FMath::Abs(float(Q.Z)));
                C=Tint(C,(.58f+.74f*V)*Tone*Wet*(.36f+.64f*Ramp(-1.f,.1f,Z)));
                int K=M.V(Q,Mist(Q,C));
                if(I&&J) Join(M,K,Sides+1);
            }
        }
    }
    // A solid, dark overhang is visible wherever the free sheet tears.
    void BuildOverhang()
    {
        constexpr int N=186;
        for(int J=0;J<=N;++J)
        {
            float Y=8.32f*(float(J)/N-.5f);
            Vec Rim=WorldPoint(Spillway().LipAt(Y).Position);
            for(int I=0;I<12;++I)
            {
                float T=I/10.f;
                float G=Ridge(Y*2.0f+T,T*3.7f);
                Vec Q=Rim+Vec(.031+.26*T+.21*(G-.52)*T,0,-T*(Rim.Z+.28));
                if(I==11) Q=Rim+Vec(.94,0,-.28);
                else if(I==10) Q=Rim+Vec(.91,0,-Rim.Z-.2);
                Col C=Tint(Col(.067f,.077f,.069f),(.36f+G)*(.58f+.61f*Ramp(.37f,0.f,T)));
                int K=M.V(Q,C);
                if(I&&J) Join(M,K,12);
            }
        }
        for(int I=0;I<40;++I)
        {
            float Y=8.32f*(I/39.f-.5f);
            float Z=2.09f-.18f*Grain(Y,71);
            int K=M.V(WorldPoint(Spillway().LipAt(Y).Position)+Vec(.031,0,0),Col(.157f,.148f,.085f));
            M.V(Vec(SillX+.94,Y,Z),Col(.093f,.11f,.065f));
            if(I) Join(M,K+1,2);
        }
    }
    void Stones()
    {
        if (!Lake&&!Falls)
        {
            for(const FStoneSite& Site:MainStones) Stone(Site.P,Site.Extent,Site.Sides,Site.Moss);
        }
        if(Falls)
        {
            BuildOverhang();
            Stone(Vec(-1.3,-2.55,-.13),Vec(.86,.69,.56),40,.39f);
            for(int Sign : {-1,1})
                for(int I=0;I<6;++I)
                    Stone(Vec(2.65+I*.35,Sign*(4.79+.13*I),.26+.35*I),Vec(1.55,1.13,1.55),24,.47f);
        }
        for(int I=0;I<207;++I)
        {
            float X=Pick(-8,17), Side=Pick()>.5f?1.f:-1.f;
            float Y=Side*(Edge(X,Side)+Pick(-.21f,2.4f));
            float H=Bed(X,Y);
            float R=Pick(.16f,.92f)*(Lake?.64f:1.f);
            Stone(Vec(X,Y,H-.09f*R), Vec(R,R*Pick(.69f,1.14f),R*Pick(.54f,1.08f)),X<8?17:11,Pick(.29f,.62f));
        }
        for(int I=0;I<1080;++I)
        {
            float X=Pick(-7,9), Side=Pick()>.5f?1.f:-1.f;
            float Y=I%2?Side*(Edge(X,Side)+Pick(-1.25f,.65f)):Pick(-3.5f,3.5f);
            float H=Bed(X,Y);
            if(Falls&&X>2.9f) continue;
            float R=Pick(.032f,.158f);
            if(H<-.22f) R*=1.26f;
            Stone(Vec(X,Y,H),Vec(R,.73f*R,.53f*R),7,0);
        }
    }

    void Trunk(Vec P,Vec Q,float R,Col C)
    {
        for(int J=0;J<=7;++J)
        {
            Vec Radial=Axis(Turn*J/7.f)*R;
            float L=.5f+.49f*FMath::Cos(Turn*J/7.f+1.03f);
            M.V(P+Radial,Tint(C,.24f+.42f*L));
            int K=M.V(Q+Radial*.53,Tint(C,.72f+.81f*L));
            if(J) Join(M,K,2);
        }
    }
    void Woods()
    {
        // Closed horizon rings. Compress the tree line on the solar azimuth.
        for(int Layer=0;Layer<3;++Layer)
        {
            float D=Layer*15.f+24.f;
            Col Fog = Lake ? Col(.91f,.369f,.383f) : Col(.604f,.762f,.81f);
            Col Ink = Lake ? Col(.125f,.035f,.105f) : Col(.061f,.134f,.121f);
            int Previous=0;
            for(int I=0;I<=244;++I)
            {
                float Angle=Turn*I/244.f;
                Vec Radial=Axis(Angle), Side=Axis(Angle+Turn*.25f);
                Vec P=Radial*D;
                float Gap=Lake ? Ramp(1.f,.83f,float(Radial.X-.24*Radial.Y)*.973f)
                               : Ramp(1.f,.89f,float(Radial.X));
                float Haze=.08f+Layer*.225f+.15f*(1.f-Gap);
                Col Top=FMath::Lerp(Ink,Fog,Haze);
                Col Base=FMath::Lerp(Ink,Fog,Haze+.17f);
                float H=(Falls?1.78f:0.f)+D*(.01f+(.035f+.095f*Gap)*Ridge(float(3*Radial.X+Layer),float(3*Radial.Y)));
                M.V(P-Up(1),Base);
                int K=M.V(P+Up(H),Top);
                if(I) M.Quad(Previous-1,Previous,K,K-1);
                Previous=K;
                if(I==244) continue;
                float Height=D*(Lake?.17f:.27f)*(.41f+.77f*Gap)*Pick(.46f,1.12f);
                P+=Up(H-.11f*Height)-Radial*.12;
                // Each copse has a different aspect ratio and an unbroken shaded base.
                float W=Height*Pick(.105f,.226f);
                bool Pine=Pick()<.54f;
                if (!Pine) W*=1.72f;
                for(int J=0;J<=18;++J)
                {
                    float T=J/18.f;
                    float Width=Pine ? (1.f-T)*(J%2?.59f:1.f) : FMath::Sqrt(1.f-T*T);
                    Vec C=P+Up(T*Height);
                    Col Shade=Tint(FMath::Lerp(Base,Top,Ramp(0.f,1.f,T)),1.f,0);
                    M.V(C-Side*(W*Width*Pick(.76f,1.14f)),Shade);
                    int Id=M.V(C+Side*(W*Width*Pick(.74f,1.13f)),Shade);
                    if(J) Join(M,Id,2);
                }
                // Crown lobes break up the edge of the broad leaf canopy.
                if(!Pine)
                    for(int J=0;J<5;++J)
                    {
                        float A=Turn*(.5f*J/4.f);
                        Vec C=P+Side*(.84*W*FMath::Cos(A))+Up((.18+.75*FMath::Sin(A))*Height);
                        float R=W*Pick(.18f,.38f);
                        int Hub=M.V(C,Tint(Top,1,0));
                        for(int L=0;L<=10;++L)
                        {
                            float B=Turn*L/10.f;
                            int Id=M.V(C+Side*(R*FMath::Cos(B))+Up(R*FMath::Sin(B)),Tint(Top,1,0));
                            if(L) M.Tri(Hub,Id-1,Id);
                        }
                    }
            }
        }
        if(Lake) return;
        for(int I=0;I<83;++I)
        {
            float X=Pick(-6,17), Side=Pick()>.5f?1.f:-1.f;
            float Y=Side*Pick(6.1f,14.f), H=Pick(5.2f,12.8f);
            Vec P(X,Y,Bed(X,Y)-.5), Q=P+Vec(Pick(-1,1),Pick(-1,1),H);
            Trunk(P,Q,Pick(.17f,.54f),Mist(P,Col(.068f,.058f,.041f)));
            float W=Pick(1.1f,2.74f);
            // Tiers of irregular drooping sprays around a narrow trunk. Gaps between
            // the boughs admit the cool haze and break up the conical silhouette.
            for(int J=0;J<7;++J)
            {
                float Scale=W*(1.f-.115f*J);
                Vec C=Q-Up(H*(.49-.073*J));
                for(int L=0;L<9;++L)
                {
                    float A=Turn*(L*.1111f+.03f*J+Pick(-.032f,.032f));
                    Vec D=Axis(A)*Scale*Pick(.64f,1.29f), B=Axis(A+Turn*.25f)*Scale;
                    float Drop=Pick(.2f,.51f)*Scale;
                    Col Tip=Mist(C,Tint(Col(.072f,.114f,.037f),Pick(.34f,1.46f)));
                    for(int N=0;N<=4;++N)
                    {
                        float T=N*.25f;
                        float Span=(.21f+.21f*FMath::Sin(T*Turn*.5f))*(1.f-T*T);
                        Vec R=C+D*T-Up(T*Drop)+Up(.13*Scale*FMath::Sin(T*Turn));
                        M.V(R-B*Span,Tint(Tip,.47f+.49f*T));
                        int K=M.V(R+B*Span-Up(Span*.26),Tint(Tip,.33f+.74f*T));
                        if(N) Join(M,K,2);
                    }
                }
            }
        }
    }
    void Sedge(Vec P,float H,bool Bloom)
    {
        for(int I=0;I<13;++I)
        {
            float A=Pick(0,Turn), W=Pick(.008f,.042f)*H, Length=Pick(.48f,1.14f)*H;
            Vec D=Axis(A), B=Axis(A+Turn*.25f)*W;
            float Lean=Pick(.07f,.68f);
            Col C=Lake?Col(.114f,.058f,.075f):FMath::Lerp(Col(.022f,.053f,.01f),Col(.25f,.327f,.023f),Pick());
            for(int J=0;J<=4;++J)
            {
                float T=J*.25f;
                Vec Q=P+D*(H*.05+Lean*T*T*Length)+Up(Length*T*(1.33-.37*T-.76*Lean*T*T));
                M.V(Q-B*(1.f-T*T),Tint(C,.065f+.66f*T));
                int K=M.V(Q+B*(1.f-T*T),Tint(C,.17f+1.14f*T));
                if(J) Join(M,K,2);
            }
        }
        if(!Bloom) return;
        for(int I=0;I<3;++I)
        {
            Vec Q=P+Axis(Turn*I/3.f)*(.2*H)+Up(Pick(.91f,1.2f)*H);
            Trunk(P,Q,.008f*H,Col(.133f,.193f,.02f));
            for(int J=0;J<7;++J)
            {
                float A=Turn*J/7.f;
                Vec D=Axis(A)*H, B=Axis(A+Turn*.25f)*(.035*H);
                Vec End=Q+D*(J%2?.071:.039)+Up((J%2?-.046:.084)*H);
                for(int L=0;L<=5;++L)
                {
                    float T=.2f*L;
                    float Arc=FMath::Sin(.5f*Turn*T);
                    Vec Mid=FMath::Lerp(Q,End,double(T))+Up(H*Arc*(J%2?.046:.011))+D*(.012*Arc);
                    Vec Petal=B*Arc*.77f;
                    Col Gold=FMath::Lerp(Col(.62f,.146f,.008f),Col(.99f,.685f,.062f),T);
                    M.V(Mid-Petal,Tint(Gold,.75f+.23f*Arc));
                    int K=M.V(Mid+Petal+Up(Arc*.008*H),Tint(Gold,1.09f));
                    if(L) Join(M,K,2);
                }
            }
        }
    }
    void Fern(Vec P,float Size)
    {
        for(int I=0;I<8;++I)
        {
            float A=Turn*(I+Pick(-.37f,.37f))/8.f, H=Pick(.49f,1.13f)*Size;
            Vec D=Axis(A), B=Axis(A+Turn*.25f);
            float Reach=Pick(.34f,1.f)*Size;
            Col C=FMath::Lerp(Col(.038f,.092f,.014f),Col(.216f,.328f,.045f),Pick());
            int Prev=0;
            for(int J=0;J<=10;++J)
            {
                float T=J*.1f;
                Vec Q=P+D*(T*Reach)+Up(T*H*(1.8-1.29*T));
                int K=M.V(Q-B*.01,Tint(C,.18f+T*.96f));
                M.V(Q+B*.01,Tint(C,.24f+T*.79f));
                if(J) M.Quad(Prev,Prev+1,K+1,K);
                Prev=K;
                if(J<2) continue;
                for(int Sign : {-1,1})
                {
                    float L=FMath::Sin(.48f*Turn*T)*Size;
                    Vec End=Q+(B*(Sign*.139)+D*.145)*L+Up(.045*L);
                    int Id=M.V(Q,Tint(C,.24f+.47f*T));
                    M.V((Q+End)*.5-D*(.041*L),Tint(C,.68f+T*.52f));
                    M.V(End,Tint(C,Pick(.88f,1.49f)));
                    M.V((Q+End)*.5+D*(.028*L)+Up(.018*L),Tint(C,.71f));
                    M.Quad(Id,Id+1,Id+2,Id+3);
                }
            }
        }
    }
    void Banks()
    {
        for(int I=0;I<(Lake?176:161);++I)
        {
            float X=Pick(-7,16), Sign=Pick()>.5f?1.f:-1.f;
            float Y=Sign*(Edge(X,Sign)+Pick(-.073f,Lake?.64f:1.57f));
            float Z=Bed(X,Y);
            if(!Lake&&I<61) Fern(Vec(X,Y,Z-.066),Pick(.91f,1.78f));
            else Sedge(Vec(X,Y,Z-.077),Pick(.35f,Lake?.97f:1.37f),!Lake&&I%7==0);
        }
        if(!Lake)
        {
            float Right=Falls?3.07f:2.69f;
            Sedge(Vec(-1.25,Right,Bed(-1.25f,Right)-.127),1.45f,true);
            Fern(Vec(.7,-3.85,Bed(.7f,-3.85f)-.088),1.58f);
            Fern(Vec(2.5,4.54,Bed(2.5f,4.54f)-.088),1.66f);
        }
    }
};

static void Pads(float Time,FHydroLabMesh& M)
{
    FRandomStream RNG(9832);
    for(int I=0;I<42;++I)
    {
        int Group=I/14;
        float X=RNG.FRandRange(-1.26f,1.26f)+(Group==0?-.31f:Group==1?4.91f:8.15f);
        float Y=RNG.FRandRange(-.66f,.66f)+(Group==0?-3.41f:Group==1?3.38f:-4.11f);
        float A=RNG.FRand()*Turn, R=RNG.FRandRange(.118f,.293f);
        float Phase=Time*1.87f+.71f*X+1.42f*Y;
        Vec P(X,Y,.022+.012*FMath::Sin(Phase)+I*.00016);
        Col Leaf=FMath::Lerp(Col(.042f,.069f,.037f),Col(.13f,.173f,.078f),RNG.FRand());
        int Hub=M.V(P,Tint(Leaf,.35f));
        for(int J=0;J<=24;++J)
        {
            float Angle=A+(Turn-.43f)*J/24.f;
            Vec D=Axis(Angle)*R*(1.f+.041f*FMath::Sin(Angle*5.f));
            Vec Edge=P+D+Up(.012+.008*FMath::Sin(Phase+Angle)+.006*FMath::Sin(Angle*8.f));
            float Catch=Sat(float(D.X/R));
            int K=M.V(FMath::Lerp(P,Edge,.89),Tint(Leaf,.82f+.33f*Catch));
            M.V(Edge,Leaf+Col(.289f,.109f,.102f)*Catch);
            if(J) {M.Tri(Hub,K-2,K); M.Quad(K-2,K-1,K+1,K);}
        }
        if(I%6) continue;
        for(int Petal=0;Petal<18;Petal++)
        {
            float Angle=Turn*Petal/9.f+A+.31f*(Petal/9);
            Vec D=Axis(Angle)*(Petal<9?.141:.093), B=Axis(Angle+.25f*Turn)*.04;
            Vec Tip=P+D+Up(Petal<9?.093:.148);
            int J=M.V(P+Up(.031),Col(1.f,.53f,.083f));
            M.V(P+D*.63+B+Up(.054),Col(.926f,.569f,.623f));
            M.V(Tip,Col(.981f,.757f,.801f));
            M.V(P+D*.63-B+Up(.054),Col(.755f,.39f,.514f));
            M.Quad(J,J+1,J+2,J+3);
        }
    }
}

// Rendering and re-entry use the same analytic trajectory. Every launch starts
// 34 mm above the receiving plane; duration includes the final descending arc.
static constexpr int SprayCount=1120;
struct FDrop
{
    static constexpr float Lift=.034f, Gravity=9.81f;
    float Upward, Duration, Age;
    Vec Origin, Velocity;
    float Radius, Energy;

    FDrop(int Index,float Time)
    {
        Upward=.75f+2.37f*Lattice(Index,5);
        Duration=(Upward+sqrtf(Upward*Upward+2.f*Gravity*Lift))/Gravity;
        Age=FMath::Fmod(Time+Lattice(Index,1),Duration);
    }

    bool Launch(int Index,float Birth)
    {
        const float Y=(Lattice(Index,17)-.5f)*7.87f;
        const auto Hit=Landing(Y,Birth);
        Energy=Sat(float(Hit.Energy)*.095f);
        if(Energy<.023f) return false;
        Origin=Hit.Position;
        Velocity=Vec((-.38f-1.51f*Lattice(Index,7))*(.64f+.36f*Energy),1.38f*(Lattice(Index,21)-.5f),Upward);
        Radius=(.0031f+.0132f*Lattice(Index,41))*(.61f+.39f*Energy);
        return true;
    }

    Vec At(float Elapsed) const
    {
        return Origin+Velocity*Elapsed+Up(Lift-.5f*Gravity*Elapsed*Elapsed);
    }
};

static void CollectReturns(float Time,float Dt,TArray<FVector4f>& Returns)
{
    // Dt is at most 80 ms, less than the shortest ballistic flight (189 ms).
    // An age wrap marks exactly one impact from the preceding launch.
    for(int J=0;J<SprayCount;++J)
    {
        FDrop Drop(J,Time);
        if(Drop.Age>=Dt || !Drop.Launch(J,Time-Drop.Age-Drop.Duration)) continue;
        const Vec Hit=Drop.At(Drop.Duration);
        Returns.Emplace(float(Hit.X),float(Hit.Y),FDrop::Gravity*Drop.Duration-Drop.Upward,Drop.Radius);
    }
}

static void Curtain(float Time,FHydroLabMesh& M)
{
    constexpr int Across=296, Flight=61, Approach=17;
    const FHydroWaterfall& Fall=Spillway();
    struct FLane { FHydroWaterfallLip Lip; double Age; };
    TArray<FLane> Lanes;
    Lanes.SetNum(Across+1);
    for(int J=0;J<=Across;++J)
    {
        FLane& Lane=Lanes[J];
        Lane.Lip=Fall.LipAt(Fall.GetWidth()*(double(J)/Across-.5));
        Lane.Age=Fall.Impact(Lane.Lip,Time).Age;
    }
    // Draw upstream first. The final row enters the pool so the moving seam stays sealed.
    // Partition sheet samples by row. Build topology after the join so adjacent
    // columns can still tear without concurrent appends to the index buffer.
    constexpr int Pitch=Across+1, Rows=Approach+Flight+2;
    const int Start=M.P.Num();
    M.P.AddUninitialized(Rows*Pitch);
    M.Tex.AddUninitialized(Rows*Pitch);
    M.Colors.AddUninitialized(Rows*Pitch);
    ParallelFor(Rows,[&](int Row)
    {
        const int I=Row-Approach;
        const double D=-double(I)/Approach;
        const double Distance=1.8*D+10.6*D*D*D*D*D;
        const float F=Sat(float(I)/Flight);
        for(int J=0;J<=Across;++J)
        {
            const FLane& Lane=Lanes[J];
            const float Y=float(Lane.Lip.Position.Y);
            FHydroWaterfallSample P=I<0 ? Fall.Approach(Lane.Lip,Time,Distance) :
                Fall.Sheet(Lane.Lip,Time,Lane.Age,F);
            if(I>Flight) P.Position+=P.Velocity*.035;
            const float Age=I<0 ? float(-Distance/1.27) : float(P.Age);
            const float Birth=Time-Age;
            const float Rope=Grain(Y*9.7f+Age*.69f,3.43f*Birth);
            const float Silk=Grain(32.f*Y+1.56f*Rope,9.68f*Birth+.85f*Rope);
            const float Fine=Grain(53.25f*Y+Silk,18.2f*Birth);
            const float Air=Sat(float(P.Air)+(.26f*(Rope-.5f)+.35f*(Silk-.5f)+.22f*(Fine-.5f))*Ramp(.02f,.33f,F));
            const float Thin=1.f-Ramp(.005f,.032f,float(P.Thickness));
            const float Coverage=Sat(float(P.Coverage)*Ramp(-.0007f,.004f,float(P.WetMargin)));
            const float Thread=Ramp(.1f,.55f,.53f*Silk+.47f*Fine);
            const float Shade=1.f-.48f*Ramp(3.14f,4.12f,FMath::Abs(Y));
            const float Glint=Ramp(.67f,.92f,.48f*Silk+.34f*Rope+.18f*Fine);
            Col Water=FMath::Lerp(Col(.013f,.084f,.102f),Col(.096f,.357f,.416f),.64f*Rope+.36f*Silk);
            Col Foam=FMath::Lerp(Col(.383f,.585f,.637f),Col(.971f,.998f,1.f),.53f*Fine+.47f*Silk);
            const float White=Ramp(.12f,.79f,Air);
            Col C=FMath::Lerp(Water,Foam,White)+Col(.54f,.67f,.698f)*Glint;
            const float Opacity=Coverage*FMath::Lerp(.64f+.22f*Rope,.987f,White)*(1.f-Thin*(1.f-Thread)*F);
            const int K=Start+Row*Pitch+J;
            M.P[K]=WorldPoint(P.Position)*100.;
            M.Colors[K]=Tint(C,Shade,Opacity);
            M.Tex[K]=FVector2D(Y,Age);
        }
    });
    M.Idx.Reserve(M.Idx.Num()+(Rows-1)*Across*6);
    for(int Row=1;Row<Rows;++Row)
    {
        const double Limit=14.+11.*(1.-Sat(float(Row-Approach)/Flight));
        for(int J=1;J<Pitch;++J)
        {
            const int K=Start+Row*Pitch+J;
            const int A=K-Pitch-1,B=K-Pitch;
            const double Gap=FMath::Abs(M.P[B].X-M.P[A].X);
            if(Gap<Limit && M.Colors[K].A+M.Colors[K-1].A+M.Colors[A].A+M.Colors[B].A>.025f)
                M.Quad(A,B,K,K-1);
        }
    }

    // The pool throws spray using the actual energy and velocity of the arriving
    // packet at the droplet's birth. Pausing or seeking never changes a trajectory.
    for(int J=0;J<SprayCount;++J)
    {
        FDrop Drop(J,Time);
        if(!Drop.Launch(J,Time-Drop.Age)) continue;
        const float Age=Drop.Age, Energy=Drop.Energy, Width=Drop.Radius;
        const float Y=float(Drop.Origin.Y);
        const Vec P=Drop.At(Age);
        const Vec Tip=(Drop.Velocity-Up(FDrop::Gravity*Age))*Width;
        const float Fade=Ramp(0,.04f,Age)*(1.f-Ramp(.87f,1.f,Age/Drop.Duration));
        const Col C=Tint(Col(.832f,.941f,.984f),.64f+.35f*Lattice(J,51),Fade*(.34f+.61f*Energy));
        const FVector2D UV(Y,Age);
        int K=M.V(P-Tip,C,UV);
        M.V(P+Vec(0,Width,0),C,UV);
        M.V(P+Tip,C,UV);
        M.V(P-Vec(0,Width,0),C,UV);
        M.Quad(K,K+1,K+2,K+3);
    }
}

void Build(int S,FHydroLabMesh& M)
{
    FReach Reach(S,M);
    Reach.Floor();
    Reach.Woods();
    Reach.Stones();
    Reach.Banks();
}
void Animate(int S,float T,FHydroLabMesh& M)
{
    if(S==0) Pads(T,M);
    if(S==2) Curtain(T,M);
}
}

void FHydroLabCurrent::Setup(int Id)
    {
        Clock=0;
        Bubbles.Reset();
        Falls=Id==2;
        Impacts.Reset();
        SprayReturns.Reset();
        if(Falls) Impacts.SetNumZeroed(Cols);
        if(Id!=1 && !Falls){Field=FHydroRiverFlow(); return;}
        FHydroLabMesh Empty;
        LabRiver::FReach Shape(Id,Empty);
        TArray<float> Depth;
        Depth.SetNumUninitialized(Rows*Cols);
        Head.Init(0,Rows*Cols);
        Contact.Init(0,Rows*Cols);
        Sources.Init(0,Rows*Cols);
        auto Stones=LabRiver::RapidsStones();
        if(Falls){
            Stones.Reset();
            auto& Rock=Stones.AddDefaulted_GetRef();
            Rock.S=1.30f;Rock.Y=-2.55f;Rock.Radius=.66f;
        }
        for(int I=0;I<Rows;++I)for(int J=0;J<Cols;++J){
            float X=13-Length*I/(Rows-1),Y=Width*((J+.5f)/Cols-.5f);
            int K=I*Cols+J;
            // The pool begins below the lip. Extend its inlet to the upstream end of this chart.
            Depth[K]=FMath::Max(0.f,-Shape.Bed(Falls?FMath::Min(2.5f,X):X,Y));
            for(const auto& Stone:Stones){
                float A=(-X-Stone.S)/Stone.Radius, B=(Y-Stone.Y)/Stone.Radius;
                float R=sqrtf(A*A+B*B);
                if(R>2.6f)continue;
                float Rim=expf(-4.8f*fabsf(R-1.04f));
                float Bow=expf(-FMath::Square((R-1.16f)*3.8f))*FMath::Clamp(-A,0.f,1.f);
                Head[K]+=.124f*Bow-.022f*Rim;
                Contact[K]=FMath::Max(Contact[K],Rim);
            }
        }
        for(auto& Stone:Stones)Stone.S+=13;
        Field.Bake(Rows,Cols,Length,Width,Falls?4.2f:3.9f,Depth,Stones);
        UE_LOG(LogTemp,Display,TEXT("DreamHydroLab hydraulic chart scene %d, open %d, %d cells"),Id+1,int(Field.bOpen),Field.Depth.Num());
        for(int K=0;K<Depth.Num();++K){
            float U=Field.Along[K];
            Sources[K]=1.04f*Field.Foam[K]+1.67f*Contact[K]+.2f*FMath::Max(0.f,U-1.46f);
            Head[K]+=FMath::Clamp(.015f*(1-U*U),-.057f,.028f);
        }
        Bubbles.Advance(Field,Length,Width,Sources,.36f);
    }
void FHydroLabCurrent::Advance(float T)
    {
        SprayReturns.Reset();
        if(!Field.Rows || T==Clock)return;
        if(Falls){
            LabRiver::CollectReturns(T,FMath::Clamp(T-Clock,0.f,.08f),SprayReturns);
            for(int J=0;J<Cols;J++){
                float Y=Width*((J+.5f)/Cols-.5f);
                const auto Hit=LabRiver::Landing(FMath::Clamp(Y,-4.15f,4.15f),T);
                const float Force=FMath::Clamp(float(Hit.Energy)*.055f,0.f,1.25f)*(1.f-FMath::SmoothStep(3.9f,4.21f,FMath::Abs(Y)));
                Impacts[J]=FVector4f(Hit.Position.X,Force/.055f,-Hit.Velocity.X,-Hit.Velocity.Z);
                for(int I=0;I<Rows;++I){
                    const int K=I*Cols+J;
                    const float D=Hit.Position.X-(13-Length*I/(Rows-1));
                    float Power=Force*expf(-D*D*5.6f);
                    Sources[K]=Power*11+Field.Foam[K];
                    Head[K]=Power*(.106f+.049f*sinf(7*Y+T*12));
                    Contact[K]=Power;
                }
            }
        }
        Bubbles.Advance(Field,Length,Width,Sources,FMath::Clamp(T-Clock,0.f,.1f),Falls?1.12f:.71f);
        Clock=T;
    }
float FHydroLabCurrent::Sample(float X,float Y,float T,FVector2D& Flow,FVector2D& Foam) const
    {
        float A=(13-X)*(Rows-1)/Length,B=(Y/Width+.5f)*Cols-.5f;
        if(A<0||A>=Rows-1||B<0||B>=Cols-1)return 0;
        int I=int(A),J=int(B),K=I*Cols+J;
        auto At=[&](const auto& D){
            return FMath::Lerp(FMath::Lerp(D[K],D[K+Cols],A-I),FMath::Lerp(D[K+1],D[K+Cols+1],A-I),B-J);
        };
        float U=At(Field.Along),V=At(Field.Across);
        float Transit=FMath::Lerp(Field.Travel[I],Field.Travel[I+1],A-I);
        float Wave=Transit-.52f*T;
        Flow=FVector2D(U,V);
        Foam=FVector2D(At(Bubbles.Coverage()),At(Contact));
        float Churn=FMath::Clamp((U+.4f*fabsf(V))*.55f,0.f,1.35f);
        return At(Head)+Churn*(.036f*sinf(7*Wave+1.2f*sinf(4*Y+T))+.018f*cosf(10*Wave-5.6f*Y));
    }
