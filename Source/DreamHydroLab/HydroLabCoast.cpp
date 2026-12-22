// Beach and wave ride studies, based on WateryJS 3218d93 (MIT).
// Copyright (c) 2026 Max Liebscher and WateryJS contributors.
#include "HydroLabCoast.h"
#include "HydroCoast.h"
#include "HydroLabBarrel.h"

namespace LabCoast
{
using namespace DreamHydro::Coast;
namespace
{
    using V=FVector;
    using C=FLinearColor;
    using Mesh=FHydroLabMesh;
    constexpr float Turn=6.2831853f;
    float Sat(float F) { return FMath::Clamp(F,0.f,1.f); }
    float Bell(float F) { return expf(-F*F); }
    float Ease(float F) { F=Sat(F);return F*F*(3-2*F); }
    V Rad(float A) { return V(cosf(A),sinf(A),0); }
    V Up(float Z) { return V(0,0,Z); }
    C Tint(C Color,float F,float A=1) { return C(Color.R*F,Color.G*F,Color.B*F,A); }

    // Small cove. Shape both the shore and wet front around the same two runnels.
    float Recess(float X) { return .04f*X*X/(1.f+X*X/81.f); }
    float Sand(float X,float Y)
    {
        const float S=Y+Recess(X);
        const float R=.029f*Bell((X-1.98f-.16f*sinf(Y*1.55f))/.26f)
                     +.034f*Bell((X+1.75f-.2f*sinf(Y*1.25f))/.3f);
        return Profile(S)+(.011f*cosf(2.52f*X)-R)*Ease(S+.3f)
               +.004f*sinf(16.1f*X+27.5f*Y)*sinf(8*X-Y);
    }

    template<class Function>
    void Patch(Mesh& M,int Rows,int Columns,Function Emit)
    {
        for(int I=0;I<=Rows;++I)for(int J=0;J<=Columns;++J){
            const int K=M.P.Num();
            Emit(float(I)/Rows,float(J)/Columns);
            if(I&&J) M.Quad(K-Columns-2,K-Columns-1,K,K-1);
        }
    }
    void Boulder(Mesh& M,V Center,V R,C Dye,float Key,int N=10)
    {
        Patch(M,N,2*N,[&](float A,float U){
            const float H=(A-.5f)*Turn*.5f;
            const float Angle=U*Turn;
            const float D=cosf(H);
            const V Dir=Rad(Angle)*D+Up(sinf(H));
            const float Detail=1.f+.085f*sinf(Angle*5+Key+H*2)*D+.09f*cosf(Key+Angle*3-H*5)*D;
            const float Sun=Sat(float(Dir.Z*.76f-Dir.X*.34f-Dir.Y*.33f));
            const V P=Center+Dir*R*Detail;
            const float Salt=.5f+.26f*sinf(7*Angle+H*5+Key)+.21f*cosf(12*H-Key);
            const float Moss=Ease((float(P.Z)+.23f*Salt-.21f)*3.f)*Ease((Salt-.36f)*3.f);
            const C Rock=FMath::Lerp(Dye,C(.096f,.158f,.041f),Moss);
            const float Gloss=.51f+.49f*Ease((float(P.Z)+.035f)*4.2f);
            M.V(P,Tint(Rock,(.29f+.85f*Sun)*Gloss*(.78f+.42f*Salt)));
        });
    }

