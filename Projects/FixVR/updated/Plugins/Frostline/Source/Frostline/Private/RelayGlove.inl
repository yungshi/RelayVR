namespace PlayerGlove {
#include "RelayGloveData.inl"
// Keys are in UE bone-local space. Anchors are relative to the approved game prop.
static FTransform Mount(bool support,bool lefty){
    auto t=BotV3::Read(Anchors[support?1:0]);
    if(lefty){
        auto p=t.GetTranslation();p.Y=-p.Y;t.SetTranslation(p);
        auto q=t.GetRotation();q.X=-q.X;q.Z=-q.Z;t.SetRotation(q);
    }
    t.SetScale3D(FVector(1,(support!=lefty)?-1.:1.,1));
    return t;
}
static FVector Offset(bool lefty){return -Mount(false,lefty).GetTranslation();}
static bool Bind(FUnit& u,USkeletalMesh* mesh){
    if(!mesh)return false;
    const auto& ref=mesh->GetRefSkeleton();
    for(int j=0;j<17;j++){
        u.qkIndex[j]=ref.FindBoneIndex(FName(Names[j]));
        if(u.qkIndex[j]==INDEX_NONE)return false;
    }
    return true;
}
static void Update(FUnit& u,const FHandData& hands,const Member& m,FVector anchor,FQuat q,bool work,float dt,FVector* wrists){
    const int primary=hands.lefty?0:1;
    const bool held=m.held&&!work;
    const bool paired=held&&(!hands.XR||hands.two)&&!hands.object;
    const bool custom=held&&u.hasWalkArt;
    const float alpha=1.f-FMath::Exp(-26.f*FMath::Min(dt,.065f));
    const float action=m.reload>0?FMath::Clamp(FMath::Sin(PI*m.reload/Gear[m.kind()].Recharge)*3.f,0.f,1.f):0.f;
    const float desired=paired?(1.f-action):0.f;
    u.supportBlend=u.qkReady?FMath::Lerp(u.supportBlend,desired,alpha):desired;
    for(int side=0;side<2;side++){
        auto* c=u.qk[side];
        if(!c)continue;
        bool complete=true;
        for(int joint=0;joint<17;++joint)complete &= c->BoneSpaceTransforms.IsValidIndex(u.qkIndex[joint]);
        if(!complete){u.qkReady=false;return;}
        const bool off=side!=primary;
        const bool close=side?hands.gripR:hands.gripL;
        const FTransform& tracked=side?hands.Right:hands.Left;
        const auto mount=Mount(off,hands.lefty);
        const auto main=Mount(false,side==0);
        const FVector artCenter=anchor+q.RotateVector(Offset(hands.lefty));
        const FVector contact=custom?artCenter+q.RotateVector(mount.GetLocation()):wrists[side];
        const float weight=off?u.supportBlend:(held?1.f:0.f);
        const FVector p=FMath::Lerp(tracked.GetLocation(),contact,weight);
        const FQuat freeQ=tracked.GetRotation()*main.GetRotation();
        const FQuat holdQ=q*mount.GetRotation();
        FQuat rotation=FQuat::Slerp(freeQ,holdQ,weight).GetNormalized();
        if(u.qkReady&&off)rotation=FQuat::Slerp(c->GetComponentQuat(),rotation,alpha).GetNormalized();
        c->SetWorldTransform(FTransform(rotation,p,main.GetScale3D()));
        wrists[side]=p;
        for(int j=0;j<17;j++){
            auto& current=c->BoneSpaceTransforms[u.qkIndex[j]];
            FTransform target=BotV3::Read(Keys[close||work||hands.object?1:0][j]);
            if(!off&&held)target=BotV3::Read(Keys[custom?(m.flash>0?8:6):(m.flash>0?3:2)][j]);
            if(off&&held){
                FTransform basePose=target;
                target.Blend(basePose,BotV3::Read(Keys[custom?7:4][j]),weight);
                if(action>0){basePose=target;target.Blend(basePose,BotV3::Read(Keys[5][j]),action);}
            }
            if(!u.qkReady)current=target;
            else{
                const FTransform old=current;
                const double degrees=FMath::RadiansToDegrees(old.GetRotation().AngularDistance(target.GetRotation()));
                const float limit=FMath::Min(18.f,780.f*dt);
                const float amount=degrees>.01?FMath::Min(alpha,float(limit/degrees)):alpha;
                current.Blend(old,target,amount);
                current.NormalizeRotation();
            }
        }
        c->MarkRefreshTransformDirty();c->RefreshBoneTransforms();
    }
    u.qkReady=true;
}
}
