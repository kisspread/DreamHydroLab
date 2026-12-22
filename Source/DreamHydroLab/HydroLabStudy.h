#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "HydroLabDock.h"
#include "HydroLabAcoustics.h"
#include "HydroLabStudy.generated.h"

class UCameraComponent;
class UProceduralMeshComponent;
class USceneCaptureComponent2D;
class UTextureRenderTarget2D;
class UNiagaraComponent;
struct FHydroLabRuntime;

UCLASS()
class DREAMHYDROLAB_API AHydroLabMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    AHydroLabMode();
};

UCLASS()
class DREAMHYDROLAB_API AHydroLabStudy : public AActor
{
    GENERATED_BODY()
public:
    AHydroLabStudy();
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void Tick(float Dt) override;
    virtual void CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult) override;
    FHydroLabAcoustics OnAcoustics;
    UPROPERTY(EditAnywhere,Category="Water",meta=(ClampMin="1",ClampMax="12")) int32 FirstStudy=1;
    UPROPERTY(EditAnywhere, Category="Water") bool bUseWorldWeather=true;
    UPROPERTY(EditAnywhere, Category="Water") bool bLowMemory=false;
private:
    UPROPERTY() TObjectPtr<UCameraComponent> Camera;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Surface;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Shore;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Motion;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Sky;
    UPROPERTY() TObjectPtr<USceneCaptureComponent2D> Mirror;
    UPROPERTY() TObjectPtr<USceneCaptureComponent2D> Through;
    UPROPERTY() TObjectPtr<USceneCaptureComponent2D> Air;
    UPROPERTY(Transient) TObjectPtr<UTextureRenderTarget2D> WaveMotion;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> BarrelMat;
    UPROPERTY(Transient) TObjectPtr<UTextureRenderTarget2D> Atlas;
    UPROPERTY(Transient) TObjectPtr<UTextureRenderTarget2D> PlumeMap;
    UPROPERTY(Transient) TObjectPtr<UTextureRenderTarget2D> IceMotion;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> WaterMat;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> BankMat;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> SkyMat;
    UPROPERTY(Transient) TArray<TObjectPtr<UNiagaraComponent>> Jets;
    UPROPERTY(Transient) TObjectPtr<APlayerController> Player;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> CurtainMat;
    FHydroLabDock Dock;
    TSharedPtr<FHydroLabRuntime> Run;
    void Select(int Id);
    void Refresh();
    void Act(int Button);
    void Controls();
};
