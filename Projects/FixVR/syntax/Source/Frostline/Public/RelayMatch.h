#pragma once
// Deterministic game model. All dimensions are virtual game units (cm). No rendering or engine dependencies.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace FrostV2 { struct Graph; }
namespace Frost {
using Id = int;
constexpr int PlayerCount=10, CatalogSize=21, Slots=4;
enum class Phase { Home, Countdown, Select, Draft, Ready, Loading, Market, Live, Debrief, Final };
enum class Finish { None, Eliminated, Timeout, Pulse, Disarmed };
enum class Beacon { Carried, Loose, Deploying, Armed, Defusing, Resolved };
enum class Job { Link, Advance, Guard, Pursue, Recover, Disarm, FallBack, Out };
enum class Role { Control, Lead, Anchor, Scout };
enum class Effect { None, Scan, Restore, Sprint, Barrier };
struct Card { const char* Origin; const char* Name; const char* Code; Role TeamRole; unsigned Color; bool Available; };
inline constexpr Card Catalog[CatalogSize]={
#include "Crew.inl"
};
inline constexpr Card Drone{"Common","Training unit","TR",Role::Anchor,0xBCCFD9,true};
inline const Card& Profile(int i) {return i>=0&&i<CatalogSize?Catalog[i]:Drone;}
inline constexpr const char* Roles[]={"Controller","Initiator","Sentinel","Duelist"};
inline constexpr const char* PhaseNames[]={"HOME","COUNTDOWN","SELECT","DRAFT","READY","LOADING","BUY","LIVE","ROUND","FINAL"};
inline constexpr const char* FinishNames[]={"","Team out","Time expired","Relay pulse","Spike defused"};
struct Kit { const char* Name; const char* Style; int Cost, Mag, Spare, Power; float Interval, Recharge, Error; };
inline constexpr Kit Gear[]={
    {"Ghost","Echo   /   Light",500,12,48,27,.25f,1.3f,.016f},
    {"Vandal","Shard   /   Impact",0,23,69,33,.129f,2.15f,.026f},
    {"Phantom","Veil   /   Rapid",2600,28,84,25,.10f,1.95f,.018f},
    {"Operator","Beacon   /   Focus",4100,5,15,110,1.28f,2.7f,.002f}
};
struct Skill { Effect Type=Effect::None; const char* Name="Offline"; int Cost=0, Limit=0, Initial=0; float Cooldown=0; bool Enabled=false; };
struct Library {
    Skill Reg[CatalogSize][Slots]{};
    Library();
    bool Add(int id,int slot,Skill def);
    const Skill& Get(int id,int slot) const;
};
struct V {
    float x=0,y=0,z=0; // Floor elevation is independent from planar steering.
    V operator+(V b) const {return {x+b.x,y+b.y,z+b.z};}
    V operator-(V b) const {return {x-b.x,y-b.y,z-b.z};}
    V operator*(float k) const {return {x*k,y*k,z*k};}
    float dot(V b) const {return x*b.x+y*b.y;}
    float len2() const {return dot(*this);}
    float len() const {return std::sqrt(len2());}
    V norm() const {float l=len();return l<.0001f?V{}:V{x,y}*(1.f/l);}
};
inline float dist(V a,V b){return (a-b).len();}
inline V facing(float a){return {std::cos(a),std::sin(a)};}
inline float yaw(V v){return std::atan2(v.y,v.x);}
struct Box {int x,y,w,d,h;const char* Style;};
inline constexpr Box Blocks[]={
#include "PortLayout.inl"
};
inline constexpr V Sites[2]={{1005,-942},{1005,942}};
constexpr float Radius=36, SiteRange=170, HoldRange=116, PlantTime=3.2f, DefuseTime=5.5f, PulseTime=32.f;
struct Harbour {
    static constexpr int W=47,H=35,Size=W*H;
    std::array<bool,Size> walk{};
    std::array<unsigned char,Size> edges{};
    Harbour();
    static bool Free(V p,float pad=Radius);
    static float Height(V p);
    static float Ray(V p,V d,float limit,float pad=0);
    static bool Visible(V a,V b,float pad=0);
    static V Slide(V start,V delta);
    static V Node(int index){return {float((index%W-23)*100),float((index/W-17)*100)};}
    int Cell(V p)const;
    V Waypoint(V from,V to)const;
};
// The original Harbour remains self-contained. An attached arena provides 3D walking and scene queries.
struct LevelSurface {
    virtual ~LevelSurface()=default;
    virtual V Spawn(bool attacking,int seat)const=0;
    virtual float Heading(bool attacking)const=0;
    virtual V SitePoint(int index)const=0;
    virtual bool Free(V p,float pad)const=0;
    virtual bool Sight(V from,V to,float eye,float center)const=0;
    virtual float Trace(V p,V d,float z,float slope,float limit)const=0;
    virtual V Slide(V start,V delta)const=0;
    virtual V Waypoint(V from,V goal)const=0;
    virtual bool CanWalkStraight(V from,V goal)const=0;
    virtual int Region(V p)const=0;
    virtual void BuildGraph(FrostV2::Graph& g)const=0;
};
struct Arena : Harbour {
    const LevelSurface* world=nullptr;
    V SitePoint(int i)const{return world?world->SitePoint(i):Sites[i];}
    bool Free(V p,float pad=Radius)const{return world?world->Free(p,pad):Harbour::Free(p,pad);}
    float Height(V p)const{return world?p.z:Harbour::Height(p);}
    float Trace(V p,V d,float z,float slope,float limit)const{return world?world->Trace(p,d,z,slope,limit):Harbour::Ray(p,d,limit);}
    bool Visible(V a,V b,float pad=0)const{return world?world->Sight(a,b,138,110):Harbour::Visible(a,b,pad);}
    bool Sight(V a,V b,float eye,float center)const{return world?world->Sight(a,b,eye,center):Harbour::Visible(a,b);}
    V Slide(V p,V d)const{return world?world->Slide(p,d):Harbour::Slide(p,d);}
    V Waypoint(V p,V to)const{return world?world->Waypoint(p,to):Harbour::Waypoint(p,to);}
    bool Straight(V a,V b)const{return world?world->CanWalkStraight(a,b):Harbour::Visible(a,b,Radius+1);}
};
struct Match;
struct BotLogic {
    virtual ~BotLogic()=default;
    virtual void Reset(Match& game)=0;
    virtual void Step(Match& game,int slot,float delta)=0;
    virtual bool Direct(const Match& game,int viewer,int subject)const=0;
    virtual void Out(int slot)=0;
};
struct Token {
    int Owner=-1, User=-1, Zone=-1;
    Beacon State=Beacon::Loose;
    V Position{};
    float Progress=0, Ttl=0;
    bool Active()const{return State==Beacon::Armed||State==Beacon::Defusing;}
};
struct Equipment {
    int type=-1, magazine=0, reserve=0;
    bool owned=false;
    void Issue(int t){type=t;magazine=Gear[t].Mag;reserve=Gear[t].Spare;owned=true;}
};
struct ArmorOffer { int points,price; };
inline constexpr ArmorOffer ArmorShop[]={{50,400},{100,1000}};
struct Member {
    int id=-1, hp=100, bank=0, kills=0, deaths=0, score=0, plants=0, saves=0, shots=0, hits=0;
    int roundFrags=0, roundPower=0, primary=-1, current=0, target=-1, lane=0, purchaseMask=0;
    int armorPaid=0,skillShield=0;
    int Protection()const{return int(armor)+skillShield;}
    int ArmorPrice(int tier)const{return ArmorShop[tier].price-armorPaid;}
    int charges[Slots]{};
    float cooldown[Slots]{};
    Equipment inventory[2]{};
    float wait=0, reload=0, flash=0, hit=0, death=0, burst=0, buff=0, armor=0, pace=0, reveal=0;
    bool alive()const{return hp>0;}
    bool carried=false, equipped=true, held=true, support=false, crouched=false, duck=false, hasDrop=false;
    V p{},vel{},goal{},mark{},last{},dropped{},focus{},traceEnd{};
    float ang=0, think=0, aimTimer=0, pathTimer=0, sample=0, cover=0, memory=0, hop=0, dodge=1;
    int stuck=0;
    Job task=Job::Link;
    const Equipment& tool()const{return inventory[current];}
    int kind()const{return tool().type;}
};
struct Options {
    float buy=20, round=95, result=5, final=14;
    int difficulty=1;
    bool league=false;
};
struct Input {
    V move{};
    float heading=0;
    V direction{1,0};
    float pitch=0, originHeight=155;
    V originOffset{};
    bool press=false, support=false, use=false, crouch=false;
};
struct Notice {int from=-1,to=-1,kind=0;float ttl=0;};
struct Match {
    Library registry;
    Arena map;
    BotLogic* brain=nullptr; // Owned by the runtime. A null adapter selects preserved V1.
    void SetBrain(BotLogic* adapter);
    void Engage(int i);
    Options options;
    Phase phase=Phase::Home;
    bool granted=false, frozen=false, pilot=false, spikeOut=false;
    bool available[CatalogSize]{};
    int roster[PlayerCount]{}, pick=-1, draft=0, cycle=0, num=0, wins[2]{}, losses[2]{}, roundWinner=-1, attack=0, preferred=0;
    float clock=0,elapsed=0,turnTime=0,announced=0,marker=0;
    Token spike;
    Member crew[PlayerCount];
    Finish reason=Finish::None;
    Notice feed[4];
    unsigned randomState=1, sessionSeed=1;
    int eventNo=0, purchases=0, rescues=0, stalls=0, deployments=0, defuses=0, attempts=0, uses=0;
    const char* hint="";
    explicit Match(unsigned seed=12345,bool creator=false);
    void Home();
    bool Play();
    bool Select(int i);
    bool Lock();
    bool Configure(Options x);
    bool Loaded();
    bool Buy(int k,int i=0);
    bool CanBuyArmor(int tier,int i=0)const;
    bool BuyArmor(int tier,int i=0);
    bool BuySkill(int s,int i=0);
    bool CanBuy(int k,int i=0)const;
    bool CanSkill(int s,int i=0)const;
    bool UseSkill(int s,int i=0);
    bool Switch(int slot,int i=0);
    bool Reload(int i=0);
    bool Grip(bool grab,V where);
    bool ToggleSpike();
    bool Interact(int i,float dt,bool holding);
    void Advance(float dt,const Input& in={});
    bool Attack(int i)const{return i/5==attack;}
    static bool Valid(int i){return i>=0&&i<PlayerCount;}
    bool Finished()const;
    int Alive(int team)const;
    int Winner()const{return wins[0]==wins[1]?-1:(wins[0]>wins[1]?0:1);}
    int Site(V p)const;
    float Remaining()const{return spike.Active()?spike.Ttl:clock;}
    void Resolve(int team,Finish why);
    void Hurt(int from,int to,int power);
    void BeginRound();
    void Cancel(int i);
    void Report(const char* text){hint=text;announced=1.65f;}
    void DraftOne();
    void Bot(int i,float dt);
    void Fire(int i,V dir,float slope,V shift,float z);
    unsigned Rand(){unsigned a=randomState;a^=a<<13;a^=a>>17;a^=a<<5;return randomState=a;}
    float Unit(){return (Rand()&65535)/65535.f;}
private:
    void Tick(float dt,const Input& in);
    void Enter(Phase p,float t){phase=p;clock=t;turnTime=0;++eventNo;}
};
} // namespace Frost