    void Palm(Mesh& M,V Base,float Height,float Key)
    {
        auto Trunk=[&](float U){return Base+V(.25f*sin(Key)*U*U,-.24f*U,U)*Height;};
        Patch(M,48,8,[&](float U,float A){
            const float R=(.027f-.011f*U)*(1+.12f*cosf(U*Turn*24))*Height;
            M.V(Trunk(U)+Rad(A*Turn)*R,Tint(C(.32f,.18f,.07f),.64f+.3f*cosf(A*Turn)+.13f*cosf(U*Turn*24)));
        });
        for(int I=0;I<16;++I){
            const float A=I*2.4f+Key;
            const V Along=Rad(A),Aside=Rad(A+Turn*.25f);
            const float L=Height*(.32f+.082f*cosf(Key+I));
            const C Green=C(.14f,.31f,.028f)*(.72f+.36f*sinf(I*17+Key));
            auto Spine=[&](float U){return Trunk(1)+(Along*U+Up(U*(1.27f-.047f*I-1.18f*U)))*L;};
            for(int J=0;J<35;++J){
                const float U=J/35.f;
                const float Span=.25f*sinf(.31f+2.82f*U)*L;
                for(int Side : {-1,1}){
                    const V Offset=Aside*(Side*Span*.72f)+Along*(Span*.66f)-Up(Span*(.23f+.11f*sinf(J+Key)));
                    const C B=Tint(Green,.76f+.53f*U+.17f*sinf(J*4+I));
                    const int K=M.V(Spine(U),B);
                    M.V(Spine(U+.032f),B);
                    M.V(Spine(U+.015f)+Offset,Tint(B,1.17f));
                    M.V(Spine(U)+Offset,Tint(B,1.17f));
                    M.Quad(K,K+1,K+2,K+3);
                }
            }
        }
    }

