#include "FrostPilot.h"
#include "FrostRuntime.h"
#include "Camera/CameraComponent.h"
#include "MotionControllerComponent.h"
#include "Components/SceneComponent.h"
#include "RelayXR.h"
#include "GameFramework/PlayerController.h"

AFrostMode::AFrostMode(){
    DefaultPawnClass=AFrostPilot::StaticClass();
    HUDClass=nullptr;
}
AFrostPilot::AFrostPilot(){
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.TickGroup=TG_PostUpdateWork;
    RootComponent=CreateDefaultSubobject<USceneComponent>(TEXT("TrackingSpace"));
    View=CreateDefaultSubobject<UCameraComponent>(TEXT("Head"));
    View->SetupAttachment(RootComponent);
    View->bLockToHmd=true;
    View->FieldOfView=83;
    auto Tracked=[&](FName Name){
        auto* C=CreateDefaultSubobject<UMotionControllerComponent>(Name);
        C->SetupAttachment(RootComponent);C->SetTrackingMotionSource(Name);return C;
    };
    Left=Tracked(TEXT("Left"));Right=Tracked(TEXT("Right"));RayL=Tracked(TEXT("LeftAim"));RayR=Tracked(TEXT("RightAim"));
}

void AFrostPilot::BeginPlay(){
    Super::BeginPlay();
    Runtime=MakeShared<FFrostRuntime>(this);
    Runtime->Start();
}
void AFrostPilot::Tick(float Dt){
    Super::Tick(Dt);
    if(Runtime)Runtime->Tick(Dt);
}
void AFrostPilot::EndPlay(const EEndPlayReason::Type Reason){
    if(Runtime)Runtime->Stop();
    Runtime.Reset();
    Super::EndPlay(Reason);
}

