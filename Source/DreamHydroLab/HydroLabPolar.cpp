// Ice front, brash and pack studies inspired by WateryJS src/ice (MIT).
// Copyright (c) 2026 Max Liebscher and WateryJS contributors.
#include "HydroLabPolar.h"
#include "HydroPolar.h"
#include "Interfaces/IPluginManager.h"
#include "Misc/AutomationTest.h"
#include "Math/Float16Color.h"

namespace LabPolar
{
using Vec=FVector;
using Pt=FVector2D;
using Col=FLinearColor;
using Mesh=FHydroLabMesh;
constexpr float Contact=1.72f;
constexpr float ImpactX=2.38f;
constexpr float ImpactY=-.65f;
constexpr float Period=12.f;
constexpr float Turn=2.f*UE_PI;
static float Sat(float A){ return FMath::Clamp(A,0.f,1.f); }
static float Noise(float A,float B){ return FMath::PerlinNoise2D(Pt(A,B)); }
static Col Tone(Col C,float Value,float Alpha=.68f){ return Col(C.R*Value,C.G*Value,C.B*Value,Alpha); }
static Vec Up(double Z){ return Vec(0,0,Z); }
static float Edge(float Y){return -3.55f+.77f*sinf(.9f*Y)+1.34f*sinf(.42f*Y+1);}

static float Heave(float X,float Y,float T,bool Pack)
{
    const float Gain=Pack?FHydroPolar::Attenuation((X-Edge(Y))*5,FHydroPolar::Freeze(T)):.52f;
    return FHydroPolar::Swell(X,Y,T,Gain);
}

float Surface(int Id,float X,float Y,float T,FVector2D& Flow,FVector2D& Foam)
{
    const bool Pack=Id==11;
    float Z=Heave(X,Y,T,Pack);
    Flow=Pt(.19f,.06f);
    Foam=Pt::ZeroVector;
    if(!Pack)
    {
        const float Age=FMath::Fmod(T,Period)-Contact;
        const float A=X-ImpactX,B=(Y-ImpactY)*.82f;
        const float D=sqrtf(A*A+B*B);
        float Crest;
        const float Lift=FHydroPolar::Burst(D,Age,4.9f,.55f,Crest);
        Z+=Lift;
        if(Age>0 && Age<6 && D<6)
        {
            const float Flare=FMath::SmoothStep(0.f,.18f,Age)*expf(-.9f*Age-.67f*D*D);
            Foam=Pt(Sat(Crest+Flare*2),Sat(Flare*3+.35f*Crest));
            Flow+=Pt(A,B)*((Crest+Flare)*2/(D+.24f));
        }
    }
    return Z;
}

void View(int Id,bool Alt,float T,Vec& Eye,Vec& Target)
{
    if(Id==10)
    {
        Eye=Alt?Vec(-6.1f,4.25f,1.18f):Vec(-7.4f,-3.6f,2.74f);
        Target=Alt?Vec(2.15f,-1.35f,.71f):Vec(4.4f,.1f,1.83f);
    }
    else
    {
        Eye=Alt?Vec(-6.3f,2.25f,10):Vec(-7.85f,-1.76f,.87f+.58f*Heave(-7.85f,-1.76f,T,true));
        Target=Alt?Vec(1.4f,-.4f,0):Vec(.65f,1.41f,-.66f);
    }
}

// Hard facets retain a different sky and sun contribution on either side of a crack.
static void Facet(Mesh& M,Vec A,Vec B,Vec C,Col Base,float Alpha)
{
    Vec N=((B-A)^(C-A)).GetSafeNormal();
    if(N.X>0) N=-N;
    const float Side=Sat(float(N|Vec(-.24f,-.76f,.57f)));
    const float Light=.68f+.45f*Side;
    const Col Tint=Tone(Base,Light,Alpha)+Col(.24f,.115f,.051f,0)*powf(Side,4);
    const int I=M.V(A,Tint);
    M.V(B,Tint); M.V(C,Tint);
    M.Tri(I,I+1,I+2);
}

// A chipped polyhedral serac with a sloping snow cap and darker submerged face.
static void Block(Mesh& M,Vec Base,Vec Size,int Seed,double Roll=0,double Pitch=0)
{
    FRandomStream R(Seed);
    const int Count=7;
    Vec Ring[4][Count];
    const FQuat Rot=FRotator(Pitch,0,Roll).Quaternion();
    const float Tint=.65f+.53f*R.FRand();
    const double Lean=(R.FRand()-.5f)*Size.Z*.39f;
    const double Slant=R.FRand()*.39f-.22f;
    for(int I=0; I<Count; ++I)
    {
        const double A=Turn*(I+.43f*R.FRand())/Count;
        const double U=cos(A),V=sin(A);
        const double Radius=.61f+.53f*R.FRand();
        const double Top=.84f+V*Slant+.28f*R.FRand();
        for(int J=0; J<4; ++J)
        {
            const double Scale=Radius*(J==3?.67f:(J==2?.93f:1.))*(.95f+.1f*R.FRand());
            const double H=J==0?0:(J==1?.20f+.12f*R.FRand():(J==2?Top*.84f:Top));
            Ring[J][I]=Base+Rot.RotateVector(Vec(U*Scale*Size.X+Lean*H,V*Scale*Size.Y,H*Size.Z));
        }
    }
    Vec Crest=Base+Rot.RotateVector(Vec(Lean,0,Size.Z*1.09f));
    for(int I=0;I<Count;++I)
    {
        const int Next=(I+1)%Count;
        for(int J=0;J<3;++J)
        {
            const Col Blue=J==0?Col(.036f,.211f,.341f):(J==1?Col(.26f,.595f,.79f):Col(.64f,.82f,.98f));
            const Col Colour=Tone(Blue,Tint*(.77f+.31f*R.FRand()));
            Facet(M,Ring[J][I],Ring[J][Next],Ring[J+1][Next],Colour,.22f);
            Facet(M,Ring[J][I],Ring[J+1][Next],Ring[J+1][I],Colour,.22f);
        }
        Facet(M,Ring[3][I],Ring[3][Next],Crest,Col(.99f,.90f,.87f),.68f);
        Facet(M,Ring[0][I],Ring[0][Next],Base,Col(.029f,.12f,.18f),.22f);
    }
}

static void Mountains(Mesh& M,bool Pack)
{
    // Ridged relief with broken snow lines. The distant range is lower in the pack study.
    constexpr int Seg=462;
    for(int L=0;L<2;++L)
    {
        for(int J=0;J<=40;++J) for(int I=0;I<=Seg;++I)
        {
            const float A=(I/float(Seg)-.5f)*4.55f;
            const float H=J/40.f;
            const float U=8.f*A+44*L;
            float Crest=1.f;
            for(int B=1;B<=16;B*=2) Crest-=FMath::Abs(Noise(U*B,43.f+L))*1.15f/B;
            const float Rough=Noise(3.9f*U,H*8)+Noise(9*U,H*15)*.37f;
            const float Slope=Noise(U*1.4f+H*1.7f,L+1.7f)+.47f*Rough;
            const float Height=(Pack?2.7f:13.2f)*(L?.73f:1.16f)*(.53f+.55f*Crest+.12f*Rough);
            const float Range=(Pack?42.f:21.f)+17*(1-L)+6*H+1.55f*Slope;
            const float Snow=FMath::SmoothStep(.54f,.7f,H+.3f*Slope+.12f*Rough);
            Col Rock=FMath::Lerp(Col(.012f,.023f,.065f),Col(.25f,.22f,.25f),Sat(.4f+Slope));
            Col Ice=FMath::Lerp(Col(.29f,.45f,.67f),Col(1.1f,.79f,.61f),Sat(.32f+Slope*1.24f));
            Col C=FMath::Lerp(Rock,Ice,Snow);
            const int K=M.V(Vec(cosf(A)*Range,sinf(A)*Range,H*Height-.31f),Tone(C,L?.73f:1.f,.93f));
            if(I&&J) M.Quad(K-Seg-2,K-Seg-1,K,K-1);
        }
    }
}

static void Front(Mesh& M)
{
    // Continuous terminus. Tall seracs split on meandering, narrow faults. The
    // fracture cuts notch the skyline as well as recessing into the wall.
    constexpr int Across=856, Vertical=130, Rows=Vertical+30;
    const int Offset=M.P.Num();
    for(int J=0;J<=Rows;++J)for(int I=0;I<=Across;++I)
    {
        const float Y=(I-Across/2)*.042f;
        const float H=FMath::Min(1.f,J/float(Vertical));
        const float In=FMath::Max(0,J-Vertical)*.19f;
        const float Shift=Y+.31f*Noise(Y*.85f,H*2.6f)+.37f*H+.041f*Noise(Y*9,7*H)+.14f*In;
        const float Crack=FMath::Square(Sat(1.f-8.6f*FMath::Abs(Noise(Shift*.82f,4.17f))));
        const float Slit=FMath::Square(Sat(1.f-5.7f*FMath::Abs(Noise(Shift*2.12f,1.61f))));
        const float Crevasse=Crack+.47f*Slit;
        const float Wear=Noise(Y*3.7f,H*4.3f+In)+.61f*Noise(Y*11.3f,H*17.f+In*5.f);
        const float Crown=4.75f+1.21f*Noise(.42f*Y,In*.4f)+.51f*Noise(1.44f*Y,In)
            +.61f*FMath::Sin(.71f*Y)+.48f*Wear-.96f*Crevasse+.25f*In;
        const float Z=-.58f+H*Crown;
        const float Layer=Noise(.6f*Y,6.1f*Z+Y*.55f+.47f*Noise(Y,1.8f*Z));
        const float Wash=FMath::Exp(-FMath::Square((Z-.18f+.075f*Wear)*3.3f));
        const float Hollow=1.f-FMath::SmoothStep(.25f,2.f,FMath::Abs(Y-ImpactY));
        const float Arch=Noise(Y*.32f,H*.85f)+.33f*Noise(1.83f*Y,H*2.45f);
        const float X=4.55f-.082f*FMath::Abs(Y)+1.27f*Arch+.22f*Wear+.041f*Layer
            +Crevasse*(.31f+.71f*H)+.46f*Wash+In+Hollow*.81f;
        const float Bright=Sat(.48f+.42f*H+.23f*Wear-.57f*Crevasse+.17f*Layer-.36f*Wash);
        const Col Blue=FMath::Lerp(Col(.002f,.056f,.14f),Col(.47f,.85f,1.04f),Bright);
        const float Snow=FMath::SmoothStep(.61f,1.02f,H+.16f*Wear-.19f*Crevasse+.05f*Layer);
        const Col C=FMath::Lerp(Blue,Col(.92f,.955f,1.04f),Snow);
        const int K=M.V(Vec(X,Y,Z),Tone(C,1,.22f));
        if(I&&J) M.Quad(K-Across-2,K-Across-1,K,K-1);
    }
    // Shade each worn ridge from its own slope. Sun catches the top and left faces.
    for(int J=0;J<=Rows;++J)for(int I=0;I<=Across;++I)
    {
        const int K=Offset+J*(Across+1)+I;
        const Vec AcrossFace=M.P[K+(I<Across)]-M.P[K-(I>0)];
        const Vec UpFace=M.P[K+(J<Rows)*(Across+1)]-M.P[K-(J>0)*(Across+1)];
        const Vec Normal=(UpFace^AcrossFace).GetSafeNormal();
        const float Lit=Sat(float(Normal|Vec(-.35f,-.74f,.57f)));
        M.Colors[K]=Tone(M.Colors[K],.54f+.62f*Lit,.22f)+Col(.24f,.13f,.065f,0)*Lit*Lit;
    }
    FRandomStream R(1173);
    // Ice-foot rubble and talus concentrate at the sheltered sides of the inlet.
    for(int I=0;I<470;++I)
    {
        const float Y=R.FRandRange(-15.f,15.f);
        if(FMath::Abs(Y-ImpactY)<1.8f) continue;
        const float W=.086f+.57f*FMath::Pow(R.FRand(),2.8f);
        const float X=3.92f-.078f*FMath::Abs(Y)+.64f*Noise(Y*.43f,2.1f)+R.FRand()*.65f;
        Block(M,Vec(X,Y,-.09f-.11f*W),Vec(W*1.17f,W*.91f,W*(.61f+R.FRand()*1.8f)),
            R.RandRange(1,74382),R.FRandRange(-55.f,55.f),R.FRandRange(-35.f,35.f));
    }
}

static void StaticPack(Mesh& M);

void Build(int Id,Mesh& M,bool bGpuPack)
{
    Mountains(M,Id==11);
    if(Id==10) Front(M);
    else if(bGpuPack) StaticPack(M);
}

// Drop from rest, then a damped rebound about the equilibrium draught.
static void Calve(Mesh& M,float T)
{
    const float Age=FMath::Fmod(T,Period)-Contact;
    FRandomStream R(920);
    for(int J=0;J<3;++J)for(int I=0;I<6;++I)
    {
        const float H=.43f+J*1.4f;
        const float Delay=.41f*J+.18f*R.FRand();
        const float Local=Age-Delay;
        const float Flight=sqrtf(2*H/9.81f);
        const float FlightTime=FMath::Clamp(Local+Flight,0.f,Flight);
        const float Fall=FlightTime/Flight;
        const float Rebound=FMath::Max(0.f,Local);
        const float Swing=expf(-1.52f*Rebound)*sinf(5.3f*Rebound);
        const float Split=(I-2.5f)*.53f;
        const float X=4.23f-.32f*FMath::SmoothStep(-1.56f,-.49f,Age)-Fall*(1.21f+.4f*R.FRand()+.68f*J)
            -(.65f+1.35f*R.FRand())*(1-expf(-.6f*Rebound));
        const float Y=ImpactY+Split*(1.f+.14f*Fall+.73f*(1-expf(-.97f*Rebound)))+.22f*R.FRand();
        const float Z=H-4.905f*FlightTime*FlightTime-.64f-.6f*Swing+Heave(X,Y,T,false);
        Block(M,Vec(X,Y,Z),Vec(.85f,.47f,1.8f),311+J*129+I*73,(R.FRand()-.5f)*Fall*48,(-24-23*R.FRand())*Fall-23*Swing);
    }
    // Spray streaks: ballistic paths and staggered launch directly at the debris line.
    for(int I=0;I<2050 && Age>0 && Age<2.7f;++I)
    {
        const float Delay=R.FRand(),Theta=R.FRand()*Turn;
        const float Speed=R.FRand()*3.77f+.35f, Rise=R.FRand()*5.84f+1.03f;
        const float Width=.0038f+.023f*R.FRand(), Along=R.FRand()*3.87f;
        const float A=Age-Delay;
        if(A<0 || A>2*Rise/9.81f) continue;
        const Vec Velocity(cosf(Theta)*Speed-1.35f,sinf(Theta)*Speed,Rise);
        const Vec Point=Vec(ImpactX-Delay*1.14f,ImpactY+Along-1.95f,.07f)+Velocity*A-Up(4.905f*A*A);
        const Vec Tip=(Velocity-Up(9.81f*A))*Width;
        const Vec Side(0,Width,0);
        const Col C=Col(.83f,1,1)*(.72f+.41f*Delay);
        const int K=M.V(Point+Tip,C);
        M.V(Point-Side,C); M.V(Point-Tip,C); M.V(Point+Side,C);
        M.Quad(K,K+1,K+2,K+3);
    }
}

// Voronoi cuts in the rest plane. Keep the seed's half of each bisector.
static void Cut(TArray<Pt>& P, Pt Other)
{
    TArray<Pt,TInlineAllocator<16>> Out;
    const double Limit=Other.SizeSquared()*.5f;
    for(int I=0;I<P.Num();++I)
    {
        const Pt A=P[I],B=P[(I+1)%P.Num()];
        const double U=(A|Other)-Limit,V=(B|Other)-Limit;
        if(U<=0) Out.Add(A);
        if(U*V<0) Out.Add(A+(B-A)*(U/(U-V)));
    }
    P.Reset();
    P.Append(Out.GetData(),Out.Num());
}

struct FPlate
{
    Mesh Shape;
    Pt Center;
    float Phase=0;
    float Openness=0;
    float Extent=0;
};

static void PlateGeometry(FPlate& Floe, const TArray<Pt>& Corners, FRandomStream& R)
{
    Mesh& M=Floe.Shape;
    const float High=.041f+.097f*R.FRand(), Depth=.31f+.51f*R.FRand();
    const float Snow=.65f+.34f*R.FRand();
    const Col Shade=Col(.47f,.63f,.85f), Dawn=Col(1.f,.745f,.63f);
    const float Ridge=R.FRand();
    const bool Pond=R.FRand()<.27f;
    const Col Middle=Pond ? Col(.14f,.37f,.53f) : FMath::Lerp(Shade,Dawn,R.FRand()*.72f);
    const float TopFinish=Pond?.44f:.68f;
    const int Core=M.V(Vec(0,0,High+.03f),Tone(Middle,Snow,TopFinish));
    const int Bottom=M.V(Vec(0,0,-Depth),Col(.05f,.14f,.21f));
    int Previous=0, First=0;
    for(int I=0;I<Corners.Num();++I)
    {
        const Pt A=Corners[I],B=Corners[(I+1)%Corners.Num()];
        const int Steps=FMath::Clamp(FMath::CeilToInt((B-A).Size()*3.3f),1,11);
        for(int J=0;J<Steps;++J)
        {
            const Pt Q=(A+(B-A)*(double(J)/Steps))*(.913f+.087f*R.FRand());
            const Vec V(Q.X,Q.Y,0);
            Floe.Extent=FMath::Max(Floe.Extent,float(Q.Size()));
            const float U=R.FRand();
            const float Crest=.008f+U*U*.061f;
            const float Open=Sat(.55f+.25f*U-.36f*float(Q.Y/(.1f+Q.Size())));
            const Col Cap=FMath::Lerp(Shade,Dawn,Open);
            const int N=M.V(V*(.36f+.42f*U)+Up(High+.035f*U),Tone(FMath::Lerp(Cap,Middle,U),Snow,TopFinish));
            M.V(V*.89f+Up(High+Crest),Tone(Cap,Snow,.68f));
            M.V(V+Up(High+Crest*.45f),Tone(Cap,Snow*.94f,.68f));
            M.V(V+Up(High+Crest*.45f),Col(.19f,.46f,.67f,.22f));
            M.V(V*(.96f+.045f*U)-Up(Depth*.2f),Col(.077f,.25f,.42f,.22f));
            M.V(V*.86f-Up(Depth),Col(.012f,.11f,.21f,.22f));
            if(!First) First=N;
            auto Stitch=[&](int L,int K){
                M.Tri(Core,L,K);
                M.Quad(L,L+1,K+1,K);
                M.Quad(L+1,L+2,K+2,K+1);
                M.Quad(L+3,K+3,K+4,L+4);
                M.Quad(L+4,K+4,K+5,L+5);
                M.Tri(Bottom,K+5,L+5);
            };
            if(Previous) Stitch(Previous,N);
            if(I==Corners.Num()-1 && J==Steps-1) Stitch(N,First);
            Previous=N;
            // Upturned rubble follows one pressure seam on each ridged plate.
            if((I==1 || I==2) && Ridge>.69f && Q.Size()>.63f)
            {
                const float W=.072f+.19f*R.FRand();
                Block(M,V*.81f+Up(High-.092f),Vec(W*1.2f,W,1.41f*W),R.RandRange(1,93014),-42+R.FRand()*64,-17);
            }
        }
    }
}

static TArray<FPlate> Partition()
{
    FRandomStream R(6138);
    TArray<FPlate> Plates;
    TArray<Pt> Seeds;
    // Broad plates alternate with fans of closely spaced chips along faults.
    for(int I=0;I<178;++I)
        Seeds.Emplace(R.FRandRange(-10.f,33.f),R.FRandRange(-31.f,31.f));
    for(int Band=0;Band<9;++Band)
    {
        const float Line=-3.55f+Band*4.1f;
        for(int J=0;J<43;++J)
        {
            const float Y=R.FRandRange(-24.f,24.f);
            const float X=Line+Y*.32f+2.14f*sinf(Y*.38f+Band)+R.FRandRange(-.82f,.82f);
            Seeds.Emplace(X,Y);
        }
    }
    for(Pt Seed:Seeds)
    {
        const float Inside=Seed.X-Edge(Seed.Y);
        if(Inside<0 || FMath::Abs(Seed.Y)>Seed.X*.82f+16.) continue;
        TArray<Pt> Corners={Pt(-6,-6),Pt(6,-6),Pt(6,6),Pt(-6,6)};
        for(Pt Other:Seeds)
        {
            const Pt D=Other-Seed;
            if(D.SizeSquared()>0 && D.SizeSquared()<97.) Cut(Corners,D);
        }
        if(Corners.Num()<3) continue;
        FPlate& Floe=Plates.AddDefaulted_GetRef();
        Floe.Center=Seed;
        Floe.Openness=.021f+.31f*FMath::Square(R.FRand())+.26f*expf(-Inside*.28f);
        Floe.Phase=R.FRand()*Turn;
        PlateGeometry(Floe,Corners,R);
    }
    return Plates;
}

static const TArray<FPlate>& PackGeometry()
{
    static const TArray<FPlate> Data=Partition();
    return Data;
}

static constexpr int MaxPlates=1024;

static void StaticPack(Mesh& M)
{
    const auto& Plates=PackGeometry();
    M.PlateUV.SetNumZeroed(M.P.Num());
    for(int I=0;I<Plates.Num();++I)
    {
        const FPlate& F=Plates[I];
        const int Start=M.P.Num();
        for(const Vec& Local:F.Shape.P)
        {
            M.P.Add(Vec(100*F.Center.X,100*F.Center.Y,0)+Local);
            M.Tex.Emplace(Local.X*.01,Local.Y*.01);
            M.PlateUV.Emplace((I+.5)/MaxPlates,Local.Z*.01);
        }
        M.Colors.Append(F.Shape.Colors);
        for(int Index:F.Shape.Idx) M.Idx.Add(Start+Index);
    }
}

bool FPack::Update(float Time,UTextureRenderTarget2D* Output,FString& Error)
{
    if(LastTime.IsSet() && LastTime.GetValue()==Time) return true;
    FDreamPipelineInvocation Job;
    Job.Trigger=TEXT("tick");
    if(Output) Job.ExternalTextures.Add(TEXT("Poses"),Output);
    Job.Scalars.Add(TEXT("Time"),Time);
    Job.Scalars.Add(TEXT("Frozen"),FHydroPolar::Freeze(Time));
    Job.Scalars.Add(TEXT("Melt"),FHydroPolar::Melt(Time));
    if(!LastTime.IsSet())
    {
        const auto Plugin=IPluginManager::Get().FindPlugin(TEXT("DreamHydro"));
        if(!Plugin){Error=TEXT("Missing DreamHydro");return false;}
        if(!Pipeline.LoadSharedFile(Plugin->GetBaseDir()/TEXT("DreamSource/Compute/IcePack.dcomp"),Error))return false;
        const auto& Plates=PackGeometry();
        if(Plates.Num()>MaxPlates){Error=TEXT("Ice atlas capacity exceeded");return false;}
        Job.Uploads.SetNum(2);
        auto& Seeds=Job.Uploads[0];
        auto& Extents=Job.Uploads[1];
        Seeds.Name=TEXT("Plates");
        Extents.Name=TEXT("Reach");
        Seeds.Bytes.SetNumZeroed(MaxPlates*sizeof(FVector4f));
        Extents.Bytes.SetNumZeroed(MaxPlates*sizeof(float));
        for(int I=0;I<Plates.Num();++I)
        {
            const auto& F=Plates[I];
            const FVector4f Data(F.Center.X,F.Center.Y,F.Phase,F.Openness);
            const float Radius=FMath::Max(.51f,F.Extent*.61f);
            FMemory::Memcpy(Seeds.Bytes.GetData()+I*sizeof(Data),&Data,sizeof(Data));
            FMemory::Memcpy(Extents.Bytes.GetData()+I*sizeof(Radius),&Radius,sizeof(Radius));
        }
    }
    if(!Pipeline.Execute(Job,Error))return false;
    LastTime=Time;
    return true;
}

static void Floes(Mesh& M,float T)
{
    const auto& Plates=PackGeometry();
    const float Freeze=FHydroPolar::Freeze(T), Melt=FHydroPolar::Melt(T);
    const float Settle=1.f-.86f*Freeze;
    for(const FPlate& F:Plates)
    {
        const float Angle=F.Phase+T*.56f;
        const float Free=F.Openness*Settle;
        const double X=F.Center.X+.34f*Free*cosf(Angle)+.24f*sin(.56f*T);
        const double Y=F.Center.Y+.38f*Free*sinf(Angle)+.21f*sin(.46f*T);
        const double Size=1.-Free-.09f*Melt;
        const double Yaw=.24f*Free*sinf(Angle*.72f);
        const double Cos=cos(Yaw)*Size, Sin=sin(Yaw)*Size;
        // The whole plate pitches with its footprint. Do not bend individual vertices.
        const double Reach=FMath::Max(.51f,F.Extent*.61f);
        const double Rise=Heave(X,Y,T,true);
        const double Dx=(Heave(X+Reach,Y,T,true)-Heave(X-Reach,Y,T,true))/(2*Reach);
        const double Dy=(Heave(X,Y+Reach,T,true)-Heave(X,Y-Reach,T,true))/(2*Reach);
        const int Offset=M.P.Num();
        for(Vec V:F.Shape.P)
        {
            const double U=V.X*Cos-V.Y*Sin, W=V.Y*Cos+V.X*Sin;
            M.P.Emplace(100*X+U,100*Y+W,100*Rise+U*Dx+W*Dy+V.Z*(1.-.41f*Melt));
        }
        M.Colors.Append(F.Shape.Colors);
        M.Tex.Append(F.Shape.Tex);
        for(int Index:F.Shape.Idx) M.Idx.Add(Offset+Index);
    }
}

static void Brash(Mesh& M,float T,bool Pack)
{
    FRandomStream R(2113);
    const float Age=FMath::Fmod(T,Period)-Contact;
    for(int I=0;I<235;++I)
    {
        const float Y=R.FRandRange(-10.f,10.f)+.14f*sinf(.44f*T+I);
        const float X=(Pack?Edge(Y)-R.FRand()*3.1f:R.FRandRange(-5.4f,3.7f))+.16f*cosf(.47f*T+I);
        const float U=R.FRand();
        const float Radius=.029f+.215f*U*U*U;
        if(!Pack && X>1.f && FMath::Abs(Y)<2.5f) continue;
        float Z=Heave(X,Y,T,Pack);
        float Pitch=10*sinf(1.5f*T+I);
        if(!Pack)
        {
            const float D=FMath::Sqrt(FMath::Square(X-ImpactX)+FMath::Square(.82f*(Y-ImpactY)));
            float Break;
            Z+=FHydroPolar::Burst(D,Age,4.9f,.55f,Break);
            Pitch+=27*Break;
        }
        const Vec P(X,Y,Z-Radius*.42f);
        if(I%12==0)
        {
            Block(M,P,Vec(.48f+.4f*U,.34f+.35f*U,Pack?.19f+.18f*U:.47f+.55f*U),2113+I,15,Pitch);
            continue;
        }
        // Small brash has a flat waterline and an oblique split edge.
        const Vec A=P+Vec(-Radius,-.34f*Radius,0),B=P+Vec(.32f*Radius,-Radius,0);
        const Vec C=P+Vec(Radius,.22f*Radius,0),D=P+Vec(.07f*Radius,Radius,0);
        const Vec Cap=P+Vec(.14f*Radius,-.1f*Radius,Radius*(.56f+.19f*U));
        Facet(M,A,B,Cap,Col(.73f,.9f,.98f),.68f);
        Facet(M,B,C,Cap,Col(.79f,.72f,.67f),.68f);
        Facet(M,C,D,Cap,Col(.52f,.77f,.94f),.68f);
        Facet(M,D,A,Cap,Col(.51f,.74f,.91f),.68f);
    }
}

void Animate(int Id,float T,Mesh& M,bool bGpuPack)
{
    if(Id==10) Calve(M,T);
    else if(!bGpuPack) Floes(M,T);
    Brash(M,T,Id==11);
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPackParity,"DreamHydro.Lab.PackGPU",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPackParity::RunTest(const FString&)
{
    FPack Pack;
    Mesh Rest,CPU;
    StaticPack(Rest);
    FString Error;
    TArray<uint8> Bytes;
    for(float T : {0.f,3.75f,18.f,35.f,48.f,0.f})
    {
        if(!Pack.Update(T,nullptr,Error) || !Pack.Readback(Bytes,Error)){AddError(Error);return false;}
        if(!TestEqual(TEXT("Pose texture"),Bytes.Num(),MaxPlates*2*8)) return false;
        CPU.Reset();
        Floes(CPU,T);
        if(!TestEqual(TEXT("Same topology"),CPU.P.Num(),Rest.P.Num()))return false;
        double MaxError=0;
        for(int I=0;I<Rest.P.Num();++I)
        {
            const int Index=int(Rest.PlateUV[I].X*MaxPlates);
            FFloat16Color Plane,Tilt;
            FMemory::Memcpy(&Plane,Bytes.GetData()+8*Index,8);
            FMemory::Memcpy(&Tilt,Bytes.GetData()+8*(Index+MaxPlates),8);
            const Pt P=Rest.Tex[I];
            const Pt D=P*float(Plane.R)+Pt(-P.Y,P.X)*float(Plane.G);
            const double Z=float(Tilt.R)+((P+D)|Pt(float(Tilt.G),float(Tilt.B)))+Rest.PlateUV[I].Y*float(Tilt.A);
            const Vec Moved=Rest.P[I]+Vec(D.X+float(Plane.B),D.Y+float(Plane.A),Z)*100.;
            MaxError=FMath::Max(MaxError,(Moved-CPU.P[I]).Size());
        }
        AddInfo(FString::Printf(TEXT("%d floes, %d vertices, %.3f s, max error %.4f cm"),PackGeometry().Num(),CPU.P.Num(),T,MaxError));
        TestTrue(TEXT("Half precision displacement within 3 mm"),MaxError<.3);
    }
    return true;
}
#endif
}
