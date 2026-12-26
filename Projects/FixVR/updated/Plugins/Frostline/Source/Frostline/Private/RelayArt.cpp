#include "RelayArt.h"
#include "IceReady.h"
#include "FrostPilot.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/AudioComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "Engine/DirectionalLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/LevelStreamingDynamic.h"
#include "Engine/Level.h"
#include "Kismet/GameplayStatics.h"
#include "Animation/AnimSequence.h"
#include "NiagaraSystem.h"
#include "NiagaraComponent.h"
#include "Sound/SoundBase.h"
#include "EngineUtils.h"
#include "NavigationSystem.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Parse.h"

namespace FLArt {
static constexpr unsigned Dark=0x142737,Metal=0x395667,Cold=0xc3dfeb,Paper=0xf0f9ff,
    Aqua=0x43ffdb,Amber=0xffae52,Signal=0xff453d,Blue=0x22779a,Clay=0xb4422a;
static FLinearColor Dye(unsigned id){return FLinearColor::FromSRGBColor(FColor((id>>16)&255,(id>>8)&255,id&255));}
template<class T> static T* Keep(AFrostPilot* owner,FString path){
    path+=TEXT(".")+FPaths::GetCleanFilename(path);
    auto* o=LoadObject<T>(nullptr,*path);
    if(o)owner->Resident.Add(o);else UE_LOG(LogTemp,Warning,TEXT("FL_ASSET missing %s"),*path);
    return o;
}
AActor* FScene::MakeAnchor(const TCHAR* name){
    FActorSpawnParameters spec;
    spec.Name=MakeUniqueObjectName(World->PersistentLevel,AActor::StaticClass(),FName(name));
    spec.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    spec.Owner=Pilot;spec.OverrideLevel=World->PersistentLevel;
    auto* a=World->SpawnActor<AActor>(AActor::StaticClass(),FTransform::Identity,spec);
    auto* root=NewObject<USceneComponent>(a);
    a->SetRootComponent(root);root->RegisterComponent();
    return a;
}
USceneComponent* FScene::Group(USceneComponent* parent){
    auto* c=NewObject<USceneComponent>(parent->GetOwner());
    c->SetupAttachment(parent);c->RegisterComponent();return c;
}
UMaterialInstanceDynamic* FScene::Material(unsigned code,float glow){
    uint64 key=uint64(code)|(uint64(FMath::RoundToInt(glow*100))<<24);
    if(auto** found=Paint.Find(key))return *found;
    auto* mid=UMaterialInstanceDynamic::Create(Surface,Pilot);
    mid->SetVectorParameterValue(TEXT("Tint"),Dye(code));
    mid->SetScalarParameterValue(TEXT("Glow"),glow);
    mid->SetScalarParameterValue(TEXT("Metal"),glow>1?0.f:.19f);
    mid->SetScalarParameterValue(TEXT("Rough"),glow>1?.82f:.53f);
    Paint.Add(key,mid);Pilot->Resident.Add(mid);return mid;
}
UStaticMeshComponent* FScene::Piece(USceneComponent* parent,Form shape,FVector center,FVector size,unsigned code,float power,FRotator spin){
    auto* c=NewObject<UStaticMeshComponent>(parent->GetOwner());
    c->SetupAttachment(parent);c->SetStaticMesh(Shapes[shape]);c->SetMaterial(0,Material(code,power));
    c->SetRelativeTransform(FTransform(spin,center,size/100.0));
    c->SetCastShadow(false);c->SetCanEverAffectNavigation(false);c->SetGenerateOverlapEvents(false);
    c->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    c->RegisterComponent();return c;
}
UInstancedStaticMeshComponent* FScene::Batch(AActor* root,Form shape,unsigned color,float glow){
    uint64 key=uint64(color)|(uint64(FMath::RoundToInt(glow*100))<<24)|(uint64(shape)<<40)|(uint64(root==Port)<<49);
    if(auto** p=Batches.Find(key))return *p;
    auto* c=NewObject<UInstancedStaticMeshComponent>(root);
    c->SetupAttachment(root->GetRootComponent());c->SetStaticMesh(Shapes[shape]);c->SetMaterial(0,Material(color,glow));
    c->SetCastShadow(false);c->SetCanEverAffectNavigation(false);c->SetGenerateOverlapEvents(false);
    c->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    c->RegisterComponent();Batches.Add(key,c);return c;
}
void Connect(UStaticMeshComponent* c,FVector a,FVector b,float width){
    auto delta=b-a;
    c->SetWorldTransform(FTransform(FRotationMatrix::MakeFromZ(delta).ToQuat(),.5*(a+b),FVector(width,width,FMath::Max(.01,delta.Size()))*.01));
}
FVector FScene::Point(V p,float z)const{return {p.x,p.y,z+(ice?p.z:Harbour::Height(p))};}
bool FScene::Setup(AFrostPilot* pawn){
    Pilot=pawn;World=Pilot->GetWorld();
    auto stamp=FPlatformTime::Seconds();
    Surface=Keep<UMaterialInterface>(Pilot,TEXT("/Game/Frostline/M_Signal"));
    TeamEdge=Keep<UMaterialInterface>(Pilot,TEXT("/Game/Frostline/VisualFix/M_TeamEdge"));
    V3Surface=Keep<UMaterialInterface>(Pilot,TEXT("/Game/Frostline/VisualFix/M_V3Surface"));
    Sky=Keep<UMaterialInterface>(Pilot,TEXT("/Game/Frostline/M_Sky"));
    const TCHAR* assets[]={TEXT("Cube"),TEXT("Cylinder"),TEXT("Sphere"),TEXT("Cone"),TEXT("Plane")};
    for(int i=0;i<ShapeCount;i++){
        Shapes[i]=Keep<UStaticMesh>(Pilot,FString(TEXT("/Engine/BasicShapes/"))+assets[i]);if(!Shapes[i])return false;
    }
    const FString base=TEXT("/Game/TimeShiftVR/CommonCharacterV1/");
    Full=Keep<USkeletalMesh>(Pilot,base+TEXT("Meshes/SK_CommonBot_Full"));
    Self=Keep<USkeletalMesh>(Pilot,base+TEXT("Meshes/SK_CommonBot_BodySelfView"));
    Gloves=Keep<USkeletalMesh>(Pilot,base+TEXT("Meshes/SK_CommonBot_FP"));
    PlayerHands=Keep<USkeletalMesh>(Pilot,TEXT("/Game/Hands/QK_CustomHand"));
    if(!Full||!Self||!Gloves||!Surface||!Sky)return false;
    const TCHAR* clips[]={TEXT("Idle"),TEXT("Walking"),TEXT("Running"),TEXT("Strafe_Left"),TEXT("Strafe_Right_Loop"),TEXT("Stepping_Backward"),
        TEXT("Idle_Crouching"),TEXT("Crouch_Walking"),TEXT("Walk_Crouching_Left"),TEXT("Walk_Crouching_Right"),TEXT("Walk_Crouching_Backward"),
        TEXT("Jumping"),TEXT("Jumping_Down"),TEXT("Hit_Reaction"),TEXT("Dying"),TEXT("Left_Turn"),TEXT("Right_Turn"),TEXT("Turn_Left_45_Degrees"),TEXT("Turning_Right_90_Degrees")};
    static_assert(UE_ARRAY_COUNT(clips)==ClipCount);
    int count=0;
    for(int i=0;i<ClipCount;i++){
        auto& m=Motion[i];
        m.Sequence=Keep<UAnimSequence>(Pilot,base+TEXT("Animations/A_Common_")+clips[i]);
        if(m.Sequence&&m.Sequence->GetSkeleton()==Full->GetSkeleton()){
            m.Length=FMath::Max(.01f,float(m.Sequence->GetPlayLength()));
            m.Samples.SetNum(FMath::CeilToInt(m.Length*24)+1);++count;
        }
    }
    if(count!=ClipCount)return false;
    const TCHAR* cues[]={TEXT("Ghost"),TEXT("Vandal"),TEXT("Phantom"),TEXT("Operator"),TEXT("Storm"),TEXT("Step"),TEXT("Impact"),TEXT("Wind"),
        TEXT("Latch"),TEXT("Hover"),TEXT("Click"),TEXT("Paid"),TEXT("Alert"),TEXT("Round"),TEXT("Pulse"),TEXT("Loss"),TEXT("Win"),TEXT("Ping"),TEXT("Start")};
    static_assert(UE_ARRAY_COUNT(cues)==SoundCount);
    int sounds=0;
    for(int i=0;i<SoundCount;i++){
        Sounds[i]=Keep<USoundBase>(Pilot,FString(TEXT("/Game/Frostline/Sound/S_"))+cues[i]);if(Sounds[i])++sounds;
    }
    VFX=Keep<UNiagaraSystem>(Pilot,TEXT("/Game/Guns/Global/VFX/NS_MuzzleSparks"));
    const auto& rig=Full->GetRefSkeleton();
    auto rest=rig.GetRefBonePose();
    if(rest.Num()<88)return false;
    for(int i=0;i<rest.Num();i++){
        int parent=rig.GetParentIndex(i);if(parent>=0)rest[i]=rest[i]*rest[parent];
    }
    auto pos=[&](const TCHAR* n){return rest[rig.FindBoneIndex(FName(n))].GetLocation();};
    if(rig.FindBoneIndex(TEXT("Head"))<0||rig.FindBoneIndex(TEXT("L_Toe"))<0||rig.FindBoneIndex(TEXT("L_Foot"))<0)return false;
    double headZ=pos(TEXT("Head")).Z;
    if(headZ<.1)return false;
    FeetScale=float(169./headZ);
    YawOffset=-float((pos(TEXT("L_Toe"))-pos(TEXT("L_Foot"))).Rotation().Yaw);
    UE_LOG(LogTemp,Display,TEXT("FL_RIG bones=%d clips=%d head_z=%.3f scale=%.3f yaw=%.2f slots=%d audio=%d vfx=%d"),rest.Num(),count,headZ,FeetScale,YawOffset,Full->GetMaterials().Num(),sounds,VFX!=nullptr);
    bool approved=false;
    GConfig->GetBool(TEXT("Frostline"),TEXT("bIceboxVerified"),approved,GGameIni);
#if WITH_EDITOR
    stage=FLNext::IsStageRequested();
#endif
    ice=(stage||approved)&&!FParse::Param(FCommandLine::Get(),TEXT("FrostBreakwater"));
    Lobby=MakeAnchor(TEXT("SignalTerminal"));Port=MakeAnchor(TEXT("RelaySites"));
    Props=MakeAnchor(TEXT("RelayEquipment"));
    auto* parent=Props->GetRootComponent();
    Beam=Piece(parent,Tube,{0,0,0},{1,1,1},Aqua,1.8f);
    Dot=Piece(parent,Ball,{0,0,0},{1.75,1.75,1.75},Paper,2.f);
    for(auto*& bar:AimMarker){bar=Piece(parent,Cube,{0,0,0},{1,1,1},Aqua,2.2f);bar->SetVisibility(false);}
    for(auto*& C:Shots){C=Piece(parent,Tube,{0,0,0},{1,1,1},Amber,2.f);C->SetVisibility(false);}
    PulseWave=Piece(parent,Tube,{0,0,0},{1,1,1},Amber,2.f);PulseWave->SetVisibility(false);
    Device=Group(parent);BuildHighlight(Device);Device->SetVisibility(false,true);
    CubeToy=Group(parent);
    Piece(CubeToy,Cube,{0,0,0},{10,10,10},Metal);
    for(int i=-1;i<2;i++)Piece(CubeToy,Cube,{0,0,i*3.1},{10.5,10.5,.6},Aqua,1.45f);
    CubeToy->SetVisibility(false,true);
    Laser({0,0,0},{0,0,1},false,false);
    if(ice)LoadPort();else BuildSet(Lobby,true);
    MakeUnit(Hero,8,false,true);
    Port->SetActorHiddenInGame(true);
    valid=true;
    UE_LOG(LogTemp,Display,TEXT("FL_ART terminal ready in %.3fs batches=%d"),FPlatformTime::Seconds()-stamp,Batches.Num());
    return true;
}
void FScene::BuildHighlight(USceneComponent* node){
    Piece(node,Tube,{0,0,0},{11,11,22},Dark);
    for(int i=-1;i<=1;i++)Piece(node,Tube,{0.,0.,9.0*i},{13.4,13.4,1.4},i==0?Aqua:Amber,1.7f);
    for(int j=0;j<4;j++){
        auto rot=FRotator(0,j*90,0);
        Piece(node,Cube,rot.RotateVector(FVector(6,0,0)),{2,4,24},Metal,.65f,rot);
        Piece(node,Cube,rot.RotateVector(FVector(7.1,0,3)),{.36,1.1,12},Aqua,2.4f,rot);
    }
    RelayLight=Piece(node,Ball,{0,0,11.8},{5.5,5.5,5.5},Aqua,2.2f);
}
void FScene::BuildSet(AActor* root,bool hall){
    auto* base=root->GetRootComponent();
    auto item=[&](Form form,FVector p,FVector dims,unsigned color,float glow=.28f,FRotator r=FRotator::ZeroRotator){
        Batch(root,form,color,glow)->AddInstance(FTransform(r,p,dims*.01));
    };
    auto box=[&](double x,double y,double z,double w,double d,double h,unsigned col,float e=.28f){
        item(Cube,{x,y,z},{w,d,h},col,e);
    };
    auto brace=[&](FVector a,FVector b,double width,unsigned color,float e=.28f){
        FVector d=b-a;item(Cube,.5*(a+b),{width,width,d.Size()+.1},color,e,FRotationMatrix::MakeFromZ(d).Rotator());
    };
    auto arc=[&](FVector at,float r,float width,unsigned c,int segments,int start,int end,float e=1.0f){
        for(int k=start;k<end;k++){
            double a=k*2*PI/segments;
            item(Cube,at+FVector(FMath::Cos(a)*r,FMath::Sin(a)*r,0),{width,2*PI*r/segments*.94,1.65},c,e,FRotator(0,360.*k/segments,0));
        }
    };
    auto label=[&](const TCHAR* text,FVector p,float yaw,float size,unsigned col){
        auto* c=NewObject<UTextRenderComponent>(root);
        c->SetupAttachment(base);
        c->SetText(FText::FromString(text));c->SetHorizontalAlignment(EHTA_Center);c->SetVerticalAlignment(EVRTA_TextCenter);
        c->SetRelativeLocationAndRotation(p,FRotator(0,yaw,0));
        c->SetWorldSize(size);c->SetTextRenderColor(Dye(col).ToFColorSRGB());c->SetCanEverAffectNavigation(false);
        c->SetCollisionEnabled(ECollisionEnabled::NoCollision);c->SetCastShadow(false);c->RegisterComponent();
    };
    if(!hall&&ice){
        // Keep the level scenery, lights and physical authored mesh untouched.
        for(int n=0;n<2;++n){
            const V site=Ice.SitePoint(n);
            const unsigned color=ReadyZone::YellowLine;
            const FVector floor=Point(site,4);
            const auto r=ReadyZone::SitesAB[n];
            for(double y:{double(r.bottom),double(r.top)})box((r.left+r.right)*.5,y,floor.Z,r.right-r.left,9,3,color,1.35f);
            for(double x:{double(r.left),double(r.right)})box(x,(r.bottom+r.top)*.5,floor.Z,9,r.top-r.bottom,3,color,1.35f);
            for(int dir:{0,180})label(n?TEXT("B"):TEXT("A"),floor+FVector(0,0,196),dir+90.f,64,color);
        }
        for(bool atk:{true,false}){
            const auto& zones=atk?ReadyZone::AttackArea:ReadyZone::DefendArea;
            const unsigned tint=atk?ReadyZone::BlueLine:ReadyZone::RedLine;
            for(int k=0;k<3;k++){
                const auto r=zones[k];
                double y=atk?r.top:r.bottom;
                box((r.left+r.right)*.5,y,105,r.right-r.left,10,5,tint,1.5f);
                if(k){
                    double prev=atk?zones[k-1].top:zones[k-1].bottom;
                    box(r.left,(y+prev)*.5,105,10,FMath::Abs(y-prev),5,tint,1.5f);
                }
            }
            if(atk)for(int j:{0,2}){
                const auto r=zones[j];
                box(j?r.right:r.left,(r.bottom+r.top)*.5,105,10,r.top-r.bottom,5,tint,1.5f);
            }
        }
        return;
    }
    // Distant silhouettes share instance buffers with the industrial foreground.
    FRandomStream stream(4812);
    for(int i=0;i<56;i++){
        float a=2*PI*i/56;double r=stream.FRandRange(6500,11100);
        double h=stream.FRandRange(2150,5130);
        FVector p(r*FMath::Cos(a),r*FMath::Sin(a),-155);
        item(Peak,p,{4300,3900,h*1.58},i%2?0x85afc7:0x75a1bb,.56f,FRotator(0,i*19,0));
        item(Peak,p+FVector(0,0,h*.56),{1320,1160,h*.49},Cold,.64f,FRotator(0,i*19,0));
    }
    auto crane=[&](FVector p,float a,float factor){
        auto spot=[&](double x,double y,double z){return p+FRotator(0,a,0).RotateVector(factor*FVector(x,y,z));};
        for(int side:{-1,1}){
            brace(spot(-105,side*78,0),spot(0,side*78,1190),36,Clay);
            brace(spot(105,side*78,0),spot(0,side*78,1190),36,Clay);
            brace(spot(0,side*78,1190),spot(-400,side*78,960),12,Dark);
            brace(spot(0,side*78,1190),spot(990,side*78,960),12,Dark);
            brace(spot(-400,side*78,963),spot(1120,side*78,963),46,Clay);
            brace(spot(-400,side*78,890),spot(1120,side*78,890),26,Clay);
            for(int x=-390;x<1070;x+=145)brace(spot(x,side*78,890),spot(x+100,side*78,963),15,Clay);
            brace(spot(805,side*46,900),spot(805,side*46,545),6,Dark);
        }
        brace(spot(805,-80,540),spot(805,80,540),30,Amber,1.25f);
        item(Cube,spot(-290,0,835),{248,198,156},Dark,.3f,FRotator(0,a,0));
        item(Cube,spot(0,0,1205),{35,35,30},Signal,2.6f);
    };
    crane({3280,-1822,0},78,1.1f);crane({-2940,2060,0},-61,.85f);
    crane({2050,2315,0},165,1.25f);
    for(int i=0;i<38;i++){
        double a=i*2*PI/38;
        double z=stream.FRandRange(180,775),r=stream.FRandRange(3300,5000);
        FVector p(r*FMath::Cos(a),r*FMath::Sin(a),0);
        box(p.X,p.Y,z*.5,490,550,z,i%3==0?Blue:Metal);
        box(p.X,p.Y,z+11,506,565,23,Cold);
        box(p.X,p.Y,z*.73,502,561,11,i%5==0?Amber:Cold,.8f);
    }
    if(hall){
        auto* sky=Piece(base,Ball,{0,0,0},{80000,80000,80000},Paper);
        sky->SetMaterial(0,Sky);
        auto* sun=NewObject<UDirectionalLightComponent>(root);
        sun->SetupAttachment(base);sun->SetRelativeRotation(FRotator(-46,138,0));
        sun->SetCastShadows(false);sun->SetIntensity(3.65f);sun->SetLightColor(FLinearColor(1,.91,.84));sun->RegisterComponent();
        box(0,0,-44,1600,2100,65,Metal);
        box(1500,0,-70,3500,5700,90,Cold);
        item(Tube,{258,35,-7},{392,392,17},Dark);
        item(Tube,{258,35,1.7},{346,346,3},Metal);
        arc({258,35,4},152,3,Aqua,70,0,70,1.6f);
        arc({258,35,3.8},140,1,Cold,70,0,70,.65f);
        for(int j=0;j<4;j++)arc({258,35,5},184,7,j%2?Amber:Aqua,40,j*10,j*10+7,1.7f);
        for(int j=-6;j<=6;j++)box(240,j*110,-10,1100,2,2,Cold,.48f);
        for(int side:{-1,1}){
            box(439,side*311,215,57,74,489,Dark);
            box(407,side*311,220,6,47,456,Metal);
            box(403,side*311,232,3,5,378,side>0?Amber:Aqua,2.1f);
            brace({415,side*312.,252},{431,side*153.,422},27,Dark);
            box(750,side*450,112,443,389,260,side==1?Blue:Clay);
            box(750,side*450,249,451,398,14,Cold);
            for(int z=0;z<=2;z++)box(480,side*256,z*32+12,8,211,6,Metal);
            for(int i=0;i<5;i++)box(395,side*(212+60*i),7,38,20,38,Metal);
        }
        box(430,0,417,100,688,32,Dark);
        box(427,0,395,31,488,7,Paper,2);
        box(680,0,2,96,594,32,Blue);
        box(623,0,24,7,726,6,Cold,.53f);
        for(int k=-4;k<=4;k++)box(624,k*91,-3,9,8,63,Metal);
        box(840,230,93,240,205,209,Clay);box(840,230,204,245,210,11,Cold);
        for(int i=0;i<11;i++)box(717,138+i*18,93,8,4,202,Clay);
        label(TEXT("07"),{708,223,101},180,106,Paper);
        label(TEXT("RELAY"),{401,308,195},180,19,Paper);
        Flakes=Batch(root,Ball,Paper,1.15f);
        for(int i=0;i<92;i++){
            FVector at(stream.FRandRange(370,920),stream.FRandRange(-510,510),stream.FRandRange(0,500));Weather.Add(at);
            Flakes->AddInstance(FTransform(FQuat::Identity,at,FVector(.013,.013,.018)));
        }
    }else{
        int serial=0;
        for(auto& b:Blocks){
            float x=b.x,y=b.y,z=b.h,w=b.w,d=b.d;
            bool wall=w>2500||d>2500;
            box(x,y,z+4,w+6,d+6,8,Cold,.45f);
            box(x,y,8,w+5,d+5,16,Metal);
            box(x,y,z-16,w+5,d+5,8,Metal);
            for(int face:{-1,1}){
                float fx=x+(w*.5f+1)*face,fy=y+(d*.5f+1)*face;
                for(int k=0;k<2;k++){
                    float edge=k?1.f:-1.f;
                    box(fx,y+(d*.5-10)*edge,z*.5,6,12,z,Dark);
                    box(x+(w*.5-10)*edge,fy,z*.5,12,6,z,Dark);
                    box(fx+3.3*face,y+(d*.5-10)*edge,z*.77,1,8,17,Amber,1.05f);
                }
                int n=FMath::Clamp(int(d/(wall?225.f:45.f)),2,24);
                for(int k=1;k<n;k++)box(fx,y-d*.5+d*k/n,z*.5,4,wall?9:4,z-44,Metal);
                n=FMath::Clamp(int(w/(wall?225.f:45.f)),2,24);
                for(int k=1;k<n;k++)box(x-w*.5+w*k/n,fy,z*.5,wall?9:4,4,z-44,Metal);
                if(wall){
                    if(d>w)box(fx+3*face,y,z-61,5,d,5,x<0?Aqua:Signal,1.35f);
                    else box(x,fy+3*face,z-61,w,5,5,y<0?Aqua:Amber,1.35f);
                }else{
                    box(fx+4*face,y,z-44,5,FMath::Min(d*.48f,90.f),8,serial%2?Amber:Cold,.95f);
                    if(w>=245){
                        brace({x-w*.42,fy+3.*face,21},{x+w*.42,fy+3.*face,z-25.},7,Metal);
                        brace({x-w*.42,fy+3.*face,z-25.},{x+w*.42,fy+3.*face,21},7,Metal);
                    }
                }
            }
            ++serial;
        }
        // Painted approach lanes, handrails, site marks and distant navigation lights.
        for(int sign:{-1,1}){
            unsigned band=sign<0?Aqua:Amber;
            for(int i=-12;i<=12;i++)for(int edge:{-1,1})
                box(i*178,sign*941+edge*220,1,120,6,1,band,.62f);
            for(int i=-10;i<=10;i++)box(i*205,0,.55,146,3,1,Metal);
            for(int i=0;i<9;i++){
                const double z=12*FMath::Min(i+1,9-i);
                box(-928+i*64,sign*923,z+.7,6,267,1,band,1.17f);
            }
            for(int i=0;i<7;i++){
                const double z=12*FMath::Min(i+1,7-i);
                box(718+i*70,sign*942,z+.8,6,420,1,band,1.05f);
            }
            for(int i=0;i<48;i++){
                float a=2*PI*i/48;
                V site=Sites[sign>0?1:0];
                V p=site+facing(a)*SiteRange;
                item(Cube,Point(p,2.1f),{9,20,2.8},band,1.5f,FRotator(0,i*7.5f,0));
            }
            box(1137,sign*942,196,11,172,90,Dark);
            box(1130,sign*942,237,4,172,6,band,2.f);
            box(1142,sign*942,106,7,10,166,Metal);
            label(sign<0?TEXT("A"):TEXT("B"),{1129,sign*942.,193},180,82,band);
            label(sign<0?TEXT("A"):TEXT("B"),{1146,sign*942.,193},0,82,band);
            label(sign<0?TEXT("A"):TEXT("B"),{-1607,sign*900.,155},180,138,Paper);
            label(sign<0?TEXT("A"):TEXT("B"),{1862,sign*1150.,128},0,121,Paper);
            for(int i=-3;i<=3;i++){
                double x=658*i;
                box(x,sign*1788,398,19,27,172,Metal);
                box(x,sign*1722,481,21,150,16,Dark);
                box(x,sign*1677,471,17,55,6,Paper,2.f);
                if(i<3)brace({x,sign*1770.,433},{x+659,sign*1770.,433},3,Dark);
            }
            box(-1813,sign*42,1,5,3100,1,Aqua,.9f);
            box(1883,sign*42,1,5,3100,1,Signal,.87f);
            for(int i=0;i<5;i++){
                auto f=FVector(sign*2070.,(i-2)*245.,1.1);
                arc(f,66,4,sign>0?Signal:Aqua,18,0,18,.8f);
            }
        }
        label(TEXT("R E L A Y"),{-1296,0,132},180,44,Paper);
        label(TEXT("07"),{1746,0,89},0,86,Paper);
        for(int k=-10;k<=10;k++)box(k*224,0,.09,1.5,3456,.16,0x829cae,.46f);
        for(int k=-7;k<=7;k++)box(0,k*224,.09,4630,1.5,.16,0x829cae,.46f);
    }
}
void FScene::LoadPort(){
    if(Map){Map->SetShouldBeLoaded(true);Map->SetShouldBeVisible(true);return;}
    bool ok=false;
    const FString path=!ice?TEXT("/Game/Frostline/L_Breakwater"):stage?TEXT("/Game/NextPass/Icebox/L_Icebox_Staged"):TEXT("/Game/Frostline/L_Icebox");
    UE_LOG(LogTemp,Display,TEXT("FL_ARENA package=%s"),*path);
    Map=ULevelStreamingDynamic::LoadLevelInstance(Pilot,path,FVector::ZeroVector,FRotator::ZeroRotator,ok);
    UE_LOG(LogTemp,Display,TEXT("FL_LOAD stream request=%d"),ok);
}
bool FScene::Enter(Match& m,bool isLeft){
    if(!Map||!Map->IsLevelVisible())return false;
    if(ice&&!arctic){
        FString why;
        if(!Ice.Load(World,why)){
            UE_LOG(LogTemp,Error,TEXT("FL_ARENA cannot activate %s"),*why);
            return false;
        }
    }
    m.map.world=ice?&Ice:nullptr;
    if(!arctic){
        BuildSet(Port,false);arctic=true;

    }
    Lobby->SetActorHiddenInGame(true);
    Hero.Root->SetActorHiddenInGame(true);
    Port->SetActorHiddenInGame(false);
    bInLobby=false;LeftHand=isLeft;buildIndex=0;
    if(!m.Loaded())return false;
    Reset(m,!m.pilot);
    int batchItems=0;for(auto& p:Batches)batchItems+=p.Value->GetInstanceCount();
    UE_LOG(LogTemp,Display,TEXT("FL_LOAD visible=1 actors=%d batches=%d instances=%d"),Map->GetLoadedLevel()->Actors.Num(),Batches.Num(),batchItems);
    return true;
}
void FScene::Reset(Match& m,bool firstPerson){
    int count=0;
    for(int i=0;i<10;i++){
        auto& u=Units[i];
        MakeUnit(u,m.crew[i].id,firstPerson&&i==0,i<5);
        u.Root->SetActorHiddenInGame(false);u.seen=false;
        u.shots=m.crew[i].shots;u.impact=0;u.next=u.blend=u.clock=u.falling=u.poseAge=0;
        u.anim=-1;u.facingOffset=0;u.footLift[0]=u.footLift[1]=0;u.qkReady=false;u.kickBlend=u.supportBlend=0;u.Pos=Point(m.crew[i].p);u.low=0;u.azimuth=FMath::RadiansToDegrees(m.crew[i].ang);
        Equip(u,m.crew[i].kind(),i==0&&LeftHand);
        u.Root->Tags.Reset();u.Root->Tags.Add(FName(*FString::Printf(TEXT("FL_Seat_%02d"),i)));
        u.Root->Tags.Add(FName(UTF8_TO_TCHAR(Profile(u.id).Name)));
        if(u.Root&&u.Body&&u.id==m.roster[i])++count;
        Shots[i]->SetVisibility(false);
        UE_LOG(LogTemp,Display,TEXT("FL_SEAT round=%d seat=%d actor=%s id=%d model=%s pos=%s"),m.num,i,*u.Root->GetName(),u.id,*u.Body->GetSkinnedAsset()->GetName(),*u.Pos.ToString());
    }
    Device->SetVisibility(false,true);PulseWave->SetVisibility(false);nextPing=0;glint=0;
    const auto& me=m.crew[0];
    ToyPos=Point(me.p,119)+FRotator(0,FMath::RadiansToDegrees(me.ang),0).RotateVector(FVector(47,-32,0));
    CubeToy->SetWorldLocation(ToyPos);
    UE_LOG(LogTemp,Display,TEXT("FL_RESET round=%d matched=%d live=%d/%d carrier=%d"),m.num,count,m.Alive(0),m.Alive(1),m.spike.Owner);
    ++sceneSerial;
}
void FScene::Return(){
    if(!valid)return;
    for(auto* bar:AimMarker)bar->SetVisibility(false);
    Port->SetActorHiddenInGame(true);
    if(Map)Map->SetShouldBeVisible(ice);
    Lobby->SetActorHiddenInGame(false);
    Hero.Root->SetActorHiddenInGame(true);
    for(auto& u:Units)if(u.Root)u.Root->SetActorHiddenInGame(true);
    for(auto* c:Shots)c->SetVisibility(false);
    Device->SetVisibility(false,true);CubeToy->SetVisibility(false,true);
    PulseWave->SetVisibility(false);
    bInLobby=true;
}
void FScene::Shutdown(){
    if(Music){Music->Stop();Music=nullptr;}
    if(!World||World->bIsTearingDown)return;
    if(Map){Map->SetShouldBeVisible(false);Map->SetShouldBeLoaded(false);Map->SetIsRequestingUnloadAndRemoval(true);}
    for(auto& u:Units)if(IsValid(u.Root))u.Root->Destroy();
    for(auto* a:{Lobby,Port,Props,Hero.Root})if(IsValid(a))a->Destroy();
}
void FScene::ApplySound(bool menu,bool music){
    if(Music&&(!menu||!music||volume<=0)){
        Music->FadeOut(.25f,0);Music=nullptr;
    }
    if(Music)Music->SetVolumeMultiplier(volume*.26f);
    if(!Music&&menu&&music&&Sounds[Start]&&volume>0){
        Music=UGameplayStatics::SpawnSound2D(Pilot,Sounds[Start],volume*.26f,1,0,nullptr,false,false);
        if(Music){Pilot->Resident.Add(Music);Music->bAutoDestroy=false;}
    }
}
void FScene::Play(Sound cue,float loudness,const FVector* point){
    if(cue<0||cue>=SoundCount||!Sounds[cue]||volume<=0||loudness<.012f)return;
    if(point){
        auto level=FMath::Clamp(1.f-float(FVector::Dist(*point,Center))/2050.f,0.f,1.f);
        if(level<.085f)return;
        UGameplayStatics::PlaySoundAtLocation(Pilot,Sounds[cue],*point,volume*loudness*level,1.f);
    }else UGameplayStatics::PlaySound2D(Pilot,Sounds[cue],volume*loudness);
    ++SoundsIssued;
}
void FScene::Laser(const FVector& from,const FVector& to,bool ok,bool show){
    if(!Beam)return;
    Beam->SetVisibility(show);Dot->SetVisibility(show);
    if(!show)return;
    Connect(Beam,from,to,.23f);Dot->SetWorldLocation(to);
    Dot->SetMaterial(0,Material(ok?Aqua:Paper,1.9f));
}
void FScene::Air(float dt){
    if(!Flakes||!bInLobby)return;
    age+=dt;
    if(age<.05f)return;
    for(int i=0;i<Weather.Num();i++){
        auto& w=Weather[i];w.Z-=age*(28+i%27);w.Y+=age*(6+i%12);
        if(w.Z<0){w.Z+=473;if(w.Y>480)w.Y-=950;}
        double k=.005*(1+i%3);
        Flakes->UpdateInstanceTransform(i,FTransform(FQuat::Identity,w,FVector(k,k,k*1.8)),false,i==Weather.Num()-1,true);
    }
    age=0;
}
void FScene::LobbyPose(int id,float dt,bool spin,bool roster,bool vr,const FVector& head,FRotator view){
    if(!valid)return;
    if(!roster){Hero.Root->SetActorHiddenInGame(true);return;}
    Hero.Root->SetActorHiddenInGame(false);
    if(Hero.id!=id){Skin(Hero,id,true);heroPhase=0;}
    if(spin)heroPhase+=dt*(roster?18:8);
    float angular=roster?heroPhase:FMath::Sin(heroPhase*.075f)*13.f;
    float target=roster?0.083f:.298f;
    FVector v=FVector(265,265*target,0);v.Z=ice?head.Z-(vr?95.:143.):vr?FMath::Max(2.,head.Z-95.):5.;
    FVector offset=FRotator(0,(vr||ice)?view.Yaw:0,0).RotateVector(v);
    V p{float(offset.X),float(offset.Y)};
    if(vr||ice){p.x+=float(head.X);p.y+=float(head.Y);}
    Member mannequin;
    mannequin.id=id;mannequin.inventory[1].Issue(1+(id%3));mannequin.current=1;
    if(Hero.kind!=mannequin.kind())Equip(Hero,mannequin.kind());
    Pose(Hero,mannequin,nullptr,p,float(v.Z),((vr||ice)?view.Yaw:0)+192+angular,dt,true,true,false);
    Air(dt);
}
void FScene::PortPose(const Match& m,float dt,const FHandData& data,int viewIndex,const FVector& head,FRotator view,bool showBody){
    if(!valid||bInLobby)return;
    if(ice){
        const bool ready=m.phase==Phase::Market;
        for(unsigned tint:{ReadyZone::BlueLine,ReadyZone::RedLine}){
            auto* line=Batch(Port,Cube,tint,1.5f);
            if(line->IsVisible()!=ready)line->SetVisibility(ready);
        }
    }
    Center=head;AmbientClock+=dt;
    if(!bNavVerified&&AmbientClock>2){
        bNavVerified=true;
        if(auto* ns=FNavigationSystem::GetCurrent<UNavigationSystemV1>(World)){
            FNavLocation projected;
            bNavReady=ns->ProjectPointToNavigation(Point(m.map.SitePoint(0),55),projected,FVector(175,175,240));
            UE_LOG(LogTemp,Display,TEXT("FL_NAV Recast=%d site=%s graph=active"),bNavReady,*projected.Location.ToString());
        }
    }
    for(int i=0;i<10;i++){
        auto& u=Units[i];const auto& c=m.crew[i];
        bool first=u.first;
        if(u.kind!=c.kind()||(i==0&&LeftHand!=data.lefty)){
            Equip(u,c.kind(),i==0&&data.lefty);
            if(i==0)LeftHand=data.lefty;
        }
        bool visibility=first?c.alive()&&showBody:true;
        if(viewIndex==i&&!first&&showBody)visibility=false;
        u.Root->SetActorHiddenInGame(!visibility);
        if(!visibility){Shots[i]->SetVisibility(false);continue;}
        const auto pt=Point(c.p);
        float range=float((pt-head).Size());
        bool hidden=FVector::DotProduct(view.Vector(),pt-head)<-60&&range>360;
        const bool turning=FMath::Abs(FMath::FindDeltaAngleDegrees(u.azimuth,FMath::RadiansToDegrees(c.ang)))>4.f;
        const bool climbing=FMath::Abs(u.Pos.Z-pt.Z)>1.5;
        bool important=first||range<710||c.flash>0||c.hit>0||(!hidden&&range<1650&&(turning||climbing));
        u.poseAge+=dt;u.next-=dt;
        if(!raw&&u.seen&&!important&&u.next>0){++VisSkips;}
        else{
            u.next=raw||important?0:(hidden?.23f:range>1600?.096f:detail<=1?.054f:.029f);
            float to=FMath::RadiansToDegrees(c.ang);
            const bool layered=m.brain&&!first&&c.alive();
            float lower=to;
            if(layered&&c.vel.len()>32){
                const float travel=FMath::RadiansToDegrees(yaw(c.vel));
                const float delta=FMath::FindDeltaAngleDegrees(to,travel);
                lower+=FMath::Clamp(delta*.52f,-32.f,32.f);
            }
            const float visualDt=FMath::Min(.065f,u.poseAge);
            const float turnDelta=FMath::FindDeltaAngleDegrees(u.azimuth,lower);
            const float cap=FMath::Min(12.f,(layered?238.f:360.f)*visualDt);
            const float turnStep=FMath::Clamp(turnDelta*(1.f-FMath::Exp(-16.f*visualDt)),-cap,cap);
            u.azimuth=first?to:FRotator::NormalizeAxis(u.azimuth+turnStep);
            const float twist=layered?FMath::Clamp(FMath::FindDeltaAngleDegrees(u.azimuth,to),-43.f,43.f):0.f;
            u.facingOffset=FMath::Lerp(u.facingOffset,twist,1.f-FMath::Exp(-13.f*visualDt));
            bool work=m.spike.User==i||(first&&m.spikeOut);
            const float h=first?FMath::FInterpTo(float(u.Pos.Z),float(pt.Z),u.poseAge,15.f):
                float(u.Pos.Z)+FMath::Clamp((float(pt.Z)-float(u.Pos.Z))*(1.f-FMath::Exp(-15.f*visualDt)),-8.f,8.f);
            Pose(u,c,first?&data:nullptr,c.p,h,u.azimuth,FMath::Min(.3f,u.poseAge),false,!work&&showBody,work);
            u.seen=true;u.poseAge=0;++Updates;
        }
        u.flash=FMath::Max(0.f,u.flash-dt);
        if(c.shots!=u.shots){
            u.shots=c.shots;u.flash=.07f;
            Play(static_cast<Sound>(c.kind()),first?.68f:.35f,first?nullptr:&pt);
            if(u.Spark&&(first||(detail>=2&&range<810)))u.Spark->Activate(true);
        }
        if(c.hit>0&&u.impact<=0)Play(Impact,first?.5f:.19f,first?nullptr:&pt);
        u.impact=c.hit;
        bool firing=u.flash>0&&c.alive()&&c.held;
        if(u.Flash)u.Flash->SetVisibility(firing&&!(u.hasWalkArt&&u.Spark&&first));
        Shots[i]->SetVisibility(firing&&(!hidden||first));
        if(firing&&u.Flash){
            FVector end=Point(c.traceEnd,112);
            Connect(Shots[i],u.Flash->GetComponentLocation(),end,.43f);
        }
        if(c.vel.len()>75&&c.alive()){
            u.step-=dt;
            if(u.step<=0){u.step=c.vel.len()>220?.31f:.49f;Play(Step,first?.32f:.13f,first?nullptr:&pt);}
        }
    }
    bool now=m.spike.Active(),loose=m.spike.State==Beacon::Loose;
    bool hand=m.spike.User>=0||(m.spikeOut&&m.crew[0].alive());
    Device->SetVisibility(hand||now||loose,true);
    if(hand&&!now){
        int k=m.spike.User>=0?m.spike.User:0;
        auto& u=Units[k];Device->SetWorldLocationAndRotation(u.Snap[k==0&&data.lefty?0:1]+FVector(0,0,4),FRotator(-10,u.azimuth,4));
    }else if(now||loose){
        Device->SetWorldLocationAndRotation(Point(m.spike.Position,13),FRotator(0,AmbientClock*50,0));
    }
    if(now){
        float pulse=FMath::Clamp(m.spike.Ttl*.041f,.17f,1.05f);
        nextPing-=dt;
        if(nextPing<=0){nextPing=pulse;Play(Pulse,.38f);}
        double s=.04+.06*nextPing/pulse;
        RelayLight->SetWorldScale3D(FVector(s));
    }
    if(m.phase==Phase::Debrief&&m.reason==Finish::Pulse&&m.turnTime<1.3f){
        PulseWave->SetVisibility(true);
        PulseWave->SetWorldLocation(Point(m.spike.Position,6));
        double k=FMath::Max(1.f,m.turnTime*34.f);PulseWave->SetWorldScale3D(FVector(k,k,.025));
    }else PulseWave->SetVisibility(false);
    const auto& me=m.crew[0];
    bool toy=m.phase==Phase::Market&&showBody&&!m.pilot;
    CubeToy->SetVisibility(toy,true);
    if(toy){
        if(data.object)ToyPos=(data.lefty?data.Right:data.Left).GetLocation();
        CubeToy->SetWorldLocationAndRotation(ToyPos,FRotator(0,AmbientClock*42,0));
    }
    bool reticle=data.XR&&data.tracked&&me.alive()&&(m.phase==Phase::Live||m.phase==Phase::Market)
        &&!m.spikeOut&&m.spike.User!=0&&me.held&&me.reload<=0&&!m.pilot&&showBody&&!m.frozen;
    if(reticle){
        const auto q=data.AimRotation();
        const FVector pos=(data.lefty?data.Left:data.Right).GetLocation()+q.GetUpVector()*7.;
        const FVector ray=q.GetForwardVector();
        const float flat=float(ray.Size2D());
        reticle=flat>.09f;
        if(reticle){
            V d{float(ray.X)/flat,float(ray.Y)/flat};
            const float depth=m.map.Trace({float(pos.X),float(pos.Y),me.p.z},d,float(pos.Z),float(ray.Z)/flat,165.f*flat)/flat;
            const float range=FMath::Min(160.f,depth-2.f);
            reticle=range>12.f;
            if(reticle){
                const FVector center=pos+ray*range;
                const auto face=FRotationMatrix::MakeFromX(head-center).ToQuat();
                const double span=FMath::Clamp((center-head).Size()*.014,1.,4.);
                for(int i=0;i<2;i++){
                    AimMarker[i]->SetWorldLocationAndRotation(center,face);
                    AimMarker[i]->SetWorldScale3D(FVector(.08,i?.15:1.,i?1.:.15)*(span*.01));
                }
            }
        }
    }
    for(auto* bar:AimMarker)bar->SetVisibility(reticle);
}
} // namespace FLArt

