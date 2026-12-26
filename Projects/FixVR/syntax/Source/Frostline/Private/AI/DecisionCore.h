#pragma once
// Engine-neutral, virtual-game-only extension. No live-world or weapon API.
// Inputs are sanitized observations and authored navigation regions.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <functional>
#include <utility>
#include <map>
#include <queue>
#include <random>
#include <cstddef>
#include <vector>
namespace FrostV2 {
struct Vec { float x=0,y=0,z=0; Vec operator-(Vec b)const{return{x-b.x,y-b.y,z-b.z};} Vec operator+(Vec b)const{return{x+b.x,y+b.y,z+b.z};} Vec operator*(float a)const{return{x*a,y*a,z*a};} };
inline float len(Vec a){return std::sqrt(a.x*a.x+a.y*a.y+a.z*a.z);}
inline float dot(Vec a,Vec b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline bool finite(Vec a){return std::isfinite(a.x)&&std::isfinite(a.y)&&std::isfinite(a.z);}
inline Vec norm(Vec a){float n=len(a);return n>1e-5f?a*(1/n):Vec{};}
enum class Style { Advance, Hold, Explore, Assist, Flexible };
struct Profile {float congestion, novelty, gazeOverlap, turnCost, scanInterval;};
inline constexpr std::array<Profile,5> Profiles{{
 {1.0f,.2f,.5f,.4f,1.8f},{2.f,.5f,2.0f,.6f,2.7f},
 {3.f,1.2f,2.2f,.5f,2.2f},{2.f,.4f,1.5f,.8f,2.4f},
 {1.7f,.9f,1.2f,.5f,1.6f}}};
struct Observation {int entity=-1, region=-1, observer=-1; Vec point{}, velocity{}; double time=0;};
struct View {Vec origin{}, direction{1,0}; float halfFovDeg=55, range=2500;};
struct VisibleCandidate {int entity=-1, region=-1; Vec point{};};
// World bridge calls this, and must use an authentic occlusion callback.
// Never expose candidate lists to the decision layer.
template<class OcclusionClear>
bool observe(const View& v,const VisibleCandidate& c,int observer,double now,OcclusionClear clear,Observation& out){
 if(c.entity<0||c.region<0||observer<0||!finite(v.origin)||!finite(v.direction)||!finite(c.point)||!std::isfinite(now)||!std::isfinite(v.range)||!std::isfinite(v.halfFovDeg)||v.range<=0||len(v.direction)<1e-5f)return false;
 Vec delta=c.point-v.origin;float d=len(delta);
 if(d<=1e-5f||d>v.range)return false;
 const float fov=std::clamp(v.halfFovDeg,1.f,89.9f);
 if(dot(norm(delta),norm(v.direction))<std::cos(fov*0.01745329252f)||!clear(v.origin,c.point))return false;
 out={c.entity,c.region,observer,c.point,{},now};return true;
}
struct Node {Vec center{};std::vector<int> links;bool gazeProxy=false;};
struct Graph {
 std::vector<Node> nodes;
 bool valid(int i)const{return i>=0&&static_cast<size_t>(i)<nodes.size();}
 bool validate()const{
  if(nodes.empty()||nodes.size()>65536)return false;
  for(size_t i=0;i<nodes.size();++i){
   if(!finite(nodes[i].center))return false;
   for(int j:nodes[i].links)if(!valid(j)||j==static_cast<int>(i))return false;
  }
  return true;
 }
};
struct Claim {int bot=-1,region=-1,gaze=-1;std::vector<int> route;double until=0;};
struct Report {
 int slot=-1,job=0,assigned=-1,region=-1,watch=-1;
 Vec position{},destination{};
 bool alive=false;
 double until=0,assistUntil=0;
};
struct PublicObjective { int kind=0,site=-1; Vec at{}; bool known=false; double updated=0; };
class TeamBoard {
 int team_;
 std::array<Report,5> allies_{};
 PublicObjective objective_{};
 std::map<int,Observation> observed_;
 std::map<int,Claim> claims_;
 std::map<int,double> empty_;
public:
 explicit TeamBoard(int team):team_(team==0||team==1?team:-1){}
 void updateObjective(int team,PublicObjective value){if(team==team_&&value.updated>=objective_.updated)objective_=value;}
 const PublicObjective& objective()const{return objective_;}
 bool updateAlly(int team,Report entry){
  if(team!=team_||entry.slot<0||entry.slot>=10||entry.slot/5!=team_||!finite(entry.position)||!finite(entry.destination))return false;
  allies_[entry.slot%5]=entry;if(!entry.alive)release(entry.slot);return true;
 }
 const Report* ally(int slot,double now)const{
  if(slot<0||slot>=10||slot/5!=team_)return nullptr;
  auto& a=allies_[slot%5];return a.slot==slot&&a.until>=now?&a:nullptr;
 }
 const std::array<Report,5>& allies()const{return allies_;}
 void reset(){allies_={};objective_={};observed_.clear();claims_.clear();empty_.clear();}
 bool publish(int team,const Observation& input){
  if(team!=team_||input.entity<0||input.entity>=10||input.entity/5==team_||input.observer<0||input.observer>=10||input.observer/5!=team_||input.region<0||!finite(input.point)||!std::isfinite(input.time))return false;
  auto it=observed_.find(input.entity);
  if(it!=observed_.end()&&input.time<=it->second.time)return false;
  Observation o=input;o.velocity={};
  if(it!=observed_.end()){double dt=o.time-it->second.time;if(dt>.02&&dt<=2.)o.velocity=(o.point-it->second.point)*(1.f/static_cast<float>(dt));}
  float speed=len(o.velocity);
  if(speed>430.f)o.velocity=o.velocity*(430.f/speed);
  observed_[o.entity]=o;return true;
 }
 const Observation* last(int entity,double now,double ttl=8.)const{
  auto i=observed_.find(entity);return i!=observed_.end()&&now>=i->second.time&&now-i->second.time<=ttl?&i->second:nullptr;
 }
 bool claim(int team,Claim c){if(team!=team_||c.bot<0||c.bot>=10||c.bot/5!=team_||!std::isfinite(c.until))return false;claims_[c.bot]=std::move(c);return true;}
 void release(int bot){claims_.erase(bot);}
 void markVisibleEmpty(int team,int region,double at){if(team==team_&&region>=0&&std::isfinite(at)){auto it=empty_.find(region);if(it==empty_.end()||it->second<at)empty_[region]=at;}}
 double lastEmpty(int region)const{auto i=empty_.find(region);return i==empty_.end()?-1e30:i->second;}
 float congestion(int region,int bot,double now)const{
  float n=0;for(auto& [id,c]:claims_)if(id!=bot&&c.until>=now&&(c.region==region||std::find(c.route.begin(),c.route.end(),region)!=c.route.end()))n+=1;return n;
 }
 float overlap(int region,int bot,double now)const{
  float n=0;for(auto& [id,c]:claims_)if(id!=bot&&c.until>=now&&c.gaze==region)n+=1;return n;
 }
 void expire(double now){
  for(auto i=claims_.begin();i!=claims_.end();)if(i->second.until<now)i=claims_.erase(i);else++i;
  for(auto i=observed_.begin();i!=observed_.end();)if(i->second.time+8.<now)i=observed_.erase(i);else++i;
  for(auto i=empty_.begin();i!=empty_.end();)if(i->second+12.<now)i=empty_.erase(i);else++i;
 }
 std::vector<float> load(size_t count,int bot,double now)const{
  std::vector<float> grid(count);
  for(const auto& [slot,c]:claims_)if(slot!=bot&&c.until>=now){
   for(int node:c.route)if(node>=0&&size_t(node)<count)grid[node]+=1.f;
   if(c.region>=0&&size_t(c.region)<count&&(c.route.empty()||c.route.back()!=c.region))grid[c.region]+=1.f;
  }
  return grid;
 }
};
// Weighted Dijkstra with a consistent straight-line A* heuristic. Links must be validated as walkable.
inline std::vector<int> route(const Graph& g,int start,int goal,Style style,const TeamBoard& b,int bot,double now){
 if(!g.valid(start)||!g.valid(goal))return{};
 auto p=Profiles[static_cast<size_t>(style)];
 auto usage=b.load(g.nodes.size(),bot,now);
 auto remaining=[&](int n){return len(g.nodes[n].center-g.nodes[goal].center);};
 std::vector<float> cost(g.nodes.size(),std::numeric_limits<float>::infinity());
 std::vector<int> prev(g.nodes.size(),-1);
 using Q=std::pair<float,int>;std::priority_queue<Q,std::vector<Q>,std::greater<Q>> heap;
 cost[start]=0;heap.push({remaining(start),start});
 while(!heap.empty()){
  auto [estimate,n]=heap.top();heap.pop();float c=cost[n];if(estimate>c+remaining(n))continue;if(n==goal)break;
  for(int j:g.nodes[n].links)if(g.valid(j)){
   float distance=std::max(1.f,len(g.nodes[j].center-g.nodes[n].center));
   float next=c+distance*(1.f+p.congestion*.31f*usage[j]);
   if(next<cost[j]){cost[j]=next;prev[j]=n;heap.push({next+remaining(j),j});}
  }
 }
 if(!std::isfinite(cost[goal]))return{};
 std::vector<int> result;for(int j=goal;j!=-1;j=prev[j])result.push_back(j);
 std::reverse(result.begin(),result.end());return result;
}
// Uncertain region memory for the virtual UI/debugger. No authoritative actor coordinates.
// A bounded reachable-neighbor expansion; not a trained motion model.
inline std::vector<float> regionBelief(const Graph& g,const TeamBoard& b,int entity,double now,float maxSpeed){
 std::vector<float> w(g.nodes.size(),0.f);
 auto* o=b.last(entity,now);
 if(!o||!g.valid(o->region)||!std::isfinite(maxSpeed)||maxSpeed<=0)return w;
 float age=static_cast<float>(now-o->time);
 if(age<=.02f){if(b.lastEmpty(o->region)<o->time)w[o->region]=1;return w;}
 std::vector<float> dist(g.nodes.size(),std::numeric_limits<float>::infinity());
 using Q=std::pair<float,int>;std::priority_queue<Q,std::vector<Q>,std::greater<Q>> q;
 dist[o->region]=0;q.push({0.f,o->region});float budget=age*maxSpeed;
 while(!q.empty()){
  auto [d,i]=q.top();q.pop();if(d>dist[i]||d>budget)continue;
  if(b.lastEmpty(i)<o->time){
   float directional=dot(norm(g.nodes[i].center-o->point),norm(o->velocity));
   w[i]=(1.f+.25f*directional)/(1.f+d/std::max(1.f,budget));
  }
  for(int j:g.nodes[i].links)if(g.valid(j)){
   float next=d+std::max(1.f,len(g.nodes[j].center-g.nodes[i].center));
   if(next<=budget&&next<dist[j]){dist[j]=next;q.push({next,j});}
  }
 }
 float total=0;for(float v:w)total+=v;
 if(total>0){for(float& v:w)v/=total;}
 return w;
}
// Authored gaze proxies are abstract game-region markers. No aim/fire function.
// Candidate list must be produced from actual visibility and future route geometry.
inline int chooseGaze(const Graph& g,const TeamBoard& b,int bot,Style style,Vec origin,Vec forward,const std::vector<int>& visibleProxies,double now,uint32_t seed){
 auto p=Profiles[static_cast<size_t>(style)];std::minstd_rand rng(seed);
 std::uniform_real_distribution<float> noise(0.f,.05f);
 int choice=-1;float best=-std::numeric_limits<float>::infinity();
 for(int i:visibleProxies)if(g.valid(i)&&g.nodes[i].gazeProxy){
  float turn=1.f-dot(norm(g.nodes[i].center-origin),norm(forward));
  float novelty=std::clamp(static_cast<float>(now-b.lastEmpty(i)),0.f,10.f)*.1f;
  float value=p.novelty*novelty-p.gazeOverlap*b.overlap(i,bot,now)-p.turnCost*turn+noise(rng);
  if(value>best){best=value;choice=i;}
 }
 return choice;
}
struct PlannerState {Style style=Style::Flexible;int region=-1;double nextThink=0,nextScan=0;};
inline bool due(double now,double& next,float interval){if(now<next)return false;next=now+std::max(.05f,interval);return true;}
} // namespace FrostV2

