#include "FrostVisualAudit.h"
#include "Engine/SkeletalMesh.h"
#include "Components/SkinnedMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Animation/AnimSequence.h"
namespace FLNext {
FRigReceipt InspectCommonRig(const USkeletalMesh* Mesh){
    FRigReceipt R;
    if(!IsValid(Mesh))return R;
    const auto& S=Mesh->GetRefSkeleton();
    R.BoneCount=S.GetNum();
    TArray<FName> Required={TEXT("Root"),TEXT("Head"),TEXT("Spine3"),TEXT("Splitter")};
    const TCHAR* Sides[]={TEXT("L"),TEXT("R")};
    const TCHAR* Joints[]={TEXT("Shoulder"),TEXT("Elbow"),TEXT("Hand"),TEXT("Foot"),TEXT("Toe")};
    const TCHAR* Digits[]={TEXT("Index"),TEXT("Middle"),TEXT("Ring"),TEXT("Pinky"),TEXT("Thumb")};
    for(const auto* Side:Sides){
        for(const auto* Joint:Joints)Required.Add(FName(*FString::Printf(TEXT("%s_%s"),Side,Joint)));
        for(const auto* Digit:Digits)for(int32 N=1;N<=3;++N)Required.Add(FName(*FString::Printf(TEXT("%s_%s%d"),Side,Digit,N)));
    }
    for(FName Name:Required)if(S.FindBoneIndex(Name)==INDEX_NONE)R.MissingBones.Add(Name);
    const auto& Pose=S.GetRefBonePose();
    if(Pose.Num()!=R.BoneCount)R.InvalidTransforms.Add(TEXT("Pose count mismatch"));
    for(int32 I=0;I<Pose.Num();++I){
        const auto& T=Pose[I];
        if(T.ContainsNaN()||T.GetScale3D().IsNearlyZero()||!T.GetRotation().IsNormalized()){
            R.InvalidTransforms.Add(S.GetBoneName(I).ToString());
        }
        if(I>0&&(S.GetParentIndex(I)<0||S.GetParentIndex(I)>=I)){
            R.InvalidTransforms.Add(FString::Printf(TEXT("Parent order %d"),I));
        }
    }
    return R;
}
bool CheckAnimation(const UAnimSequence* Clip,const USkeletalMesh* Mesh,FString& Reason){
    if(!IsValid(Clip)||!IsValid(Mesh)||!Mesh->GetSkeleton()||Clip->GetSkeleton()!=Mesh->GetSkeleton()){
        Reason=TEXT("Missing animation or mismatched skeleton");return false;
    }
    if(!FMath::IsFinite(Clip->GetPlayLength())||Clip->GetPlayLength()<=0.f){
        Reason=TEXT("Invalid animation duration");return false;
    }
    Reason.Reset();return true;
}
bool ReadSocketTransform(const USkinnedMeshComponent* Mesh,FName Name,FTransform& Result){
    if(!IsValid(Mesh)||Name.IsNone()||!Mesh->DoesSocketExist(Name))return false;
    const FTransform T=Mesh->GetSocketTransform(Name,RTS_World);
    if(T.ContainsNaN())return false;
    Result=T;return true;
}
bool AttachmentConsistent(const USceneComponent* Child,const USceneComponent* Parent,FName Socket,double ToleranceCm,FString& Reason){
    if(!IsValid(Child)||!IsValid(Parent)||Child->GetAttachParent()!=Parent||Child->GetAttachSocketName()!=Socket){
        Reason=TEXT("Attachment parent/socket mismatch");return false;
    }
    if(!FMath::IsFinite(ToleranceCm)||ToleranceCm<0.){
        Reason=TEXT("Invalid QA tolerance");return false;
    }
    const FTransform Relative=Child->GetRelativeTransform();
    const FTransform Expected=Relative*Parent->GetSocketTransform(Socket,RTS_World);
    if(Expected.ContainsNaN()||Child->GetComponentTransform().ContainsNaN()||
       FVector::Dist(Expected.GetTranslation(),Child->GetComponentLocation())>ToleranceCm){
        Reason=TEXT("Attachment transform mismatch");return false;
    }
    Reason.Reset();return true;
}
}
