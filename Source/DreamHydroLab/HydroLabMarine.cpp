#include "HydroLabMesh.h"
// WateryJS study environments. Geometry is in metres, with +Z up.
// Site profile, boot last and fracture topology adapted from WateryJS (MIT).
#include "HydroIceEdge.h"

namespace LabMarine
{
using Vec = FVector;
using Col = FLinearColor;
static const Vec Up(0,0,1);
static Vec Rad(double A) { return Vec(cos(A),sin(A),0); }
static float Ramp(float L,float H,float X)
{
    float U=FMath::Clamp((X-L)/(H-L),0.f,1.f);
    return U*U*(3-2*U);
}
static Col Lit(Col C,float A)
{
    return Col(C.R*A,C.G*A,C.B*A,C.A);
}
static Col Mix(Col A,Col B,float K)
{
    return A+(B-A)*K;
}

// Loft an indexed patch in meridian order.
template<class Sample>
static void Patch(FHydroLabMesh& M,int Rows,int Cols,Sample Emit)
{
    for(int I=0;I<=Rows;++I)
    for(int J=0;J<=Cols;++J)
    {
        const int K=Emit(float(I)/Rows,float(J)/Cols);
        if(I&&J) M.Quad(K-Cols-2,K-Cols-1,K,K-1);
    }
}
static void Rod(FHydroLabMesh& M,Vec A,Vec B,double R,double EndR,Col C,int N=7)
{
    Vec X,Y;
    (B-A).GetSafeNormal().FindBestAxisVectors(X,Y);
    Patch(M,1,N,[&](float U,float V)
    {
        const Vec D=X*cos(2*PI*V)+Y*sin(2*PI*V);
        return M.V(A+(B-A)*U+D*(R+(EndR-R)*U), Lit(C,.74+.27*D.Y+.26*D.Z+.10*U));
    });
}
static void Blob(FHydroLabMesh& M,Vec P,Vec Size,Col C,float Phase,int N=9,float Rough=.13f)
{
    Patch(M,5,N,[&](float U,float V)
    {
        double Lat=(U-.5)*PI, Ang=V*2*PI;
        Vec D=Rad(Ang)*cos(Lat)+Up*sin(Lat);
        float H=sin(D.Y*6+Phase)*cos(D.X*8-Phase)+.68*sin(D.Z*13+Phase+D.X*4);
        return M.V(P+D*Size*(1+H*Rough),Lit(C,.62+.39*D.Z+.18*D.Y+.10*D.X+.072*H));
    });
}
static void Headlands(FHydroLabMesh& M,int Scene)
{
    for(int Layer=0;Layer<2;++Layer)
    {
        double D=Layer?68:99;
        FRandomStream R(6158+Layer);
        Patch(M,4,520,[&](float U,float V)
        {
            double A=V*2*PI;
            double H=.082+.037*cos(A*8+Layer)+.026*sin(21*A)+.014*cos(39*A+Layer)+.006*sin(79*A)+.007*R.FRand();
            if(Scene==3) H*=.72;
            if(Scene==4) H=H*.29-.027-.012*cos(5*A);
            double Z=-.025+(H+.025)*U;
            Col C=Scene==5?Col(.235f,.39f,.49f,0):Col(.19f,.41f,.53f,0);
            if(Scene==5) C=Mix(C,Col(.83f,.95f,1),Ramp(.64f,.95f,U+R.FRandRange(-.13f,.13f)));
            return M.V((Rad(A)*(.82+.18*U)+Up*Z)*D,Lit(C,(Layer?.78:1.18)*(.95+.07*U+.04*cos(96*A))));
        });
    }
}

// Oblique sand bar from demo/lagoon/site.js, remapped from Three.js -Z to UE +X.
static double Sand(double X,double Y)
{
    double Along=.933*X-.36*(Y-2), Across=-.933*(Y-2)-.36*X+.01*Along*Along-.25*sin(.32*Along);
    double W=Across/(Across>=0?2.6:1.7);
    double Depth=.53+.022*FMath::Abs(Along)+(Across>=0?.79:1.46)*(1-exp(-W*W));
    // Eroded sand tongue along the right bank, with a shallow apron for the reef camera.
    double Beach=FMath::Square((X-7.1)/3.8)+FMath::Square((Y-5.1)/4.1);
    Depth=FMath::Min(Depth,-.31+Beach*.94+.047*sin(X*4.2+Y));
    return -Depth+.018*sin(4.65*(.6*Y-.8*X)+1.25*sin(X*.76))+.032*sin(X*1.7)*cos(2.5*Y);
}
static void Palm(FHydroLabMesh& M,Vec Base,float H,float Heading,FRandomStream& R)
{
    auto Stem=[&](double U) {return Base+H*(Up*U+Rad(Heading)*(.45*U-.24*U*U)+Rad(Heading+1.8)*(.085*sin(U*3)));};
    for(int I=0;I<24;++I)
    {
        float U=I/24.f;
        float W=H*(.023-.008*U);
        Rod(M,Stem(U),Stem((I+1)/24.),W*1.15,W,Lit(Col(.29f,.17f,.085f),R.FRandRange(.68f,1.15f)));
    }
    Vec P=Stem(1);
    for(int I=0;I<16;++I)
    {
        float K=I/15.f;
        Vec D=Rad(Heading+I*2.399),Side=Up^D;
        float L=H*R.FRandRange(.38f,.56f);
        auto Leaf=[&](float U){return P+L*(D*(U*(1-.4*K))+Up*((.28+K)*U-.79*U*U));};
        Col Green=Mix(Col(.038f,.126f,.017f),Col(.35f,.53f,.06f),K*K);
        for(int J=0;J<15;++J)
        {
            float U=J/15.f;
            Rod(M,Leaf(U),Leaf(U+1/15.f),L*.009*(1-U),L*.009*(1-U-.066),Green,3);
            for(int Sign=-1;Sign<=1;Sign+=2)
            {
                double W=L*(.06+.16*sin(U*PI))*R.FRandRange(.7f,1.15f);
                Vec Tip=Leaf(U+.075f)+(Side*Sign+D*.44-Up*(1.05-K*.53))*W;
                Col C=Lit(Green,R.FRandRange(.66f,1.36f));
                int A=M.V(Leaf(U),C), B=M.V(Leaf(U+.07f),C), E=M.V(Tip,Lit(C,1.37f));
                M.Tri(A,B,E);
            }
        }
    }
}
static void Island(FHydroLabMesh& M,Vec Center,double Radius,int Palms,FRandomStream& R)
{
    auto Point=[&](double U,double A)
    {
        double K=1+.09*sin(3*A)+.09*cos(5*A)+.035*cos(11*A);
        double Z=.17-.20*U*U+.018*U*cos(A*8)+.009*U*sin(A*17);
        return Center+Radius*(U*K*Rad(A)*Vec(.72,1.2,1)+Up*Z);
    };
    Patch(M,20,115,[&](float U,float V)
    {
        Vec P=Point(U*1.26,2*PI*V);
        Col C=Mix(Col(.45f,.31f,.17f), Col(.96f,.8f,.52f),Ramp(.01f,.21f,P.Z));
        C=Mix(Col(.15f,.19f,.045f),C,Ramp(.28f,.50f,U));
        return M.V(P,Lit(C,R.FRandRange(.9f,1.04f)));
    });
    // Bluff fragments are partly buried and darken the contact line.
    for(int J=0;J<70;++J)
    {
        double A=J*2.399;
        Vec P=Point(R.FRandRange(.82f,.97f),A);
        double W=Radius*R.FRandRange(.005f,.048f);
        Blob(M,P-Up*(.23*W),Vec(1,.77,.57)*W,Col(.17f,.123f,.091f),J,6,.21f);
    }
    for(int I=0;I<Palms;++I)
    {
        double A=2*PI*I/Palms;
        Vec P=Point(R.FRandRange(.18f,.58f),A)-Up*.17;
        Palm(M,P,Radius*R.FRandRange(.51f,.91f),A,R);
    }
    for(int I=0;I<100;++I)
    {
        float U=R.FRandRange(.11f,1.f);
        Vec P=Point(U,R.FRand()*6.28);
        Col C=U<.61?Mix(Col(.033f,.153f,.031f),Col(.31f,.45f,.068f),R.FRand()):Col(.27f,.22f,.14f);
        Blob(M,P,Vec(1,1,.8)*(Radius*R.FRandRange(.024f,.136f)),C,I);
    }
}
// Plates grow in terraces with a scalloped, pale feeding rim. The lip and
// interior use different ring heights, so they read clearly from low angles.
static void TableCoral(FHydroLabMesh& M,Vec P,double Radius,Col Color,float Phase)
{
    Patch(M,4,14,[&](float U,float V)
    {
        double A=V*2*PI;
        double Lobe=sin(5*A+Phase)+.43*cos(8*A-Phase);
        double W=FMath::Min(1.,1.21*U+.08)*(1+.12*Lobe);
        double H=.41*W+.093*sin(3*A+Phase)*W+.028*Lobe*W-(U>.9?.143:0);
        Col Tone=Mix(Lit(Color,.28f+U),Col(.99f,.78f,.47f,.58f),U>.64&&U<.92?.51f:.06f);
        return M.V(P+Radius*(Rad(A)*W+Up*H),Tone);
    });
}
static void SeaFan(FHydroLabMesh& M,Vec P,double H,float Angle,Col Hue)
{
    Vec Across=Rad(Angle);
    Vec Drift=Rad(Angle+1.57);
    auto FanPoint=[&](double U,double V)
    {
        double A=1.36*V+.054*sin(U*19+V*5);
        return P+H*(Up*(U*(.32+.68*cos(A)))+Across*(.76*U*sin(A))
            +Drift*(.126*U*sin(A*4.3+U*3)));
    };
    for(int I=0;I<11;++I)
    {
        double V=I*.2-1;
        for(int J=0;J<5;++J)
        {
            double U=J*.2;
            Vec Next=FanPoint(U+.2,V);
            Col Branch=Mix(Lit(Hue,.3f),Hue,U);
            Rod(M,FanPoint(U,V),Next,H*(.023-.015*U),H*(.02-.017*U),Branch,3);
            if(I<10&&J>1)
                Rod(M,Next,FanPoint(U+.17,V+.2),H*.006,H*.004,Hue,3);
        }
    }
}
static void Lagoon(FHydroLabMesh& M)
{
    FRandomStream R(6138);
    Vec Beds[]={{-1.3,-2,1.22},{-.29,-1,1.06},{.85,-.95,.62},{-1.16,2.36,1.23},
        {.2,2.59,.78},{1.16,3.4,1.12},{3.8,2.35,1.8},{4,-3.67,1.58},{6.2,-2.8,.92},
        {-.55,-3.55,1.24},{2.15,-4.2,1.1},{2.6,.11,.65},{7.7,.62,1.46},{-2.7,-1.53,.54},
        {4.8,-.20,1.11},{5.6,-1.05,.73},{3.26,-1.65,.79},{.88,1.32,.53},
        {-.43,3.84,.83},{2.25,2.17,.69},{-.8,-.12,.48},{1.88,-2.96,.84}};
    Patch(M,219,219,[&](float U,float V)
    {
        auto Map=[](double T){ T=2*T-1; return 8*T+46*T*T*T; };
        double X=Map(U)+1, Y=Map(V), Z=Sand(X,Y);
        float Shade=1;
        for(Vec B:Beds) Shade*=.39f+.61f*Ramp(.34f,1.18f,Vec(X-B.X,Y-B.Y,0).Size()/B.Z);
        Col C=Mix(Col(.27f,.53f,.49f),Col(.85f,.82f,.54f),Ramp(-2.45f,-.51f,Z));
        C=Mix(C,Col(.44f,.307f,.168f),Ramp(-.21f,.04f,Z));
        C=Mix(C,Col(.98f,.82f,.57f),Ramp(.017f,.17f,Z));
        C.A=.79f;
        double Ripples=sin(18.5*X-7.4*Y+1.6*sin(Y*2.4+.53*X));
        return M.V(Vec(X,Y,Z),Lit(C,Shade*(.94+.077*Ripples+.038*Ripples*Ripples+.06*R.FRand())));
    });
    Col Hues[]={{.81f,.085f,.16f},{.4f,.033f,.36f},{.96f,.31f,.071f},{.2f,.047f,.41f},{.76f,.09f,.32f}};
    for(int I=0;I<int(UE_ARRAY_COUNT(Beds));++I)
    {
        Vec B=Beds[I];
        int Density=FMath::Clamp(int(B.Z*61.),24, 80);
        for(int J=0;J<Density;++J)
        {
            double A=J*2.399;
            Vec P=Vec(B.X,B.Y,0)+Rad(A)*(B.Z*sqrt(double(J)/Density)*(.9+.18*cos(3*A+I)));
            P.Z=Sand(P.X,P.Y);
            if(P.Z>-.24) continue;
            double W=FMath::Min(.30,-P.Z*.401)*R.FRandRange(.45f,1.07f)*FMath::Min(1.,B.Z+.22);
            Col C=Lit(Hues[(I+(J>Density*.65?2:0))%5],R.FRandRange(.64f,1.2f));
            C.A=.58f;
            Blob(M,P,Vec(1,.91,1.12)*W,C,J,8,.19f);
            if(J%13==1)
            {
                for(int K=0;K<3;++K)
                    TableCoral(M,P+(Rad(K*2.4)*.41+Up*(.68+K*.26))*W,W*(1.18-.19*K),C,J+K*.31f);
            }
            else if(J==3)
            {
                SeaFan(M,P,W*2.09,1.1f+.48f*sin(I),Col(.93f,.128f,.136f,.58f));
            }
            else if(J%7==0)
            {
                for(int K=0;K<7;++K)
                {
                    Vec D=Rad(2.399*K);
                    Vec Q=P+(D*R.FRandRange(.42f,1.33f)+Up*1.32)*W;
                    Rod(M,P,Q,W*.19,W*.132,C,4);
                    for(int L=-1;L<2;++L)
                    {
                        Vec End=Q+(Up*R.FRandRange(.27f,.66f)+Rad(K+L*2)*.42)*W;
                        Rod(M,Q,End,W*.13,W*.046,Mix(C,Col(1,.61f,.3f,.58f),.34f),4);
                    }
                }
            }
        }
    }
    for(int I=0;I<740;++I)
    {
        double X=R.FRandRange(-4,12), Y=R.FRandRange(-7,7);
        Vec P(X,Y,Sand(X,Y));
        if(I%3==0)
            Blob(M,P,Vec(1,.76,.58)*R.FRandRange(.036f,.23f),Col(.22f,.24f,.15f),I,6);
        else if(P.Z<-.58 && sin(X*2+Y*1.44)>.09)
        {
            for(int J=0;J<12;++J)
            {
                Vec D=Rad(J*2.39), Side=Up^D;
                double L=R.FRandRange(.21f,.48f), W=R.FRandRange(.009f,.028f);
                Col C=Mix(Col(.018f,.216f,.115f,.36f),Col(.27f,.45f,.038f,.36f),R.FRand());
                Patch(M,4,1,[&](float U,float V)
                {
                    Vec At=P+D*(L*(.06+.49*U*U))+Up*(L*(1.33*U-.52*U*U));
                    At+=Vec(.093*U*U,.03*sin(U*4+I)*U,0)+Side*((2*V-1)*W*(1-.965*U*U));
                    return M.V(At,Lit(C,.18+U*(.77+.31*V)));
                });
            }
        }
    }
    for(int J=0;J<94;++J)
    {
        Vec P=Vec(7.1,5.1,0)+Rad(J*2.399)*R.FRandRange(1.75f,2.67f);
        P.Z=Sand(P.X,P.Y);
        double W=J%12==0?.36:R.FRandRange(.034f,.16f);
        Blob(M,P,Vec(1,.8,.63)*W,Col(.24f,.208f,.154f),J,8,.19f);
    }
    Island(M,Vec(16,10,0),6.8,6,R);
    Island(M,Vec(28,-19,0),9.8,5,R);
    Island(M,Vec(41,-3,0),5.4,3,R);
}

static void Buoy(FHydroLabMesh& M,float T,const FHydroOcean& Ocean,float Amplitude)
{
    // Sample the same surface as the water mesh, smoothing pitch over the hull.
    float X=3.8f+.15f*cos(1.8f*T),Y=-3.6f+.12f*sin(T);
    auto Z=[&](float A,float B){return Amplitude*Ocean.Height(X+A,Y+B);};
    Vec P(X,Y,.66*Z(0,0)+.085*(Z(.45f,0)+Z(-.45f,0)+Z(0,.45f)+Z(0,-.45f)));
    Vec N=Vec(Z(-.58f,0)-Z(.58f,0),Z(0,-.58f)-Z(0,.58f),2.42).GetSafeNormal();
    Vec AxisX=(Vec(0,1,0)^N).GetSafeNormal(),AxisY=N^AxisX;
    auto Point=[&](double A,double Radius,double H)
    {
        return P+N*H+(AxisX*cos(A)+AxisY*sin(A))*Radius;
    };
    Col Red(.89f,.068f,.011f),Metal(.073f,.096f,.105f),White(.94f,.95f,.86f),Rubber(.014f,.019f,.022f);
    auto Ring=[&](double H,double H1,double R0,double R1,Col C)
    {
        Patch(M,1,32,[&](float U,float V)
        {
            float A=2*PI*V;
            return M.V(Point(A,U?R1:R0,U?H1:H),Lit(C,H==H1?1:.67+.33*sin(A+.58)+.12*U));
        });
    };
    Ring(-.52,-.045,.26,.61,Metal);
    Ring(-.045,.21,.61,.61,Red);
    Ring(.21,.25,.62,.62,Rubber);
    Ring(.25,.36,.61,.51,Red);
    Ring(.36,.36,.51,.237,Red);
    Ring(.36,.48,.237,.195,Metal);
    Ring(.48,.79,.195,.157,Red);
    Ring(.79,.99,.157,.13,White);
    Ring(.99,1.17,.13,.105,Red);
    Ring(1.17,1.22,.24,.24,Metal);
    Ring(1.22,1.22,.24,0,Metal);
    Ring(1.22,1.37,.088,.088,Col(1,.49f,.082f,0));
    Ring(1.37,1.41,.104,.014,Red);
    Ring(1.41,1.71,.013,.009,Metal);
    for(int J=0;J<18;++J)
    {
        float A=2*PI*J/18;
        Rod(M,Point(A,.451,.595),Point(A+PI/9,.451,.595),.012,.012,White,5);
        if(J%3==0)
        {
            Rod(M,Point(A,.451,.354),Point(A,.451,.595),.013,.013,White,5);
            Rod(M,Point(A,.315,.354),Point(A,.187,1.175),.016,.016,Red,5);
        }
    }
    // Distant gulls with articulated wings.
    for(int J=0;J<7;++J)
    {
        float Q=T*.092f+J*.137f;
        Vec Center(32+J*1.3,21*sin(Q)-9,5.05+1.17*cos(T*.53+J*2.4)+.27*J);
        double Flap=.27*sin(T*5.2+J*1.43);
        for(int Side=-1;Side<=1;Side+=2)
        {
            Vec Elbow=Center+Vec(.1,.37*Side,.16+Flap*.5);
            Vec Tip=Center+Vec(.07,.86*Side,.12+Flap*1.48);
            int A=M.V(Center-Vec(.16,0,0),White), B=M.V(Center+Vec(.16,0,0),Metal);
            int C=M.V(Elbow+Vec(.1,0,0),Metal),D=M.V(Elbow-Vec(.12,0,0),White);
            M.Quad(A,B,C,D); M.Tri(C,D,M.V(Tip,Metal));
        }
    }
}

// The cuts share vertices before the weight arrives. Off-line triangulation
// keeps both the concave parent sheet and each free shard watertight.
struct FShard
{
    const char* Loop;
    const char* Tris;
    double Lag, DX, DY, Pitch, Roll;
    bool Pinned;
};
static const FShard IceCuts[]={
    {"qrabcdeABCDERSQPONMLKJIijklmnop","deAcdADERDRSJIiSQPcABbcBDSPJijbBCLKJMLJabCJjkDPONMJaCDNJkONkraDrDOOklpqrlmnprOopOOlnOno",0,0,0,0,0,false}, // plate
    {"BCDEW","EWBBCDEBD",0.04,0.001,0,0,0,true}, // heel
    {"ABW","BWA",0.015,0.002,-0.002,0,0.03,true}, // ball
    {"ATUGFW","WATUGFWTUWUF",0,0.015,-0.004,0,0.06,true}, // toe
    {"eATf","eATTfe",0.09,0.009,-0.016,-0.14,0.043,false}, // back
    {"fTUHg","UHgfTUfUg",0.01,0.026,-0.019,-0.27,0.23,false}, // wedge
    {"gHIh","gHIhgI",0.016,0.018,-0.012,-0.12,0.54,false}, // lip
    {"hIi","Iih",0.15,0.016,-0.007,0.06,0.12,false}, // tip
    {"UHVG","GUHVGH",0.035,0.034,0.006,0.42,0.15,false}, // chip
    {"HVI","VIH",0.075,0.026,0.004,-0.08,0.24,false}, // blade
    {"GVIJK","VIJKGVJKV",0.069,0.012,0.009,0.05,0.139,false}, // sail
    {"WEF","WEF",0.076,0.002,0.001,-0.025,-0.03,true}, // heelChip
    {"FGKL","FGKKLF",0.114,0.01,0.004,-0.04,0.07,false}, // wing
    {"EFLMQR","LMQQREEFLQEL",0.17,-0.004,0.003,0.017,-0.008,false}, // keel
    {"QMNOP","NOPPQMNPM",0.25,-0.001,0.002,0.01,0,false}, // spur
    {"QRS","QRS",0.21,0,0,0.017,0.024,false}, // shiver
};
static Vec Anchor(char Key)
{
    static const Vec Points[]={

        Vec(0.415,-0.295,0),Vec(0.267,-0.173,0),Vec(0.182,-0.094,0),Vec(0.143,-0.062,0),
        Vec(0.082,-0.023,0),Vec(0.043,0.001,0),Vec(0.012,0.034,0),Vec(-0.013,0.132,0),
        Vec(-0.047,0.196,0),Vec(-0.073,0.286,0),Vec(-0.103,0.454,0),Vec(-0.145,0.97,0),
        Vec(-0.19,2.1,0),Vec(-1.45,2.1,0),Vec(-1.45,-1.6,0),Vec(1.45,-1.6,0),
        Vec(1.45,-0.62,0),Vec(0.805,-0.434,0),Vec(0.103,-0.111,0),Vec(0.087,-0.186,0),
        Vec(0.094,-0.279,0),Vec(-0.061,-0.287,0),Vec(-0.069,-0.143,0),Vec(-0.058,-0.079,0),
        Vec(-0.04,-0.022,0),Vec(-0.027,0.018,0),Vec(-0.056,0.116,0),Vec(-0.098,0.087,0),
        Vec(-0.113,-0.014,0),Vec(-0.206,-0.09,0),Vec(-0.312,-0.134,0),Vec(-0.399,-0.219,0),
        Vec(-0.467,-0.305,0),Vec(-0.251,-0.295,0),Vec(-0.177,-0.207,0),Vec(-0.118,-0.193,0),
        Vec(-0.141,-0.234,0),Vec(0.043,-0.043,0),Vec(-0.016,-0.009,0),Vec(-0.058,0.035,0),
        Vec(-0.002,-0.101,0),
    };
    return Points[Key>='a'?Key-'a':Key-'A'+18];
}

constexpr double MacroScale=9.;
constexpr double Freeboard=.009;
static void Boot(FHydroLabMesh& M,double T,double Bend)
{
    // Ankle roll, heel plant, toe strike and recovery are timed separately.
    double Step=Ramp(.04f,.74f,T), Roll=Ramp(.72f,1.19f,T), Lift=Ramp(3.08f,4.25f,T);
    double Pitch=.315*(1-Roll)+.24*Lift-atan(Bend/.275);
    double Rise=.23*(1-Step)+.50*Lift;
    double Ankle=-.292+.062*cos(Pitch)-.68*(1-Step)-.68*Lift;
    auto Foot=[&](double X,double Y,double Z)
    {
        return MacroScale*Vec(-Y,Ankle+X*cos(Pitch)-Z*sin(Pitch),
            Freeboard+Rise+.062*sin(Pitch)+X*sin(Pitch)+Z*cos(Pitch));
    };
    // Cross-sections of the WateryJS winter boot, ordered heel to toe.
    static const Vec Last[]={
        {-.069,.0001,.052},{-.064,.029,.123},{-.051,.045,.147},{-.025,.051,.172},{.008,.052,.186},
        {.037,.051,.176},{.056,.05,.144},{.074,.049,.119},{.089,.049,.106},{.105,.052,.097},
        {.132,.055,.086},{.15,.056,.08},{.17,.055,.076},{.19,.052,.073},{.206,.045,.069},
        {.219,.031,.061},{.225,.015,.05},{.226,.0001,.035}
    };
    auto Cross=[](double X)
    {
        int I=1;
        while(I<17&&X>Last[I].X) ++I;
        Vec A=Last[I-1],B=Last[I];
        return A+(B-A)*FMath::Clamp((X-A.X)/(B.X-A.X),0.,1.);
    };
    auto Tread=[](double X)
    {
        return .011*exp(-FMath::Square((X-.037)/.041))+.017*FMath::Square(FMath::Max(0.,(X-.174)/.055));
    };
    auto Spow=[](double X,double Power){return (X<0?-1:1)*pow(FMath::Abs(X),Power);};
    auto Upper=[&](double X,double A,double Extra)
    {
        Vec S=Cross(X);
        double H=.023+Tread(X)*.68;
        double W=.00165*sin(X*206+2.6*sin(A))*exp(-FMath::Square((X-.117)/.024));
        return Foot(X,(S.Y+Extra)*Spow(cos(A),.74),H+Spow(sin(A),.84)*(S.Z-H+W+Extra));
    };
    Col Leather(.039f,.048f,.067f,.68f), Dark(.009f,.013f,.021f,.68f), Cord(.088f,.073f,.061f,.68f);
    for(int Layer=0;Layer<3;++Layer)
    {
        double Lo=Layer==0?0.:(Layer==1?.022:.026), Hi=Layer==0?.022:(Layer==1?.026:.032);
        Patch(M,52,14,[&](float U,float V)
        {
            double X=-.069+.295*U,R=Cross(X).Y,A=V*2*PI;
            double Z=Tread(X)+Lo+(Hi-Lo)*(.5+.5*Spow(sin(A),.3));
            Vec P=Foot(X,(R+(Layer==1?.004:.003))*Spow(cos(A),.42),Z);
            return M.V(P,Lit(Layer==1?Cord:Dark,.62+.26*sin(A)+.13*cos(262*X)));
        });
    }
    Patch(M,64,32,[&](float U,float V)
    {
        double X=-.069+.295*U,A=PI*V;
        bool Toe=X>.161+.023*sin(A);
        Col C=Toe?Col(.046f,.035f,.026f,.68f):Leather;
        C=Mix(C,Col(.14f,.083f,.04f,.68f),.74f*Ramp(.04f,.18f,X)*Ramp(-.12f,.92f,sin(A)));
        if(X<.068&&sin(A)<.42+.23*sin(26*X)) C=Dark;
        if(X<.139&&X>.014&&FMath::Abs(cos(A))<.28) C=Dark;
        float Shade=.38+.67*sin(A)-.14*cos(A)+.26*Ramp(.08f,.212f,X);
        Shade*=.89+.11*cos(37*X+4*A)+.032*sin(A*47+X*328);
        return M.V(Upper(X,A,Toe?.002:0),Lit(C,Shade));
    });
    // Raised leather piping, a reinforced heel, and snow caught along the welt.
    FRandomStream Beads(1831);
    for(int I=0;I<186;++I)
    {
        double X=Beads.FRandRange(-.059f,.209f),A=Beads.FRandRange(.15f,3.02f);
        Vec P=Upper(X,A,X>.161+.023*sin(A)?.0028:.0007);
        double Radius=Beads.FRandRange(.0021f,.0062f);
        Col Spark=Lit(Col(.54f,.67f,.81f,.68f),Beads.FRandRange(.13f,.93f));
        int K=M.V(P+Up*Radius,Spark);
        M.V(P-Vec(0,Radius,Radius),Spark); M.V(P+Vec(0,Radius,-Radius),Spark);
        M.Tri(K,K+1,K+2);
    }
    for(int Side=-1;Side<=1;Side+=2)
    {
        auto Panel=[&](double U)
        {
            double X=-.059+.123*U;
            double A=.49+.23*sin(26*X);
            return Upper(X,Side==1?A:PI-A,.0014);
        };
        for(int I=0;I<21;++I)
        {
            double U=I/21.;
            Rod(M,Panel(U),Panel(U+1./21.),.011,.011,Dark,4);
            auto Cap=[&](double V)
            {
                double A=(Side==1?V:2-V)*PI*.5;
                return Upper(.161+.023*sin(A),A,.0021);
            };
            Rod(M,Cap(U),Cap(U+1./21.),.006,.006,Dark,4);
        }
        for(int I=0;I<43;++I)
        {
            double X=-.056+.00615*I;
            auto Stitch=[&](double A){return Foot(A,Side*(Cross(A).Y+.0036),Tread(A)+.027);};
            Rod(M,Stitch(X),Stitch(X+.0036),.004,.004,Col(.18f,.195f,.208f,.68f),3);
        }
        for(int I=0;I<6;++I)
        {
            auto Lace=[&](double U)
            {
                double X=.136-.0175*(I+U),A=PI*.5+Side*(1-2*U)*.44;
                return Upper(X,A,.005+.003*sin(U*PI)+.0017*Side);
            };
            Vec Eye=Lace(0);
            Vec Right(0,1,0), Front=Vec(1,0,.48*Side).GetSafeNormal();
            Patch(M,1,11,[&](float U,float V)
            {
                double A=2*PI*V;
                return M.V(Eye+(Right*cos(A)+Front*sin(A))*(.025+.023*U),
                    Lit(Col(.31f,.26f,.19f,.68f),.48+.43*cos(A)+.37*U));
            });
            Blob(M,Eye-Up*.009,Vec(.027,.03,.015),Dark,I,6,.02f);
            for(int J=0;J<6;++J) Rod(M,Lace(J/6.),Lace((J+1)/6.),.021,.021,Cord,6);
        }
    }
    // Expand the cuff above the flex point. Separate sinusoidal folds move the
    // seam and the fabric together as the shin leans into the step.
    Vec Bottom=Foot(0,0,.092);
    Patch(M,62,44,[&](float U,float V)
    {
        double H=.046+.62*U,A=V*2*PI;
        double F=H+.016*sin(3*A+.5)+.013*cos(A)-.019*sin(2*A+H*7.4);
        double R=.073+.013*U+.012*(1-exp(-U*14))+.0067*sin(92*F)+.0054*cos(139*F+A);
        double Lean=-.20*(1-Roll)+.11*Roll+.12*Lift;
        Vec P=Bottom+MacroScale*Vec(-R*sin(A),R*1.12*cos(A)+H*Lean,H+.004*sin(3*A));
        float Shade=.68+.33*cos(A)+.21*sin(92*F+.84)+.22*cos(139*F+A+1.2);
        if(U<.032||FMath::Abs(V-.23f)<.012f||FMath::Abs(V-.73f)<.012f) Shade*=.38f;
        return M.V(P,Lit(Col(.022f,.033f,.049f,.68f),Shade));
    });
}

static void Ice(FHydroLabMesh& M,float Time,float IceThicknessMm)
{
    double T=FMath::Fmod(Time,10.f);
    FHydroIceEdge Edge;
    Edge.ThicknessMm=FMath::Clamp(double(IceThicknessMm),8.,75.);
    const FHydroIceEdgeResponse State=Edge.Evaluate(T);
    const double Thickness=Edge.ThicknessMm*.001;
    const double Load=State.Pressure, Release=State.Unload;
    double Reset=1-Ramp(8.75f,9.95f,T);
    double Bend=State.BendMetres+State.DropMetres;
    double Shade=Ramp(.32f,.76f,T)*(1-Ramp(3.08f,3.77f,T));
    FRandomStream R(1937);
    for(const FShard& Cut:IceCuts)
    {
        bool Base=&Cut==IceCuts;
        Vec Pivot(0,0,0);
        int Count=0;
        for(const char* K=Cut.Loop;*K;++K) { Pivot+=Anchor(*K); ++Count; }
        Pivot/=Count;
        double Winding=0;
        for(int I=0;I<Count;++I)
            Winding+=(Anchor(Cut.Loop[I])^Anchor(Cut.Loop[(I+1)%Count])).Z;
        double Age=FMath::Max(0.,State.FreeSeconds-Cut.Lag);
        double Split=Ramp(0,.36f,Age);
        double Drift=(.65*Split+.35*(1-exp(-Age*1.65)))*Reset;
        double Bounce=exp(-FMath::Max(0.,Age-.19)*2.65)*sin((Age-.19)*13);
        double Swing=Ramp(0,.17f,Age)*(1+.19*Bounce)*(1-.97*Ramp(.22f,.85f,Age))*Reset;
        double Pinned=Cut.Pinned?1-Release:0;
        double Slide=Drift*(1-.90*Pinned);
        auto Pose=[&](Vec P)
        {
            if(!Base)
            {
                Vec D=P-Pivot;
                double Roll=Swing*(D.X*Cut.Pitch+D.Y*Cut.Roll)*(1-Pinned);
                P.Z+=Roll+(.004*Bounce+.0021*sin(Age*4+Pivot.X*34))*Slide;
                P.Z-=Cut.Pinned?Bend*(P.Y+.292)/.275:0;
                P+=Vec(-Cut.DY-D.Y*Cut.DX*3,Cut.DX+D.X*Cut.DX*3,0)*Slide;
                P-=D*(.015*State.Opened*Reset+.031*Slide);
            }
            return MacroScale*(P+Up*Freeboard);
        };
        auto Tint=[&](Vec P)
        {
            double F=.42+.18*sin(24*P.X+2*sin(29*P.Y))+.121*cos(57*P.Y-6*P.X)+.097*sin(181*P.X+58*P.Y);
            double D=FMath::Sqrt(FMath::Square(P.X)+FMath::Square(FMath::Max(0.,FMath::Abs(P.Y+.153)-.096)));
            double Shadow=1-.89*Shade*(1-Ramp(.043f,.091f,D));
            Col Frost=Mix(Col(.027f,.059f,.113f,.44f),Col(.181f,.295f,.365f,.44f),F);
            Frost=Mix(Frost,Col(.56f,.72f,.86f,.44f),Ramp(.69f,.89f,F)*.55f);
            return Lit(Frost,Shadow*(1+Swing*Cut.Roll));
        };
        for(const char* K=Cut.Tris;*K;K+=3)
        {
            Vec A=Anchor(K[0]),B=Anchor(K[1]),C=Anchor(K[2]);
            const int N=Base?15:6;
            int Prev=0;
            for(int I=0;I<=N;++I)
            {
                int Row=0;
                for(int J=0;J<=N-I;++J)
                {
                    Vec P=A+((B-A)*I+(C-A)*J)/N;
                    int Id=M.V(Pose(P),Tint(P));
                    if(!J) Row=Id;
                    if(I)
                    {
                        M.Tri(Prev+J,Prev+J+1,Id);
                        if(J) M.Tri(Prev+J,Id,Id-1);
                    }
                }
                Prev=Row;
            }
            int U=M.V(Pose(A-Up*Thickness),Col(.039f,.098f,.131f));
            int V=M.V(Pose(B-Up*Thickness),Col(.042f,.094f,.14f));
            M.Tri(U,V,M.V(Pose(C-Up*Thickness),Col(.035f,.097f,.125f)));
        }
        for(int I=0;I<Count;++I)
        {
            char A=Cut.Loop[I],B=Cut.Loop[(I+1)%Count];
            Vec P=Anchor(A),Q=Anchor(B);
            bool Rim=A>='a'&&B>='a';
            Vec Inward=(Up^(Q-P)).GetSafeNormal()*(Winding<0?-1.:1.);
            double K=Rim?1:Load*Reset;
            // Bevel the frozen meniscus and shade the cut as blue glass.
            // Side and top have separate vertex streams to keep material IDs stable.
            int Steps=FMath::Clamp(int((P-Q).Size()*110),6,27);
            Patch(M,3,Steps,[&](float U,float V)
            {
                Vec At=P+(Q-P)*V;
                float Stria=.76+.12*sin(V*94+I)+.08*cos(V*143)+R.FRand()*.14;
                Col Glass=Mix(Col(.024f,.066f,.096f,.22f),Col(.236f,.41f,.48f,.22f),U);
                if(U>.95) Glass=Col(.45f,.65f,.72f,.22f);
                return M.V(Pose(At-Up*((1-U)*Thickness)),Lit(Glass,Stria));
            });
            Patch(M,2,Steps,[&](float U,float V)
            {
                Vec At=P+(Q-P)*V;
                double Chip=sin(V*PI)*(.48+.25*sin(31*V+I)+.27*sin(V*61));
                double Width=K*(Rim?.0036:.00176)*(.41+Chip+R.FRand()*.48);
                double Shift=U<.1?-.00012:U*Width;
                Col C=Tint(At);
                float Glaze=R.FRandRange(.39f,.81f);
                Col Lip=Mix(C,Col(.75f,.91f,1,.44f),Glaze);
                if(U<.1&&!Rim) Lip=Lit(C,.29f);
                if(U>.95) Lip=Mix(C,Lip,.08f);
                return M.V(Pose(At+Inward*(Shift*K)+Up*(.00039*K)),Mix(C,Lip,K));
            });
        }
    }
    // Fine cracks on the intact portion of the shelf.
    for(int I=0;I<6;++I)
    {
        Vec Start=Anchor("LKDRCA"[I]);
        static const Vec Travel[]={
            {-.13,-.18,0},{-.23,.034,0},{-.14,-.38,0},
            {-.34,-.24,0},{.16,-.36,0},{.18,-.22,0}
        };
        for(int J=0;J<38;++J)
        {
            Vec End=Start+Travel[I]/38+Rad(R.FRand()*2*PI)*.004;
            float W=Load*Reset*.00119*Ramp(40,4,J)*Ramp(.044f+J*.013f,.244f+J*.013f,State.AgeSeconds);
            Vec Shift=Up*(Freeboard+.00072);
            Vec Offset=(Up^(End-Start)).GetSafeNormal()*W;
            Vec A=Start+Shift,B=End+Shift;
            int K=M.V((A-Offset)*MacroScale,Col(.035f,.058f,.104f));
            M.V((B-Offset)*MacroScale,Col(.064f,.092f,.12f));
            M.V(B*MacroScale,Col(.32f,.49f,.59f));
            M.V(A*MacroScale,Col(.54f,.72f,.81f));
            M.V((A+Offset)*MacroScale,Col(.21f,.27f,.33f));
            M.V((B+Offset)*MacroScale,Col(.14f,.23f,.29f));
            M.Quad(K,K+1,K+2,K+3); M.Quad(K+3,K+2,K+5,K+4);
            if(J%9==4)
            {
                Vec Middle=End;
                Vec Branch=Travel[I]/146+Rad(.61*I+J)*.004;
                for(int L=0;L<7;++L)
                {
                    Vec Tip=Middle+Branch+Rad(L*2.4)*.0013;
                    Rod(M,(Middle+Shift)*MacroScale,(Tip+Shift)*MacroScale,
                        W*(4-.45*L),W*(3.5-.45*L),Col(.31f,.47f,.62f),3);
                    Middle=Tip;
                }
            }
            Start=End;
        }
    }
    if(T<4.23) Boot(M,T,Bend);
}

static void Winter(FHydroLabMesh& M)
{
    FRandomStream R(6181);
    for(int I=0;I<78;++I)
    {
        double X=R.FRandRange(3.9f,29.f),Y=R.FRandRange(-25.f,25.f);
        if(X<9||(X<14&&Y<-.4*X)) continue;
        Vec P(X,Y,0);
        double W=R.FRandRange(.19f,1.45f);
        double H=R.FRandRange(.065f,.17f);
        if(X>17&&FMath::Abs(Y)>9) { W*=2.3; H*=9; }
        int N=R.RandRange(5,11);
        int Middle=M.V(P+Up*H,Col(.61f,.8f,.89f));
        for(int J=0;J<N;++J)
        {
            Vec Out=Rad(J*2*PI/N);
            Vec At=P+Out*(W*R.FRandRange(.71f,1.18f));
            M.V(At+Up*(H*R.FRandRange(.69f,1.22f)),Lit(Col(.78f,.91f,1),R.FRandRange(.71f,1.09f)));
            M.V(At-Up*.41,Lit(Col(.071f,.28f,.41f),.71+.29*Out.Y));
        }
        for(int J=0;J<N;++J)
        {
            int A=Middle+1+2*J,B=Middle+1+2*((J+1)%N);
            M.Tri(Middle,A,B);
            M.Quad(A,B,B+1,A+1);
        }
    }
    // Bubbles frozen into the plate form families of different sizes. Only
    // use sample centres safely inside the immobile triangle fan.
    auto OnPlate=[](Vec P)
    {
        P/=MacroScale;
        for(const char* K=IceCuts[0].Tris;*K;K+=3)
        {
            Vec A=Anchor(K[0]),B=Anchor(K[1]),C=Anchor(K[2]);
            if(((B-A)^(P-A)).Z>=0&&((C-B)^(P-B)).Z>=0&&((A-C)^(P-C)).Z>=0)
                return true;
        }
        return false;
    };
    for(int I=0;I<132;++I)
    {
        Vec Center(R.FRandRange(-3.6f,1.6f),R.FRandRange(-5.f,4.f),Freeboard*MacroScale+.0037);
        if(!OnPlate(Center)) continue;
        double Radius=R.FRandRange(.012f,.054f);
        for(int J=0;J<15;++J)
        {
            double Angle=2.399*J;
            Vec P=Center+Rad(Angle)*(Radius*R.FRandRange(1.2f,2.6f)*sqrt(double(J)));
            double Size=Radius/(1+.27*J);
            if(!OnPlate(P)||!OnPlate(P+Vec(Size,Size,0))||!OnPlate(P-Vec(Size,Size,0))) continue;
            double Gain=R.FRandRange(.42f,.92f);
            int Middle=M.V(P,Col(.116f,.182f,.238f,.44f));
            for(int L=0;L<8;++L)
            {
                Vec D=Rad(L*PI*.25);
                Col Shell=Mix(Col(.081f,.136f,.219f,.44f),Col(.67f,.83f,.98f,.44f),.5+.46*D.Y);
                int K=M.V(P+D*Size+Up*.00086,Lit(Shell,Gain));
                if(L) M.Tri(Middle,K-1,K);
            }
            M.Tri(Middle,Middle+8,Middle+1);
        }
    }
    // Wind-packed snow crystals on the intact sheet.
    for(int I=0;I<930;++I)
    {
        Vec P(R.FRandRange(-4.2f,-1.2f),R.FRandRange(-5.f,5.f),Freeboard*MacroScale);
        if(!OnPlate(P)) continue;
        if(P.X>-.43*P.Y-.41) continue;
        P.Z+=.003;
        if(sin(P.X*8+P.Y*4)+cos(P.Y*7.9)<0) continue;
        double W=R.FRandRange(.008f,.039f);
        Blob(M,P,Vec(1,.77,.32)*W,Col(.79f,.91f,1),I,5);
        for(int J=0;J<17;++J)
        {
            Vec D=Rad(J*2.399);
            Vec Q=P+D*(W*R.FRandRange(.44f,2.15f)*sqrt(double(J)));
            Vec A=D*(W*R.FRandRange(.083f,.39f)),B=Up^A;
            int K=M.V(Q+A,Col(.61f,.83f,.92f));
            M.V(Q-A+B,Col(.91f,.95f,1));
            M.V(Q-B+Up*(.37*W),Col(.46f,.61f,.78f));
            M.Tri(K,K+1,K+2);
        }
    }
}

void Build(int S,FHydroLabMesh& M)
{
    Headlands(M,S);
    if(S==3) Lagoon(M);
    if(S==5) Winter(M);
}
void Animate(int S,float T,FHydroLabMesh& M,float IceThicknessMm,const FHydroOcean& Ocean,float Amplitude)
{
    if(S==4) Buoy(M,T,Ocean,Amplitude);
    if(S==5) Ice(M,T,IceThicknessMm);
}
} // namespace LabMarine
