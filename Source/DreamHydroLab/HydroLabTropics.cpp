// Skiff form, wake and prop-root structure adapted from WateryJS 3218d93.
// Copyright (c) 2026 Max Liebscher and WateryJS contributors. MIT notice in Experiments/DreamHydroLab.
#include "HydroLabTropics.h"

namespace LabTropics
{
using V=FVector;
using C=FLinearColor;
using Mesh=FHydroLabMesh;
static constexpr double Tau=6.283185307179586;
static const V Up(0,0,1);
static V Rad(double A) {return V(cos(A),sin(A),0);}
static C Tint(C Col,double Gain){return C(float(Col.R*Gain),float(Col.G*Gain),float(Col.B*Gain),Col.A);}
static V Cross(V A,V B){return V::CrossProduct(A,B);}
static double Light(V N){return .46+.54*FMath::Max(0.,N.Dot(V(.36,-.45,.817)));}

static void Panel(Mesh& M,V A,V B,V D,V E,C Dye)
{
    int I=M.V(A,Dye);
    M.V(B,Dye); M.V(D,Dye); M.V(E,Dye);
    M.Quad(I,I+1,I+2,I+3);
}

static void Box(Mesh& M,V Centre,V Half,C Dye)
{
    V P[8];
    for(int I=0;I<8;I++) P[I]=Centre+V(I&1?Half.X:-Half.X,I&2?Half.Y:-Half.Y,I&4?Half.Z:-Half.Z);
    Panel(M,P[4],P[5],P[7],P[6],Dye);
    Panel(M,P[0],P[1],P[3],P[2],Tint(Dye,.29));
    Panel(M,P[4],P[5],P[1],P[0],Tint(Dye,.72));
    Panel(M,P[6],P[7],P[3],P[2],Tint(Dye,.52));
    Panel(M,P[0],P[4],P[6],P[2],Tint(Dye,.47));
    Panel(M,P[1],P[5],P[7],P[3],Tint(Dye,.68));
}

// A parallel-transported frame keeps tapering tubes watertight at bends.
static void Tube(Mesh& M,V A,V B,V D,double R,double End,C Dye,int Steps=6,int Sides=7)
{
    V Side,Other;
    (B-A).GetSafeNormal().FindBestAxisVectors(Side,Other);
    for(int I=0;I<=Steps;++I)
    {
        const double U=double(I)/Steps,K=1-U;
        const V Point=A*(K*K)+B*(2*K*U)+D*(U*U);
        const V Axis=((B-A)*K+(D-B)*U).GetSafeNormal();
        Other=Cross(Axis,Side).GetSafeNormal();
        Side=Cross(Other,Axis);
        double Bright=Light(Axis)*.15+.87;
        if(Dye.A>.8) Bright*=.54+.46*FMath::SmoothStep(-.08,.36,Point.Z);
        for(int J=0;J<Sides;++J)
        {
            const V N=Side*cos(Tau*J/Sides)+Other*sin(Tau*J/Sides);
            const int At=M.V(Point+N*(R*K+End*U),Tint(Dye,Bright*Light(N)));
            if(I){
                int Prev=J?At-1:At+Sides-1;
                M.Quad(Prev-Sides,At-Sides,At,Prev);
            }
        }
    }
}

static void Rock(Mesh& M,V P,V Scale,C Dye,FRandomStream& RNG,int Sides=9,int Rings=5)
{
    const double Angle=RNG.FRand()*Tau;
    for(int I=0;I<=Rings;++I){
        const double Phi=Tau*(.5*I/Rings-.25);
        for(int J=0;J<Sides;++J){
            const V N=Rad(Angle+Tau*J/Sides)*cos(Phi)+Up*sin(Phi);
            const double F=(I==0||I==Rings)?1.:RNG.FRandRange(.77f,1.19f);
            int K=M.V(P+(Scale*N)*F,Tint(Dye,Light(N)*F));
            if(I){
                int A=J?K-1:K+Sides-1;
                M.Quad(A-Sides,K-Sides,K,A);
            }
        }
    }
}

static FHydroWakeSource Route(float T)
{
    // Unbounded time and smooth heading through the loop seam.
    float A=.39f*T-.63f;
    return {FVector2f(9.1f*sinf(A),-6.25f*cosf(A)+1.25f*sinf(2*A)),
            FVector2f(3.549f*cosf(A),2.4375f*sinf(A)+.975f*cosf(2*A))};
}

static double Beam(double X)
{
    double U=(X+2.15)/4.3;
    if(U<=.42) return .83*(1-.14*FMath::Square((.42-U)/.42));
    return .83*pow(FMath::Max(0.,1.-pow((U-.42)/.58,2.1)),.62);
}
static double Sheer(double X){return .45+.2*pow((X+2.15)/4.3,2.4);}

static void Boat(Mesh& M,float Time)
{
    auto At=Route(Time);
    const V Origin(At.Centre.X,At.Centre.Y,.026+.015*sin(Time*4));
    V Forward=V(At.Velocity.X,At.Velocity.Y,0).GetSafeNormal();
    const V Right=Cross(Up,Forward);
    const V Bow=(Forward+Up*(.019+.013*sin(5*Time))).GetSafeNormal();
    const V Star=(Right-Up*(.036+.025*sin(2.7*Time))).GetSafeNormal();
    const V Normal=Cross(Bow,Star);
    const C Rail(.74f,.79f,.74f,.15f),Dark(.032f,.039f,.046f,.08f),Hull(.025f,.175f,.23f,.17f),
        Liner(.45f,.54f,.52f,.15f),Wood(.46f,.198f,.068f,.56f),Red(.87f,.125f,.026f,.17f);
    const int Start=M.P.Num();
    for(double Side : {-1.,1.}){
        // Chine, topside, rub rail, bright trim and inner liner.
        for(int I=0;I<=52;++I){
            const double T=1.-pow(1.-I/52.,1.35);
            const double X=-2.15+4.3*T, B=Side*Beam(X), H=Sheer(X);
            const double K=-.15+.75*pow(FMath::Max(0.,(T-.6)/.4),2.2);
            const double L=Side>0?.68:1.;
            int J=0;
            auto Row=[&](double Y,double Z,C Col){
                int N=M.V(V(X,Y,Z),Tint(Col,L));
                if(I&&J) M.Quad(N-12,N-11,N,N-1);
                ++J;
            };
            Row(0,K,Dark); Row(.8*B,K+.08,Dark); Row(.844*B,K+.13,Hull);
            Row(.968*B,H-.109,Hull); Row(.99*B,H-.08,Red);
            Row(1.006*B,H-.069,Dark); Row(1.01*B,H-.039,Dark);
            Row(1.01*B,H,Rail); Row(.946*B,H,Rail); Row(.937*B,H-.05,Liner);
            Row(.758*B,FMath::Max(.077,K+.09),Tint(Liner,.59));
        }
        for(int I=0;I<9;I++){
            const double X=-1.97+I*.39,W=Side*Beam(X);
            Tube(M,V(X,.735*W,.084),V(X,.855*W,.25),V(X,.936*W,Sheer(X)-.016),.025,.018,Rail,2,5);
        }
        Tube(M,V(-1.7,.92*Side*Beam(-1.7),.45),V(-1.36,.8*Side,.72),V(-1,.92*Side*Beam(-1),.46),.013,.013,Rail);
    }
    Box(M,V(-2.134,0,.19),V(.026,.692,.252),Liner);
    for(int I=-5;I<=5;I++)
        Box(M,V(-.4, I*.101,.102),V(1.69-.043*abs(I),.048,.02),Tint(Wood,.46+.04*(I%3)));
    for(double X:{-1.41,.15,1.24}){
        const double H=Sheer(X)-.116, W=Beam(X)*.903;
        Box(M,V(X,0,H-.027),V(.145,W,.024),Dark);
        for(int I=-1;I<=1;++I) Box(M,V(X+I*.104,0,H),V(.049,W,.018),Tint(Wood,1.+I*.08));
        for(int Side:{-1,1}) Box(M,V(X,Side*.79*W,H+.021),V(.01,.011,.003),Rail);
    }
    for(int I=0;I<14;I++){
        double A=1.54+.61*I/14.,B=1.54+.61*(I+1)/14.;
        Panel(M,V(A,-Beam(A),Sheer(A)),V(B,-Beam(B),Sheer(B)),V(B,Beam(B),Sheer(B)),V(A,Beam(A),Sheer(A)),Liner);
    }
    // Cleats, mooring line, portable fuel tank, and an orange lifebuoy.
    for(double X:{-1.93,1.54}) for(double D:{-1.,1.})
        Box(M,V(X,D*Beam(X)*.96,Sheer(X)+.024),V(.081,.018,.029),Rail);
    for(int I=0;I<34;++I){
        V P(-.62,-.257,.131);
        double A=Tau*I/34,B=Tau*(I+1)/34;
        Tube(M,P+Rad(A)*.219,P+Rad((A+B)*.5)*.219,P+Rad(B)*.219,.045,.045,I%9<2?Rail:Red,1,7);
    }
    Box(M,V(-1.85,.29,.205),V(.195,.172,.115),Red);
    Box(M,V(-1.88,.29,.33),V(.068,.046,.021),Dark);
    Box(M,V(-2.31,0,.102),V(.12,.098,.42),Dark);
    Box(M,V(-2.385,0,.535),V(.213,.165,.182),Dark);
    Box(M,V(-2.385,0,.615),V(.22,.169,.038),Red);
    Box(M,V(-2.385,0,.731),V(.184,.138,.027),Liner);
    Tube(M,V(-2.22,0,.532),V(-2.,-.12,.582),V(-1.74,-.31,.57),.032,.035,Dark);
    Tube(M,V(-2.56,0,-.29),V(-2.415,0,-.29),V(-2.28,0,-.29),.032,.076,Dark);
    for(int I=0;I<3;++I){
        double A=Time*24.+Tau*I/3;
        V P(-2.53,0,-.29),D(0,cos(A),sin(A)),E=Cross(V(1,0,0),D);
        Panel(M,P,P+D*.19+E*.02,P+D*.151+E*.094,P+E*.026,C(.27f,.19f,.07f));
    }
    for(int I=Start;I<M.P.Num();I++){
        V Q=M.P[I];
        M.P[I]=Origin*100.+Q.X*Bow+Q.Y*Star+Q.Z*Normal;
    }
    // Ballistic droplets on both shoulders and in the churn behind the outboard.
    FRandomStream RNG(6321);
    for(int I=0;I<440;++I){
        double Age=fmod(Time+.42*RNG.FRand(),.42),Side=I%2?1.:-1.;
        bool Jet=I%3==0;
        V P=Origin+Forward*((Jet?-2.38:.76)-Age*3.6)+Right*Side*((Jet?.08:.745)+Age*RNG.FRandRange(.54f,1.61f));
        P.Z+=Age*(RNG.FRandRange(.4f,2.1f)-4.905*Age);
        if(P.Z<0)continue;
        double W=RNG.FRandRange(.003f,.019f);
        int K=M.V(P-Right*W,Rail); M.V(P+Right*W,Rail); M.V(P+Up*W*1.55,Rail);
        M.Tri(K,K+1,K+2);
    }
}

// Root chart holds local flow reduction, lateral deflection, foam and a standing
// bow wave. Intersections are computed on the exact centreline used by Tube.
constexpr int N=321;
constexpr double Cell=.05;
static void Footprint(FField& Field,V At,double Radius)
{
    const int CX=FMath::RoundToInt(At.X/Cell)+N/2,CY=FMath::RoundToInt(At.Y/Cell)+N/2;
    const int R=FMath::CeilToInt(Radius*5/Cell);
    for(int I=FMath::Max(0,CX-R);I<=FMath::Min(N-1,CX+R+20);++I){
        for(int J=FMath::Max(0,CY-R);J<=FMath::Min(N-1,CY+R);++J){
            const double X=((I-N/2)*Cell-At.X)/Radius,Y=((J-N/2)*Cell-At.Y)/Radius;
            const double Dist=sqrt(X*X+Y*Y);
            const double Rim=exp(-FMath::Square((Dist-1.2)*.89));
            const double Lee=X>0?exp(-.2*X-.53*Y*Y):0;
            FVector4f& Q=Field.RootChart[I+J*N];
            Q.X+=float(.38*Rim+.8*Lee);
            Q.Y+=float(-1.3*X*Y/FMath::Square(1.+Dist*Dist));
            Q.Z+=float(.88*Rim+.4*Lee);
            Q.W+=float(.034*Rim*FMath::Clamp(-X,-.6,1.));
        }
    }
}

static void Leaves(Mesh& M,V Point,double Radius,FRandomStream& RNG,bool Near)
{
    const C Gold(.47f,.53f,.061f,.35f),Green(.078f,.204f,.022f,.32f);
    for(int I=0;I<(Near?155:44);++I){
        const double A=RNG.FRand()*Tau,H=RNG.FRandRange(-1.f,1.f),F=sqrt(1.-H*H);
        V Direction=Rad(A)*F+Up*H;
        V Tip=Point+Direction*V(1,1,.63)*Radius;
        V B=Rad(A+1.57)*RNG.FRandRange(.028f,.074f)*(Near?1.:1.65);
        V L=(Rad(A)+Up*RNG.FRandRange(-.58f,1.f))*RNG.FRandRange(.07f,.17f)*(Near?1.:1.65);
        C Dye=Tint(FMath::Lerp(Green,Gold,RNG.FRand()*.83f),(.45+.49*H+.18*RNG.FRand())*Light(Direction)+.072);
        int K=M.V(Tip-L,Tint(Dye,.46));
        M.V(Tip+B,Dye); M.V(Tip+L,Tint(Dye,1.42)); M.V(Tip-B,Tint(Dye,.76)); M.V(Tip+Up*.029,Tint(Dye,1.24));
        for(int J=0;J<4;J++) M.Tri(K+J,K+((J+1)%4),K+4);
    }
}

static void Mangrove(Mesh& M,V P,FField& Field,FRandomStream& RNG)
{
    const bool Near=P.Size2D()<6;
    const double H=RNG.FRandRange(2.81f,4.65f);
    const C Bark(.205f,.105f,.051f,.97f),Root(.28f,.144f,.068f,.94f);
    const V Lean=Rad(Tau*RNG.FRand())*.41;
    auto Axis=[&](double Z){return P+Lean*FMath::Square((Z+.6)/(H+.6))+Up*Z;};
    Tube(M,P-Up*.6,P+Up*(H-.6)*.5,Axis(H),.128,.055,Bark,12);
    Footprint(Field,Axis(0),.115);
    const double Rotation=Tau*RNG.FRand();
    auto Prop=[&](V From,double A,double Reach,double Width){
        // Two tangent-continuous arches allow the prop to turn sideways, twist
        // around its neighbours and thin towards its submerged foot.
        V End=From+Reach*Rad(A);
        End.Z=-.58;
        const V Crosswise=Rad(A+Tau*.25);
        const V Joint=From+Rad(A)*Reach*RNG.FRandRange(.48f,.77f)
            +Crosswise*Reach*RNG.FRandRange(-.35f,.35f)+Up*RNG.FRandRange(-.19f,.14f);
        const V Slope=Rad(A)*Reach*.28+Crosswise*RNG.FRandRange(-.13f,.13f)
            -Up*(From.Z*RNG.FRandRange(.09f,.51f));
        const double Taper=RNG.FRandRange(.42f,.81f);
        C Stain=Tint(Root,RNG.FRandRange(.59f,1.28f));
        Tube(M,From,Joint-Slope,Joint,Width*1.36,Width,Stain,5,Near?8:5);
        Tube(M,Joint,Joint+Slope,End,Width,Width*Taper,Stain,7,Near?8:5);
        V Last=Joint;
        for(int J=1;J<=7;++J){
            const double U=J/7.,K=1.-U;
            const V At=Joint*K*K+(Joint+Slope)*2*K*U+End*U*U;
            if(At.Z<=0&&Last.Z>0){
                Footprint(Field,Last+(At-Last)*(Last.Z/(Last.Z-At.Z)),Width*(1.-(1.-Taper)*U));
                break;
            }
            Last=At;
        }
        return Joint;
    };
    for(int I=0;I<(Near?11:7);++I){
        const double A=Rotation+2.39996*I+RNG.FRandRange(-.65f,.65f);
        const double Height=.29+I*.102+RNG.FRandRange(-.073f,.12f);
        const double Reach=.29+Height*RNG.FRandRange(.49f,1.29f);
        const double Width=RNG.FRandRange(.024f,.067f);
        const V Bend=Prop(Axis(Height),A,Reach,Width);
        if(Near&&Bend.Z>.31&&RNG.FRand()<.78f){
            const double Angle=A+(I%2?1.:-1.)*RNG.FRandRange(.52f,1.34f);
            V Spur=Prop(Bend,Angle,RNG.FRandRange(.28f,.69f),Width*.53);
            if(Spur.Z>.45&&I%2)Prop(Spur,Angle-1.74,.33,Width*.26);
        }
        if(Near&&Bend.Z>.33&&I%3==1){
            const V Tip=Bend+Rad(A-.3)*.19-Up*RNG.FRandRange(.17f,float(Bend.Z-.07));
            Tube(M,Bend,.5*(Bend+Tip)+Rad(A)*.094,Tip,.014,.006,Root,5,5);
        }
    }
    for(int I=0;I<(Near?8:5);I++){
        const V From=Axis(H*(.51+I*.059));
        const V To=From+Rad(I*2.4+P.X)*RNG.FRandRange(.76f,1.32f)+Up*.67;
        Tube(M,From,.5*(From+To)-Up*.27,To,.048,.013,Bark,5,6);
        if(Near&&I%3==0)Tube(M,To,To-Up*.6+Lean*.2,To-Up*(To.Z-.28),.013,.008,Root);
        Leaves(M,To,.75,RNG,Near);
        if(Near)Leaves(M,(From+To)*.5,.5,RNG,false);
    }
    Leaves(M,Axis(H),.93,RNG,Near);
}

// The shoreline and foliage share the same ground function. A low pass
// below the sun opens the eastern channel into a wider lake.
static double Pass(V P){
    return FMath::SmoothStep(.58,.91,Rad(.13).Dot(P.GetSafeNormal2D()));
}

static double Ground(V P){
    const double R=P.Size2D();
    const double Bank=R-18.6-13*Pass(P)+.46*sin(.78*P.Y)+.63*sin(.57*P.X+.71*P.Y);
    const double Undergrowth=.12*sin(P.X*2.4)+.089*cos(P.Y*2.6+.7*P.X);
    return FMath::Max(-2.86,Bank*.34)+FMath::SmoothStep(-.3,2.,Bank)*Undergrowth;
}

static void Terrain(Mesh& M,bool Swamp,FRandomStream& RNG)
{
    const C Sand=Swamp?C(.26f,.168f,.072f,.86f):C(.314f,.325f,.215f,.81f);
    const double Step=Swamp?.125:.4;
    for(int I=-90;I<=90;I++)for(int J=-90;J<=90;J++){
        double X=Step*I,Y=Step*J;
        double Depth=Swamp?.345-.12*sin(X*.87)+.057*cos(Y*1.54):-Ground(V(X,Y,0));
        double Sun=.68+.19*sin(3.3*X+cos(Y*4))+.11*cos(X*5.7+sin(Y*7));
        if(Swamp) Sun*=.62+.41*(1.-FMath::SmoothStep(-.6,1.5,X))+.21*cos(X*2-Y*5);
        const C Soil=Swamp?Sand:FMath::Lerp(Sand,C(.068f,.104f,.027f,.9f),
            float(FMath::SmoothStep(.03,.45,-Depth)));
        int K=M.V(V(X,Y,-Depth+.042*RNG.FRand()),Tint(Soil,Sun));
        if(I>-90&&J>-90) M.Quad(K-182,K-181,K,K-1);
    }
    for(int I=0;I<(Swamp?670:440);I++){
        const double A=RNG.FRand()*Tau,R=Swamp?RNG.FRandRange(.15f,8.f):RNG.FRandRange(17.5f,20.4f);
        const V Axis=Rad(A);
        double Scale=Swamp?RNG.FRandRange(.018f,.13f):RNG.FRandRange(.23f,1.09f);
        V Site=Axis*R;
        if(!Swamp) Site+=Axis*(13*Pass(Axis));
        Site.Z=Swamp?-.27:Ground(Site)-.09;
        Rock(M,Site,V(Scale,Scale*.91,Scale*.62),Tint(Sand,.31+.55*RNG.FRand()),RNG,9,5);
    }
    // Layered, broken ridges in the distance.
    for(int Ring=0;Ring<3;++Ring){
        for(int I=0;I<=240;I++){
            double A=(I%240)*Tau/240;
            double Peak=7+Ring*4+2.3*sin(9*A+Ring)+1.86*cos(17*A+Ring)+sin(29*A);
            V Pos=Rad(A)*(30+Ring*21);
            if(!Swamp)Peak*=.89-.64*Pass(Pos);
            C Dye(.043f+.065f*Ring,.113f+.079f*Ring,.124f+.086f*Ring,.78f);
            int K=M.V(Pos-Up*3,Tint(Dye,.37));
            M.V(Pos*1.18+Up*Peak,Tint(Dye,1.+.16*sin(27*A)));
            if(I)M.Quad(K-2,K,K+1,K-1);
        }
    }
    if(Swamp)return;
    for(int I=0;I<495;++I){
        const V D=Rad(RNG.FRand()*Tau);
        const double Gap=Pass(D);
        if(Gap>.91)continue;
        V P=D*(RNG.FRandRange(20.4f,28.f)+13.*Gap);
        P.Z=Ground(P);
        const double H=RNG.FRandRange(3.6f,9.3f)*(1.-.83*Gap);
        const C Needle=FMath::Lerp(C(.017f,.067f,.043f,.86f),C(.165f,.229f,.039f,.8f),RNG.FRand());
        Tube(M,P-Up*.36,P+Up*H*.45,P+Up*H,.109,.034,C(.13f,.075f,.037f),1,5);
        for(int J=0;J<6;++J){
            V Top=P+Up*(H*(.24+.146*J));
            double R=H*(.207-.028*J);
            Rock(M,Top,V(R,R,H*.184),Tint(Needle,.55+.105*J),RNG,8,4);
        }
    }
    for(int I=0;I<1090;++I){
        const V D=Rad(RNG.FRand()*Tau);
        const double Gap=Pass(D);
        if(Gap>.93)continue;
        V P=D*(RNG.FRandRange(18.6f,22.5f)+13.*Gap);
        P.Z=Ground(P);
        if(P.Z<.005)continue;
        const double Size=RNG.FRandRange(.21f,1.21f)*(1.-.71*Gap);
        const C Leaf=FMath::Lerp(C(.039f,.108f,.023f,.88f),C(.41f,.35f,.042f,.81f),RNG.FRand());
        Rock(M,P+Up*.15,V(Size,Size,.84*Size),Leaf,RNG,8,4);
        if(I%6==0)Leaves(M,P+Up*(Size*.69),Size*.84,RNG,false);
    }
}

void Build(int Id,Mesh& M,FField& Field)
{
    FRandomStream RNG(9427+Id);
    Terrain(M,Id==9,RNG);
    Field.RootChart.Reset();
    if(Id==9){
        Field.RootChart.Init(FVector4f(0,0,0,0),N*N);
        // A winding channel with a stand on the right and open water on the left.
        for(int I=0;I<8;++I)for(int J=-4;J<=4;J++){
            double X=.45+I*1.57+RNG.FRandRange(-.25f,.25f);
            double Y=J*1.91+RNG.FRandRange(-.3f,.3f);
            if(J==0 || (I<3&&J<0))continue;
            Mangrove(M,V(X,Y+.46*sin(1.3*X),0),Field,RNG);
        }
        Mangrove(M,V(-.56,1.29,0),Field,RNG);
        Mangrove(M,V(1.48,-1.87,0),Field,RNG);
        Mangrove(M,V(3.11,-1.34,0),Field,RNG);
    }
}

void FField::Prepare(int Id,float T)
{
    if(Id==8) Trail.Rebuild(T,Route);
}

float FField::Surface(int Id,float X,float Y,float T,FVector2D& Flow,FVector2D& Foam) const
{
    Flow=Foam=FVector2D::ZeroVector;
    if(Id==8){
        float Z=.024f*sinf(X*1.641f+Y*1.1f-2.42f*T)+.017f*cosf(Y*3.7f+X*1.6f+3.3f*T);
        return Z+Trail.Sample(X,Y,Flow,Foam);
    }
    float Wave=.054f*sinf(3.43f*X+.89f*Y-3.17f*T)+.018f*sinf(7*X-2.5f*Y-4.1f*T);
    float A=X*20+N/2,B=Y*20+N/2;
    if(A<0||A>=N-1||B<0||B>=N-1||RootChart.IsEmpty())return Wave;
    int I=int(A),J=int(B),K=I+N*J;
    FVector4f Q=FMath::Lerp(FMath::Lerp(RootChart[K],RootChart[K+1],A-I),
        FMath::Lerp(RootChart[K+N],RootChart[K+N+1],A-I),B-J);
    float Open=1.f/(1.f+Q.X);
    Flow=FVector2D(.62*Open,.84*Q.Y+.057*sinf(6*X-T));
    Foam=FVector2D(FMath::Min(.91f,Q.Z*(.68f+.21f*cosf(4*X-5*T))),FMath::Min(.68f,10*fabsf(Q.W)));
    return Wave*Open+Q.W+.012f*(1-Open)*sinf(17*X+4*Y-6*T);
}

void Animate(int Id,float T,Mesh& M)
{
    if(Id==8){Boat(M,T);return;}
    FRandomStream RNG(312);
    for(int I=0;I<45;++I){
        const double X=fmod(RNG.FRand()*11.+T*.39,11.)-6.;
        const double Y=RNG.FRandRange(-3.3f,.62f)+.105*sin(4*X+T);
        const V P(X,Y,.054*sin(3.43*X+.89*Y-3.17*T)+.018*sin(7*X-2.5*Y-4.1*T)+.014);
        V A=Rad(X*2+Y+I)*.087,B=Cross(A,Up)*.43;
        C Dye=I%3?C(.56f,.225f,.012f):C(.257f,.342f,.031f);
        Panel(M,P-A,P+B,P+A+Up*.018,P-B,Dye);
    }
}

void View(int Id,bool Alt,float T,V& Eye,V& Target)
{
    if(Id==9){
        Eye=Alt?V(-1.95,-.2,.445):V(-4.36,-2.39,1.31);
        Target=Alt?V(.27,1.3,.25):V(.98,.97,.58);
        return;
    }
    const auto Hull=Route(T);
    const V P(Hull.Centre.X,Hull.Centre.Y,0);
    const V D=V(Hull.Velocity.X,Hull.Velocity.Y,0).GetSafeNormal(),Right=Cross(Up,D);
    Eye=P-D*(Alt?4.4:6.68)+Right*(Alt?-2.9:1.73)+Up*(Alt?6.35:1.54);
    Target=P+D*(Alt?-1.7:.12)+Up*(Alt?.084:.71);
}
}
