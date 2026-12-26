#pragma once
#include "RelayMatch.h"
#include "AI/Planner.h"
#include <array>
#include <vector>

namespace Frost {
enum class ContactKind : unsigned char { None, Direct, Shared, Prediction };
struct Traits {float pace, awareness, trust, reaction, mistake, turn;};
inline constexpr Traits Personality[5]={
    {1.09f,.57f,.60f,.32f,.085f,3.85f},{.88f,.95f,.69f,.45f,.04f,2.74f},
    {1.02f,.81f,.48f,.42f,.10f,3.38f},{.96f,.70f,.91f,.47f,.06f,2.98f},
    {1.f,.74f,.76f,.39f,.09f,3.36f}
};
inline constexpr const char* StyleNames[]={"Advance","Guard","Detour","Assist","Flexible"};
struct AgentView {
    int style=0,region=-1,assigned=-1,gaze=-1,preview=-1,entity=-1;
    ContactKind kind=ContactKind::None;
    float confidence=0,halfFov=55;
    V look{},future{},prediction{},memoryPoint{};
    double seen=-1;
    std::vector<int> visible,blocked;
    std::vector<std::pair<int,float>> distribution;
};
struct DecisionStats {
    int observations=0,shared=0,predictions=0,refresh=0,retries=0,actions=0;
    int routeChecks=0,overlap=0,gazeChecks=0,sameGaze=0;
    int scans=0,shifts=0,misses=0;
};
class RelayDirector final : public BotLogic {
public:
    void Reset(Match& game)override;
    void Step(Match& game,int i,float dt)override;
    bool Direct(const Match& game,int viewer,int subject)const override;
    void Out(int slot)override;
    int StyleIndex(int i)const{return Match::Valid(i)?agents[i].view.style:-1;}
    const AgentView& Inspect(int i)const{return agents[i].view;}
    const FrostV2::Plan& PlanFor(int i)const{return agents[i].planner.current();}
    const FrostV2::Graph& Network()const{return graph;}
    const FrostV2::TeamBoard& Team(int t)const{return board[t==1?1:0];}
    bool Recent(int team,int entity,double now)const{return team>=0&&team<2&&board[team].last(entity,now);}
    DecisionStats stats;
private:
    struct Agent {
        AgentView view;
        FrostV2::Planner planner;
        uint32_t seed=1;
        Traits trait{};
        double ambientUntil=0,beliefAfter=0,nextTeam=0,detourUntil=0;
        float ambientTurn=0,drift=0;
        int nextPath=0,context=-1,gazeCursor=0;
        V finalGoal{},detour{};
        float draw(){seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return (seed&65535)/65535.f;}
    };
    struct Mission {
        bool attack=false,active=false,loose=false,duty=false,late=false;
        int lane=0,owner=-1;
        V site{},location{},home{};
    };
    std::array<Agent,PlayerCount> agents;
    FrostV2::TeamBoard board[2]{FrostV2::TeamBoard(0),FrostV2::TeamBoard(1)};
    FrostV2::Graph graph;
    std::vector<int> corners;
    const LevelSurface* cached=nullptr;
    void Prepare(const Arena& arena);
    int Region(const Arena& arena,V point)const;
    V Point(int region)const;
    void Sense(Match& game,int bot);
    Mission MissionFor(const Match& game,int bot)const;
    void Share(const Match& game,int bot,const Mission& mission);
    void Recall(const Arena& arena,int bot,Member& self,double now);
    void Choose(const Arena& arena,int bot,Member& self,const Mission& mission,double now,float roundSeconds);
    void Move(const Arena& arena,int bot,Member& self,const Mission& mission,double now,float dt);
};
}

