#include "FrostAngleProxy.h"
#include "Components/BoxComponent.h"
#include "Engine/CollisionProfile.h"

AFrostAngleProxy::AFrostAngleProxy(){
    PrimaryActorTick.bCanEverTick=false;
    Boundary=CreateDefaultSubobject<UBoxComponent>(TEXT("AI_AngleProxy"));
    SetRootComponent(Boundary);
    Boundary->InitBoxExtent(FVector(100,100,100));
    Boundary->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
    Boundary->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Boundary->SetGenerateOverlapEvents(false);
    Boundary->SetCanEverAffectNavigation(false);
    Boundary->SetHiddenInGame(true);
    SetActorHiddenInGame(true);
    SetActorEnableCollision(false);
    Tags.AddUnique(FName(TEXT("AI_AngleProxy")));
#if WITH_EDITORONLY_DATA
    Boundary->ShapeColor=FColor(28,211,223);
#endif
}
void AFrostAngleProxy::AppendCandidates(TArray<FVector>& Out)const{
    if(!bGenerateCandidates||!IsValid(Boundary))return;
    const FVector Extent=Boundary->GetScaledBoxExtent();
    const FQuat Q=Boundary->GetComponentQuat();
    if(Extent.Z<65.||FMath::Max(Extent.X,Extent.Y)<95.)return;
    for(float SignX:{-1.f,1.f})for(float SignY:{-1.f,1.f}){
        const FVector Local(SignX*(Extent.X+CornerOffset),SignY*(Extent.Y+CornerOffset),-Extent.Z);
        Out.Add(Boundary->GetComponentLocation()+Q.RotateVector(Local));
    }
}
