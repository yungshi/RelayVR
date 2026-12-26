#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/GameModeBase.h"
#include "FrostPilot.generated.h"

class UCameraComponent;
class UMotionControllerComponent;
class FFrostRuntime;

UCLASS()
class FROSTLINE_API AFrostMode final : public AGameModeBase {
    GENERATED_BODY()
public:
    AFrostMode();
};
UCLASS()
class FROSTLINE_API AFrostPilot final : public APawn {
    GENERATED_BODY()
public:
    AFrostPilot();
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void Tick(float Dt) override;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UCameraComponent> View;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UMotionControllerComponent> Left;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UMotionControllerComponent> Right;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UMotionControllerComponent> RayL;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UMotionControllerComponent> RayR;
    UPROPERTY(Transient) TArray<TObjectPtr<UObject>> Resident;
private:
    TSharedPtr<FFrostRuntime> Runtime;
};

