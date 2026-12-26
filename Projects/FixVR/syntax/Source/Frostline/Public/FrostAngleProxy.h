#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FrostAngleProxy.generated.h"

class UBoxComponent;

// A designer-authored viewing boundary. The renderer and the physical scene ignore it.
UCLASS(BlueprintType, meta=(DisplayName="AI_AngleProxy"))
class FROSTLINE_API AFrostAngleProxy final : public AActor
{
    GENERATED_BODY()
public:
    AFrostAngleProxy();
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Frostline|Sight")
    TObjectPtr<UBoxComponent> Boundary;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Frostline|Sight")
    bool bGenerateCandidates=true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Frostline|Sight", meta=(ClampMin="0",ClampMax="90",Units="cm"))
    float CornerOffset=28.f;
    void AppendCandidates(TArray<FVector>& Out)const;
};
