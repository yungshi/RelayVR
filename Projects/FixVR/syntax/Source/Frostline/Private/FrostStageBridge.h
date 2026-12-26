#pragma once
// Authored region metadata and optional cached walkable polygons.
#include "CoreMinimal.h"
class UWorld;
namespace FLNext {
struct FRegion {
    int32 Id=INDEX_NONE,SourceId=INDEX_NONE;
    FVector Center=FVector::ZeroVector;
    TArray<int32> Links;
    TArray<FVector> Corners;
    TArray<float> PhysicalZ,Support;
    bool bProxy=false;
};
struct FStageGraph {
    FString Map,Revision;
    TArray<FRegion> Nodes;
    TArray<FVector> Spawns,Goals;
    TMap<int32,int32> Recovery;
    void Reset(){Map.Reset();Revision.Reset();Nodes.Reset();Spawns.Reset();Goals.Reset();Recovery.Reset();}
    bool Load(const FString& Filename,FString& Error);
    bool ValidateNavigation(UWorld* World,TArray<FString>& Errors,int32 MaxNodes=1024) const;
    // Position in approved virtual game space, including floor height.
    int32 FindRegion(const FVector& Point,double MaxDistanceCm) const;
};
// Optional quality/diagnostic gate. Default off; no change to V1.
bool IsStageRequested();
bool IsDebugRequested();
void DrawRegions(UWorld* World,const FStageGraph& Graph,float Lifetime,int32 Limit=256);
}
