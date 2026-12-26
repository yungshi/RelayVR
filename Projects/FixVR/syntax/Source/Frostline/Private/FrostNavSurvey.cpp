#include "FrostAngleProxy.h"
#if WITH_EDITOR
#include "AI/NavigationSystemBase.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "NavMesh/RecastNavMesh.h"
#include "NavigationSystem.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "UObject/Package.h"
#include "Engine/StaticMesh.h"
#include "PhysicsEngine/BodySetup.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonWriter.h"
#include "Policies/CondensedJsonPrintPolicy.h"

namespace {
using FNavWriter=TJsonWriter<TCHAR,TCondensedJsonPrintPolicy<TCHAR>>;
void WriteNavPoint(FNavWriter& Writer,FVector P){
    Writer.WriteArrayStart();
    Writer.WriteValue(P.X);Writer.WriteValue(P.Y);Writer.WriteValue(P.Z);
    Writer.WriteArrayEnd();
}
void SurveyFrostStage(UWorld* World){
    if(!World||!World->GetOutermost()->GetName().StartsWith(TEXT("/Game/NextPass/Icebox/L_Icebox_Staged"))){
        UE_LOG(LogTemp,Error,TEXT("FL_SURVEY refused outside the staging level"));return;
    }
    auto* NS=FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
    if(!NS){
        FNavigationSystem::AddNavigationSystemToWorld(*World,FNavigationSystemRunMode::EditorMode);
        NS=FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
    }
    if(!NS){UE_LOG(LogTemp,Error,TEXT("FL_SURVEY no nav system"));return;}
    int32 volumes=0,physical=0,sourceTriMeshes=0,cookedTriMeshes=0,physicsStates=0,navAssets=0;
    FBox SurveyBounds(ForceInit);
    for(TActorIterator<ANavMeshBoundsVolume> It(World);It;++It){
        NS->OnNavigationBoundsUpdated(*It);++volumes;
        FVector Origin,Extent;
        It->GetActorBounds(false,Origin,Extent);
        SurveyBounds+=FBox(Origin-Extent,Origin+Extent);
    }
    for(TActorIterator<AStaticMeshActor> It(World);It;++It){
        auto* C=It->GetStaticMeshComponent();
        if(C&&C->IsCollisionEnabled()&&C->CanEverAffectNavigation()){
            ++physical;
            if(C->IsPhysicsStateCreated())++physicsStates;
            if(UStaticMesh* SM=C->GetStaticMesh().Get()){
                if(SM->ContainsPhysicsTriMeshData(true))++sourceTriMeshes;
                if(SM->GetNavCollision())++navAssets;
                if(auto* Body=SM->GetBodySetup()){
                    if(Body->TriMeshGeometries.Num()>0)++cookedTriMeshes;
                }
            }
            FNavigationSystem::UpdateComponentData(*C);
        }
    }
    UE_LOG(LogTemp,Display,TEXT("FL_SURVEY physical=%d bounds=%d building"),physical,volumes);
    NS->Build();
    auto* Mesh=Cast<ARecastNavMesh>(NS->GetDefaultNavDataInstance(FNavigationSystem::DontCreate));
    if(!Mesh){UE_LOG(LogTemp,Error,TEXT("FL_SURVEY Recast is missing"));return;}
    // UE 5.7 tile counts do not guarantee a dense index range.
    // Enumerate the real Detour tile references after generation has finished.
    Mesh->EnsureBuildCompletion();
    TArray<FNavTileRef> TileRefs;
    Mesh->GetAllNavMeshTiles(TileRefs);
    int32 ReadableTiles=0;
    TArray<NavNodeRef> Refs;
    TMap<NavNodeRef,int32> Index;
    for(const FNavTileRef Tile:TileRefs){
        TArray<FNavPoly> Polys;
        if(!Mesh->GetPolysInTile(Tile,Polys))continue;
        if(!Polys.IsEmpty())++ReadableTiles;
        for(const auto& Poly:Polys){
            if(Poly.Ref==0||Index.Contains(Poly.Ref))continue;
            TArray<FVector> Verts;
            if(!Mesh->GetPolyVerts(Poly.Ref,Verts)||Verts.Num()<3)continue;
            Index.Add(Poly.Ref,Refs.Num());Refs.Add(Poly.Ref);
        }
    }
    FString Text;
    const TSharedRef<FNavWriter> Writer=TJsonWriterFactory<TCHAR,TCondensedJsonPrintPolicy<TCHAR>>::Create(&Text);
    auto& W=Writer.Get();
    W.WriteObjectStart();
    W.WriteValue(TEXT("map"),World->GetOutermost()->GetName());
    W.WriteValue(TEXT("status"),TEXT("SURVEY"));
    W.WriteValue(TEXT("physical_meshes"),physical);
    W.WriteValue(TEXT("volumes"),volumes);
    W.WriteValue(TEXT("tiles"),Mesh->GetNavMeshTilesCount());
    W.WriteValue(TEXT("tile_refs"),TileRefs.Num());
    W.WriteValue(TEXT("readable_tiles"),ReadableTiles);
    W.WriteValue(TEXT("source_triangle_meshes"),sourceTriMeshes);
    W.WriteValue(TEXT("created_triangle_meshes"),cookedTriMeshes);
    W.WriteValue(TEXT("physics_states"),physicsStates);
    W.WriteValue(TEXT("nav_asset_count"),navAssets);
    // A bounded set of independent vertical scene queries checks physical
    // geometry even if the navigation tile enumeration returns no regions.
    int32 ProbeHits=0,ProbeCount=0,NavProjections=0;
    if(SurveyBounds.IsValid){
        const FVector Span=SurveyBounds.GetSize();
        FCollisionQueryParams ProbeParams(SCENE_QUERY_STAT(FrostFloorProbe),true);
        for(int32 X=0;X<5;++X)for(int32 Y=0;Y<5;++Y){
            const FVector Start(SurveyBounds.Min.X+(X+.5)*Span.X/5.,
                SurveyBounds.Min.Y+(Y+.5)*Span.Y/5.,SurveyBounds.Max.Z+100.);
            const FVector End(Start.X,Start.Y,SurveyBounds.Min.Z-100.);
            FHitResult Hit;
            ++ProbeCount;
            if(World->LineTraceSingleByChannel(Hit,Start,End,ECC_Visibility,ProbeParams)){
                ++ProbeHits;
                FNavLocation Projected;
                if(Mesh->ProjectPoint(Hit.ImpactPoint,Projected,FVector(50,50,100)))++NavProjections;
            }
        }
    }
    W.WriteValue(TEXT("independent_floor_queries"),ProbeCount);
    W.WriteValue(TEXT("independent_floor_hits"),ProbeHits);
    W.WriteValue(TEXT("independent_nav_projections"),NavProjections);
    UE_LOG(LogTemp,Display,TEXT("FL_SURVEY_DIAG refs=%d readable=%d sourceTri=%d cookedTri=%d states=%d navAssets=%d floor=%d/%d nav=%d"),TileRefs.Num(),ReadableTiles,sourceTriMeshes,cookedTriMeshes,physicsStates,navAssets,ProbeHits,ProbeCount,NavProjections);
    W.WriteArrayStart(TEXT("regions"));
    int32 Hits=0,LinkCount=0;
    FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(FrostSurvey),true);
    for(int32 I=0;I<Refs.Num();++I){
        FVector Center=FVector::ZeroVector;
        Mesh->GetPolyCenter(Refs[I],Center);
        FNavLocation Exact;
        if(Mesh->ProjectPoint(Center,Exact,FVector(2,2,45))&&Exact.NodeRef==Refs[I])Center=Exact.Location;
        W.WriteObjectStart();
        W.WriteValue(TEXT("id"),I);
        W.WriteValue(TEXT("gazeProxy"),false);
        W.WriteIdentifierPrefix(TEXT("center_cm"));WriteNavPoint(W,Center);
        FHitResult Hit;
        const bool bHit=World->LineTraceSingleByChannel(Hit,Center+FVector(0,0,45),Center-FVector(0,0,75),ECC_Visibility,TraceParams);
        W.WriteValue(TEXT("floor"),bHit);
        if(bHit){++Hits;W.WriteValue(TEXT("physical_z"),Hit.ImpactPoint.Z);}
        TArray<FVector> Verts;
        Mesh->GetPolyVerts(Refs[I],Verts);
        W.WriteArrayStart(TEXT("vertices"));for(const auto& V:Verts)WriteNavPoint(W,V);W.WriteArrayEnd();
        W.WriteObjectEnd();
    }
    W.WriteArrayEnd();W.WriteValue(TEXT("down_hits"),Hits);
    W.WriteArrayStart(TEXT("edges"));
    for(int32 I=0;I<Refs.Num();++I){
        TArray<NavNodeRef> Adjacent;
        Mesh->GetPolyNeighbors(Refs[I],Adjacent);
        for(auto Ref:Adjacent){
            const int32* Next=Index.Find(Ref);if(!Next||*Next==I)continue;
            W.WriteArrayStart();W.WriteValue(I);W.WriteValue(*Next);W.WriteArrayEnd();++LinkCount;
        }
    }
    W.WriteArrayEnd();
    W.WriteArrayStart(TEXT("wall_proxies"));
    int32 Proxies=0;
    for(TActorIterator<AFrostAngleProxy> It(World);It;++It){
        auto* Box=It->Boundary.Get();if(!Box||!It->bGenerateCandidates)continue;
        W.WriteObjectStart();
        W.WriteValue(TEXT("name"),It->GetActorLabel());
        W.WriteValue(TEXT("collision"),Box->IsCollisionEnabled()||Box->CanEverAffectNavigation());
        W.WriteIdentifierPrefix(TEXT("center_cm"));WriteNavPoint(W,Box->GetComponentLocation());
        W.WriteIdentifierPrefix(TEXT("extent_cm"));WriteNavPoint(W,Box->GetScaledBoxExtent());
        W.WriteValue(TEXT("yaw"),Box->GetComponentRotation().Yaw);
        W.WriteObjectEnd();++Proxies;
    }
    W.WriteArrayEnd();W.WriteObjectEnd();W.Close();
    const FString Path=FPaths::ProjectSavedDir()/TEXT("NextPassAudit/NavSurvey.json");
    const bool bWrote=FFileHelper::SaveStringToFile(Text,*Path,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    UE_LOG(LogTemp,Display,TEXT("FL_SURVEY saved=%d regions=%d links=%d floorHits=%d proxies=%d"),bWrote,Refs.Num(),LinkCount,Hits,Proxies);
}
FAutoConsoleCommandWithWorld GFrostNavSurvey(TEXT("Frost.SurveyStage"),TEXT("Build Recast and capture physical staging data."),
    FConsoleCommandWithWorldDelegate::CreateStatic(&SurveyFrostStage));
}
#endif
