#include "FrostSurface.h"
#include "FrostAngleProxy.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "Misc/Paths.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "AI/Planner.h"

namespace FLNext {
namespace {
inline Frost::V Position(FVector P){return {float(P.X),float(P.Y),float(P.Z)};}
inline FVector Position(Frost::V P){return FVector(P.x,P.y,P.z);}
}
FString FIceSurface::File(){return FPaths::ProjectContentDir()/TEXT("Frostline/Nav/IceboxGraph.json");}
bool FIceSurface::Load(UWorld* World,FString& Error){
    Scene=nullptr;
    FStageGraph Data;
    if(!IsValid(World)||!Data.Load(File(),Error))return false;
    if(Data.Map!=TEXT("/Game/NextPass/Icebox/L_Icebox_Staged")||Data.Spawns.Num()!=10||Data.Goals.Num()!=2){
        Error=TEXT("Map or team positions missing from the navigation cache");return false;
    }
    Grid.polys.clear();Grid.polys.reserve(Data.Nodes.Num());
    Travel.nodes.clear();Travel.nodes.reserve(Data.Nodes.Num());
    for(const auto& Node:Data.Nodes){
        Frost::WalkPolygon P;
        P.center=Position(Node.Center);
        for(int32 I=0;I<Node.Corners.Num();++I){
            auto Corner=Position(Node.Corners[I]);Corner.z=Node.PhysicalZ[I];P.corners.push_back(Corner);
        }
        P.support.reserve(Node.Support.Num());
        for(float Value:Node.Support)P.support.push_back(Value);
        for(auto N:Node.Links)P.links.push_back(N);
        Travel.nodes.push_back({{P.center.x,P.center.y,P.center.z},P.links,false});
        Grid.polys.push_back(std::move(P));
    }
    if(!Grid.Index()||!Travel.validate()){Error=TEXT("Invalid navigation cache topology");return false;}
    for(int I=0;I<10;++I){
        Starts[I]=Position(Data.Spawns[I]);
        if(!Free(Starts[I],36)){Error=FString::Printf(TEXT("Invalid spawn %d"),I);return false;}
    }
    for(int I=0;I<2;++I){
        Goals[I]=Position(Data.Goals[I]);
        if(!Free(Goals[I],36)){Error=FString::Printf(TEXT("Invalid site %d"),I);return false;}
    }
    Corners.Reset();
    for(TActorIterator<AFrostAngleProxy> It(World);It;++It)It->AppendCandidates(Corners);
    if(Corners.IsEmpty()){Error=TEXT("No active AI_AngleProxy boundaries");return false;}
    Scene=World;
    UE_LOG(LogTemp,Display,TEXT("FL_SURFACE loaded revision=%s cells=%d proxyCorners=%d"),*Data.Revision,RegionCount(),ProxyPoints());
    return true;
}
void FIceSurface::BuildGraph(FrostV2::Graph& Out)const{
    Out=Travel;
    for(auto& Point:Corners)Out.nodes.push_back({{float(Point.X),float(Point.Y),float(Point.Z)},{},true});
}
bool FIceSurface::Free(V p,float pad)const{
    const int n=Region(p);if(n<0)return false;
    const V d=Grid.Nearest(n,p)-p;
    return std::abs(d.z)<46.f&&d.len()<(pad>0?3.f:44.f);
}
namespace {
constexpr float BodyRadius=35.f,BodyHalfHeight=87.f,FloorSkin=3.f,MaxStep=22.f;
const FName BodyProfile(TEXT("Pawn"));
const FCollisionShape BodyCapsule=FCollisionShape::MakeCapsule(BodyRadius,BodyHalfHeight);
}
bool FIceSurface::Ground(V at,float baseZ,float& z)const{
    if(!Scene)return false;
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(FrostSupport),false);
    const FVector Base(at.x,at.y,baseZ+BodyHalfHeight);
    FHitResult Floor;
    const auto Down=[&](float lift){
        return Scene->SweepSingleByProfile(Floor,Base+FVector(0,0,lift),Base-FVector(0,0,26),
            FQuat::Identity,BodyProfile,BodyCapsule,Query)&&!Floor.bStartPenetrating&&Floor.ImpactNormal.Z>=.7193398;
    };
    if(!Down(25.f)&&!Down(10.f))return false;
    z=float(Floor.Location.Z)-BodyHalfHeight;
    if(FMath::Abs(z-baseZ)>MaxStep+.01f)return false;
    // The capsule can balance over an edge where there is no floor under the body.
    FHitResult Center;
    const FVector Foot(at.x,at.y,z);
    if(!Scene->LineTraceSingleByProfile(Center,Foot+FVector(0,0,27),Foot-FVector(0,0,26),BodyProfile,Query)||
        Center.bStartPenetrating||FMath::Abs(Center.ImpactPoint.Z-z)>24.)return false;
    if(Center.ImpactNormal.Z>=.7193398)return true;
    // A thin bevel can make the center trace report a riser even when the full
    // capsule is resting on a walkable tread. Require opposed supporting contacts.
    auto Tread=[&](FVector Offset){
        FHitResult Hit;
        return Scene->LineTraceSingleByProfile(Hit,Foot+Offset+FVector(0,0,27),Foot+Offset-FVector(0,0,26),BodyProfile,Query)&&
            !Hit.bStartPenetrating&&Hit.ImpactNormal.Z>=.7193398&&FMath::Abs(Hit.ImpactPoint.Z-z)<=24.;
    };
    return (Tread(FVector(0.,-11.,0.))&&Tread(FVector(0.,11.,0.)))||
           (Tread(FVector(-11.,0.,0.))&&Tread(FVector(11.,0.,0.)));
}
bool FIceSurface::CheckBody(V at,float& heightError)const{
    float Z=0;
    if(!Ground(at,at.z,Z))return false;
    heightError=FMath::Abs(Z-at.z);
    const FVector Start(at.x,at.y,at.z+BodyHalfHeight+FloorSkin);
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(FrostStand),false);
    return heightError<=2.f&&!Scene->SweepTestByProfile(Start,Start+FVector(0,0,1),FQuat::Identity,BodyProfile,BodyCapsule,Query);
}
bool FIceSurface::StepBody(V from,V& next)const{
    float Z=0;
    if(!Ground(next,from.z,Z))return false;
    next.z=Z;
    // A valid capsule support hit can still lie outside the filtered game
    // graph after replacing interpolated elevation with measured elevation.
    // Reject that candidate before any movement is committed; existing
    // SlideChecked tangential fallback remains available.
    if(!Free(next,BodyRadius))return false;
    const FVector A=Position(from)+FVector(0,0,BodyHalfHeight+FloorSkin);
    const FVector B=Position(next)+FVector(0,0,BodyHalfHeight+FloorSkin);
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(FrostWalk),false);
    const auto Clear=[&](FVector P,FVector Q){
        return !Scene->SweepTestByProfile(P,Q,FQuat::Identity,BodyProfile,BodyCapsule,Query);
    };
    if(Clear(A,B))return true;
    const double High=FMath::Min(A.Z,B.Z)+MaxStep;
    const FVector Up(A.X,A.Y,High),Across(B.X,B.Y,High);
    return Clear(A,Up)&&Clear(Up,Across)&&Clear(Across,B);
}
Frost::V FIceSurface::Slide(V start,V delta)const{
    if(delta.len2()<1.e-7f)return start;
    // Normal locomotion fits in one sweep. The grid still checks each intermediate
    // adjacency. A single 17 cm move must not stop mid-step on a narrow riser.
    if(delta.len2()<=18.f*18.f){
        V next=Grid.Slide(start,delta);
        if((next-start).len2()<1.e-7f)return start;
        if(StepBody(start,next))return next;
        // Resolve oblique contacts inside the same corridor; never push across a wall.
        V axis=delta.norm();
        V tangent{-axis.y,axis.x};
        for(float side:{1.f,-1.f}){
            V shift=(axis*.70710678f+tangent*(side*.70710678f))*delta.len();
            next=Grid.Slide(start,shift);
            if((next-start).dot(axis)>delta.len()*.3f&&StepBody(start,next))return next;
        }
    }
    return Grid.SlideChecked(start,delta,[this](V from,V& next){return StepBody(from,next);});
}
bool FIceSurface::Sight(V a,V b,float eye,float center)const{
    if(!Scene)return false;
    const FVector A=Position(a)+FVector(0,0,eye),B=Position(b)+FVector(0,0,center);
    return !Scene->LineTraceTestByChannel(A,B,ECC_Visibility,FCollisionQueryParams(SCENE_QUERY_STAT(FrostView),true));
}
float FIceSurface::Trace(V p,V d,float z,float slope,float limit)const{
    if(!Scene)return 0;
    FVector start(p.x,p.y,z),end=start+FVector(d.x,d.y,slope)*double(limit);
    FHitResult hit;
    return Scene->LineTraceSingleByChannel(hit,start,end,ECC_Visibility,FCollisionQueryParams(SCENE_QUERY_STAT(FrostLevelRay),true))?limit*hit.Time:limit;
}
Frost::V FIceSurface::Waypoint(V from,V goal)const{
    if(Grid.Clear(from,goal))return goal;
    const int start=Region(from),end=Region(goal);
    if(start<0||end<0)return from;
    if(start==end)return Grid.Nearest(start,goal);
    const FrostV2::TeamBoard empty(0);
    const auto route=FrostV2::route(Travel,start,end,FrostV2::Style::Advance,empty,0,0);
    if(route.size()<2)return from;
    for(int step=std::min(5,int(route.size())-1);step>0;--step){
        const auto point=Grid.polys[route[step]].center;
        if(Grid.Clear(from,point))return point;
    }
    // Cross a tight portal via its common boundary instead of steering across a concave corner.
    auto& neighbor=Grid.polys[route[1]];
    V gate=Grid.Nearest(start,neighbor.center);
    V across=Grid.Nearest(route[1],gate);
    if(dist(gate,across)<4.f)return across+(neighbor.center-across)*.09f;
    return neighbor.center;
}
}
