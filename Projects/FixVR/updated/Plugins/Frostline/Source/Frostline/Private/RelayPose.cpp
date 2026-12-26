#include "RelayArt.h"
#include "Engine/StaticMesh.h"
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"
#include "FrostPilot.h"
#include "Engine/World.h"
#include "Engine/SkeletalMesh.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"

namespace FLArt {
namespace {
constexpr unsigned Graphite=0x152a3c,Foam=0xd2e7ee,Steel=0x47627b,Teal=0x40ffdc,Coral=0xff4548,Gold=0xffb23f;
static FName Side(int n,const TCHAR* name){return FName(*FString::Printf(TEXT("%c_%s"),n?'R':'L',name));}
struct FJointMap {
    int Upper=-1,Lower=-1,Hand=-1,Digits[5][3]{};
    void Init(const FReferenceSkeleton& S,int n){
        Upper=S.FindBoneIndex(Side(n,TEXT("Shoulder")));Lower=S.FindBoneIndex(Side(n,TEXT("Elbow")));Hand=S.FindBoneIndex(Side(n,TEXT("Hand")));
        const TCHAR* Names[]={TEXT("Index"),TEXT("Middle"),TEXT("Ring"),TEXT("Pinky"),TEXT("Thumb")};
        for(int j=0;j<5;j++)for(int k=0;k<3;k++)
            Digits[j][k]=S.FindBoneIndex(Side(n,*FString::Printf(TEXT("%s%d"),Names[j],k+1)));
    }
};
struct FParts {
    FJointMap Arm[2];
    int Head=-1,Foot[2]{},Toe[2]{},Split=-1,Chest=-1,Root=-1;
    const FReferenceSkeleton* Source=nullptr;
    int Count=-1;
    bool Valid=false;
    void Read(const FReferenceSkeleton& S){
        if(Source==&S&&Count==S.GetNum())return;
        Source=&S;
        for(int i=0;i<2;i++){Arm[i].Init(S,i);Foot[i]=S.FindBoneIndex(Side(i,TEXT("Foot")));Toe[i]=S.FindBoneIndex(Side(i,TEXT("Toe")));}
        Head=S.FindBoneIndex(TEXT("Head"));Chest=S.FindBoneIndex(TEXT("Spine3"));Split=S.FindBoneIndex(TEXT("Splitter"));
        Root=S.FindBoneIndex(TEXT("Root"));Count=S.GetNum();
        Valid=Root>=0&&Head>=0&&Chest>=0&&Split>=0;
        for(int i=0;i<2;++i){
            const auto& A=Arm[i];
            Valid=Valid&&Foot[i]>=0&&Toe[i]>=0&&A.Upper>=0&&A.Lower>=0&&A.Hand>=0;
            for(int j=0;j<5;++j)for(int k=0;k<3;++k)Valid=Valid&&A.Digits[j][k]>=0;
        }
    }
};
static FParts Joints;
// Adapted from the project's two-link visual driver. Component-space targets prevent parent rotations accumulating.
struct FPose {
    const FReferenceSkeleton& Sk;
    TArray<FTransform>& Local;
    TArray<FTransform,TInlineAllocator<96>> CS;
    explicit FPose(const FReferenceSkeleton& sk,TArray<FTransform>& local):Sk(sk),Local(local){
        CS.SetNum(local.Num());Rebuild();
    }
    void Update(int i){
        int p=Sk.GetParentIndex(i);CS[i]=p>=0?Local[i]*CS[p]:Local[i];CS[i].NormalizeRotation();
    }
    void Rebuild(int start=0){for(int i=start;i<Local.Num();i++)Update(i);}
    FVector P(int i)const{return CS[i].GetTranslation();}
    void Turn(int i,FQuat q){
        auto t=CS[i];t.SetRotation(q.GetNormalized());
        int p=Sk.GetParentIndex(i);Local[i]=p>=0?t.GetRelativeTransform(CS[p]):t;Local[i].NormalizeRotation();Rebuild(i);
    }
    void Face(int a,int b,FVector to){
        auto src=(P(b)-P(a)).GetSafeNormal(),dst=(to-P(a)).GetSafeNormal();
        if(!src.IsNearlyZero()&&!dst.IsNearlyZero())Turn(a,FQuat::FindBetweenNormals(src,dst)*CS[a].GetRotation());
    }
    void Solve(const FJointMap& arm,FVector target,FVector pole){
        int a=arm.Upper,b=arm.Lower,c=arm.Hand;
        FVector root=P(a),d=target-root;
        double l1=(P(b)-root).Size(),l2=(P(c)-P(b)).Size();
        if(l1<1e-6||l2<1e-6)return;
        double l=FMath::Clamp(d.Size(),FMath::Abs(l1-l2)+.001*(l1+l2),.997*(l1+l2));
        FVector x=d.GetSafeNormal();if(x.IsNearlyZero())x=FVector::ForwardVector;
        FVector y=FVector::VectorPlaneProject(pole,x).GetSafeNormal();
        if(y.IsNearlyZero())y=FVector::VectorPlaneProject(FVector::RightVector,x).GetSafeNormal();
        double along=(l1*l1-l2*l2+l*l)/(2*l);
        FVector mid=root+x*along+y*FMath::Sqrt(FMath::Max(0.,l1*l1-along*along));
        Face(a,b,mid);Face(b,c,root+x*l);
    }
    void Fingers(const FJointMap& arm,FVector along,FVector across,float amount,int side){
        FVector oldX=(P(arm.Digits[1][0])-P(arm.Hand)).GetSafeNormal();
        FVector oldY=(P(arm.Digits[0][0])-P(arm.Digits[3][0])).GetSafeNormal();
        if(oldX.IsNearlyZero()||oldY.IsNearlyZero())return;
        auto from=FRotationMatrix::MakeFromXY(oldX,oldY).ToQuat();
        auto to=FRotationMatrix::MakeFromXY(along,across).ToQuat();
        Turn(arm.Hand,to*from.Inverse()*CS[arm.Hand].GetRotation());
        // Apply all finger curls directly in local space. No full-hierarchy rebuild per digit.
        for(int j=0;j<5;j++){
            for(int k=0;k<3;k++){
                int n=arm.Digits[j][k];
                if(n<0)continue;
                float degrees=j==4?24.f:(k==1?72.f:k==0?42.f:36.f);
                if(j==0)degrees*=.69f;
                FVector axis=j==4?along:across;
                FVector localAxis=CS[n].GetRotation().UnrotateVector(axis.GetSafeNormal());
                auto q=FQuat(localAxis,FMath::DegreesToRadians(degrees*amount*(side?1.f:-1.f)));
                Local[n].SetRotation((Local[n].GetRotation()*q).GetNormalized());
            }
        }
    }
};
#include "RelayWalk.inl"
#include "RelayGlove.inl"
}
void FSampleBank::Sample(TArray<FTransform>& result,const TArray<FTransform>& ref,float seconds,bool loop){
    if(!Sequence||Samples.Num()<2||!FMath::IsFinite(Length)||Length<=0.f||!FMath::IsFinite(seconds)){result=ref;return;}
    seconds=FMath::Max(0.f,seconds);
    float t=loop?FMath::Fmod(seconds,Length):FMath::Min(Length,seconds);
    float f=FMath::Clamp(t/Length*(Samples.Num()-1),0.f,float(Samples.Num()-1));
    int a=FMath::FloorToInt(f),b=FMath::Min(a+1,Samples.Num()-1);
    for(int idx:{a,b}){
        auto& s=Samples[idx].Local;
        if(!s.IsEmpty())continue;
        s=ref;
        const FAnimExtractContext ctx(double(idx)*Length/(Samples.Num()-1));
        for(int k=0;k<s.Num();k++){
            Sequence->GetBoneTransform(s[k],FSkeletonPoseBoneIndex(k),ctx,false);
            if(s[k].ContainsNaN()||s[k].GetScale3D().IsNearlyZero())s[k]=ref[k];
            s[k].NormalizeRotation();
        }
    }
    result.SetNum(ref.Num());
    for(int i=0;i<ref.Num();i++)result[i].Blend(Samples[a].Local[i],Samples[b].Local[i],f-a);
}
void FScene::MakeUnit(FUnit& u,int id,bool first,bool blue){
    if(u.Root&&u.first==first){Skin(u,id,blue);return;}
    if(u.Root){u.Root->Destroy();u=FUnit{};}
    u.Root=MakeAnchor(first?TEXT("PilotFrame"):TEXT("RelayFrame"));
    u.first=first;
    auto* base=u.Root->GetRootComponent();
    auto addMesh=[&](USkeletalMesh* rig){
        auto* c=NewObject<UPoseableMeshComponent>(u.Root);
        c->SetupAttachment(base);c->SetSkinnedAssetAndUpdate(rig);
        c->SetCastShadow(false);c->SetCanEverAffectNavigation(false);
        c->SetGenerateOverlapEvents(false);c->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        c->SetBoundsScale(1.85f);c->RegisterComponent();c->SetComponentTickEnabled(false);
        return c;
    };
    u.Body=addMesh(first?Self:Full);
    if(first){u.Body->SetVisibility(false);u.Body->SetHiddenInGame(true);}
    if(!first){
        if(TeamEdge && &u!=&Hero){
            u.Rim=addMesh(Full);
            u.Rim->SetLeaderPoseComponent(u.Body);
            auto* edge=UMaterialInstanceDynamic::Create(TeamEdge,u.Rim);
            edge->SetVectorParameterValue(TEXT("TeamTint"),blue?FLinearColor(.015f,.17f,2.f):FLinearColor(2.f,.012f,.008f));
            for(int slot=0;slot<u.Rim->GetNumMaterials();++slot)u.Rim->SetMaterial(slot,edge);
        }
    }
    if(first){
        u.Arms=addMesh(Gloves);
        if(PlayerGlove::Bind(u,PlayerHands)){
            for(auto*& hand:u.qk)hand=addMesh(PlayerHands);
            u.Arms->SetVisibility(false);u.Arms->SetHiddenInGame(true);
        }else{
            for(int slot=0;slot<Gloves->GetMaterials().Num();++slot){
                const auto name=Gloves->GetMaterials()[slot].MaterialSlotName.ToString();
                u.Arms->ShowMaterialSection(slot,slot,name.Contains(TEXT("Hand")),0);
            }
        }
    }
    u.Tool=Group(base);u.Helm=Group(base);u.Flag=Group(base);
    if(!first){
        u.Visor=Piece(u.Helm,Cube,{8.2,0,1.2},{5,17,4.3},Teal,1.8f);
        Piece(u.Helm,Cube,{7.5,0,4.3},{6,20,1.7},Graphite);
        for(int sign:{-1,1}){
            Piece(u.Helm,Tube,{0.,9.4*sign,1},{8,8,3},Steel,.38f,FRotator(0,0,90));
            Piece(u.Helm,Tube,{0.,11.1*sign,1},{5,5,1},blue?Teal:Coral,1.1f,FRotator(0,0,90));
        }
        Piece(u.Flag,Cube,{0,0,0},{2.3,13,2.3},blue?Teal:Coral,1.7f);
        u.Shadow=Piece(base,Tube,{0,0,1},{74,53,.7},0x425c71,.20f);
    }
    u.ready=true;
    Skin(u,id,blue);
}
void FScene::Skin(FUnit& u,int id,bool blue){
    u.id=id;
    auto accent=Profile(id).Color;
    auto team=blue?Teal:Coral;
    auto apply=[&](UPoseableMeshComponent* c){
        if(!c)return;
        auto* sk=Cast<USkeletalMesh>(c->GetSkinnedAsset());
        if(!sk)return;
        for(int j=0;j<sk->GetMaterials().Num();j++){
            const FString part=sk->GetMaterials()[j].MaterialSlotName.ToString();
            bool main=part.Contains(TEXT("Torso"))||part.Contains(TEXT("Shin"))||part.Contains(TEXT("UpperArm"));
            bool head=part.Contains(TEXT("Head"));
            bool band=part.Contains(TEXT("Forearm"));
            unsigned color=main?accent:band?(blue?0x24a9b1:0xd13d48):head?Foam:Graphite;
            c->SetMaterial(j,Material(color,main?.41f:head?.32f:.28f));
        }
    };
    apply(u.Body);apply(u.Arms);
    if(u.Visor)u.Visor->SetMaterial(0,Material(team,1.65f));
    TArray<USceneComponent*> children;
    u.Helm->GetChildrenComponents(false,children);
    for(auto* c:children)if(c->ComponentHasTag(TEXT("Crest")))c->DestroyComponent();
    if(u.first)return;
    int style=id%5;
    auto crest=[&](FVector p,FVector size,FRotator rot){
        auto* c=Piece(u.Helm,Cube,p,size,accent,.7f,rot);c->ComponentTags.Add(TEXT("Crest"));
    };
    crest({-.6,0,8},{13,16,4},FRotator(-12,0,0));
    if(style==0||style==3)crest({1,-9,9},{2.7,2.7,16},FRotator(-15,0,-16));
    if(style==1||style==4)for(int side:{-1,1})crest({-5,side*8.,9},{5,2,11},FRotator(-25,0,side*14));
    if(style==2)crest({4,0,7},{18,21,2.1},FRotator(-4,0,0));
    if(style==3)crest({-8,0,1},{6,22,9},FRotator(-18,0,0));
    if(style==4)crest({-1,0,11},{13,3,5},FRotator(-9,0,0));
}
void FScene::Equip(FUnit& u,int k,bool lefty){
    if(!u.Tool||k<0||k>=4)return;
    for(auto* child:u.Parts)if(IsValid(child))child->DestroyComponent();
    u.Parts.Reset();u.Spark=nullptr;u.kind=k;
    static const unsigned bands[]={0x70eddd,0xff8c55,0x9d88ff,0xffce63};
    static const float spans[]={20,47,40,66};
    float reach=spans[k];
    auto bit=[&](FVector p,FVector s,unsigned c,float glow=.32f,FRotator r=FRotator::ZeroRotator,Form shape=Cube){
        auto* part=Piece(u.Tool,shape,p,s,c,glow,r);u.Parts.Add(part);return part;
    };
    auto attachBurst=[&](const FVector& at){
        if(!VFX||(!u.first&&detail<2))return;
        auto* burst=NewObject<UNiagaraComponent>(u.Root);
        burst->SetupAttachment(u.Tool);burst->SetAutoActivate(false);burst->SetAsset(VFX);
        burst->SetRelativeLocation(at);burst->SetRelativeScale3D(FVector(.32));burst->SetAutoDestroy(false);
        burst->RegisterComponent();u.Spark=burst;u.Parts.Add(burst);
    };
    // Four stylized emitters. All local dimensions are visual-only and centered on the game hand pivot.
    auto band=bands[k];
    u.hasWalkArt=false;u.Tool->SetWorldScale3D(FVector::OneVector);
    if(k==1 && (u.first||BotV3::Rig.Init(Full->GetRefSkeleton()))){
        if(!WalkArt){
            WalkArt=BotV3::MakeMesh();
            if(WalkArt)Pilot->Resident.Add(WalkArt);
        }
        if(WalkArt){
            const FTransform art=BotV3::Read(BotV3::Prop);
            auto* visual=bit({},FVector(100),0x384756,.42f);
            visual->SetStaticMesh(WalkArt);
            if(V3Surface)visual->SetMaterial(0,V3Surface);
            if(u.first){
                visual->SetRelativeTransform(FTransform(FQuat::Identity,PlayerGlove::Offset(lefty),FVector(.8)));
            }else visual->SetRelativeTransform(FTransform(art.GetRotation(),art.GetLocation()*FeetScale,FVector(FeetScale)));
            const FVector fx=visual->GetRelativeTransform().TransformPosition(FVector(86,0,7));
            u.Flash=bit(fx,{8,6,6},band,3.f,FRotator::ZeroRotator,Ball);
            u.Flash->SetVisibility(false);u.hasWalkArt=true;attachBurst(fx);
            return;
        }
    }
    bit({3,0,0},{6,4,13},Graphite,.32f,FRotator(-13,0,0));
    bit({reach*.31,0,7},{reach*.74,6.8,7},Steel);
    bit({reach*.46,0,11},{reach*.65,6,.88},Foam,.5f);
    bit({reach*.75,0,7},{reach*.46,5.4,4.6},Graphite);
    for(int side:{-1,1}){
        bit({reach*.42,side*3.54,7},{reach*.51,.64,1.7},band,1.42f);
        bit({reach*.1,side*3.8,7},{reach*.12,1.,6},Foam,.46f,FRotator(18,0,0));
    }
    if(k>0){
        bit({-6,0,7},{20,6,4.8},Graphite);
        bit({-14,0,4},{6,7,12},Steel,.36f,FRotator(-9,0,0));
        bit({13,0,1},{6,5,10},band,.68f,FRotator(12,0,0));
        bit({reach*.61,0,3},{10,5,4},Graphite);
    }
    if(k==1||k==3){
        bit({reach*.22,0,14},{k==3?19.:8.,5,5},Graphite,.35f,FRotator(90,0,0),Tube)->SetRelativeScale3D(FVector(.054,.054,k==3?.182:.082));
        bit({reach*.23,0,16.8},{k==3?13.:6.,1,.52},band,1.42f);
    }
    if(k==2)bit({34,0,7},{9,9,13},Steel,.33f,FRotator(90,0,0),Tube);
    bit({reach,0,7},{6,6,3},band,.68f,FRotator(90,0,0),Tube);
    u.Flash=bit({reach+3,0,7},{8,6,6},band,3.f,FRotator::ZeroRotator,Ball);
    u.Flash->SetVisibility(false);
    attachBurst(FVector(reach+3,0,7));
}
void FScene::Pose(FUnit& u,const Member& m,const FHandData* hands,V pos,float z,float yawDeg,float dt,bool hero,bool toolVisible,bool work){
    if(!u.ready||!Full||!u.Body||!u.Root||!FMath::IsFinite(dt)||dt<0.f)return;
    const auto& sk=Full->GetRefSkeleton();
    Joints.Read(sk);auto& j=Joints;
    if(!j.Valid)return;
    const auto& ref=sk.GetRefBonePose();
    const bool first=hands!=nullptr,alive=m.alive(),lefty=first&&hands->lefty;
    const int primary=lefty?0:1;
    float speed=m.vel.len();
    auto bodyYaw=FRotator(0,yawDeg,0);
    FQuat yawQ=bodyYaw.Quaternion();
    FVector scenePoint(pos.x,pos.y,z);
    if(first){
        FVector behind=Center-yawQ.GetForwardVector()*15.f;
        scenePoint.X=behind.X;scenePoint.Y=behind.Y;
    }
    auto localSpeed=yawQ.UnrotateVector({m.vel.x,m.vel.y,0});
    bool low=m.crouched||work;
    int clip=Idle;float pace=1;
    if(!alive)clip=Fall;
    else if(m.hop>0)clip=m.hop>.32f?Hop:Land;
    else if(m.hit>.115f&&!hero)clip=Hit;
    else if(speed>25){
        if(FMath::Abs(localSpeed.Y)>FMath::Abs(localSpeed.X)*1.12)
            clip=localSpeed.Y>0?(low?SideR:Right):(low?SideL:Left);
        else if(localSpeed.X<-20)clip=low?BackLow:Reverse;
        else clip=low?Sneak:speed>218?Run:Walk;
        pace=FMath::Clamp(speed/(low?100.f:clip==Run?320.f:153.f),.58f,1.68f);
    }else if(low)clip=Crouch;
    else if(!hero&&!first){
        float turn=FMath::FindDeltaAngleDegrees(u.azimuth,FMath::RadiansToDegrees(m.ang));
        if(FMath::Abs(turn)>24)clip=turn>0?(turn>72?PivotR:TurnR):(turn<-50?PivotL:TurnL);
    }
#if WITH_EDITOR
    if(hero&&PreviewMotion>=0&&PreviewMotion<ClipCount)clip=PreviewMotion;
#endif
    if(u.anim!=clip){
        u.BlendFrom=u.Bones;u.blend=u.Bones.IsEmpty()?1.f:0.f;
        u.anim=clip;u.clock=alive&&speed>25?u.gait*Motion[clip].Length:0;
    }
    const bool walkV3=!first&&!hero&&clip==Walk&&BotV3::Rig.Init(sk);
    if(walkV3)pace=speed*Motion[Walk].Length/(127.5f*FeetScale*(.983f+.009f*(m.id%5)));
    u.clock+=dt*pace;
    if(speed>25&&Motion[clip].Length>0.f&&FMath::IsFinite(u.clock))u.gait=FMath::Fmod(u.clock/Motion[clip].Length,1.f);
    if(!walkV3)Motion[clip].Sample(u.Bones,ref,u.clock,alive&&clip!=Hit&&clip!=Hop&&clip!=Land);
    if(walkV3){
#if WITH_EDITOR
        static bool notedWalk=false;
        if(!notedWalk){notedWalk=true;UE_LOG(LogTemp,Display,TEXT("FL_V3 walking id=%d speed=%.2f"),m.id,speed);}
#endif
        u.Bones=ref;
        FPose step(sk,u.Bones);BotV3::Rig.Walk(step,u.gait);
    }
    if(u.blend<1&&u.BlendFrom.Num()==u.Bones.Num()){
        u.blend=FMath::Min(1.f,u.blend+dt*(clip==Fall?8.5f:6.2f));
        for(int k=0;k<u.Bones.Num();k++){
            FTransform temp;temp.Blend(u.BlendFrom[k],u.Bones[k],FMath::SmoothStep(0.f,1.f,u.blend));u.Bones[k]=temp;
        }
    }
    // Root translation belongs to the match controller. Keep vertical pelvis motion for steps and reactions.
    for(int n=0;n<=j.Root;n++){
        auto v=u.Bones[n].GetTranslation(),origin=ref[n].GetTranslation();
        v.X=origin.X;v.Y=origin.Y;u.Bones[n].SetTranslation(v);
    }
    FPose rig(sk,u.Bones);
    // Distribute the head/upper-body turn before solving the existing hand constraints.
    if(!first&&!hero&&alive&&FMath::Abs(u.facingOffset)>.05f){
        FQuat upper=FRotator(0,u.facingOffset*.78f,0).Quaternion();
        FQuat gaze=FRotator(0,u.facingOffset*.22f,0).Quaternion();
        rig.Turn(j.Chest,upper*rig.CS[j.Chest].GetRotation());
        rig.Turn(j.Head,gaze*rig.CS[j.Head].GetRotation());
        yawQ=FRotator(0,yawDeg+u.facingOffset,0).Quaternion();
    }
    const auto modelQ=FRotator(0,yawDeg+YawOffset,0).Quaternion();
    float size=FeetScale*(hero?1.03f:first?1.f:(.983f+.009f*(m.id%5)));
    float floorMin=FMath::Min(float(rig.P(j.Toe[0]).Z),float(rig.P(j.Toe[1]).Z))*size;
    float lift=alive&&m.hop<=0?FMath::Clamp(3.35f-floorMin,-15.f,15.f):0.f;
    if(first){
        float diff=FMath::Clamp(float(Center.Z-z)-float(rig.P(j.Head).Z)*size,-30.f,11.f);
        if(diff<0)lift+=diff*.63f;
    }
    u.Pos=FVector(pos.x,pos.y,z);
    u.Root->SetActorLocationAndRotation(u.Pos,FRotator::ZeroRotator);
    FTransform model(modelQ,scenePoint+FVector(0,0,lift),FVector(size));
    u.Body->SetWorldTransform(model);if(u.Arms)u.Arms->SetWorldTransform(model);
    if(u.Rim)u.Rim->SetWorldTransform(model);
    // Only the displayed feet follow local support. Never change the match capsule or navigation.
    if(ice&&!first&&!hero&&alive&&m.hop<=0){
        const auto& grid=Ice.Surface();
        for(int side=0;side<2;side++){
            const int foot=j.Foot[side];
            const FVector toe=model.TransformPosition(rig.P(j.Toe[side]));
            const V probe{float(toe.X),float(toe.Y),pos.z};
            const int region=grid.Region(probe);
            float desired=0.f;
            if(region>=0){
                const V floor=grid.Nearest(region,probe);
                if(dist(floor,probe)<3.f&&FMath::Abs(floor.z-pos.z)<=22.f){
                    const float contact=FMath::Clamp(1.f-(float(toe.Z)-z-3.35f)/12.f,0.f,1.f);
                    desired=FMath::Clamp(floor.z-z,-12.f,12.f)*contact;
                }
            }
            u.footLift[side]+=FMath::Clamp((desired-u.footLift[side])*(1.f-FMath::Exp(-24.f*FMath::Min(dt,.065f))),-5.f,5.f);
            if(FMath::Abs(u.footLift[side])<.1f)continue;
            FJointMap leg;
            leg.Hand=foot;leg.Lower=sk.GetParentIndex(foot);
            if(leg.Lower<0)continue;
            leg.Upper=sk.GetParentIndex(leg.Lower);
            if(leg.Upper<0||sk.GetBoneName(leg.Lower)!=Side(side,TEXT("Knee"))||sk.GetBoneName(leg.Upper)!=Side(side,TEXT("Hip")))continue;
            const FQuat footQ=rig.CS[foot].GetRotation();
            const FVector pole=model.InverseTransformVectorNoScale(bodyYaw.Vector());
            rig.Solve(leg,rig.P(foot)+FVector(0,0,u.footLift[side]/size),pole);
            rig.Turn(foot,footQ);
        }
    }
    FVector wrist[2];FQuat handQ[2];
    FVector aimOrigin=scenePoint+yawQ.RotateVector({28,14,136});
    FQuat itemQ=yawQ;
    float reload=0;
    if(m.reload>0&&m.kind()>=0)reload=FMath::Sin(PI*m.reload/Gear[m.kind()].Recharge);
    u.kickBlend=FMath::Lerp(u.kickBlend,m.flash/.075f,1.f-FMath::Exp(-38.f*FMath::Min(dt,.065f)));
    const float flash=u.kickBlend;
    float supportAt=m.kind()==0?10.f:m.kind()==1?26.f:m.kind()==2?23.f:31.f;
    if(first){
        wrist[0]=hands->Left.GetLocation();wrist[1]=hands->Right.GetLocation();
        handQ[0]=hands->Left.GetRotation();handQ[1]=hands->Right.GetRotation();
        aimOrigin=wrist[primary];itemQ=handQ[primary];
        if(hands->XR&&m.held&&!work)itemQ=hands->AimRotation();
        itemQ=(itemQ*FRotator((hands->XR?0.f:flash*3.5f)-reload*29,0,reload*22*(lefty?-1:1)).Quaternion()).GetNormalized();
        if(!hands->XR&&m.held&&!work){
            wrist[1-primary]=aimOrigin+itemQ.RotateVector(FVector(supportAt,-3,1));
            handQ[1-primary]=itemQ;
        }
    }else{
        FVector shoulder=model.TransformPosition(rig.P(j.Arm[1].Upper));
        float lower=hero?15.f:work?22.f:0.f;
        aimOrigin=shoulder+yawQ.RotateVector(FVector(hero?19:26,hero?-3:-6,-13-lower-11*reload));
        itemQ=(yawQ*FRotator((hero?-24.f:-1.f)+flash*4-reload*28,hero?-12.f:0.f,reload*18).Quaternion()).GetNormalized();
        wrist[1]=aimOrigin;wrist[0]=aimOrigin+itemQ.RotateVector(FVector(supportAt,-3,2));
        handQ[0]=handQ[1]=itemQ;
    }
    if(first&&u.qk[0]&&u.qk[1])PlayerGlove::Update(u,*hands,m,aimOrigin,itemQ,work,dt,wrist);
    const bool savedGrip=!first&&u.hasWalkArt&&alive&&m.held&&!work&&BotV3::Rig.Init(sk);
    if(savedGrip){
#if WITH_EDITOR
        static bool notedShot=false;
        if(!notedShot&&m.flash>0&&m.shots>0){notedShot=true;UE_LOG(LogTemp,Display,TEXT("FL_V3 shot id=%d kind=%d shots=%d fx=%d"),m.id,m.kind(),m.shots,u.Flash!=nullptr);}
#endif
        itemQ=(modelQ*BotV3::Rig.Grip(rig,flash-5.f*reload)).GetNormalized();
        for(int a=0;a<2;a++)u.Snap[a]=model.TransformPosition(rig.P(j.Arm[a].Hand));
    }else if(alive){
        for(int a=0;a<2;a++){
            int side=a?1:-1;
            auto& chain=j.Arm[a];
            FVector target=model.InverseTransformPosition(wrist[a]);
            FVector pole=model.InverseTransformVectorNoScale(yawQ.RotateVector(FVector(-.15,side*.63,-1)));
            rig.Solve(chain,target,pole);
            bool hold=a==primary?(m.held||work):(!first||hands->two||hands->object||!hands->XR);
            FQuat palm=hold&&a==primary?itemQ:handQ[a];
            FVector right=model.InverseTransformVectorNoScale(palm.GetRightVector());
            FVector forward=model.InverseTransformVectorNoScale(palm.GetForwardVector());
            FVector up=model.InverseTransformVectorNoScale(palm.GetUpVector());
            float curl=hold?.92f:(first&&(a?hands->gripR:hands->gripL)?.74f:.09f);
            u.handCurl[a]=FMath::Lerp(u.handCurl[a],curl,1.f-FMath::Exp(-25.f*FMath::Min(dt,.065f)));
            if(!first||!u.qk[a])rig.Fingers(chain,hold?(forward-right*side*.43-up*.22).GetSafeNormal():forward,up,u.handCurl[a],a);
            u.Snap[a]=model.TransformPosition(rig.P(chain.Hand));
            float error=float(FVector::Distance(u.Snap[a],wrist[a]));
            MaxWrist=FMath::Max(MaxWrist,error);WristSum+=error;++poseCount;
        }
    }else{
        for(int i=0;i<2;i++)u.Snap[i]=model.TransformPosition(rig.P(j.Arm[i].Hand));
    }
    // Reject collapsed arm chains before submitting a frame to the shared mesh.
    if(!first&&alive){
        bool repair=false;
        for(const auto& arm:j.Arm){
            for(int idx:{arm.Upper,arm.Lower,arm.Hand}){
                const auto& t=u.Bones[idx];
                const double len=ref[idx].GetTranslation().Size();
                const double actual=t.GetTranslation().Size();
                if(t.ContainsNaN()||t.GetScale3D().GetAbsMin()<1.e-5||
                   (idx!=arm.Upper&&len>.001&&(actual<.55*len||actual>1.55*len))){
                    u.Bones[idx]=ref[idx];repair=true;
                }
            }
        }
        if(repair){
            rig.Rebuild();
            for(int side=0;side<2;side++){
                const auto& chain=j.Arm[side];
                rig.Solve(chain,model.InverseTransformPosition(wrist[side]),model.InverseTransformVectorNoScale(yawQ.RotateVector(FVector(-.15,side?.63:-.63,-1))));
                u.Snap[side]=model.TransformPosition(rig.P(chain.Hand));
            }
        }
    }
    auto commit=[&](UPoseableMeshComponent* c){
        if(!c)return;
        if(c->BoneSpaceTransforms.Num()==u.Bones.Num())c->BoneSpaceTransforms=u.Bones;
        else{
            auto* mesh=Cast<USkeletalMesh>(c->GetSkinnedAsset());if(!mesh)return;
            const auto& partial=mesh->GetRefSkeleton();
            for(int n=0;n<partial.GetNum()&&n<c->BoneSpaceTransforms.Num();n++){
                int original=sk.FindBoneIndex(partial.GetBoneName(n));
                if(original>=0)c->BoneSpaceTransforms[n]=u.Bones[original];
            }
        }
        c->MarkRefreshTransformDirty();c->RefreshBoneTransforms();
    };
    if(!first)commit(u.Body);
    else if(!u.qk[0])commit(u.Arms);
    if(!first){
        const auto at=model.TransformPosition(rig.P(j.Head));
        if(alive&&at.Z>z+60){
            u.Helm->SetWorldLocationAndRotation(at+FVector(0,0,2),yawQ);
            u.Flag->SetWorldLocationAndRotation(at+FVector(0,0,25),yawQ);
        }
        u.Helm->SetVisibility(alive,true);u.Flag->SetVisibility(alive&&!hero,true);
        u.Shadow->SetWorldLocationAndRotation({scenePoint.X,scenePoint.Y,z+1.1},bodyYaw);
    }
    bool show=alive&&toolVisible&&!work;
    if(u.Tool->IsVisible()!=show)u.Tool->SetVisibility(show,true);
    if(u.Tool&&show){
        bool dropped=!m.held&&m.hasDrop;
        FVector at=dropped?Point(m.dropped,7):u.Snap[primary];
        if(first&&(hands->XR||u.qk[primary])&&!dropped)at=aimOrigin;
        FQuat orient=dropped?FRotator(0,yawDeg,87).Quaternion():itemQ;
        if(u.hasWalkArt&&!first)u.Tool->SetWorldScale3D(FVector(size/FeetScale));
        u.Tool->SetWorldLocationAndRotation(at,orient);
        if(!dropped)MaxHandGap=FMath::Max(MaxHandGap,float(FVector::Dist(u.Snap[primary],u.Tool->GetComponentLocation())));
    }
    if(u.Flash)u.Flash->SetVisibility(show&&m.flash>0);
}
} // namespace FLArt