    void Tuft(Mesh& M,V Base,float Size,FRandomStream& R)
    {
        for(int Blade=0;Blade<34;++Blade){
            const float Angle=R.FRand()*Turn;
            const V D=Rad(Angle),Across=Rad(Angle+Turn*.25f);
            const float L=Size*R.FRandRange(.52f,1.36f);
            const float Tilt=R.FRandRange(.21f,.96f);
            const C Leaf=FMath::Lerp(C(.019f,.085f,.031f),C(.275f,.4f,.056f),R.FRand());
            const V Root=Base+D*(L*.075f);
            Patch(M,4,2,[&](float U,float W){
                const V P=Root+D*(L*U*U*Tilt)+Up(L*U*(1.43f-.76f*U*Tilt));
                M.V(P+Across*((W-.5f)*L*.124f*(1-U)),Tint(Leaf,(.22f+U)*(.85f+.34f*W),.34f));
            });
        }
    }
    float Shelf(float X)
    {
        return 4.67f+.5f*sinf(X*.92f)+.24f*cosf(2.6f*X)+.1f*sinf(6.2f*X);
    }
    float Dune(float X,float Y)
    {
        const float Rise=Y-Shelf(X);
        return .135f*Rise+Ease(Rise*.46f)*(.53f+.25f*sinf(.8f*X+Y)+.12f*cosf(3.7f*X-Y*1.9f));
    }
    void Islands(Mesh& M)
    {
        for(int Band=0;Band<3;++Band){
            const float Radius=35.f+Band*18;
            Patch(M,9,420,[&](float U,float S){
                const float A=Turn*S,B=A+Band*2;
                const float Ridge=Sat(.18f+.47f*sinf(4*B)+.29f*cosf(7*B)+.12f*sinf(29*B)+.05f*cosf(77*B));
                const float H=Radius*.19f*Ridge*(1.f-.16f*Band);
                const C Dye=FMath::Lerp(C(.05f,.153f,.19f),C(.36f,.6f,.76f),.21f*Band+.36f*U);
                M.V(Rad(A)*(Radius+U*4+sin(B*17)) + Up(-.25f+U*H),Tint(Dye,.88f+.12f*sinf(B*22),.42f));
            });
        }
    }
    float BeachHeight(float X,float Y,float T,FSwash& Wave)
    {
        Wave=Swash(X,Y+Recess(X),T+.83f);
        return Wave.Height+.026f*sinf(1.24f*X-1.83f*Y+T*2.14f)*Ease(-Y*.5f);
    }
    void Anchorage(Mesh& M,float T)
    {
        // The waterplane is sampled at both ends so the hull pitches with passing waves.
        FSwash Sample;
        constexpr float X=2.21f,Y=-15.2f;
        const float Bow=BeachHeight(X+1.2f,Y,T,Sample),Stern=BeachHeight(X-1.2f,Y,T,Sample);
        const float Roll=.091f*sinf(1.83f*T);
        auto Boat=[&](float U,float W,float Z){
            return V(X+U,Y+W-Roll*Z,.5f*(Bow+Stern)+U*(Bow-Stern)/2.4f+Roll*W+Z);
        };
        Patch(M,6,24,[&](float U,float W){
            const float A=Turn*W;
            const float R=.52f+.48f*U;
            const float Q=R*cosf(A);
            M.V(Boat(1.56f*Q,.58f*R*sinf(A),.51f*U-.22f+.11f*Q*Q),
                Tint(U>.72f?C(.93f,.84f,.66f):C(.041f,.106f,.147f),.72f+.18f*cosf(A)));
        });
        Patch(M,2,5,[&](float U,float W){
            M.V(Boat(.27f+.024f*cosf(W*Turn),.024f*sinf(W*Turn),U*3.72f),C(.096f,.067f,.058f));
        });
        for(int Side : {-1,1}){
            Patch(M,12,9,[&](float U,float W){
                const float H=Side<0?2.96f:2.21f;
                const float Width=Side<0?1.61f:1.17f;
                const C Dye=Side<0&&U>.66f ? C(.96f,.235f,.068f) : C(.97f,.94f,.87f);
                M.V(Boat(.27f+Side*(.062f+Width*(1-U)*W),.23f*(1-U)*sinf(W*Turn*.5f),
                    .5f+H*U+.08f*W),Tint(Dye,.74f+.24f*W,.23f));
            });
        }
        // Beads leave the advancing foam crest, then fall back through the film.
        FRandomStream R(736);
        for(int I=0;I<750;++I){
            const float A=FMath::Fmod(T+R.FRand(),.33f);
            const float L=R.FRandRange(-3.8f,3.8f),B=R.FRandRange(-3.f,2.1f);
            const float Z=BeachHeight(L,B,T-A,Sample);
            const float Speed=R.FRandRange(.55f,1.62f);
            const float D=R.FRandRange(.001f,.011f);
            if(Sample.Roller<.31f || Sand(L,B)>Z) continue;
            const V At=V(L+Sample.Velocity.X*A,B+Sample.Velocity.Y*A,Z+Speed*Sample.Roller*A-4.905f*A*A);
            const C Tinting(.78f,.94f,.98f,.2f);
            const int K=M.V(At-Up(D),Tinting);
            M.V(At+V(D,0,0),Tinting);
            M.V(At+Up(D),Tinting);
            M.V(At-V(D,0,0),Tinting);
            M.Quad(K,K+1,K+2,K+3);
        }
    }
    float Chase(float T) { return -3.f+2.55f*sinf(.51f*T); }
    FSection Break(float X,float T)
    {
        // Peeling progresses alongshore. Keep material stations aligned through launch.
        const float Lead=X-Chase(T);
        const float Curl=Ease((7.f-Lead)*.29f)*Ease((Lead+9.f)*.37f);
        const float Drop=Sat(.79f-.126f*Lead+.14f*sinf(1.65f*T-.92f*X)+.024f*sinf(7.2f*X+T*3.8f));
        const float Crest=.32f*sinf(1.05f*T-.38f*X)+.055f*sinf(1.16f*X-.48f*T);
        const float H=1.63f+.109f*cosf(X*1.47f-T*.72f)+.034f*sinf(4.37f*X+1.73f*T);
        return {Crest,H,Drop,Curl};
    }
    void Barrel(float T,Mesh& M)
    {
        constexpr int Rows=BarrelData::Rows-1,Columns=BarrelData::Columns-1;
        for(int I=0;I<=Rows;++I){
            const float U=2.f*I/Rows-1.f;
            const float X=Chase(T)+U*(8.f+U*U*10.f);
            const FSection Wave=Break(X,T);
            for(int J=0;J<=Columns;++J){
                const float S=float(J)/Columns;
                const auto P=Wave.Point(S);
                const float Film=S*11.f-T*1.76f;
                const float Ripples=.58f*sinf(7.8f*X+4*Film)+.29f*cosf(19*X-12*Film)+.13f*sinf(X*38+20*Film);
                const float Feather=Ease((.17f-fabsf(S-.42f))/.13f);
                const float Streak=.5f+.5f*sinf(8*Film+2.37f*Ripples+X*3);
                const float Filigree=sinf(33*X+2.7f*Ripples+Film*16.2f)*cosf(Film*11.f+7.f*X);
                const float Foam=Sat((Feather+.24f*Streak+.28f*Ripples+.35f*Filigree-.74f)*1.54f);
                const float Clear=Sat(.17f+float(P.Y)*.42f+.08f*Ripples);
                const C Blue=FMath::Lerp(C(.005f,.103f,.138f),C(.018f,.48f,.53f),Clear);
                const C White=C(.83f,.95f,.97f)*(.84f+.14f*Ripples);
                C Tinting=FMath::Lerp(Blue,White,Foam);
                const float Rim=Bell((S-.741f)*21.f);
                Tinting+=C(.18f,.34f,.38f)*Rim;
                Tinting+=C(.061f,.109f,.152f)*Ease(Filigree*1.5f)*Ease((.74f-S)*5.f);
                const float Cut=Ease((fabsf(X-Chase(T))-10.f)/7.f);
                const float Z=float(P.Y)+.063f*(Ripples+Filigree*.5f)*Feather-.041f-Cut*2.1f;
                Tinting.A=.04f;
                const int K=M.V(V(X,P.X,Z),Tinting,FVector2D(X,S*11.f));
                if(I&&J) M.Quad(K-Columns-2,K-Columns-1,K,K-1);
            }
        }
        // Ballistic spray from the down-going tip. Each bead follows its own release event.
        FRandomStream R(965);
        for(int I=0;I<BarrelData::Droplets;++I){
            const BarrelData::FDrop Seed(I,R);
            const float Age=FMath::Fmod(T+Seed.Phase,.39f);
            const float X=Chase(T-Age)+Seed.Along;
            const FSection Wave=Break(X,T-Age);
            const bool Splash=I%3!=0;
            const FVector2D P=Wave.Point(Seed.Station);
            const V Velocity(Seed.Velocity);
            const V At=V(X,P.X,Splash?.056f:P.Y)+Velocity*Age-Up(4.905f*Age*Age);
            const float Radius=Seed.Radius;
            if(At.Z<0. || Wave.Flight<.32f || (Splash&&Wave.Flight<.63f)) continue;
            const C White(.76f,.92f,.97f,.09f);
            const V Tail=(Velocity-Up(9.81f*Age))*Radius;
            const int K=M.V(At-Tail,White);
            M.V(At+V(Radius,Radius,0),White);
            M.V(At+Tail,White);
            M.V(At-V(Radius,Radius,0),White);
            M.Quad(K,K+1,K+2,K+3);
        }
    }
}

float Breaking(float Time,FVector& PositionM,float& ImpactSpeedMS)
{
    constexpr int Samples=40;
    PositionM=FVector::ZeroVector;
    ImpactSpeedMS=0;
    float Sum=0;
    for(int I=0;I<Samples;++I)
    {
        const float X=Chase(Time)+10.4f*(I+.5f)/Samples-6.8f;
        const auto Wave=Break(X,Time);
        const auto Lip=Wave.Point(10.f/23.f);
        const float Impact=Wave.Fold*Ease((Wave.Flight-.63f)/.37f);
        PositionM+=FVector(X,Lip.X,0)*Impact;
        ImpactSpeedMS+=Impact*Wave.Flight*sqrtf(2.f*9.81f*.512f*Wave.Height);
        Sum+=Impact;
    }
    if(Sum>0.f){PositionM/=Sum;ImpactSpeedMS/=Sum;}
    return Sum/Samples;
}

void Build(int Id, FHydroLabMesh& M)
{
    Islands(M);
    FRandomStream R(6357);
    const bool Cove=Id==6;
    Patch(M,180,220,[&](float U,float W){
        const float Q=2.f*W-1.f;
        const float X=Q*(11.f+Q*Q*(Cove?5.f:24.f)),Y=23.f*U-14.f;
        const float Z=Cove ? Sand(X,Y) : Dune(X,Y);
        const float Fleck=.96f+.036f*cosf(8*X+4*Y)+.065f*R.FRand();
        M.V(V(X,Y,Z),Tint(C(.85f,.626f,.362f),Fleck,.79f));
    });
    if(!Cove){
        for(int I=0;I<278;++I){
            const float X=R.FRandRange(-12.f,30.f);
            const float Y=Shelf(X)+R.FRandRange(-.38f,3.75f);
            const float H=R.FRandRange(.03f,.47f);
            const V P(X,Y,Dune(X,Y));
            Boulder(M,P,V(H,H*.85f,H*.62f),C(.31f,.178f,.097f),I,6);
            if(Y>Shelf(X)+1.01f) Tuft(M,P,H*1.28f,R);
        }
        for(int I=0;I<17;++I){
            const float X=R.FRandRange(2.f,26.f),Y=R.FRandRange(6.4f,8.54f);
            Palm(M,V(X,Y,Dune(X,Y)-.11f),R.FRandRange(1.79f,3.64f),I);
        }
        return;
    }
    for(int Side : {-1,1}){
        for(int J=0;J<76;++J){
            const float X=Side*R.FRandRange(4.3f,8.f),Y=R.FRandRange(-5.8f,3.f);
            const float H=R.FRandRange(.32f,1.52f);
            Boulder(M,V(X,Y,Sand(X,Y)),V(H,H*.89f,H*.72f),C(.35f,.261f,.187f),J);
            if(Y>-.7f||H>.9f) Tuft(M,V(X,Y,Sand(X,Y)+H*.53f),R.FRandRange(.28f,.68f),R);
            if(Y<1.7f&&J%5==0) Palm(M,V(X,Y,Sand(X,Y)),R.FRandRange(1.47f,2.28f),J);
        }
    }
    for(int I=0;I<75;++I){
        const float X=R.FRandRange(3.4f,4.9f)*(I%2?1.f:-1.f),Y=R.FRandRange(.34f,4.3f);
        Tuft(M,V(X,Y,Sand(X,Y)-.021f),R.FRandRange(.18f,.58f),R);
    }
    // Stranded shells follow a broken wrack line.
    for(int I=0;I<380;++I){
        const float X=R.FRandRange(-3.7f,3.7f);
        const float Y=1.78f+.32f*cosf(3.5f*X)+R.FRandRange(-.44f,.44f);
        const float H=R.FRandRange(.009f,.044f);
        const C Color=FMath::Lerp(C(.89f,.75f,.52f),C(.48f,.115f,.044f),R.FRand());
        Boulder(M,V(X,Y,Sand(X,Y)),V(H,H*.83f,H*.44f),Color,I,4);
    }
    for(int I=0;I<176;++I){
        const float X=R.FRandRange(-3.9f,3.9f),Y=R.FRandRange(-3.f,3.f);
        const float H=I<8 ? R.FRandRange(.18f,.32f) : R.FRandRange(.014f,.069f);
        Boulder(M,V(X,Y,Sand(X,Y)),V(1.38f*H,H,.72f*H),FMath::Lerp(C(.074f,.085f,.092f),C(.48f,.236f,.111f),R.FRand()),I,6);
    }
}

void Animate(int Id,float T,FHydroLabMesh& M)
{
    if(Id==7) Barrel(T,M); else Anchorage(M,T);
}

float Surface(int Id,float X,float Y,float T,FVector2D& Flow,FVector2D& Foam)
{
    Flow=Foam=FVector2D::ZeroVector;
    if(Id==6){
        if(Y>4.f) return -.13f;
        const float Reach=Y+Recess(X);
        FSwash Wave;
        const float Z=BeachHeight(X,Y,T,Wave);
        Flow=Wave.Velocity;
        Foam=FVector2D(Wave.Foam,Wave.Roller);
        const float Depth=Z-.061f*Reach;
        const float Lace=.68f+.17f*sinf(X*9.f+T*1.3f+Y*12.f)+.14f*cosf(X*4.1f-Y*6+T*3.3f);
        Foam.X=Sat(Wave.Foam*Lace+.58f*Bell(Depth*26.f));
        return Z;
    }
    const FSection Wave=Break(X,T);
    const float Delta=Y-Wave.Base;
    float Contact=0.f,Trail=0.f;
    // Advect short-lived air parcels in the shoreward jet after impact.
    // Reject the outer grid before evaluating the history. The active lip
    // spans [-9,7] around the moving crest, with less than 1.2 m of drift.
    if(Y>=-4.f && Y<=6.f && fabsf(X-Chase(T))<10.5f)
    {
        // At station 10/23 the spline is exactly on a knot. The launch
        // distance is affine in flight progress. Cache its endpoint values.
        static const double Flat=FSection{0,1,0,0}.Point(10.f/23.f).X;
        static const double Start=FSection{0,1,0,1}.Point(10.f/23.f).X;
        static const double End=FSection{0,1,1,1}.Point(10.f/23.f).X;
        auto Lip=[](const FSection& W)
        {
            const double Tip=FMath::Lerp(Start,End,double(W.Flight));
            return float(W.Base+W.Height*FMath::Lerp(Flat,Tip,double(W.Fold)));
        };
        Contact=Bell((Y-Lip(Wave))*3.f)*Wave.Fold*Ease((Wave.Flight-.63f)/.37f);
        for(int I=1;I<=4;++I)
        {
            const float Age=.19f*I;
            const auto Past=Break(X-.17f*Age,T-Age);
            const float Birth=Past.Fold*Ease((Past.Flight-.63f)/.37f);
            const float Front=Lip(Past)+Age*(1.86f-.81f*Age);
            Trail+=Birth*Bell((Y-Front)/(.14f+.28f*Age))*expf(-1.72f*Age);
        }
    }
    Foam=FVector2D(Sat(.83f*Contact+.57f*Trail+.12f*Bell(Delta-1.82f)),Contact);
    Flow=FVector2D(.17f,1.6f+Contact);
    const float Reach=Y-Shelf(X);
    const float Wash=Ease((Y-2.64f)*.81f)*(.085f+.078f*sinf(3.2f*T-.78f*X-1.8f*Y));
    Foam.X=Sat(Foam.X+.68f*Bell((Wash-.135f*Reach)*10.f));
    return Wash+.086f*Contact+.022f*sinf(3.2f*Y-3.9f*T+X*1.18f);
}

void View(int Id,bool Alt,float T,FVector& Eye,FVector& Target)
{
    if(Id==6){
        if(Alt){
            // Follow the wet margin even at low water. Integrate over the
            // profile to suppress jumps as an isolated pool drains.
            float Reach=-3.f;
            FSwash Wave;
            for(int I=0;I<100;++I){
                const float Y=-3.f+(I+.5f)*.064f;
                const float Head=BeachHeight(-.67f,Y,T,Wave)-Sand(-.67f,Y);
                Reach+=.064f*Ease(.5f+Head*7.6f);
            }
            Eye=V(-2.12f,1.98f+.28f*Reach,1.38f);
            Target=V(-.67f,.65f*Reach-.39f,.036f);
        }else{
            Eye=V(-1.35f,4.32f,2.11f);
            Target=V(.31f,-1.52f,.38f);
        }
    }else if(Alt){
        Eye=V(-6.45f,4.2f,1.94f);
        Target=V(1.6f,1.22f,.61f);
    }else{
        const float X=Chase(T);
        const FSection Now=Break(X,T),Ahead=Break(X+3.8f,T);
        Eye=V(X,Now.Base+.697f*Now.Height,.355f*Now.Height);
        Target=V(X+3.8f,Ahead.Base+.756f*Ahead.Height,.28f);
    }
}
}
