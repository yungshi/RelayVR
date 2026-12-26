#pragma once
#include "CoreMinimal.h"
class USkeletalMesh;
class USkinnedMeshComponent;
class UAnimSequence;
class USceneComponent;
namespace FLNext {
struct FRigReceipt {
    TArray<FName> MissingBones;
    TArray<FString> InvalidTransforms;
    int32 BoneCount=0;
    bool IsValid()const{return BoneCount>0&&MissingBones.IsEmpty()&&InvalidTransforms.IsEmpty();}
};
// Read-only QA helpers. No procedural changes to poses, hands or game objects.
FRigReceipt InspectCommonRig(const USkeletalMesh* Mesh);
bool CheckAnimation(const UAnimSequence* Clip,const USkeletalMesh* Mesh,FString& Reason);
bool ReadSocketTransform(const USkinnedMeshComponent* Mesh,FName Name,FTransform& Result);
bool AttachmentConsistent(const USceneComponent* Child,const USceneComponent* Parent,FName Socket,double ToleranceCm,FString& Reason);
}
