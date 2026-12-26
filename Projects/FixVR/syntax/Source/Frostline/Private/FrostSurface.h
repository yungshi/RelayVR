#pragma once
#include "CoreMinimal.h"
#include "AI/WalkGrid.h"
#include "AI/DecisionCore.h"
#include "FrostStageBridge.h"
namespace FLNext {
class FIceSurface final : public Frost::LevelSurface {
    using V=Frost::V;
    UWorld* Scene=nullptr;
    Frost::WalkGrid Grid;
    V Starts[10]{},Goals[2]{};
    FrostV2::Graph Travel;
    TArray<FVector> Corners;
    bool Ground(V at,float baseZ,float& z)const;
    bool StepBody(V from,V& next)const;
public:
    bool Load(UWorld* World,FString& Error);
    V Spawn(bool attack,int seat)const override{return Starts[(attack?0:5)+seat];}
    float Heading(bool attack)const override{return attack?1.57079633f:-1.57079633f;}
    V SitePoint(int i)const override{return Goals[i];}
    bool Free(V p,float pad)const override;
    bool Sight(V from,V to,float eye,float center)const override;
    float Trace(V p,V d,float z,float slope,float limit)const override;
    V Slide(V start,V delta)const override;
    bool CheckBody(V at,float& heightError)const;
    V Waypoint(V from,V goal)const override;
    bool CanWalkStraight(V from,V goal)const override{return Grid.Clear(from,goal);}
    int Region(V p)const override{return Grid.Region(p);}
    void BuildGraph(FrostV2::Graph& Out)const override;
    int RegionCount()const{return int(Grid.polys.size());}
    int ProxyPoints()const{return Corners.Num();}
    const Frost::WalkGrid& Surface()const{return Grid;}
    static FString File();
};
}
