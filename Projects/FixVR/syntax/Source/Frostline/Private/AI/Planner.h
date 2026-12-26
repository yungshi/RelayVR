#pragma once
#include "DecisionCore.h"
// Virtual-game planner: role preferences + soft region claims.
// Game/UE adapter supplies approved regions and its OWN pose only.
namespace FrostV2 {
enum RegionKind : uint32_t { Progress=1,Hold=2,Explore=4,Assist=8,Objective=16 };
struct GoalCandidate {int region=-1;uint32_t kind=0;float priority=0;};
struct SelfFrame {
 int bot=-1,team=-1,region=-1;
 Vec position{},forward{1,0};
 double now=0;
 bool alive=true;
 std::vector<GoalCandidate> goals;
 std::vector<int> visibleGaze;
 std::vector<int> upcomingGaze;
};
struct Plan {int goal=-1,gaze=-1,preview=-1;std::vector<int> path;bool ambientScan=false;};
inline Style assignStyle(int slot,uint32_t matchSeed){
 if(slot<0)return Style::Flexible;
 return static_cast<Style>((static_cast<unsigned>(slot)%5+matchSeed%5)%5);
}
inline float roleBonus(Style style,uint32_t kind){
 static constexpr float w[5][5]={{3,.1f,.3f,.4f,1.5f},{.2f,3,.3f,1,.6f},{.4f,.2f,3,.4f,1},{.8f,1,.5f,3,1},{1,1,1,1,1.7f}};
 float s=0;for(unsigned k=0;k<5;++k)if(kind&(1u<<k))s+=w[static_cast<size_t>(style)][k];
 return s;
}
class Planner {
 PlannerState state_{};
 Plan plan_{};
 uint32_t seed_;
 std::mt19937 rng_;
 double nextGaze_=0.;
public:
 Planner(Style style=Style::Flexible,uint32_t seed=1):seed_(seed),rng_(seed){state_.style=style;}
 void replan(){state_.nextThink=0;}
 const Plan& current()const{return plan_;}
 bool routeDue(double now)const{return state_.nextThink<=now||plan_.goal<0;}
 bool scanDue(double now)const{return nextGaze_<=now;}
 const Plan& update(const Graph& g,TeamBoard& board,const SelfFrame& f){
  if(!f.alive||!g.valid(f.region)||f.bot<0||f.team<0||f.team>1||!finite(f.position)||!finite(f.forward)||!std::isfinite(f.now)){
   board.release(f.bot);plan_=Plan{};state_.nextThink=0;nextGaze_=0;return plan_;
  }
  board.expire(f.now);
  const auto profile=Profiles[static_cast<size_t>(state_.style)];
  plan_.ambientScan=false;
  if(due(f.now,state_.nextThink,.72f+.053f*(f.bot%5))||!g.valid(plan_.goal)){
   float best=-std::numeric_limits<float>::infinity();
   Plan next=plan_;next.goal=-1;next.path.clear();
   for(auto& c:f.goals){
    if(!g.valid(c.region)||!std::isfinite(c.priority))continue;
    auto path=route(g,f.region,c.region,state_.style,board,f.bot,f.now);
    if(path.empty())continue;
    float distance=0;for(size_t i=1;i<path.size();++i)distance+=len(g.nodes[path[i]].center-g.nodes[path[i-1]].center);
    float crowded=board.congestion(c.region,f.bot,f.now);
    float value=std::clamp(c.priority,-5.f,5.f)+roleBonus(state_.style,c.kind)-distance*.00039f-profile.congestion*crowded*.45f;
    if(value>best){best=value;next.goal=c.region;next.path=std::move(path);}
   }
   plan_=std::move(next);
  }
  if(due(f.now,nextGaze_,.25f)){
   plan_.gaze=chooseGaze(g,board,f.bot,state_.style,f.position,f.forward,f.visibleGaze,f.now,rng_());
   // Preview is only a future region label. It grants NO current perception.
   plan_.preview=chooseGaze(g,board,f.bot,state_.style,f.position,f.forward,f.upcomingGaze,f.now,rng_());
  }
  if(due(f.now,state_.nextScan,profile.scanInterval)){
   std::uniform_real_distribution<float> chance(0,1);
   plan_.ambientScan=chance(rng_)<.2f; // ambient animation independent of hidden actor state
  }
  board.claim(f.team,{f.bot,plan_.goal,plan_.gaze,plan_.path,f.now+1.2});
  return plan_;
 }
 void reset(TeamBoard& b,int bot){b.release(bot);state_.nextThink=state_.nextScan=nextGaze_=0;plan_=Plan{};rng_.seed(seed_);}
};
}

