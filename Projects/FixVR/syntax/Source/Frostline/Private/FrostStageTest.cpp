#include "FrostSurface.h"
#if WITH_EDITOR
#include "RelayAI.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Engine/World.h"
#include "UObject/Package.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "NavigationSystem.h"
#include "NavigationPath.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"

namespace {
using namespace Frost;
static FVector WorldPoint(V p){return {p.x,p.y,p.z};}
void ValidateFrostStage(const TArray<FString>& Args,UWorld* World){
    if(!World||!World->GetOutermost()->GetName().StartsWith(TEXT("/Game/NextPass/Icebox/L_Icebox_Staged"))){
        UE_LOG(LogTemp,Error,TEXT("FL_VALIDATION expected the Icebox staging world"));return;
    }
    const int32 Count=Args.IsEmpty()?2:FMath::Clamp(FCString::Atoi(*Args[0]),1,100);
    const bool UseV2=Args.Num()<2||Args[1]!=TEXT("1");
    const bool Regulation=Args.Num()>2&&Args[2]==TEXT("league");
    int RosterChecks=0,ScoredGames=0,SideChecks=0;
    TArray<TSharedPtr<FJsonValue>> Results;
    const FString Out=FPaths::ProjectSavedDir()/TEXT("NextPassAudit");
    FString Error;
    FLNext::FIceSurface Surface;
    if(!Surface.Load(World,Error)){UE_LOG(LogTemp,Error,TEXT("FL_VALIDATION %s"),*Error);return;}
    auto* NS=FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
    if(!NS){UE_LOG(LogTemp,Error,TEXT("FL_VALIDATION no navigation system"));return;}
    NS->Build();
    FLNext::FStageGraph Audit;
    if(!Audit.Load(FLNext::FIceSurface::File(),Error)){UE_LOG(LogTemp,Error,TEXT("FL_VALIDATION %s"),*Error);return;}
    TArray<FString> Bad;
    Audit.ValidateNavigation(World,Bad,10000);
    const auto Begin=FPlatformTime::Seconds();
    int NavPaths=0,Walks=0,ValidStarts=0,OccludedPairs=0;
    int BodyFailed=0,RouteBodies=0,RouteFailed=0,Alternates=0,AlternateNavPaths=0,AlternateWalks=0;
    float MaxErrorCm=0;
    auto Body=[&](V Pos){
        float HeightError=0.f;
        bool Ok=Surface.CheckBody(Pos,HeightError);
        MaxErrorCm=FMath::Max(MaxErrorCm,HeightError);
        return Ok;
    };
    int FullGames=0,Rounds=0,Plants=0,Defuses=0,Retries=0,Outside=0,Checks=0,Shots=0;
    int64 TickChecks=0,TickInvalid=0;
    TArray<TSharedPtr<FJsonValue>> InvalidDetails;
    int Kinds[5]{};
    int Decisions=0,Direct=0,Shared=0,Predictions=0,RouteMatches=0,RouteChecks=0,GazeMatches=0,GazeChecks=0;
    FString Samples=TEXT("game,round,s,slot,style,x,y,z,velocity,zone,cell,state,observed,target,goal_x,goal_y,goal_z,mark_x,mark_y,retries\n");
    FString Legs=TEXT("slot,site,step,x,y,z,cell,source,mark_x,mark_y,mark_z,heading_to,travel_cm,left_cm\n");
    TArray<V> Starts;
    for(int i=0;i<10;++i)Starts.Add(Surface.Spawn(i<5,i%5));
    for(const auto& Pair:Audit.Recovery)if(Audit.Nodes.IsValidIndex(Pair.Value)){
        auto Point=Audit.Nodes[Pair.Value].Center;
        Starts.Add(V{float(Point.X),float(Point.Y),float(Point.Z)});++Alternates;
    }
    for(int i=0;i<Starts.Num();++i){
        auto Start=Starts[i];
        if(Surface.Free(Start,36)&&Body(Start))++ValidStarts;
        if(i<10)for(int j=0;j<i;++j)if(!Surface.Sight(Start,Starts[j],148,119))++OccludedPairs;
        for(int site=0;site<2;++site){
            V dest=Surface.SitePoint(site);
            UNavigationPath* P=UNavigationSystemV1::FindPathToLocationSynchronously(World,WorldPoint(Start),WorldPoint(dest));
            bool bValid=IsValid(P)&&P->IsValid()&&!P->IsPartial();
            if(bValid){if(i<10)++NavPaths;else ++AlternateNavPaths;}
            V p=Start,mark=p;
            int step=0;
            for(;step<1600&&(dist(p,dest)>55||FMath::Abs(p.z-dest.z)>55);++step){
                if(step%6==0||dist(mark,p)<26)mark=Surface.Waypoint(p,dest);
                auto d=mark-p;
                const V Previous=p;
                p=Surface.Slide(p,d.norm()*std::min(17.f,d.len()));
                const int Cell=Surface.Region(p);
                if(step<1100||step%20==0)Legs+=FString::Printf(TEXT("%d,%d,%d,%.3f,%.3f,%.3f,%d,%d,%.3f,%.3f,%.3f,%d,%.3f,%.3f\n"),
                    i,site,step,p.x,p.y,p.z,Cell,Audit.Nodes.IsValidIndex(Cell)?Audit.Nodes[Cell].SourceId:-1,
                    mark.x,mark.y,mark.z,Surface.Region(mark),dist(Previous,p),dist(p,dest));
                ++RouteBodies;if(!Body(p))++RouteFailed;
            }
            bool bArrived=dist(p,dest)<=55&&FMath::Abs(p.z-dest.z)<=55;
            if(bArrived){if(i<10)++Walks;else ++AlternateWalks;}
            UE_LOG(LogTemp,Display,TEXT("FL_WALK slot=%d site=%d recast=%d arrived=%d steps=%d remaining=%.1f cell=%d position=%.1f,%.1f,%.1f"),
                i,site,bValid,bArrived,step,dist(p,dest),Surface.Region(p),p.x,p.y,p.z);
        }
    }
    FFileHelper::SaveStringToFile(Legs,*(Out/TEXT("StageLegs.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    const bool bGeometry=NavPaths==20&&Walks==20&&Bad.IsEmpty()&&ValidStarts==Starts.Num()&&OccludedPairs>0&&
        AlternateNavPaths==Alternates*2&&AlternateWalks==Alternates*2&&RouteFailed==0&&Body(Surface.SitePoint(0))&&Body(Surface.SitePoint(1));
    for(int trial=0;trial<Count&&(bGeometry||trial<2);++trial){
        RelayDirector AI;
        Match M(2423+trial*119,Regulation);
        if(Regulation){Options Rules;Rules.league=true;if(!M.Configure(Rules))return;}
        else M.attack=trial%2;
        M.map.world=&Surface;M.pilot=true;
        if(UseV2)M.SetBrain(&AI);
        if(!M.Play())return;
        M.Advance(3.03f);
        if(!M.Select(8)||!M.Lock())return;
        M.Advance(4);
        if(!M.Loaded())return;
        int finished=0;
        bool HasResult=false;
        for(int frame=0;frame<(Regulation?600000:24000)&&M.phase!=Phase::Home;frame++){
            const Phase prior=M.phase;
            M.Advance(1.f/30);
            if(prior==Phase::Market&&M.phase==Phase::Live){
                TSet<int32> Draft;
                bool Valid=M.roster[0]==8&&M.Alive(0)==5&&M.Alive(1)==5;
                for(int i=0;i<PlayerCount;++i){Draft.Add(M.crew[i].id);Valid=Valid&&M.crew[i].id==M.roster[i];}
                if(Valid&&Draft.Num()==PlayerCount)++RosterChecks;
                const int ExpectedAttack=Regulation?(M.num<=12?0:M.num<=24?1:(M.num-25)%2):trial%2;
                if(M.attack==ExpectedAttack&&M.spike.Owner==ExpectedAttack*5&&M.crew[M.spike.Owner].carried)++SideChecks;
            }
            if(prior==Phase::Live&&M.phase==Phase::Debrief){++Rounds;++finished;++Kinds[int(M.reason)];}
            // The original 2 Hz physical body sample remains unchanged.
            // Independently check graph membership and finite state for every
            // living member at each 30 Hz game model tick, including rounds
            // beyond the three retained path CSV samples.
            if(M.phase==Phase::Live)for(int i=0;i<10;i++){
                const auto& member=M.crew[i];if(!member.alive())continue;
                ++TickChecks;
                const bool Finite=FMath::IsFinite(member.p.x)&&FMath::IsFinite(member.p.y)&&FMath::IsFinite(member.p.z)&&FMath::IsFinite(member.ang);
                const bool InGraph=Finite&&Surface.Free(member.p,36);
                if(!InGraph){
                    ++TickInvalid;
                    if(InvalidDetails.Num()<100){
                        auto D=MakeShared<FJsonObject>();
                        D->SetNumberField(TEXT("game"),trial);D->SetNumberField(TEXT("round"),M.num);
                        D->SetNumberField(TEXT("frame"),frame);D->SetNumberField(TEXT("slot"),i);
                        D->SetBoolField(TEXT("finite"),Finite);
                        D->SetNumberField(TEXT("cell"),Finite?Surface.Region(member.p):-1);
                        if(Finite){
                            D->SetNumberField(TEXT("x"),member.p.x);D->SetNumberField(TEXT("y"),member.p.y);D->SetNumberField(TEXT("z"),member.p.z);
                        }
                        InvalidDetails.Add(MakeShared<FJsonValueObject>(D));
                        UE_LOG(LogTemp,Warning,TEXT("FL_INVALID_TICK game=%d round=%d frame=%d slot=%d finite=%d cell=%d xyz=%.3f %.3f %.3f"),trial,M.num,frame,i,Finite,Finite?Surface.Region(member.p):-1,member.p.x,member.p.y,member.p.z);
                    }
                }
            }
            if(M.phase==Phase::Live&&frame%15==0)for(int i=0;i<10;i++){
                auto& m=M.crew[i];if(!m.alive())continue;
                ++Checks;
                if(!Body(m.p)){
                    if(BodyFailed<8)UE_LOG(LogTemp,Display,TEXT("FL_BODY game=%d slot=%d cell=%d xyz=%.3f,%.3f,%.3f"),trial,i,Surface.Region(m.p),m.p.x,m.p.y,m.p.z);
                    ++BodyFailed;
                }
                if(!Surface.Free(m.p,36)||!FMath::IsFinite(m.ang))++Outside;
                if(trial<3)Samples+=FString::Printf(TEXT("%d,%d,%.3f,%d,%d,%.2f,%.2f,%.2f,%.2f,%d,%d,%d,%d,%d,%.2f,%.2f,%.2f,%.2f,%.2f,%d\n"),
                    trial,M.num,M.turnTime,i,UseV2?AI.StyleIndex(i):-1,m.p.x,m.p.y,m.p.z,m.vel.len(),m.lane,Surface.Region(m.p),int(m.task),
                    UseV2?int(AI.Inspect(i).kind):-1,m.target,m.goal.x,m.goal.y,m.goal.z,m.mark.x,m.mark.y,m.stuck);
            }
            if(M.phase==Phase::Final&&prior!=Phase::Final){
                const bool ValidScore=Regulation?(FMath::Max(M.wins[0],M.wins[1])>=13&&FMath::Abs(M.wins[0]-M.wins[1])>=2):finished==1;
                HasResult=M.Finished()&&ValidScore&&M.Winner()>=0&&finished==M.num&&finished==M.wins[0]+M.wins[1];
                if(HasResult)++ScoredGames;
                auto Row=MakeShared<FJsonObject>();
                Row->SetNumberField(TEXT("rounds"),finished);
                Row->SetNumberField(TEXT("team0"),M.wins[0]);
                Row->SetNumberField(TEXT("team1"),M.wins[1]);
                Row->SetNumberField(TEXT("winner"),M.Winner());
                Row->SetNumberField(TEXT("attack_team"),M.attack);
                Row->SetNumberField(TEXT("plants"),M.deployments);
                Row->SetNumberField(TEXT("defuses"),M.defuses);
                Results.Add(MakeShared<FJsonValueObject>(Row));
                Plants+=M.deployments;Retries+=M.stalls;Defuses+=M.defuses;
                for(auto& member:M.crew)Shots+=member.shots;
            }
        }
        if(HasResult&&M.phase==Phase::Home&&M.num==0&&M.pick==-1)++FullGames;
        Decisions+=AI.stats.refresh;Direct+=AI.stats.observations;Shared+=AI.stats.shared;Predictions+=AI.stats.predictions;
        RouteMatches+=AI.stats.overlap;RouteChecks+=AI.stats.routeChecks;GazeMatches+=AI.stats.sameGaze;GazeChecks+=AI.stats.gazeChecks;
        if(trial%5==0||trial+1==Count)UE_LOG(LogTemp,Display,TEXT("FL_STAGE_RUN %d/%d rounds=%d invalid=%d timeout=%d plants=%d retries=%d seconds=%.1f"),
            trial+1,Count,Rounds,Outside,Kinds[2],Plants,Retries,FPlatformTime::Seconds()-Begin);
        if(trial==2)FFileHelper::SaveStringToFile(Samples,*(Out/TEXT("StagePaths.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    }
    auto Data=MakeShared<FJsonObject>();
    Data->SetBoolField(TEXT("geometry_ok"),bGeometry);
    Data->SetBoolField(TEXT("v2"),UseV2);
    Data->SetBoolField(TEXT("regulation"),Regulation);
    Data->SetArrayField(TEXT("results"),Results);
    Data->SetNumberField(TEXT("roster_checks"),RosterChecks);
    Data->SetNumberField(TEXT("side_checks"),SideChecks);
    Data->SetNumberField(TEXT("scored_games"),ScoredGames);
    Data->SetBoolField(TEXT("passed"),bGeometry&&FullGames==Count&&ScoredGames==Count&&RosterChecks==Rounds&&SideChecks==Rounds&&(Regulation?Rounds>=13*Count:Rounds==Count)&&Outside==0&&TickInvalid==0&&BodyFailed==0&&Shots>0&&(!UseV2||Direct>0));
    Data->SetNumberField(TEXT("physical_body_failures"),BodyFailed);
    Data->SetNumberField(TEXT("max_ground_error_cm"),MaxErrorCm);
    Data->SetNumberField(TEXT("checked_route_positions"),RouteBodies);
    Data->SetNumberField(TEXT("invalid_route_bodies"),RouteFailed);
    Data->SetNumberField(TEXT("verified_starts_including_alternates"),ValidStarts);
    Data->SetNumberField(TEXT("active_alternates"),Alternates);
    Data->SetNumberField(TEXT("standing_only"),Audit.Recovery.Num()-Alternates);
    Data->SetNumberField(TEXT("alternate_nav_paths"),AlternateNavPaths);
    Data->SetNumberField(TEXT("alternate_steered_routes"),AlternateWalks);
    Data->SetNumberField(TEXT("requested"),Count);
    Data->SetNumberField(TEXT("completed"),FullGames);
    Data->SetNumberField(TEXT("rounds"),Rounds);
    Data->SetNumberField(TEXT("projected_outside_navmesh"),Bad.Num());
    Data->SetNumberField(TEXT("nav_paths"),NavPaths);
    Data->SetNumberField(TEXT("steered_routes"),Walks);
    Data->SetNumberField(TEXT("occluded_pairs"),OccludedPairs);
    Data->SetNumberField(TEXT("checked_positions"),Checks);
    Data->SetNumberField(TEXT("invalid_positions"),Outside);
    Data->SetNumberField(TEXT("checked_tick_positions"),double(TickChecks));
    Data->SetNumberField(TEXT("invalid_tick_positions"),double(TickInvalid));
    Data->SetArrayField(TEXT("invalid_tick_details"),InvalidDetails);
    Data->SetNumberField(TEXT("stuck_retries"),Retries);
    Data->SetNumberField(TEXT("actions"),Shots);
    Data->SetNumberField(TEXT("plants"),Plants);
    Data->SetNumberField(TEXT("defuses"),Defuses);
    Data->SetNumberField(TEXT("team_out"),Kinds[1]);
    Data->SetNumberField(TEXT("timeouts"),Kinds[2]);
    Data->SetNumberField(TEXT("pulses"),Kinds[3]);
    Data->SetNumberField(TEXT("decisions"),Decisions);
    Data->SetNumberField(TEXT("observations"),Direct);
    Data->SetNumberField(TEXT("shared"),Shared);
    Data->SetNumberField(TEXT("predictions"),Predictions);
    Data->SetNumberField(TEXT("route_overlap"),RouteMatches);Data->SetNumberField(TEXT("route_nodes"),RouteChecks);
    Data->SetNumberField(TEXT("gaze_overlap"),GazeMatches);Data->SetNumberField(TEXT("gaze_checks"),GazeChecks);
    Data->SetNumberField(TEXT("elapsed_seconds"),FPlatformTime::Seconds()-Begin);
    FString Text;
    auto Writer=TJsonWriterFactory<>::Create(&Text);
    FJsonSerializer::Serialize(Data,Writer);
    FFileHelper::SaveStringToFile(Text,*(Out/TEXT("StageMatches.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    FFileHelper::SaveStringToFile(Samples,*(Out/TEXT("StagePaths.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    UE_LOG(LogTemp,Display,TEXT("FL_STAGE_TEST geometry=%d projected_errors=%d recast=%d walk=%d occluded=%d rounds=%d"),bGeometry,Bad.Num(),NavPaths,Walks,OccludedPairs,Rounds);
}
FAutoConsoleCommandWithWorldAndArgs GFrostStageValidate(TEXT("Frost.TestStage"),TEXT("Test both sites from every spawn and run N simulated matches in the staged editor world."),FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&ValidateFrostStage));
}
#endif
