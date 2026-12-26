#include "RelayAI.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>
namespace Frost {
namespace FV=FrostV2;
namespace {
constexpr float Pi=3.14159265358979f;
inline FV::Vec ToGraph(V a){return {a.x,a.y,a.z};}
inline V ToGame(FV::Vec a){return {a.x,a.y,a.z};}
inline float Nonnegative(float v){return std::max(0.f,v);}
inline float Turn(float yawNow,float next,float step){
    float gap=std::remainder(next-yawNow,2.f*Pi);
    float ease=std::min(1.f,.37f+std::abs(gap)*.9f);
    return std::remainder(yawNow+std::clamp(gap,-step*ease,step*ease),2.f*Pi);
}
inline float Separation(V a,V b){return std::max(dist(a,b),std::abs(a.z-b.z));}
inline FV::View Eyes(const Member& m,float half){
    return {ToGraph(m.p),ToGraph(facing(m.ang)),half,3580.f};
}
bool InSight(const Arena& arena,const Member& self,float halfFov,V point,float center){
    FV::Observation visible;
    return FV::observe(Eyes(self,halfFov),{0,0,ToGraph(point)},0,0.,
        [&](FV::Vec,FV::Vec){return arena.Sight(self.p,point,self.crouched?108.f:148.f,center);},visible);
}
}
void RelayDirector::Prepare(const Arena& arena){
    if(cached==arena.world&&!graph.nodes.empty())return;
    cached=arena.world;
    graph.nodes.clear();corners.clear();
    if(arena.world)arena.world->BuildGraph(graph);
    else{
        // Keep the old BFS connectivity for the control map. Only authored major
        // boundaries participate in gaze planning. Loose boxes are deliberately absent.
        graph.nodes.resize(Harbour::Size);
        constexpr int offset[]={1,-1,Harbour::W,-Harbour::W,Harbour::W+1,Harbour::W-1,-Harbour::W+1,-Harbour::W-1};
        for(int n=0;n<Harbour::Size;n++){
            auto& node=graph.nodes[n];
            node.center=ToGraph(Harbour::Node(n));
            if(arena.walk[n]){
                for(int j=0;j<8;j++)if(arena.edges[n]&(1<<j))node.links.push_back(n+offset[j]);
            }
        }
        for(auto& b:Blocks){
            if(b.h<215||std::max(b.w,b.d)<270||!std::strcmp(b.Style,"box"))continue;
            for(float sx:{-1.f,1.f})for(float sy:{-1.f,1.f}){
                V at{b.x+sx*(b.w*.5f+21),b.y+sy*(b.d*.5f+21)};
                if(arena.Free(at,2.f))graph.nodes.push_back({ToGraph(at),{},true});
            }
        }
    }
    if(!graph.validate()){graph.nodes.clear();return;}
    for(int n=0;n<int(graph.nodes.size());++n)if(graph.nodes[n].gazeProxy)corners.push_back(n);
}
int RelayDirector::Region(const Arena& arena,V p)const{
    if(arena.world)return arena.world->Region(p);
    int x=int(std::round(p.x/100))+23,y=int(std::round(p.y/100))+17;
    int n=x+Harbour::W*y;
    if(n>=0&&n<Harbour::Size&&arena.walk[n]&&arena.Straight(p,Harbour::Node(n)))return n;
    return arena.Cell(p);
}
V RelayDirector::Point(int n)const{return graph.valid(n)?ToGame(graph.nodes[n].center):V{};}
void RelayDirector::Reset(Match& game){
    Prepare(game.map);
    if(game.num<=1)stats={};
    for(auto& team:board)team.reset();
    for(int i=0;i<PlayerCount;i++){
        Agent& a=agents[i];a=Agent{};
        FV::Style style=FV::assignStyle(i%5,game.sessionSeed+uint32_t(2*(i/5)));
        a.view.style=int(style);
        a.seed=(game.sessionSeed*2654435761u)^(uint32_t(i+13)*2246822519u)^(uint32_t(game.num+1)*3266489917u);
        if(!a.seed)a.seed=7;
        a.planner=FV::Planner(style,a.seed);
        a.trait=Personality[a.view.style];
        a.trait.pace*=.961f+.077f*a.draw();
        a.trait.reaction*=.89f+.24f*a.draw();
        a.view.halfFov=51.f+6.f*a.draw();
        a.drift=(a.draw()-.5f)*.66f;
        a.view.look=game.crew[i].p+facing(game.crew[i].ang)*360.f;
        a.nextTeam=game.elapsed+.012*i;
        a.beliefAfter=game.elapsed+.027*i;
        game.crew[i].think=.015f*i;
        game.crew[i].pathTimer=.018f*i;
    }
}
void RelayDirector::Out(int slot){
    if(!Match::Valid(slot))return;
    auto& a=agents[slot];a.planner.reset(board[slot/5],slot);a.view.kind=ContactKind::None;
    a.view.distribution.clear();a.view.entity=-1;
    FV::Report dead;dead.slot=slot;dead.alive=false;dead.until=1.e18;
    board[slot/5].updateAlly(slot/5,dead);
}
bool RelayDirector::Direct(const Match& game,int viewer,int subject)const{
    if(!Match::Valid(viewer)||!Match::Valid(subject)||viewer/5==subject/5)return false;
    const auto& self=game.crew[viewer];const auto& other=game.crew[subject];
    if(!self.alive()||!other.alive())return false;
    return InSight(game.map,self,agents[viewer].view.halfFov,other.p,other.crouched?92.f:119.f);
}
// This is the sole adapter for observations of the opposing team. No entity reference
// crosses into the planner. A shared memory can never become a direct contact.
void RelayDirector::Sense(Match& game,int bot){
    auto& a=agents[bot];auto& self=game.crew[bot];auto& team=board[bot/5];
    int nearest=-1;float best=1.e10f;
    std::array<int,5> occupied{};occupied.fill(-1);
    for(int j=5*(1-bot/5);j<5*(2-bot/5);j++){
        if(!Direct(game,bot,j))continue;
        const V point=game.crew[j].p;
        int cell=Region(game.map,point);
        if(graph.valid(cell)){
            team.publish(bot/5,{j,cell,bot,ToGraph(point),{},game.elapsed});
            occupied[j%5]=cell;
        }
        ++stats.observations;
        float rank=dist(point,self.p)*(self.target==j?.84f:1.f);
        if(rank<best){nearest=j;best=rank;}
    }
    // Negative evidence requires visibility of the actual walkable region.
    // Do not clear a region merely because its associated proxy was visible.
    if(graph.valid(a.view.region)){
        const auto& links=graph.nodes[a.view.region].links;
        if(!links.empty()){
            int cell=links[(a.gazeCursor++)%links.size()];
            if(std::find(occupied.begin(),occupied.end(),cell)==occupied.end()&&
                InSight(game.map,self,a.view.halfFov,Point(cell),116))
                team.markVisibleEmpty(bot/5,cell,game.elapsed);
        }
    }
    if(nearest>=0){
        if(self.target!=nearest){
            self.aimTimer=std::max(.17f,a.trait.reaction+.15f*a.draw()-.043f*game.options.difficulty);
            if(a.draw()<a.trait.mistake){self.aimTimer+=.17f;++stats.misses;}
        }
        self.focus=game.crew[nearest].p;self.memory=1.25f;
        auto& v=a.view;v.kind=ContactKind::Direct;v.entity=nearest;v.confidence=1;
        v.seen=game.elapsed;v.memoryPoint=self.focus;v.distribution.clear();v.prediction=self.focus;
        if(self.hit>0&&game.registry.Get(self.id,0).Type!=Effect::Scan)game.UseSkill(0,bot);
        if(a.draw()<.115f&&game.registry.Get(self.id,1).Type!=Effect::Scan)game.UseSkill(1,bot);
    }
    self.target=nearest;
    if(self.kind()>=0&&(!self.tool().magazine||(nearest<0&&self.tool().magazine<=Gear[self.kind()].Mag/4))){
        if(!game.Reload(bot)&&self.tool().reserve==0&&self.current==1)game.Switch(0,bot);
    }
}
RelayDirector::Mission RelayDirector::MissionFor(const Match& g,int i)const{
    const auto& m=g.crew[i];Mission o;
    o.attack=g.Attack(i);o.active=g.spike.Active();
    o.lane=o.active?g.spike.Zone:m.lane;
    o.owner=o.attack&&Match::Valid(g.spike.Owner)&&g.spike.Owner/5==i/5?g.spike.Owner:-1;
    o.loose=o.attack&&g.spike.State==Beacon::Loose;
    if(o.owner>=0&&g.Site(g.crew[o.owner].p)>=0)o.lane=g.Site(g.crew[o.owner].p);
    o.site=g.map.SitePoint(std::clamp(o.lane,0,1));
    o.home=g.map.world?g.map.world->Spawn(true,0):V{-1900,0};
    o.location=o.active||o.loose?g.spike.Position:(o.owner>=0?g.crew[o.owner].p:o.site);
    o.duty=o.active?!o.attack:(m.carried||o.loose);
    if(o.duty&&!m.carried){
        // Only the closest available ally commits. Others use independent support slots.
        int owner=-1;float best=1.e10f;
        for(int j=(i/5)*5;j<(i/5+1)*5;j++)if(g.crew[j].alive()&&(j||g.pilot||g.spike.User==0)){
            float score=Separation(g.crew[j].p,o.location)+(g.spike.User==j?-10000.f:0.f);
            if(score<best){best=score;owner=j;}
        }
        if(owner>=0)o.duty=owner==i;
    }
    o.late=o.active?g.spike.Ttl<15:g.clock<17;
    return o;
}
void RelayDirector::Share(const Match& g,int i,const Mission& o){
    auto& a=agents[i];auto& b=board[i/5];
    b.updateObjective(i/5,{o.active?2:(o.loose?1:0),o.active?o.lane:-1,
        o.active||o.attack?ToGraph(o.location):FV::Vec{},o.attack||o.active,g.elapsed});
    auto share=[&](int j){
        const auto& mate=g.crew[j];const auto& view=agents[j].view;
        b.updateAlly(i/5,{j,int(mate.task),mate.lane,view.region,view.gaze,ToGraph(mate.p),ToGraph(mate.goal),
            mate.alive(),g.elapsed+.74,mate.alive()&&(mate.hp<47||mate.hit>0||mate.carried)?g.elapsed+1.65:0.});
    };
    share(i);
    if(i/5==0&&!g.pilot)share(0);
    a.nextTeam=g.elapsed+.155+.01*(i%5);
}
void RelayDirector::Recall(const Arena&,int i,Member& m,double now){
    auto& a=agents[i];auto& b=board[i/5];auto& v=a.view;
    if(now<a.beliefAfter||m.target>=0)return;
    a.beliefAfter=now+.47+.043*(i%5);
    const FV::Observation* last=nullptr;
    for(int j=5*(1-i/5);j<5*(2-i/5);++j){
        const auto* item=b.last(j,now,6.8);
        if(item&&(!last||item->time>last->time))last=item;
    }
    v.distribution.clear();
    if(!last){v.kind=ContactKind::None;v.entity=-1;v.confidence=0;return;}
    float age=float(now-last->time);
    bool own=last->observer==i;
    v.confidence=(own?.97f:a.trait.trust)*std::exp(-age*.41f);
    v.kind=age>.42f||own?ContactKind::Prediction:ContactKind::Shared;
    v.seen=last->time;v.entity=last->entity;v.memoryPoint=ToGame(last->point);
    if(!own)++stats.shared;
    V estimate=v.memoryPoint;
    if(v.kind==ContactKind::Prediction){
        auto belief=FV::regionBelief(graph,b,last->entity,now,385);
        float remaining=a.draw();int sample=-1;
        for(int j=0;j<int(belief.size());j++)if(belief[j]>0){
            v.distribution.emplace_back(j,belief[j]);remaining-=belief[j];if(remaining<=0&&sample<0)sample=j;
        }
        if(v.distribution.empty()){v.confidence=0;v.kind=ContactKind::None;v.entity=-1;return;}
        if(sample<0)sample=v.distribution.back().first;
        estimate=Point(sample);++stats.predictions;
    }
    v.prediction=estimate;
    if(m.memory<.32f&&v.confidence>.105f&&a.draw()<v.confidence){
        m.memory=.42f+.48f*v.confidence;m.focus=estimate;
    }
}
void RelayDirector::Choose(const Arena& arena,int i,Member& self,const Mission& o,double now,float roundSeconds){
    auto& a=agents[i];auto& v=a.view;auto& team=board[i/5];
    const int context=int(o.active)*2+int(o.duty)*4+int(o.loose)*8+int(o.late)*16+o.lane;
    if(context!=a.context){a.context=context;a.planner.replan();a.detourUntil=0;}
    v.region=Region(arena,self.p);v.assigned=o.lane;
    FV::SelfFrame frame;frame.bot=i;frame.team=i/5;frame.region=v.region;
    frame.position=ToGraph(self.p);frame.forward=ToGraph(facing(self.ang));frame.now=now;
    const bool routeDue=a.planner.routeDue(now);
    struct Option {int region;V goal;Job job;};
    std::vector<Option> choices;
    if(routeDue){
        ++stats.refresh;
        auto add=[&](V dest,uint32_t kind,float priority,Job task){
            int cell=Region(arena,dest);
            if(!graph.valid(cell))return;
            for(const auto& choice:choices)if(choice.region==cell)return;
            frame.goals.push_back({cell,kind,priority});
            choices.push_back({cell,dest,task});
        };
        const V spread=facing(2.399963f*i+a.drift);
        if(o.duty){
            bool carry=self.carried&&!o.active;
            add(carry?o.site:o.location,FV::Objective,5.f,carry?Job::Advance:o.active?Job::Disarm:Job::Recover);
        }else if(o.active){
            add(arena.Slide(o.location,spread*(190.f+60.f*(i%4))),FV::Objective|FV::Hold,3.1f,Job::Guard);
            if(!o.late&&self.memory>0)add(self.focus,FV::Progress,2.1f,Job::Pursue);
        }else{
            const bool attack=o.attack;
            V posted=arena.Slide(o.site,spread*(225+78.f*(i%3)));
            V other=arena.SitePoint(1-o.lane);
            bool regroup=attack&&(o.late||roundSeconds>19);
            bool search=!attack&&(roundSeconds>26&&v.style!=1);
            V priority=regroup?arena.Slide(o.location,spread*198.f):search?o.home:posted;
            add(priority,attack||search?FV::Progress:FV::Hold,regroup||search?4.0f:2.2f,attack?Job::Advance:search?Job::Pursue:Job::Guard);
            if(!regroup&&!search){
                if(attack)add(arena.Slide(o.site,spread*375.f),FV::Hold,.8f,Job::Guard);
                if(roundSeconds<17.f)add(arena.Slide(other,spread*234.f),FV::Explore,.92f,Job::Advance);
                const FV::Report* help=nullptr;
                for(auto& mate:team.allies()){
                    if(mate.slot<0||mate.slot==i||!mate.alive||mate.until<now)continue;
                    if(!help||mate.assistUntil>help->assistUntil)help=&mate;
                }
                if(help){
                    V assist=ToGame(help->position);
                    add(arena.Slide(assist,spread*164.f),FV::Assist,help->assistUntil>now?2.15f:.23f,Job::Link);
                }
            }
            if(self.memory>0&&self.target<0&&v.confidence>.16f)
                add(self.focus,FV::Progress|FV::Explore,1.95f+1.5f*v.confidence,Job::Pursue);
            if(self.target>=0&&!o.late){
                V ahead=(self.focus-self.p).norm();
                if(a.draw()<.24f)self.dodge*=-1;
                bool rest=self.hp<53&&(self.reload>0||a.draw()<.28f);
                V delta=ahead*(rest?-160.f:dist(self.p,self.focus)>1160?230.f:5.f)+V{-ahead.y,ahead.x}*(146.f*self.dodge);
                add(arena.Slide(self.p,delta),FV::Progress|FV::Hold,4.f,rest?Job::FallBack:Job::Pursue);
            }
        }
    }
    if(a.planner.scanDue(now)){
        ++stats.scans;
        v.visible.clear();v.blocked.clear();
        auto& path=a.planner.current().path;
        V future=self.mark;
        if(!path.empty())future=Point(path[std::min(int(path.size())-1,a.nextPath+1)]);
        if(Separation(self.p,future)>630||Separation(self.p,future)<25)future=self.p;
        if(a.draw()<=a.trait.awareness&&!corners.empty()){
            const int origin=(int(a.draw()*float(corners.size()))+i)%int(corners.size());
            int checked=0;
            for(int k=0;k<int(corners.size())&&checked<5;k++){
                int n=corners[(origin+k)%corners.size()];
                V p=Point(n),delta=p-self.p;
                if(delta.len2()>1260.f*1260.f||delta.len2()<100.f*100.f||std::abs(delta.z)>315)continue;
                ++checked;
                const bool clear=InSight(arena,self,v.halfFov,p,132.f);
                if(clear){frame.visibleGaze.push_back(n);v.visible.push_back(n);}
                else{
                    v.blocked.push_back(n);
                    if(Separation(self.p,future)>32&&arena.Sight(future,p,148,132))frame.upcomingGaze.push_back(n);
                }
            }
        }
    }
    auto& plan=a.planner.update(graph,team,frame);
    if(routeDue){
        a.nextPath=plan.path.size()>1?1:0;
        self.goal=o.duty&&o.active?o.location:o.site;
        for(const auto& choice:choices)if(choice.region==plan.goal){self.goal=choice.goal;self.task=choice.job;break;}
        a.finalGoal=self.goal;
        for(size_t n=1;n<plan.path.size()&&n<=8;n++){
            ++stats.routeChecks;
            if(team.congestion(plan.path[n],i,now)>0)++stats.overlap;
        }
    }
    v.gaze=plan.gaze;v.preview=plan.preview;
    if(v.gaze>=0){++stats.gazeChecks;if(team.overlap(v.gaze,i,now)>0)++stats.sameGaze;}
    if(plan.ambientScan){
        a.ambientUntil=now+.46;a.ambientTurn=(a.draw()>.5f?1.f:-1.f)*(.48f+a.draw()*.68f);
        ++stats.shifts;
    }
    v.future=graph.valid(v.preview)?Point(v.preview):a.finalGoal;
    if(now<a.detourUntil){self.mark=a.detour;return;}
    if(Separation(self.p,a.finalGoal)<560&&arena.Straight(self.p,a.finalGoal)){
        self.mark=a.finalGoal;return;
    }
    if(plan.path.empty()){
        self.mark=arena.Waypoint(self.p,self.goal);return;
    }
    const int count=int(plan.path.size());
    a.nextPath=std::clamp(a.nextPath,0,count-1);
    if(Separation(self.p,Point(plan.path[a.nextPath]))<48&&a.nextPath+1<count)++a.nextPath;
    for(int step=std::min(count-1,a.nextPath+2);step>a.nextPath;--step){
        if(arena.Straight(self.p,Point(plan.path[step]))){a.nextPath=step;break;}
    }
    V next=Point(plan.path[a.nextPath]);
    if(!arena.Straight(self.p,next))next=arena.Waypoint(self.p,next);
    if(Separation(self.p,next)<8&&Separation(self.goal,self.p)>76)next=arena.Waypoint(self.p,self.goal);
    self.mark=next;
}
void RelayDirector::Move(const Arena& arena,int i,Member& self,const Mission& o,double now,float dt){
    auto& a=agents[i];auto& v=a.view;
    const bool combat=self.target>=0;
    if(self.sample<=0){
        self.sample=.94f;
        if(dist(self.last,self.p)<22&&dist(self.goal,self.p)>96&&!combat){
            ++stats.retries;++self.stuck;self.dodge*=-1;
            a.planner.replan();self.pathTimer=0;
            V diversion=facing(a.draw()*2*Pi)*(125+39.f*std::min(4,self.stuck));
            a.detour=arena.Slide(self.p,diversion);a.detourUntil=now+.46;self.mark=a.detour;
            if(self.stuck>=3){
                self.stuck=0;
                if(!o.duty&&!o.active)self.lane=1-self.lane;
                self.mark=a.detour=arena.Waypoint(self.p,self.goal);a.detourUntil=now+.72;
            }
        }else self.stuck=0;
        self.last=self.p;
    }
    float speed=(self.buff>0?395.f:320.f)*a.trait.pace;
    if(o.late&&o.duty)speed=std::max(speed,328.f);
    V desired=self.mark-self.p;
    V want=desired.norm()*std::min(speed,desired.len()*7.f);
    if(combat&&!o.duty)want=want*.61f;
    for(const auto& mate:board[i/5].allies())if(mate.slot!=i&&mate.alive&&mate.until>=now){
        V delta=self.p-ToGame(mate.position);float l=delta.len();
        if(l<99&&l>.1f&&std::abs(delta.z)<93)want=want+delta.norm()*((99-l)*(o.duty?1.45f:4.4f));
    }
    if(want.len()>speed)want=want.norm()*speed;
    V before=self.p;
    self.p=arena.Slide(before,want*dt);self.vel=(self.p-before)*(1.f/dt);
    V heading=desired.len()>40?desired.norm():self.vel.len()>5?self.vel.norm():facing(self.ang);
    if(self.vel.len()<12&&desired.len()<48)heading=(o.attack?o.site-self.p:o.home-self.p).norm();
    v.look=self.p+heading*380;
    if(combat||self.memory>0)v.look=self.focus;
    else if(now<a.ambientUntil)v.look=self.p+facing(yaw(heading)+a.ambientTurn)*382;
    else if(graph.valid(v.preview)&&dist(self.p,v.future)<820)v.look=v.future;
    else if(graph.valid(v.gaze))v.look=Point(v.gaze);
    else if(self.vel.len()<15)v.look=self.p+facing(yaw(heading)+a.drift+std::sin(float(now)*1.6f+i)*.42f)*500;
    V look=v.look-self.p;
    if(look.len()>1)self.ang=Turn(self.ang,yaw(look),dt*a.trait.turn*(combat?1.37f:1.f));
}
void RelayDirector::Step(Match& g,int i,float dt){
    auto& m=g.crew[i];if(!m.alive()||g.phase!=Phase::Live||dt<=0)return;
    auto& a=agents[i];auto& v=a.view;
    const auto o=MissionFor(g,i);double now=g.elapsed;
    m.think-=dt;m.pathTimer-=dt;m.sample-=dt;
    m.aimTimer=Nonnegative(m.aimTimer-dt);m.memory=Nonnegative(m.memory-dt);
    if(m.target>=0&&!Direct(g,i,m.target)){
        m.target=-1;v.kind=ContactKind::Prediction;v.confidence*=.85f;a.beliefAfter=now;
    }
    if(m.think<=0){
        m.think=.118f+.042f*a.draw()+.006f*(i%4);
        Sense(g,i);
    }
    if(now>=a.nextTeam)Share(g,i,o);
    if(o.duty&&((!o.active&&m.carried&&g.Site(m.p)>=0)||((o.active||o.loose)&&Separation(m.p,o.location)<HoldRange-5))){
        if(g.Interact(i,dt,true)){
            m.task=o.attack?Job::Link:Job::Disarm;m.crouched=true;m.vel={};
            m.pathTimer=0;a.planner.replan();board[i/5].release(i);return;
        }
    }
    g.Cancel(i);m.crouched=false;
    if(m.target<0)Recall(g.map,i,m,now);
    if(m.pathTimer<=0){
        m.pathTimer=.153f+.015f*(i%4)+a.draw()*.028f;
        Choose(g.map,i,m,o,now,g.turnTime);
    }
    int retries=stats.retries;
    Move(g.map,i,m,o,now,dt);
    if(stats.retries>retries)++g.stalls;
    if(m.target>=0){
        if(!Direct(g,i,m.target)){m.target=-1;v.kind=ContactKind::Prediction;return;}
        if(m.aimTimer<=0&&m.wait<=0&&m.reload<=0&&facing(m.ang).dot((m.focus-m.p).norm())>.979f){
            ++stats.actions;g.Engage(i);
        }
        if(!o.duty&&m.vel.len()<70&&m.reload<=0&&i%2)m.crouched=true;
    }
}
} // namespace Frost

