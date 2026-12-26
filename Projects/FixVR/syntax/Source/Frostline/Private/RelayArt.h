#pragma once
#include "CoreMinimal.h"
#include "RelayMatch.h"
#include "FrostSurface.h"

class AFrostPilot;
class UWorld;
class AActor;
class USceneComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;
class USkeletalMesh;
class UPoseableMeshComponent;
class UAnimSequence;
class USoundBase;
class UNiagaraSystem;
class UNiagaraComponent;
class ADirectionalLight;
class ULevelStreamingDynamic;
class UAudioComponent;

namespace FLArt {
using namespace Frost;
enum Form { Cube,Tube,Ball,Peak,SheetPlane,ShapeCount };
enum Clip { Idle,Walk,Run,Left,Right,Reverse,Crouch,Sneak,SideL,SideR,BackLow,Hop,Land,Hit,Fall,TurnL,TurnR,PivotL,PivotR,ClipCount };
enum Sound { G0,G1,G2,G3,Storm,Step,Impact,Wind,Latch,Hover,Click,Paid,Alert,Round,Pulse,Loss,Win,Ping,Start,SoundCount };
struct FKeyframe {TArray<FTransform> Local;};
struct FSampleBank {
    UAnimSequence* Sequence=nullptr;
    float Length=0;
    TArray<FKeyframe> Samples;
    void Sample(TArray<FTransform>& result,const TArray<FTransform>& ref,float seconds,bool loop);
};
struct FUnit {
    AActor* Root=nullptr;
    UPoseableMeshComponent* Body=nullptr;
    UPoseableMeshComponent* Arms=nullptr;
    UPoseableMeshComponent* Rim=nullptr;
    USceneComponent* Tool=nullptr;
    USceneComponent* Helm=nullptr;
    USceneComponent* Flag=nullptr;
    UStaticMeshComponent* Flash=nullptr;
    UStaticMeshComponent* Shadow=nullptr;
    UStaticMeshComponent* Visor=nullptr;
    UNiagaraComponent* Spark=nullptr;
    TArray<USceneComponent*> Parts;
    TArray<FTransform> Bones,BlendFrom;
    FVector Pos=FVector::ZeroVector;
    FVector Snap[2]={FVector::ZeroVector,FVector::ZeroVector};
    UPoseableMeshComponent* qk[2]{};
    int qkIndex[17]{};
    bool qkReady=false;
    float supportBlend=0,footLift[2]{},handCurl[2]{},kickBlend=0;
    bool hasWalkArt=false;
    int id=-99,kind=-1,anim=-1,shots=0,ammo=0;
    float facingOffset=0;
    float next=0,blend=0,clock=0,azimuth=0,low=0,flash=0,step=0,impact=0,falling=0,gait=0,poseAge=0,air=0;
    bool first=false,ready=false,seen=false,ground=false;
};
struct FHandData {
    FTransform Left,Right;
    bool XR=false,lefty=false,two=false,gripL=false,gripR=false,object=false;
    float heldHeight=166;
    bool tracked=false,offTracked=false;
    float twoWeight=0;
    FQuat AimRotation()const{
        const auto& main=lefty?Left:Right;
        FQuat q=main.GetRotation();
        if(XR&&twoWeight>.001f&&offTracked){
            FVector span=(lefty?Right:Left).GetLocation()-main.GetLocation();
            if(span.Size()>10&&span.Size()<70&&FVector::DotProduct(span.GetSafeNormal(),q.GetForwardVector())>.44)
                q=FQuat::Slerp(q,FRotationMatrix::MakeFromXZ(span,q.GetUpVector()).ToQuat(),.72*twoWeight).GetNormalized();
        }
        return q;
    }
};
class FScene {
public:
    AFrostPilot* Pilot=nullptr;
    UWorld* World=nullptr;
    AActor* Lobby=nullptr;
    AActor* Port=nullptr;
    AActor* Props=nullptr;
    ULevelStreamingDynamic* Map=nullptr;
    FLNext::FIceSurface Ice;
    bool ice=false,stage=false;
#if WITH_EDITOR
    int32 PreviewMotion=INDEX_NONE;
#endif
    UMaterialInterface* Surface=nullptr;
    UMaterialInterface* TeamEdge=nullptr;
    UMaterialInterface* V3Surface=nullptr;
    UMaterialInterface* Sky=nullptr;
    UStaticMesh* WalkArt=nullptr;
    UStaticMesh* Shapes[ShapeCount]{};
    USoundBase* Sounds[SoundCount]{};
    UAudioComponent* Music=nullptr;
    UNiagaraSystem* VFX=nullptr;
    USkeletalMesh* Full=nullptr;
    USkeletalMesh* Self=nullptr;
    USkeletalMesh* Gloves=nullptr;
    USkeletalMesh* PlayerHands=nullptr;
    FSampleBank Motion[ClipCount];
    TMap<uint64,UMaterialInstanceDynamic*> Paint;
    TMap<uint64,UInstancedStaticMeshComponent*> Batches;
    FUnit Hero,Units[10];
    USceneComponent* Device=nullptr;
    USceneComponent* CubeToy=nullptr;
    UStaticMeshComponent* Beam=nullptr;
    UStaticMeshComponent* Dot=nullptr;
    UStaticMeshComponent* AimMarker[2]{};
    UStaticMeshComponent* RelayLight=nullptr;
    UStaticMeshComponent* Shots[10]{};
    UStaticMeshComponent* PulseWave=nullptr;
    UInstancedStaticMeshComponent* Flakes=nullptr;
    FVector Center=FVector::ZeroVector,ToyPos=FVector::ZeroVector;
    float FeetScale=1,FeetOffset=0,MaxWrist=0,WristSum=0,MaxHandGap=0,FootZ=0,AmbientClock=0;
    float YawOffset=0,volume=.65f,age=0,nextPing=0,glint=0,heroPhase=0,homeHeading=0;
    float sceneScale=1;
    int detail=0,Updates=0,VisSkips=0,poseCount=0,SoundsIssued=0,buildIndex=0,sceneSerial=0;
    bool raw=false,arctic=false,valid=false,bNavVerified=false,bNavReady=false,bNew=true,bInLobby=true,LeftHand=false;
    FVector Anchor=FVector(0,0,0);
    FRotator SceneLook=FRotator::ZeroRotator;
    TArray<FVector> Weather;
    bool Setup(AFrostPilot* Pawn);
    void Shutdown();
    void LoadPort();
    bool Enter(Match& m,bool isLeft);
    void Reset(Match& m,bool firstPerson);
    void Return();
    void LobbyPose(int id,float dt,bool spin,bool roster,bool vr,const FVector& head,FRotator view);
    void PortPose(const Match& m,float dt,const FHandData& data,int ViewIndex,const FVector& head,FRotator view,bool showBody);
    void Laser(const FVector& from,const FVector& to,bool ok,bool show);
    void Play(Sound cue,float loudness=1.f,const FVector* point=nullptr);
    void ApplySound(bool menu,bool music);
    void DrawProbe();
    FVector Point(V p,float z=0)const;
private:
    AActor* MakeAnchor(const TCHAR* name);
    USceneComponent* Group(USceneComponent* parent);
    UMaterialInstanceDynamic* Material(unsigned code,float intensity);
    UStaticMeshComponent* Piece(USceneComponent* parent,Form shape,FVector center,FVector size,unsigned code,float power=.28f,FRotator spin=FRotator::ZeroRotator);
    UInstancedStaticMeshComponent* Batch(AActor* root,Form shape,unsigned color,float glow=.28f);
    void BuildSet(AActor* root,bool hall);
    void BuildHighlight(USceneComponent* node);
    void MakeUnit(FUnit& u,int id,bool first,bool blue);
    void Skin(FUnit& u,int id,bool blue);
    void Equip(FUnit& u,int k,bool lefty=false);
    void Pose(FUnit& u,const Member& member,const FHandData* hands,V pos,float z,float yawDeg,float dt,bool hero,bool toolVisible,bool work);
    void Air(float dt);
};
void Connect(UStaticMeshComponent* c,FVector a,FVector b,float width);
}

