#include "FrostStageBridge.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Misc/FileHelper.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "NavigationSystem.h"
#include "NavigationPath.h"
#include "Engine/World.h"
#include "DrawDebugHelpers.h"
namespace FLNext {
namespace {
bool Integer(double V,int32& Out){
    if(!FMath::IsFinite(V)||V<0.||V>double(MAX_int32)||FMath::FloorToDouble(V)!=V)return false;
    Out=static_cast<int32>(V);return true;
}
bool Vector3(const FJsonObject& O,const TCHAR* Key,FVector& Out){
    const TArray<TSharedPtr<FJsonValue>>* A=nullptr;
    if(!O.TryGetArrayField(Key,A)||!A||A->Num()!=3)return false;
    double V[3]{};
    for(int32 I=0;I<3;++I)if(!(*A)[I].IsValid()||!(*A)[I]->TryGetNumber(V[I])||!FMath::IsFinite(V[I]))return false;
    Out=FVector(V[0],V[1],V[2]);return !Out.ContainsNaN();
}
}
bool FStageGraph::Load(const FString& Filename,FString& Error){
    FString Text;
    TSharedPtr<FJsonObject> Doc;
    if(!FFileHelper::LoadFileToString(Text,*Filename)||!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),Doc)||!Doc.IsValid()){
        Error=TEXT("Region JSON could not be loaded");return false;
    }
    FStageGraph Candidate;
    FString Status;double Schema=0;
    if(!Doc->TryGetNumberField(TEXT("schema"),Schema)||Schema!=1.||
        !Doc->TryGetStringField(TEXT("status"),Status)||Status!=TEXT("NORMALIZED_AUTHOR_REVIEWED_NOT_RUNTIME_VERIFIED")||
        !Doc->TryGetStringField(TEXT("map"),Candidate.Map)||Candidate.Map.IsEmpty()||
        !Doc->TryGetStringField(TEXT("map_revision"),Candidate.Revision)||Candidate.Revision.IsEmpty()){
        Error=TEXT("Region schema/review metadata mismatch");return false;
    }
    auto ReadPoints=[](const FJsonObject& Source,const TCHAR* Name,TArray<FVector>& Points){
        const TArray<TSharedPtr<FJsonValue>>* Array=nullptr;
        if(!Source.HasField(Name))return true;
        if(!Source.TryGetArrayField(Name,Array)||!Array||Array->Num()>64)return false;
        for(const auto& Value:*Array){
            if(!Value.IsValid()||Value->Type!=EJson::Array)return false;
            const auto& V=Value->AsArray();
            if(V.Num()!=3)return false;
            double X[3]{};
            for(int32 C=0;C<3;++C)if(!V[C].IsValid()||!V[C]->TryGetNumber(X[C])||!FMath::IsFinite(X[C])||FMath::Abs(X[C])>1000000.)return false;
            Points.Emplace(X[0],X[1],X[2]);
        }
        return true;
    };
    if(!ReadPoints(*Doc,TEXT("spawns_cm"),Candidate.Spawns)||!ReadPoints(*Doc,TEXT("goals_cm"),Candidate.Goals)){
        Error=TEXT("Invalid staging coordinates");return false;
    }
    const TArray<TSharedPtr<FJsonValue>>* Rows=nullptr;
    if(!Doc->TryGetArrayField(TEXT("nodes"),Rows)||!Rows||Rows->Num()<1||Rows->Num()>10000){
        Error=TEXT("Invalid region count");return false;
    }
    auto Numbers=[](const FJsonObject& O,const TCHAR* Key,TArray<float>& Values,int Limit){
        const TArray<TSharedPtr<FJsonValue>>* Array=nullptr;
        if(!O.TryGetArrayField(Key,Array)||!Array||Array->Num()>Limit)return false;
        Values.Reserve(Array->Num());
        for(const auto& Value:*Array){
            double Num=0.;
            if(!Value.IsValid()||!Value->TryGetNumber(Num)||!FMath::IsFinite(Num)||FMath::Abs(Num)>100000.)return false;
            Values.Add(float(Num));
        }
        return true;
    };
    const TSharedPtr<FJsonObject>* Policy=nullptr;
    TArray<float> Capsule,Forbidden;
    double MaxStep=0.;
    if(!Doc->TryGetObjectField(TEXT("standing_policy"),Policy)||!Policy||!Policy->IsValid()||
        !Numbers(**Policy,TEXT("capsule_cm"),Capsule,2)||Capsule.Num()!=2||Capsule[0]!=35.f||Capsule[1]!=87.f||
        !(*Policy)->TryGetNumberField(TEXT("max_step_cm"),MaxStep)||MaxStep!=22.||
        !Numbers(**Policy,TEXT("forbidden"),Forbidden,64)||Forbidden.IsEmpty()){
        Error=TEXT("Missing or invalid traversal policy");return false;
    }
    TSet<int32> Restricted;
    for(float V:Forbidden){
        int32 N=INDEX_NONE;
        if(!Integer(V,N)||Restricted.Contains(N)){Error=TEXT("Invalid restricted source ID");return false;}
        Restricted.Add(N);
    }
    TSet<int32> Sources;
    for(int32 I=0;I<Rows->Num();++I){
        const TSharedPtr<FJsonValue>& Value=(*Rows)[I];
        if(!Value.IsValid()||Value->Type!=EJson::Object){Error=TEXT("Invalid node object");return false;}
        const TSharedPtr<FJsonObject> Row=Value->AsObject();
        FRegion Node;double Id=0;const TArray<TSharedPtr<FJsonValue>>* Links=nullptr;
        if(!Row.IsValid()||!Row->TryGetNumberField(TEXT("id"),Id)||!Integer(Id,Node.Id)||Node.Id!=I||
            !Vector3(*Row,TEXT("center_cm"),Node.Center)||!Row->TryGetBoolField(TEXT("gazeProxy"),Node.bProxy)||
            !Row->TryGetArrayField(TEXT("links"),Links)||!Links||Links->Num()>Rows->Num()){
            Error=FString::Printf(TEXT("Invalid node %d"),I);return false;
        }
        double SourceId=0.;
        if(!Row->TryGetNumberField(TEXT("source_id"),SourceId)||!Integer(SourceId,Node.SourceId)||
            Restricted.Contains(Node.SourceId)||Sources.Contains(Node.SourceId)||Node.bProxy||
            !ReadPoints(*Row,TEXT("vertices"),Node.Corners)||Node.Corners.Num()<3||
            !Numbers(*Row,TEXT("physical_vertices_z"),Node.PhysicalZ,64)||Node.PhysicalZ.Num()!=Node.Corners.Num()||
            !Numbers(*Row,TEXT("support_grid_cm"),Node.Support,16388)){
            Error=FString::Printf(TEXT("Unapproved or malformed walking cell %d"),I);return false;
        }
        Sources.Add(Node.SourceId);
        for(const auto& Link:*Links){
            double N=0;int32 J=INDEX_NONE;
            if(!Link.IsValid()||!Link->TryGetNumber(N)||!Integer(N,J)||J==I||J>=Rows->Num()||Node.Links.Contains(J)){
                Error=FString::Printf(TEXT("Invalid link at %d"),I);return false;
            }
            Node.Links.Add(J);
        }
        Candidate.Nodes.Add(MoveTemp(Node));
    }
    const TArray<TSharedPtr<FJsonValue>>* Alternatives=nullptr;
    if(!(*Policy)->TryGetArrayField(TEXT("alternatives"),Alternatives)||!Alternatives||Alternatives->Num()!=Restricted.Num()){
        Error=TEXT("Standing replacements incomplete");return false;
    }
    for(const auto& Value:*Alternatives){
        if(!Value.IsValid()||Value->Type!=EJson::Object){Error=TEXT("Invalid standing replacement");return false;}
        const auto& Item=Value->AsObject();
        double From=-1.,Target=-1.,Node=-1.;int32 SourceIndex,TargetIndex,Index=INDEX_NONE;
        bool Eligible=false;FVector Stand;
        if(!Item.IsValid()||!Item->TryGetNumberField(TEXT("source_id"),From)||!Integer(From,SourceIndex)||
            !Restricted.Contains(SourceIndex)||Candidate.Recovery.Contains(SourceIndex)||
            !Item->TryGetNumberField(TEXT("target_id"),Target)||!Integer(Target,TargetIndex)||Restricted.Contains(TargetIndex)||
            !Item->TryGetNumberField(TEXT("node"),Node)||!Item->TryGetBoolField(TEXT("eligible"),Eligible)||
            !Vector3(*Item,TEXT("center_cm"),Stand)||Eligible!=Sources.Contains(TargetIndex)||
            (!Eligible&&Node!=-1.)||(Eligible&&(!Integer(Node,Index)||!Candidate.Nodes.IsValidIndex(Index)||
                Candidate.Nodes[Index].SourceId!=TargetIndex||!Candidate.Nodes[Index].Center.Equals(Stand-FVector(0,0,90),.02)))){
            Error=TEXT("Replacement is inconsistent with physical evidence");return false;
        }
        // A standing-only replacement never becomes a spawn or path node.
        Candidate.Recovery.Add(SourceIndex,Index);
    }
    TSet<int32> Reached;TArray<int32> Queue;Reached.Add(0);Queue.Add(0);
    for(int32 Cursor=0;Cursor<Queue.Num();++Cursor){
        const int32 At=Queue[Cursor];
        for(int32 N:Candidate.Nodes[At].Links){
            if(!Candidate.Nodes[N].Links.Contains(At)){Error=TEXT("Asymmetric graph connection");return false;}
            if(!Reached.Contains(N)){Reached.Add(N);Queue.Add(N);}
        }
    }
    if(Reached.Num()!=Candidate.Nodes.Num()){Error=TEXT("Disconnected walking graph");return false;}
    *this=MoveTemp(Candidate);Error.Reset();return true;
}
bool FStageGraph::ValidateNavigation(UWorld* World,TArray<FString>& Errors,int32 MaxNodes)const{
    Errors.Reset();
    if(!IsValid(World)||Nodes.IsEmpty()||Nodes.Num()>FMath::Clamp(MaxNodes,1,10000)){
        Errors.Add(TEXT("No world/graph, or graph exceeds inspection budget"));return false;
    }
    auto* Nav=FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
    if(!Nav){Errors.Add(TEXT("Navigation unavailable"));return false;}
    // Inspection only. Project the authored waypoints without moving any actor.
    for(const auto& Node:Nodes){
        FNavLocation Projected;
        if(!Nav->ProjectPointToNavigation(Node.Center,Projected,FVector(40,40,75))||
            FVector::DistSquared(Node.Center,Projected.Location)>FMath::Square(75.)){
            Errors.Add(FString::Printf(TEXT("Region %d is off the reviewed navigation surface"),Node.Id));
        }
    }
    return Errors.IsEmpty();
}
int32 FStageGraph::FindRegion(const FVector& Point,double MaxDistanceCm)const{
    if(Point.ContainsNaN()||!FMath::IsFinite(MaxDistanceCm)||MaxDistanceCm<=0.)return INDEX_NONE;
    double Best=FMath::Square(MaxDistanceCm);int32 Choice=INDEX_NONE;
    for(const auto& N:Nodes){
        const double D=FVector::DistSquared(Point,N.Center);
        if(D<Best){Best=D;Choice=N.Id;}
    }
    return Choice;
}
bool IsStageRequested(){return FParse::Param(FCommandLine::Get(),TEXT("FrostNextStage"));}
bool IsDebugRequested(){
#if WITH_EDITOR
    return FParse::Param(FCommandLine::Get(),TEXT("FrostNextDebug"));
#else
    return false;
#endif
}
void DrawRegions(UWorld* World,const FStageGraph& Graph,float Lifetime,int32 Limit){
#if WITH_EDITOR
    if(!World||!IsDebugRequested())return;
    const int32 Count=FMath::Min(Graph.Nodes.Num(),FMath::Clamp(Limit,0,256));
    for(int32 I=0;I<Count;++I){
        const auto& N=Graph.Nodes[I];
        DrawDebugSphere(World,N.Center,16.f,6,N.bProxy?FColor::Cyan:FColor::Silver,false,FMath::Clamp(Lifetime,0.f,2.f));
    }
#endif
}
}
