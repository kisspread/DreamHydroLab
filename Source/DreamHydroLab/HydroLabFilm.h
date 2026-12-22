#pragma once
#include "CoreMinimal.h"
#include "Engine/GameViewportClient.h"
#include "HAL/PlatformProcess.h"
#include "Misc/Paths.h"

// The optional review run sends the game viewport directly to an encoder.
// No dumps of per-frame BMPs on disk.
struct FHydroLabFilm
{
    FProcHandle Process;
    void* Sink=nullptr;
    FDelegateHandle Delegate;
    int Written=0;
    bool Dive=false;
    void Start(bool bDive=false){
        Dive=bDive;
        Delegate=UGameViewportClient::OnScreenshotCaptured().AddRaw(this,&FHydroLabFilm::Encode);
    }
    void Encode(int Width,int Height,const TArray<FColor>& Pixels){
        if(!Sink){
            void* Source=nullptr;
            if(!FPlatformProcess::CreatePipe(Source,Sink,true))return;
            const FString Destination=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/(Dive?TEXT("Experiments/DreamHydroLab/Transit.mp4"):TEXT("Experiments/DreamHydroLab/DreamHydroLab.mp4")));
            FString Args=FString::Printf(TEXT("-hide_banner -loglevel error -y -f rawvideo -pix_fmt bgra -s %dx%d -r 30 -i pipe:0 -an -c:v libx264 -preset veryfast -crf 16 -pix_fmt yuv420p -movflags +faststart \"%s\""),Width,Height,*Destination);
            Process=FPlatformProcess::CreateProc(TEXT("ffmpeg.exe"),*Args,false,true,true,nullptr,0,nullptr,nullptr,Source);
            FPlatformProcess::ClosePipe(Source,nullptr);
            if(!Process.IsValid()){UE_LOG(LogTemp,Error,TEXT("DreamHydroLab encoder not found"));return;}
        }
        int Sent=0;
        if(FPlatformProcess::WritePipe(Sink,reinterpret_cast<const uint8*>(Pixels.GetData()),Pixels.Num()*4,&Sent)&&Sent==Pixels.Num()*4)Written++;
    }
    void Finish(){
        if(Delegate.IsValid())UGameViewportClient::OnScreenshotCaptured().Remove(Delegate);
        Delegate.Reset();
        if(Sink){FPlatformProcess::ClosePipe(nullptr,Sink);Sink=nullptr;}
        if(Process.IsValid()){
            FPlatformProcess::WaitForProc(Process);
            int Code=-1;
            FPlatformProcess::GetProcReturnCode(Process,&Code);
            FPlatformProcess::CloseProc(Process);
            UE_LOG(LogTemp,Display,TEXT("DreamHydroLab encoded %d frames, exit=%d"),Written,Code);
        }
    }
    ~FHydroLabFilm(){Finish();}
};
