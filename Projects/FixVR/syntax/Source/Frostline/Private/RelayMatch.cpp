#include "RelayMatch.h"
#include "IceReady.h"

namespace Frost {
namespace {
float Pos(float x){return x>0?x:0;}
constexpr int Steps[]={1,-1,Harbour::W,-Harbour::W,Harbour::W+1,Harbour::W-1,-Harbour::W+1,-Harbour::W-1};
bool SkillSlot(int slot){return slot>=0 && slot<Slots;}
}
Library::Library() {
    for(int id=0;id<CatalogSize;id++){
        const auto r=Catalog[id].TeamRole;
        Add(id,0,{Effect::Scan,"Ping",200,2,1,9,true});
        if(r==Role::Control||r==Role::Anchor) Add(id,1,{Effect::Barrier,"Shield",350,1,0,12,true});
        if(r==Role::Lead) Add(id,1,{Effect::Restore,"Patch",300,2,0,12,true});
        if(r==Role::Scout) Add(id,1,{Effect::Sprint,"Rush",250,2,0,10,true});
    }
}
bool Library::Add(int id,int slot,Skill def){
    if(id<0||id>=CatalogSize||!SkillSlot(slot)||def.Cost<0||def.Cost>9000||def.Limit<0||def.Limit>9||
       def.Initial<0||def.Initial>def.Limit||def.Cooldown<0||!std::isfinite(def.Cooldown)||!def.Name||
       (def.Enabled&&(def.Type==Effect::None||def.Limit==0)))return false;
    Reg[id][slot]=def;
    return true;
}
const Skill& Library::Get(int id,int slot)const{
    static const Skill Empty{};
    return id>=0&&id<CatalogSize&&SkillSlot(slot)?Reg[id][slot]:Empty;
}
bool Harbour::Free(V p,float pad){
    if(!(std::abs(p.x)<2350-pad && std::abs(p.y)<1750-pad))return false;
    for(auto& b:Blocks)
        if(std::abs(p.x-b.x)<=b.w*.5f+pad && std::abs(p.y-b.y)<=b.d*.5f+pad)return false;
    return true;
}
float Harbour::Height(V p){
    // Same treads and landing heights as the authored map.
    if(std::abs(std::abs(p.y)-923)<135 && p.x>=-932 && p.x<-356){
        int i=int((p.x+932)/64);
        return std::min(i+1,9-i)*12.f;
    }
    if(std::abs(std::abs(p.y)-942)<212.5f && p.x>=715 && p.x<1205){
        int i=int((p.x-715)/70);
        return std::min(i+1,7-i)*12.f;
    }
    return 0;
}
float Harbour::Ray(V p,V d,float limit,float pad){
    float best=limit;
    const float ix=1.f/(std::abs(d.x)<1e-7f?1e-7f:d.x);
    const float iy=1.f/(std::abs(d.y)<1e-7f?1e-7f:d.y);
    for(auto& b:Blocks){
        const float sx=b.x-p.x,sy=b.y-p.y,ex=b.w*.5f+pad,ey=b.d*.5f+pad;
        float a=(sx-ex)*ix,c=(sx+ex)*ix;
        if(a>c)std::swap(a,c);
        if(c<0||a>best)continue;
        float e=(sy-ey)*iy,f=(sy+ey)*iy;
        if(e>f)std::swap(e,f);
        float enter=std::max(a,e);
        if(std::min(c,f)>=std::max(0.f,enter))best=std::min(best,Pos(enter));
    }
    return best;
}
bool Harbour::Visible(V a,V b,float pad){
    V d=b-a;float l=d.len();
    return l<.01f || Ray(a,d*(1.f/l),l,pad)>=l-.005f;
}
V Harbour::Slide(V start,V d){
    int n=std::clamp(int(d.len()/18)+1,1,64);
    d=d*(1.f/n);
    for(int k=0;k<n;k++){
        V x{start.x+d.x,start.y};
        if(Free(x)&&Height(x)-Height(start)<=17)start=x;
        V y{start.x,start.y+d.y};
        if(Free(y)&&Height(y)-Height(start)<=17)start=y;
    }
    return start;
}
Harbour::Harbour(){
    for(int i=0;i<Size;i++)walk[i]=Free(Node(i),Radius+6);
    for(int i=0;i<Size;i++)if(walk[i]){
        V a=Node(i);
        for(int j=0;j<8;j++){
            int n=i+Steps[j];
            if(n<0||n>=Size||!walk[n])continue;
            V b=Node(n);
            if(dist(a,b)>145||!Visible(a,b,Radius+2))continue;
            bool ok=true;
            float lastZ=Height(a);
            for(int s=1;s<=10;s++){
                float z=Height(a+(b-a)*(.1f*s));
                if(std::abs(z-lastZ)>17)ok=false;
                lastZ=z;
            }
            if(ok)edges[i]|=static_cast<unsigned char>(1<<j);
        }
    }
}
int Harbour::Cell(V p)const{
    const int x=std::clamp(int(std::round(p.x*.01f))+23,0,W-1);
    const int y=std::clamp(int(std::round(p.y*.01f))+17,0,H-1);
    float best=1e12f;int found=-1;
    for(int a=std::max(0,x-3);a<=std::min(W-1,x+3);a++){
        for(int b=std::max(0,y-3);b<=std::min(H-1,y+3);b++){
            int n=a+b*W;
            const float d=(Node(n)-p).len2();
            if(walk[n]&&d<best&&Visible(p,Node(n),Radius-.05f)){found=n;best=d;}
        }
    }
    return found;
}
V Harbour::Waypoint(V from,V to)const{
    auto clear=[&](V v){
        if(!Visible(from,v,Radius-.01f))return false;
        if(std::max(std::abs(from.y),std::abs(v.y))<720)return true;
        const int steps=int(dist(from,v)/20)+1;
        float previous=Height(from);
        for(int s=1;s<=steps;s++){
            float next=Height(from+(v-from)*(float(s)/steps));
            if(next-previous>17)return false;
            previous=next;
        }
        return true;
    };
    if(clear(to))return to;
    int start=Cell(from),end=Cell(to);
    if(start<0||end<0)return start<0?from:Node(start);
    if(start==end)return Node(start);
    std::array<short,Size> prev{};
    std::array<short,Size> list{};
    int count=1;list[0]=short(start);prev[start]=-1;
    for(int j=0;j<count && !prev[end];++j){
        int k=list[j];
        for(int a=0;a<8;a++)if(edges[k]&(1<<a)){
            int n=k+Steps[a];
            if(!prev[n]){prev[n]=short(k+1);list[count++]=short(n);}
        }
    }
    if(!prev[end])return Node(start);
    for(int k=end;k!=start;k=prev[k]-1)if(clear(Node(k)))return Node(k);
    return Node(start);
}

Match::Match(unsigned seed,bool creator):granted(creator),randomState(seed?seed:1){
    for(int i=0;i<CatalogSize;i++)available[i]=Catalog[i].Available;
    Home();
}
void Match::Home(){
    for(int i=0;i<PlayerCount;i++){roster[i]=-1;crew[i]=Member{};}
    for(auto& f:feed)f=Notice{};
    draft=cycle=num=wins[0]=wins[1]=losses[0]=losses[1]=attack=0;
    pick=roundWinner=-1;reason=Finish::None;spike=Token{};
    frozen=spikeOut=false;hint="";elapsed=announced=marker=0;
    purchases=rescues=stalls=deployments=defuses=attempts=uses=0;
    Enter(Phase::Home,0);
}
bool Match::Play(){
    if(phase!=Phase::Home)return false;
    sessionSeed=randomState;
    if(!granted)options=Options{};
    Enter(Phase::Countdown,3);return true;
}
bool Match::Configure(Options o){
    if(!granted||phase!=Phase::Home||!std::isfinite(o.buy)||!std::isfinite(o.round)||!std::isfinite(o.result)||!std::isfinite(o.final))return false;
    options=o;if(options.league)attack=0;
    options.buy=std::clamp(o.buy,3.f,90.f);options.round=std::clamp(o.round,15.f,180.f);
    options.difficulty=std::clamp(o.difficulty,0,3);
    options.result=std::clamp(o.result,1.f,15.f);options.final=std::clamp(o.final,3.f,60.f);
    return true;
}
bool Match::Select(int i){
    if(phase!=Phase::Select||i<0||i>=CatalogSize||!available[i])return false;
    pick=i;return true;
}
bool Match::Lock(){
    if(phase!=Phase::Select||pick<0||pick>=CatalogSize||!available[pick])return false;
    roster[0]=pick;draft=0;
    Enter(Phase::Draft,.18f);return true;
}
void Match::DraftOne(){
    if(phase!=Phase::Draft||draft>=9)return;
    // Alternate teams so that a scarce role isn't exhausted by the first squad.
    int slot=(draft%2==0)?5+draft/2:1+draft/2;
    int counts[2][4]{};bool used[CatalogSize]{};
    for(int n=0;n<PlayerCount;n++){
        if(roster[n]<0||roster[n]>=CatalogSize)continue;
        used[roster[n]]=true;
        ++counts[n/5][int(Profile(roster[n]).TeamRole)];
    }
    int best=-9999,chosen=-1;
    for(int i=0;i<CatalogSize;i++)if(available[i]&&!used[i]){
        int role=int(Profile(i).TeamRole);
        int weight=-1000*counts[slot/5][role]+int(Rand()%100);
        if(weight>best){best=weight;chosen=i;}
    }
    roster[slot]=chosen>=0?chosen:CatalogSize+slot;
    clock=.18f;
    if(++draft==9)Enter(Phase::Ready,1.5f);
}
bool Match::Loaded(){
    if(phase!=Phase::Loading||draft!=9||roster[0]!=pick)return false;
    for(int id:roster)if(id<0||(id<CatalogSize&&!available[id]))return false;
    BeginRound();return true;
}
int Match::Alive(int team)const{
    int a=0;
    for(int i=0;i<PlayerCount;i++)if(i/5==team&&crew[i].alive())++a;
    return a;
}
int Match::Site(V p)const{
    if(ReadyZone::Applies(*this)){
        for(int i=0;i<2;i++)if(ReadyZone::SitesAB[i].Contains(p)&&std::abs(p.z-map.SitePoint(i).z)<95)return i;
        return -1;
    }
    for(int i=0;i<2;i++)if(dist(p,map.SitePoint(i))<=SiteRange && (!map.world||std::abs(p.z-map.SitePoint(i).z)<95))return i;
    return -1;
}
bool Match::Finished()const{
    return options.league ? std::max(wins[0],wins[1])>=13 && std::abs(wins[0]-wins[1])>=2 : wins[0]+wins[1]>=1;
}
void Match::BeginRound(){
    ++num;
    // Quick matches keep the side chosen at the terminal. Regulation starts on attack.
    if(options.league)attack=num<=12?0:num<=24?1:((num-25)&1);
    preferred=int(Rand()%2);
    spike=Token{};spikeOut=false;announced=marker=0;
    for(auto& f:feed)f=Notice{};
    Enter(Phase::Market,options.buy);
    for(int i=0;i<PlayerCount;i++){
        auto& m=crew[i];
        const auto old=m;
        m=Member{};m.id=roster[i];
        m.kills=old.kills;m.deaths=old.deaths;m.score=old.score;m.shots=old.shots;m.hits=old.hits;
        m.plants=old.plants;m.saves=old.saves;
        bool reset=num==1||(options.league && (num==13||num>=25));
        m.bank=reset?(num>=25?4800:3400):old.bank;
        // All players get a small starting pulse tool. The upgraded side format is a paid option.
        m.inventory[0].Issue(0);m.inventory[0].owned=!reset&&old.alive()&&old.inventory[0].owned;
        if(!m.inventory[0].owned){m.inventory[0].magazine=8;m.inventory[0].reserve=24;}
        if(!reset&&old.alive())m.armor=old.armor;
        if(!reset&&old.alive()&&old.inventory[1].owned){
            m.inventory[1].Issue(old.inventory[1].type);m.current=1;m.primary=old.primary;
        }
        for(int j=0;j<Slots;j++)m.charges[j]=registry.Get(m.id,j).Initial;
        int seat=i%5;
        m.p={Attack(i)?-2070.f:2070.f,float((seat==0?0:((seat%2)?-1:1)*((seat+1)/2))*245)};
        m.ang=Attack(i)?0.f:3.14159265f;
        if(map.world){m.p=map.world->Spawn(Attack(i),seat);m.ang=map.world->Heading(Attack(i));}
        m.last=m.p;m.lane=seat>=3?1-preferred:preferred;
        m.think=.021f*i;m.sample=.85f+.03f*i;
        m.dodge=i%2?1.f:-1.f;
        if(i!=0||pilot){
            int k=m.bank>=4100 && seat==2?3:1+int(Rand()%2);
            if(m.primary<0&&(!Buy(k,i)&&!Buy(2,i)))Buy(0,i);
            if(m.bank>=750)BuySkill(1,i);
        }
    }
    spike.Owner=attack*5;
    spike.State=Beacon::Carried;spike.Position=crew[spike.Owner].p;
    crew[spike.Owner].carried=true;
    if(brain)brain->Reset(*this);
    if(num==13){losses[0]=losses[1]=0;}
}
bool Match::CanBuy(int k,int i)const{
    if(!Valid(i)||phase!=Phase::Market||frozen||k<0||k>3)return false;
    const auto& m=crew[i];
    return m.alive()&&m.bank>=Gear[k].Cost&&!(m.purchaseMask&(1<<k))&&
        (k==0?!m.inventory[0].owned:m.primary!=k);
}
bool Match::Buy(int k,int i){
    if(!CanBuy(k,i))return false;
    auto& m=crew[i];m.bank-=Gear[k].Cost;m.purchaseMask|=1<<k;
    m.current=k?1:0;m.inventory[m.current].Issue(k);if(k)m.primary=k;
    m.equipped=m.held=true;m.hasDrop=false;m.reload=m.wait=0;
    ++purchases;
    if(i==0)Report("Equipment linked");
    return true;
}
bool Match::CanBuyArmor(int tier,int i)const{
    if(phase!=Phase::Market||frozen||!Valid(i)||tier<0||tier>=2)return false;
    const auto& m=crew[i];
    return m.alive()&&m.armor<ArmorShop[tier].points&&m.ArmorPrice(tier)>0&&m.bank>=m.ArmorPrice(tier);
}
bool Match::BuyArmor(int tier,int i){
    if(!CanBuyArmor(tier,i))return false;
    auto& m=crew[i];
    m.bank-=m.ArmorPrice(tier);
    m.armorPaid=ArmorShop[tier].price;
    m.armor=float(ArmorShop[tier].points);
    ++purchases;
    return true;
}
bool Match::BuySkill(int s,int i){
    if(!Valid(i)||phase!=Phase::Market||frozen||!SkillSlot(s))return false;
    auto& m=crew[i];const auto& def=registry.Get(m.id,s);
    if(!def.Enabled||def.Type==Effect::None||!m.alive()||m.charges[s]>=def.Limit||m.bank<def.Cost)return false;
    m.bank-=def.Cost;++m.charges[s];return true;
}
bool Match::CanSkill(int s,int i)const{
    if(!Valid(i)||phase!=Phase::Live||frozen||!SkillSlot(s))return false;
    auto& m=crew[i];auto& def=registry.Get(m.id,s);
    return def.Enabled && def.Type!=Effect::None&&m.alive()&&m.charges[s]>0&&m.cooldown[s]<=0&&
        !m.reload&&spike.User!=i&&!(i==0&&spikeOut);
}
bool Match::UseSkill(int s,int i){
    if(!CanSkill(s,i))return false;
    auto& m=crew[i];auto& d=registry.Get(m.id,s);
    switch(d.Type){
        case Effect::Scan:for(int j=0;j<PlayerCount;j++)if(j/5!=i/5&&crew[j].alive()&&dist(m.p,crew[j].p)<1600)crew[j].reveal=4;break;
        case Effect::Restore:if(m.hp>=100)return false;m.hp=std::min(100,m.hp+32);break;
        case Effect::Sprint:m.buff=4.0f;break;
        case Effect::Barrier:m.skillShield=28;break;
        default:return false;
    }
    --m.charges[s];m.cooldown[s]=d.Cooldown;++uses;
    if(i==0)Report(d.Name);
    return true;
}
bool Match::Switch(int slot,int i){
    if(!Valid(i)||frozen||(phase!=Phase::Live&&phase!=Phase::Market)||slot<0||slot>1||
        (i==0&&spikeOut)||spike.User==i)return false;
    auto& m=crew[i];
    if(!m.alive()||m.hasDrop||m.inventory[slot].type<0||m.current==slot)return false;
    m.current=slot;m.reload=0;m.wait=.34f;return true;
}
bool Match::Grip(bool grab,V where){
    auto& m=crew[0];
    if(frozen||!m.alive()||spikeOut||spike.User==0||(phase!=Phase::Live&&phase!=Phase::Market)||m.held==grab)return false;
    if(grab){
        if(m.hasDrop&&(dist(where,m.dropped)>105||dist(m.p,m.dropped)>165||!map.Visible(m.p,m.dropped)))return false;
        m.hasDrop=false;m.held=true;m.wait=.18f;
    }else{
        m.held=false;m.reload=0;m.hasDrop=true;
        m.dropped=map.Slide(m.p,(where-m.p).norm()*std::min(65.f,dist(where,m.p)));
    }
    return true;
}
bool Match::Reload(int i){
    if(!Valid(i)||frozen||phase!=Phase::Live||spike.User==i||(i==0&&spikeOut))return false;
    auto& m=crew[i];if(!m.alive()||!m.held||m.reload>0||m.kind()<0)return false;
    auto& k=m.tool();
    if(k.reserve<=0||k.magazine>=(k.owned?Gear[k.type].Mag:8))return false;
    m.reload=Gear[k.type].Recharge;m.wait=0;
    return true;
}
void Match::Cancel(int i){
    if(!Valid(i)||spike.User!=i)return;
    spike.State=spike.Active()?Beacon::Armed:Beacon::Carried;
    spike.Progress=0;spike.User=-1;
}
bool Match::ToggleSpike(){
    if(phase!=Phase::Live||frozen||!crew[0].alive()||(!crew[0].carried&&Attack(0)))return false;
    Cancel(0);spikeOut=!spikeOut;crew[0].reload=0;return true;
}
bool Match::Interact(int i,float dt,bool holding){
    if(!Valid(i)||phase!=Phase::Live||frozen||dt<0||!std::isfinite(dt))return false;
    auto& m=crew[i];
    if(!m.alive()||!holding){Cancel(i);return false;}
    if(Attack(i)&&spike.State==Beacon::Loose&&dist(spike.Position,m.p)<HoldRange&&map.Visible(m.p,spike.Position)){
        spike.Owner=i;m.carried=true;spike.State=Beacon::Carried;++rescues;
        if(i==0&&!pilot){spikeOut=true;Report("Spike recovered");}
        return true;
    }
    if(spike.User!=-1&&spike.User!=i)return false;
    bool plant=Attack(i)&&spike.Owner==i&&Site(m.p)>=0&&!spike.Active();
    bool defuse=!Attack(i)&&spike.Active()&&dist(m.p,spike.Position)<=HoldRange&&map.Visible(m.p,spike.Position);
    if((!plant&&!defuse)||(i==0&&!pilot&&!spikeOut)){Cancel(i);return false;}
    if(spike.User<0)++attempts;
    spike.User=i;m.reload=0;
    spike.State=plant?Beacon::Deploying:Beacon::Defusing;
    spike.Progress+=dt;
    if(plant&&spike.Progress>=PlantTime){
        spike.Position=m.p;spike.Zone=Site(m.p);
        spike.State=Beacon::Armed;spike.Owner=spike.User=-1;spike.Progress=0;spike.Ttl=PulseTime;
        m.carried=false;++m.plants;++deployments;
        if(i==0)spikeOut=false;
        m.score+=100;
        for(int j=attack*5;j<attack*5+5;j++)crew[j].bank=std::min(9000,crew[j].bank+230);
        Report(spike.Zone?"Site B linked":"Site A linked");
    }else if(defuse&&spike.Progress>=DefuseTime){
        ++m.saves;++defuses;m.score+=125;Resolve(i/5,Finish::Disarmed);
    }
    return true;
}
void Match::Resolve(int team,Finish why){
    if(phase!=Phase::Live||team<0||team>1||why==Finish::None)return;
    roundWinner=team;reason=why;++wins[team];losses[team]=0;losses[1-team]=std::min(3,losses[1-team]+1);
    for(int n=0;n<PlayerCount;n++){
        auto& m=crew[n];m.vel={};m.reload=m.wait=0;
        int income=n/5==team?2950:1450+450*losses[n/5];
        m.bank=std::min(9000,m.bank+income);
        if(n/5==team)m.score+=100;
    }
    spike.State=Beacon::Resolved;spike.User=-1;spikeOut=false;
    Enter(Phase::Debrief,options.result);
}
void Match::Hurt(int from,int to,int power){
    if(phase!=Phase::Live||frozen||!Valid(from)||!Valid(to)||from/5==to/5||power<1)return;
    auto& a=crew[from];auto& b=crew[to];
    if(!a.alive()||!b.alive())return;
    ++a.hits;
    const int shieldHit=std::min(power,b.skillShield);
    b.skillShield-=shieldHit;power-=shieldHit;
    int absorb=std::min(power,int(b.armor));b.armor-=absorb;
    int applied=std::min(b.hp,power-absorb);
    b.hp-=applied;b.hit=.27f;a.score+=applied;a.roundPower+=applied;
    if(from==0)marker=.17f;
    if(b.alive()){
        if(!brain&&b.target<0){b.focus=a.p;b.memory=1.25f;}
        return;
    }
    if(brain)brain->Out(to);
    Cancel(to);
    if(b.carried){
        b.carried=false;spike.Owner=-1;spike.State=Beacon::Loose;spike.Position=b.p;
    }
    if(to==0)spikeOut=false;
    b.task=Job::Out;b.vel={};b.death=.001f;b.reload=0;
    ++b.deaths;++a.kills;++a.roundFrags;a.bank=std::min(9000,a.bank+170);
    for(int j=3;j>0;j--)feed[j]=feed[j-1];
    feed[0]={from,to,a.kind(),4.25f};
    if(Alive(1-attack)==0)Resolve(attack,Finish::Eliminated);
    else if(Alive(attack)==0&&!spike.Active())Resolve(1-attack,Finish::Eliminated);
}
void Match::Fire(int i,V dir,float slope,V shift,float z){
    if(!Valid(i)||phase!=Phase::Live||frozen||spike.User==i||(i==0&&spikeOut))return;
    auto& m=crew[i];
    if(!m.alive()||!m.held||m.kind()<0||m.wait>0||m.reload>0||dir.len2()<.01f)return;
    if(brain&&(i!=0||pilot)&&(!Valid(m.target)||!brain->Direct(*this,i,m.target)))return;
    auto& ammo=m.inventory[m.current];
    if(ammo.magazine<=0){if(!Reload(i)&&m.current!=0)Switch(0,i);return;}
    const auto& kit=Gear[m.kind()];
    ++m.shots;--ammo.magazine;m.flash=.075f;m.wait=kit.Interval;m.burst=std::min(1.f,m.burst+.21f);
    V from=m.p+shift;
    if(!map.Free(from,0)||!map.Visible(m.p,from)||shift.len()>140)from=m.p;
    float jitter=kit.Error*(m.support?.36f:1.f)*(m.crouched?.7f:1.f)*m.burst;
    V d=(i==0&&!pilot)?dir.norm():facing(yaw(dir)+(Unit()*2-1)*jitter);
    float nearT=map.Trace(from,d,z,slope,6200);
    int target=-1;
    for(int j=0;j<PlayerCount;j++)if(j/5!=i/5&&crew[j].alive()){
        if(brain&&(i!=0||pilot)&&!brain->Direct(*this,i,j))continue;
        auto& t=crew[j];V delta=t.p-from;
        float u=delta.dot(d);float altitude=z+u*slope-map.Height(t.p);
        if(u<=0||u>=nearT||altitude<0||altitude>(t.crouched?146:194))continue;
        if((delta-d*u).len2()<35*35){target=j;nearT=u;}
    }
    m.traceEnd=from+d*nearT;
    if(map.world)m.traceEnd.z=z+nearT*slope-120;
    if(target>=0)Hurt(i,target,kit.Power);
}
void Match::SetBrain(BotLogic* adapter){
    brain=adapter;
    for(int i=0;i<PlayerCount;++i){
        auto& m=crew[i];m.target=-1;m.memory=0;m.focus={};m.aimTimer=0;
        m.think=.016f*i;m.pathTimer=0;m.cover=0;m.stuck=0;
    }
    if(brain)brain->Reset(*this);
}
void Match::Engage(int i){
    auto& m=crew[i];
    if(!Valid(m.target))return;
    if(brain&&!brain->Direct(*this,i,m.target))return;
    auto& t=crew[m.target];
    V delta=t.p-m.p;
    m.support=true;
    float probability=.115f+options.difficulty*.085f;
    if(m.kind()==3)probability+=.045f;
    probability+=std::clamp(.075f-delta.len()*.000070f,-.092f,.052f);
    if(t.vel.len()>210)probability*=.58f;
    if(m.vel.len()>120)probability*=.73f;
    const float error=std::min(.90f,50.f/std::max(50.f,delta.len()))+.017f;
    // The original Win64 V1 build consumed the right operand first at this point.
    // Sequence the draws explicitly so inlining, compiler and platform cannot change a seeded replay.
    float angle=0.f;
    if(Unit()>=probability){
        const float sign=Unit()<.5f?1.f:-1.f;
        angle=(error+Unit()*.18f)*sign;
    }
    float z=map.Height(m.p)+128;
    float slope=(map.Height(t.p)+102-z)/std::max(1.f,delta.len());
    Fire(i,facing(m.ang+angle),slope,{},z);
    if(m.kind()!=3 && m.shots%4==0)m.aimTimer=.52f+.39f*Unit();
    if(m.carried&&dist(m.p,map.SitePoint(m.lane))<280)m.aimTimer=.48f;
}
void Match::Bot(int i,float dt){
    if(brain){brain->Step(*this,i,dt);return;}
    auto& m=crew[i];
    if(!m.alive()||phase!=Phase::Live)return;
    const bool att=Attack(i);
    const bool active=spike.Active();
    const bool objective=active?!att:(att&&(spike.Owner==i||spike.State==Beacon::Loose));
    const float speed=(m.buff>0?395.f:320.f);
    m.think-=dt;m.pathTimer-=dt;m.sample-=dt;m.aimTimer=Pos(m.aimTimer-dt);
    m.cover=Pos(m.cover-dt);m.memory=Pos(m.memory-dt);
    if(m.think<=0){
        const float nearPlayer=dist(m.p,crew[0].p);
        m.think=(nearPlayer<1300?.105f:.172f)+.041f*Unit();
        int closest=-1;float best=3600;
        for(int j=0;j<PlayerCount;j++)if(i/5!=j/5&&crew[j].alive()){
            V delta=crew[j].p-m.p;float range=delta.len();
            if(range>best || !map.Visible(m.p,crew[j].p))continue;
            if(turnTime<5.5f && !att && range>1800 && crew[j].flash<=0)continue;
            if(range>900 && crew[j].flash<=0 && crew[j].reveal<=0&&facing(m.ang).dot(delta.norm())<-.4f)continue;
            closest=j;best=range;
        }
        if(m.target!=closest&&closest>=0)m.aimTimer=.43f+.27f*Unit()-.08f*options.difficulty;
        m.target=closest;
        if(closest>=0){
            m.focus=crew[closest].p;m.memory=1.6f;
            if(m.hp<70&&m.cover<=0&&Unit()<.35f&&!objective)m.cover=.8f+.5f*Unit();
            if(Unit()<.13f)UseSkill(1,i);
            if(m.hit>.02f)UseSkill(0,i);
            for(int f=(i/5)*5;f<(i/5)*5+5;f++)if(crew[f].target<0&&dist(crew[f].p,m.p)<800){
                crew[f].focus=m.focus;crew[f].memory=.86f;
            }
        }
        if(!m.tool().magazine||(closest<0&&m.tool().magazine<=Gear[m.kind()].Mag/4)){
            if(!Reload(i)&&m.tool().reserve==0&&m.current==1)Switch(0,i);
        }
    }
    bool channel=false;
    if(objective&&((!active&&m.carried&&Site(m.p)!=-1)||
            (active&&dist(m.p,spike.Position)<HoldRange-6)||
            (spike.State==Beacon::Loose&&dist(m.p,spike.Position)<HoldRange-6))){
        channel=Interact(i,dt,true);
        if(phase!=Phase::Live)return;
    }
    if(channel){
        m.task=att?Job::Link:Job::Disarm;m.crouched=true;m.vel={};m.pathTimer=0;return;
    }
    Cancel(i);m.crouched=false;
    if(m.target>=0&&!crew[m.target].alive())m.target=-1;
    const bool hostile=m.target>=0;
    bool late=active?spike.Ttl<14:clock<16;
    if(m.pathTimer<=0){
        m.pathTimer=.28f+.12f*Unit();
        V offset=facing(i*2.39996f+float(num)*.34f);
        int lane=active?spike.Zone:(att&&spike.Owner>=0&&Site(crew[spike.Owner].p)!=-1?Site(crew[spike.Owner].p):m.lane);
        const V site=map.SitePoint(lane);
        if(objective){
            m.task=active?Job::Disarm:(m.carried?Job::Advance:Job::Recover);
            m.goal=active||!m.carried?spike.Position:site;
            if(!map.world&&m.carried&&m.p.x<-410 && !late)m.goal={-320.f,lane?906.f:-906.f};
        }else if(m.cover>0 && hostile&&!late){
            m.task=Job::FallBack;
            V away=(m.p-m.focus).norm();
            m.goal=map.Slide(m.p,away*215+V{-away.y,away.x}*(220*m.dodge));
        }else if(active){
            m.task=Job::Guard;
            m.goal=map.Slide(spike.Position,offset*(280.f+75.f*(i%3)));
        }else if(!att&&m.memory>0&&!hostile){
            m.task=Job::Pursue;m.goal=m.focus;
        }else if(att){
            m.task=Job::Advance;
            V follow=spike.Owner>=0?crew[spike.Owner].p:spike.Position;
            bool regroup=(turnTime>7 && (i%5<3||late))||turnTime>19;
            m.goal=map.Slide(regroup?follow:site,offset*(160.f+65.f*(i%3)));
            if(!map.world&&spike.Owner==0&&!pilot&&turnTime>9&&follow.x<0)m.goal=map.Slide(site,offset*260);
        }else{
            m.task=Job::Guard;
            m.goal=map.Slide(site,offset*(260.f+120.f*(i%3)));
            if(turnTime>24 && i%5!=1){m.task=Job::Pursue;m.goal=map.Slide(map.world?map.world->Spawn(true,0):V{-1880,0},offset*280);}
        }
        if(hostile&&!objective&&!late&&m.cover<=0){
            V towards=(m.focus-m.p).norm();
            if(Unit()<.22f)m.dodge*=-1;
            float fwd=dist(m.p,m.focus)>1150?165.f:-25.f;
            m.goal=map.Slide(m.p,towards*fwd+V{-towards.y,towards.x}*(137*m.dodge));
        }
        m.mark=map.Waypoint(m.p,m.goal);
    }
    if(m.sample<=0){
        m.sample=.93f;
        if(dist(m.last,m.p)<24&&dist(m.goal,m.p)>93&&!hostile){
            ++m.stuck;++stalls;m.dodge*=-1;
            V divert=facing(Unit()*6.28f);
            m.mark=map.Slide(m.p,divert*(130+55.f*m.stuck));m.pathTimer=.55f;
            if(m.stuck>=3){
                m.lane=1-m.lane;m.stuck=0;m.mark=map.Waypoint(m.p,map.world?map.SitePoint(m.lane):V{400,0});
            }
        }else m.stuck=0;
        m.last=m.p;
    }
    V toward=m.mark-m.p;
    V want=toward.norm()*std::min(speed,toward.len()*7);
    if(hostile&&!objective&&m.cover<=0)want=want*.56f;
    for(int j=0;j<PlayerCount;j++)if(i!=j&&crew[j].alive()){
        V delta=m.p-crew[j].p;
        float l=delta.len();
        if(l<89&&l>.1f)want=want+delta.norm()*((89-l)*4.f);
    }
    if(want.len()>speed)want=want.norm()*speed;
    V before=m.p;
    m.p=map.Slide(before,want*dt);m.vel=(m.p-before)*(1.f/dt);
    if(hostile){
        auto& t=crew[m.target];
        V delta=t.p-m.p;
        m.ang=yaw(delta);
        if(m.aimTimer<=0&&m.wait<=0&&m.reload<=0&&map.Visible(m.p,t.p)){
            Engage(i);
        }
        if(!objective && m.vel.len()<70 && m.reload<=0 && i%2)m.crouched=true;
    }else if(m.memory>0)m.ang=yaw(m.focus-m.p);
    else if(m.vel.len()>18)m.ang=yaw(m.vel);
    else m.ang=att?0.f:3.141593f;
}
void Match::Tick(float dt,const Input& in){
    if(frozen||phase==Phase::Home||phase==Phase::Select||phase==Phase::Loading)return;
    elapsed+=dt;turnTime+=dt;clock=Pos(clock-dt);
    announced=Pos(announced-dt);marker=Pos(marker-dt);
    for(auto& f:feed)f.ttl=Pos(f.ttl-dt);
    if(phase==Phase::Market&&ReadyZone::Applies(*this)){
        ReadyZone::Prepare(*this,dt,in);
        if(clock<=.00001f)for(auto& member:crew){
            member.vel={};member.pathTimer=0;member.mark=member.last=member.p;
        }
    }
    if(phase!=Phase::Live){
        if(clock>.00001f)return;
        switch(phase){
            case Phase::Countdown:Enter(Phase::Select,0);break;
            case Phase::Draft:DraftOne();break;
            case Phase::Ready:Enter(Phase::Loading,0);break;
            case Phase::Market:Enter(Phase::Live,options.round);Report(Attack(0)?"Link the spike at A or B":"Hold both relay sites");break;
            case Phase::Debrief:if(Finished())Enter(Phase::Final,options.final);else BeginRound();break;
            case Phase::Final:Home();break;
            default:break;
        }
        return;
    }
    if(spike.Active()){
        spike.Ttl=Pos(spike.Ttl-dt);
        if(spike.Ttl<=0){Resolve(attack,Finish::Pulse);return;}
    }else if(clock<=0){Resolve(1-attack,Finish::Timeout);return;}
    for(auto& m:crew){
        m.hit=Pos(m.hit-dt);m.flash=Pos(m.flash-dt);m.wait=Pos(m.wait-dt);
        m.burst=Pos(m.burst-dt*1.43f);m.buff=Pos(m.buff-dt);m.reveal=Pos(m.reveal-dt);
        if(!m.alive()){m.death+=dt;continue;}
        for(float& timer:m.cooldown)timer=Pos(timer-dt);
        if(m.reload>0){
            m.reload=Pos(m.reload-dt);
            if(m.reload==0){
                auto& a=m.inventory[m.current];
                int qty=std::min(a.reserve,(a.owned?Gear[a.type].Mag:8)-a.magazine);
                a.magazine+=qty;a.reserve-=qty;
            }
        }
    }
    auto& p=crew[0];
    if(!pilot&&p.alive()){
        p.ang=in.heading;p.support=in.support&&p.held;p.crouched=in.crouch;
        V motion=in.move.len2()>1?in.move.norm():in.move;
        p.vel=motion*(p.crouched?154.f:(p.buff>0?425.f:325.f));
        V np=map.Slide(p.p,p.vel*dt);
        for(int j=1;j<PlayerCount;j++)if(crew[j].alive()&&(!map.world||std::abs(np.z-crew[j].p.z)<98)&&dist(np,crew[j].p)<62){
            V away=(np-crew[j].p).norm();np=map.Slide(np,away*(62-dist(np,crew[j].p)));
        }
        p.vel=(np-p.p)*(1.f/dt);p.p=np;
        bool claimed=Interact(0,dt,in.use||(spikeOut&&in.press));
        if(phase!=Phase::Live)return;
        if(!spikeOut&&!claimed&&in.press&&!in.use)
            Fire(0,in.direction,std::tan(std::clamp(in.pitch,-1.48f,1.48f)),in.originOffset,in.originHeight+map.Height(p.p));
    }
    // Rotate the first thinker to avoid a fixed team advantage.
    int first=cycle++%10;
    for(int j=0;j<PlayerCount&&phase==Phase::Live;j++){
        int i=(j+first)%10;
        if(i||pilot)Bot(i,dt);
    }
    if(spike.Owner>=0)spike.Position=crew[spike.Owner].p;
}
void Match::Advance(float dt,const Input& in){
    if(!(dt>0)||!std::isfinite(dt))return;
    // Bound simulation increments even when a shader is still streaming.
    for(int i=0;dt>.000001f&&i<6000;i++){
        float step=std::min(1.f/30,dt);
        Tick(step,in);dt-=step;
    }
}
} // namespace Frost

