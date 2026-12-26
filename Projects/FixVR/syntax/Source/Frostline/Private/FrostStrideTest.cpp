#include "FrostSurface.h"
#if WITH_EDITOR
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "HAL/IConsoleManager.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "UObject/Package.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"

// A fixed-rate CMC run is separate from the game model, VR input and pose rendering.
namespace {
using Frost::V;
// Explicit opt-in calibration of native character movement. Defaults preserve
// the prior one-tick baseline, collision shape and acceptance thresholds.
TAutoConsoleVariable<int32> GStrideSubsteps(TEXT("Frost.StrideSubsteps"),1,TEXT("Native CMC ticks per 60Hz input frame; 1, 2, or 4."),ECVF_Default);
TAutoConsoleVariable<int32> GStrideFlatBase(TEXT("Frost.StrideFlatBase"),0,TEXT("Floor calibration: 0 rounded, 1 flat, 2 adaptive measured support."),ECVF_Default);
TAutoConsoleVariable<int32> GStrideRampSpeed(TEXT("Frost.StrideRampSpeed"),0,TEXT("Keep total speed rather than horizontal speed on ramps when enabled."),ECVF_Default);
void RunFrostStride(UWorld* World){
    if(!World||World->GetOutermost()->GetName()!=TEXT("/Game/NextPass/Icebox/L_Icebox_Staged"))return;
    FString Why;
    FLNext::FIceSurface Map;
    FLNext::FStageGraph Source;
    if(!Map.Load(World,Why)||!Source.Load(Map.File(),Why)){
        UE_LOG(LogTemp,Error,TEXT("FL_STRIDE load failed %s"),*Why);return;
    }
    TArray<V> Seeds;
    for(int32 Slot=0;Slot<10;++Slot)Seeds.Add(Map.Spawn(Slot<5,Slot%5));
    for(const auto& Pair:Source.Recovery)if(Source.Nodes.IsValidIndex(Pair.Value)){
        const auto Center=Source.Nodes[Pair.Value].Center;
        Seeds.Add(V{float(Center.X),float(Center.Y),float(Center.Z)});
    }
    FActorSpawnParameters Params;
    Params.ObjectFlags|=RF_Transient;
    Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::DontSpawnIfColliding;
    ACharacter* Actor=World->SpawnActor<ACharacter>(FVector(0.,0.,3200.),FRotator::ZeroRotator,Params);
    if(!Actor){UE_LOG(LogTemp,Error,TEXT("FL_STRIDE transient character unavailable"));return;}
    auto* Capsule=Actor->GetCapsuleComponent();
    auto* CMC=Actor->GetCharacterMovement();
    Capsule->SetCapsuleSize(35.f,87.f,true);
    Capsule->SetCollisionProfileName(TEXT("Pawn"));
    // UMovementComponent::OnRegister skips automatic binding in an editor-only world.
    // Register just the transient character's capsule, never alter global World flags.
    const bool InitiallyBound=CMC->HasValidData();
    CMC->SetUpdatedComponent(Capsule);
    CMC->Activate(true);
    if(!CMC->HasValidData()||CMC->UpdatedComponent.Get()!=Capsule||CMC->GetCharacterOwner()!=Actor){
        World->DestroyActor(Actor);UE_LOG(LogTemp,Error,TEXT("FL_STRIDE character binding failed"));return;
    }
    CMC->bRunPhysicsWithNoController=true;
    CMC->bAlwaysCheckFloor=true;
    CMC->MaxStepHeight=22.f;
    CMC->MaxWalkSpeed=325.f;
    CMC->SetWalkableFloorAngle(44.f);
    const int32 Substeps=FMath::Clamp(GStrideSubsteps.GetValueOnGameThread(),1,4);
    const int32 FloorMode=FMath::Clamp(GStrideFlatBase.GetValueOnGameThread(),0,2);
    const bool FlatBase=FloorMode==1;
    const bool AdaptiveFloor=FloorMode==2;
    const bool RampSpeed=GStrideRampSpeed.GetValueOnGameThread()!=0;
    CMC->bUseFlatBaseForFloorChecks=FlatBase;
    CMC->bMaintainHorizontalGroundVelocity=!RampSpeed;
    CMC->MaxSimulationTimeStep=1.f/(60.f*Substeps);
    CMC->MaxSimulationIterations=8;
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(FrostBodyAudit),false,Actor);
    const FCollisionShape Shape=FCollisionShape::MakeCapsule(35.f,87.f);
    const FName Profile(TEXT("Pawn"));
    const FString Dir=FPaths::ProjectSavedDir()/TEXT("Frostline/Pass4");
    auto Summary=MakeShared<FJsonObject>();
    TArray<TSharedPtr<FJsonValue>> Reports;
    int32 Reached=0,Frames=0,Contacts=0,Grounded=0;
    int64 MicroTicks=0,MicroOverlaps=0;
    int64 AdaptiveQueries=0,AdaptiveRounded=0,AdaptiveFlat=0,AdaptiveSwitches=0,AdaptiveNeither=0;
    TArray<TSharedPtr<FJsonValue>> ContactSamples;
    FString Csv=TEXT("start,site,frame,x,y,z,speed,floor,mode,overlap,region,target_x,target_y\n");
    constexpr float Dt=1.f/60.f;
    constexpr double Offset=89.15;
    bool bCapsule=Capsule->IsCollisionEnabled()&&Capsule->GetScaledCapsuleRadius()==35.f&&Capsule->GetScaledCapsuleHalfHeight()==87.f;
    auto Overlap=[&](const FVector& At){return World->OverlapBlockingTestByProfile(At,FQuat::Identity,Profile,Shape,Query);};
    // Both candidates are native engine floor queries with the same unchanged
    // body, step limit and walkable angle. A short look-ahead avoids selecting
    // a flat box floor probe that loses support at a seam. Never change actor
    // position or movement mode in this selector.
    auto SelectFloor=[&](const V& Axis){
        const FVector At=Actor->GetActorLocation();
        const bool Previous=CMC->bUseFlatBaseForFloorChecks;
        auto QueryFloor=[&](bool Flat,const FVector& Location){
            CMC->bUseFlatBaseForFloorChecks=Flat;
            FFindFloorResult Result;
            CMC->FindFloor(Location,Result,false);
            ++AdaptiveQueries;
            return Result;
        };
        auto Valid=[](const FFindFloorResult& F){
            return F.IsWalkableFloor()&&!F.HitResult.bStartPenetrating&&
                FMath::IsFinite(F.GetDistanceToFloor())&&F.GetDistanceToFloor()>=-22.f&&F.GetDistanceToFloor()<=24.41f;
        };
        const auto Rounded=QueryFloor(false,At);
        const auto Flat=QueryFloor(true,At);
        bool UseFlat=Valid(Flat);
        const FVector Direction=FVector(Axis.x,Axis.y,0).GetSafeNormal();
        // Predict only the local floor plane, not the destination or a new path.
        if(UseFlat&&!Direction.IsNearlyZero()){
            const FVector Normal=Flat.HitResult.ImpactNormal;
            for(const double Look:{6.,12.}){
                const FVector Delta=Direction*Look;
                const double Rise=FMath::Clamp(-(Normal.X*Delta.X+Normal.Y*Delta.Y)/FMath::Max(.72,Normal.Z),-22.,22.);
                const auto Ahead=QueryFloor(true,At+Delta+FVector(0,0,Rise+3.));
                if(!Valid(Ahead)){UseFlat=false;break;}
            }
        }
        // If only one native current probe is walkable, choose it. If neither
        // is walkable, retain the engine's real failure instead of inventing support.
        if(!UseFlat&&!Valid(Rounded)&&Valid(Flat))UseFlat=true;
        const auto& Chosen=UseFlat?Flat:Rounded;
        CMC->bUseFlatBaseForFloorChecks=UseFlat;
        if(UseFlat)++AdaptiveFlat;else ++AdaptiveRounded;
        if(!Valid(Chosen))++AdaptiveNeither;
        if(Previous!=UseFlat)++AdaptiveSwitches;
        if(Valid(Chosen)&&(Previous!=UseFlat||!CMC->CurrentFloor.IsWalkableFloor())){
            CMC->CurrentFloor=Chosen;
        }
        CMC->bForceNextFloorCheck=true;
    };
    for(int32 Slot=0;Slot<Seeds.Num()&&bCapsule;++Slot)for(int32 Site=0;Site<2;++Site){
        const V Seed=Seeds[Slot],Goal=Map.SitePoint(Site);
        const FVector Start(Seed.x,Seed.y,Seed.z+90.f);
        CMC->StopMovementImmediately();
        CMC->SetMovementMode(MOVE_None);
        CMC->bUseFlatBaseForFloorChecks=FlatBase;
        CMC->bForceNextFloorCheck=true;
        const bool Placed=!Overlap(Start)&&Actor->SetActorLocation(Start,false,nullptr,ETeleportType::TeleportPhysics);
        CMC->SetMovementMode(MOVE_Walking);
        V Position=Seed,Target=Seed,Anchor=Seed;
        int32 Ticks=0,Blocked=0,NoGround=0,MaxAir=0,Air=0,Outside=0;
        float Step=0.f,Speed=0.f;
        bool Arrived=false;
        if(Placed)for(;Ticks<4200;++Ticks){
            if(Frost::dist(Position,Goal)<=55&&FMath::Abs(Position.z-Goal.z)<55){Arrived=true;break;}
            if(Ticks%10==0||Frost::dist(Position,Target)<20)Target=Map.Waypoint(Position,Goal);
            const V Axis=(Target-Position).norm();
            bool MicroTouch=false,MicroGround=true,MicroOutside=false;
            for(int32 Micro=0;Micro<Substeps;++Micro){
                if(AdaptiveFloor)SelectFloor(Axis);
                Actor->AddMovementInput(FVector(Axis.x,Axis.y,0),1.f,true);
                CMC->TickComponent(Dt/float(Substeps),LEVELTICK_All,&CMC->PrimaryComponentTick);
                const FVector Actual=Actor->GetActorLocation();
                ++MicroTicks;
                const bool Over=Overlap(Actual);
                MicroTouch|=Over;
                MicroGround&=CMC->IsMovingOnGround()&&CMC->CurrentFloor.IsWalkableFloor();
                MicroOutside|=Map.Region(V{float(Actual.X),float(Actual.Y),float(Actual.Z-Offset)})<0;
                if(Over){
                    ++MicroOverlaps;
                    if(ContactSamples.Num()<120){
                        auto Detail=MakeShared<FJsonObject>();
                        Detail->SetNumberField(TEXT("start"),Slot);
                        Detail->SetNumberField(TEXT("site"),Site);
                        Detail->SetNumberField(TEXT("frame"),Ticks);
                        Detail->SetNumberField(TEXT("microstep"),Micro);
                        Detail->SetNumberField(TEXT("x"),Actual.X);
                        Detail->SetNumberField(TEXT("y"),Actual.Y);
                        Detail->SetNumberField(TEXT("z"),Actual.Z);
                        Detail->SetNumberField(TEXT("floor_dist"),CMC->CurrentFloor.FloorDist);
                        Detail->SetNumberField(TEXT("line_dist"),CMC->CurrentFloor.LineDist);
                        Detail->SetBoolField(TEXT("line_floor"),CMC->CurrentFloor.bLineTrace);
                        Detail->SetNumberField(TEXT("floor_normal_z"),CMC->CurrentFloor.HitResult.ImpactNormal.Z);
                        TArray<FHitResult> Hits;
                        World->SweepMultiByProfile(Hits,Actual,Actual+FVector(0,0,.01),
                            FQuat::Identity,Profile,Shape,Query);
                        TArray<TSharedPtr<FJsonValue>> Impact;
                        for(const FHitResult& Hit:Hits)if(Hit.bStartPenetrating||Hit.bBlockingHit){
                            auto Item=MakeShared<FJsonObject>();
                            Item->SetStringField(TEXT("actor"),GetNameSafe(Hit.GetActor()));
                            Item->SetBoolField(TEXT("initial"),Hit.bStartPenetrating);
                            Item->SetNumberField(TEXT("depth_cm"),Hit.PenetrationDepth);
                            Item->SetNumberField(TEXT("normal_z"),Hit.Normal.Z);
                            Item->SetNumberField(TEXT("impact_normal_z"),Hit.ImpactNormal.Z);
                            Impact.Add(MakeShared<FJsonValueObject>(Item));
                        }
                        Detail->SetArrayField(TEXT("hits"),Impact);
                        ContactSamples.Add(MakeShared<FJsonValueObject>(Detail));
                    }
                }
            }
            if(Slot==0&&Site==0&&Ticks==1){
                UE_LOG(LogTemp,Display,TEXT("FL_STRIDE_INIT bound=%d valid=%d input=%s velocity=%s mode=%d floor=%d"),InitiallyBound,CMC->HasValidData(),*Actor->GetLastMovementInputVector().ToString(),*CMC->Velocity.ToString(),int(CMC->MovementMode),CMC->CurrentFloor.IsWalkableFloor());
            }
            const auto Here=Actor->GetActorLocation();
            const float OldZ=Position.z;
            Position={float(Here.X),float(Here.Y),float(Here.Z-Offset)};
            Speed=FMath::Max(Speed,float(CMC->Velocity.Size2D()));
            Step=FMath::Max(Step,FMath::Abs(Position.z-OldZ));
            const bool Touch=MicroTouch||Overlap(Here);
            const bool Floor=MicroGround&&CMC->IsMovingOnGround()&&CMC->CurrentFloor.IsWalkableFloor();
            if(Floor){++Grounded;Air=0;}else{++NoGround;MaxAir=FMath::Max(MaxAir,++Air);}
            if(Touch)++Blocked;
            const int32 Region=Map.Region(Position);
            if(Region<0||MicroOutside)++Outside;
            if(Ticks%10==0||Touch)Csv+=FString::Printf(TEXT("%d,%d,%d,%.3f,%.3f,%.3f,%.2f,%d,%d,%d,%d,%.3f,%.3f\n"),
                Slot,Site,Ticks,Here.X,Here.Y,Here.Z,CMC->Velocity.Size2D(),Floor,int(CMC->MovementMode),Touch,Region,Target.x,Target.y);
            ++Frames;
            if(Ticks%120==119){
                if(Frost::dist(Position,Anchor)<8)break;
                Anchor=Position;
            }
            if(MaxAir>60||Blocked>5)break;
        }
        auto Item=MakeShared<FJsonObject>();
        Item->SetNumberField(TEXT("start"),Slot);Item->SetNumberField(TEXT("site"),Site);
        Item->SetNumberField(TEXT("start_region"),Map.Region(Seed));
        Item->SetBoolField(TEXT("placed"),Placed);Item->SetBoolField(TEXT("arrived"),Arrived);
        Item->SetNumberField(TEXT("frames"),Ticks);Item->SetNumberField(TEXT("peak_speed_cm_s"),Speed);
        Item->SetNumberField(TEXT("remaining_cm"),Frost::dist(Goal,Position));
        Item->SetNumberField(TEXT("cell"),Map.Region(Position));
        Item->SetNumberField(TEXT("overlaps"),Blocked);
        Item->SetNumberField(TEXT("off_grid_frames"),Outside);
        Item->SetNumberField(TEXT("off_ground_frames"),NoGround);
        Item->SetNumberField(TEXT("max_air_frames"),MaxAir);
        Item->SetNumberField(TEXT("max_vertical_step_cm"),Step);
        const bool Ok=Placed&&Arrived&&!Blocked&&!Outside&&MaxAir<=3&&Step<=22.1f&&Speed>0;
        Item->SetBoolField(TEXT("ok"),Ok);
        Reports.Add(MakeShared<FJsonValueObject>(Item));
        if(Ok)++Reached;
        Contacts+=Blocked;
    }
    const bool Bound=CMC->HasValidData();
    const bool Destroyed=World->DestroyActor(Actor);
    Summary->SetBoolField(TEXT("bound_before_explicit_registration"),InitiallyBound);
    Summary->SetBoolField(TEXT("bound_through_test"),Bound);
    Summary->SetArrayField(TEXT("routes"),Reports);
    Summary->SetNumberField(TEXT("frame_rate"),60);
    Summary->SetNumberField(TEXT("physics_substeps"),Substeps);
    Summary->SetNumberField(TEXT("physics_ticks"),double(MicroTicks));
    Summary->SetNumberField(TEXT("physics_overlap_ticks"),double(MicroOverlaps));
    Summary->SetBoolField(TEXT("flat_base"),FlatBase);
    Summary->SetNumberField(TEXT("floor_mode"),FloorMode);
    Summary->SetBoolField(TEXT("adaptive_floor"),AdaptiveFloor);
    Summary->SetNumberField(TEXT("adaptive_floor_queries"),double(AdaptiveQueries));
    Summary->SetNumberField(TEXT("adaptive_rounded_ticks"),double(AdaptiveRounded));
    Summary->SetNumberField(TEXT("adaptive_flat_ticks"),double(AdaptiveFlat));
    Summary->SetNumberField(TEXT("adaptive_switches"),double(AdaptiveSwitches));
    Summary->SetNumberField(TEXT("adaptive_neither_walkable"),double(AdaptiveNeither));
    Summary->SetBoolField(TEXT("maintain_ramp_speed"),RampSpeed);
    Summary->SetArrayField(TEXT("contact_samples"),ContactSamples);
    Summary->SetNumberField(TEXT("frames"),Frames);
    Summary->SetNumberField(TEXT("grounded"),Grounded);
    Summary->SetNumberField(TEXT("overlap_frames"),Contacts);
    Summary->SetNumberField(TEXT("passed_routes"),Reached);
    Summary->SetNumberField(TEXT("expected_routes"),Seeds.Num()*2);
    Summary->SetBoolField(TEXT("capsule_35_87"),bCapsule);
    Summary->SetBoolField(TEXT("transient_destroyed"),Destroyed);
    Summary->SetBoolField(TEXT("passed"),bCapsule&&Destroyed&&Reached==Seeds.Num()*2&&MicroOverlaps==0);
    FString Text;
    auto Writer=TJsonWriterFactory<>::Create(&Text);
    FJsonSerializer::Serialize(Summary,Writer);
    FFileHelper::SaveStringToFile(Text,*(Dir/TEXT("Stride.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    FFileHelper::SaveStringToFile(Csv,*(Dir/TEXT("Stride.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    UE_LOG(LogTemp,Display,TEXT("FL_STRIDE reached=%d/%d frames=%d overlaps=%d"),Reached,Seeds.Num()*2,Frames,Contacts);
}
FAutoConsoleCommandWithWorld GFrostStride(TEXT("Frost.TestStride"),TEXT("Run the editor transient character movement test."),FConsoleCommandWithWorldDelegate::CreateStatic(&RunFrostStride));
}
#endif

