#pragma once
#include "RelayMatch.h"
namespace Frost::ReadyZone {
// Icebox graph revision d9093853. With +Y facing the defending side, screen right is -X.
struct Rect { float left,bottom,right,top;
    bool Contains(V p)const{return p.x>=left&&p.x<=right&&p.y>=bottom&&p.y<=top;}
};
inline constexpr Rect SitesAB[]={{-7480,2260,-5030,3710},{730,1010,2310,2670}};
inline constexpr Rect AttackArea[]={{-7910,-3500,-4010,-1230},{-4010,-3500,-2920,-880},{-2920,-3500,-1240,-1360}};
inline constexpr Rect DefendArea[]={{-8500,2260,-200,6000},{-200,1010,1210,6000},{1210,-680,3300,6000}};
inline constexpr unsigned BlueLine=0x15bbff,RedLine=0xff354f,YellowLine=0xffdf34;
inline bool Applies(const Match& g){
    return g.map.world&&dist(g.map.SitePoint(0),{-5990,3140})<2&&dist(g.map.SitePoint(1),{1510,2530})<2;
}
inline bool Inside(V p,bool attack){
    for(auto r:(attack?AttackArea:DefendArea))if(r.Contains(p))return true;
    return false;
}
inline constexpr V WaitAt[2][5]={
    {{-5822,2516,100},{-4370,2522,100},{-4130,2460,100},{1636,3495,100},{1900,3650,100}},
    {{-5979,-1571,100},{-5447,-1393,100},{-3762,-1235,100},{-4617,-1292,100},{-1857,-1482,100}}};
inline void Prepare(Match& g,float dt,const Input& in){
    for(int i=0;i<PlayerCount;i++){
        auto& m=g.crew[i];const bool atk=g.Attack(i);
        V move{};
        if(!i&&!g.pilot){
            m.ang=in.heading;m.crouched=in.crouch;
            move=(in.move.len2()>1?in.move.norm():in.move)*(m.crouched?154.f:325.f);
        }else{
            const V goal=WaitAt[atk?1:0][i%5];
            m.pathTimer-=dt;
            if(m.pathTimer<=0){
                m.mark=g.map.Waypoint(m.p,goal);
                m.pathTimer=.22f+.013f*i;
            }
            V d=m.mark-m.p;
            if(dist(m.p,goal)>48&&d.len()>2)move=d.norm()*std::min(285.f,d.len()/dt);
            m.ang=move.len2()>1?yaw(move):g.map.world->Heading(atk);
        }
        const V before=m.p;
        auto attempt=[&](V step){
            V next=g.map.Slide(before,step);
            if(!Inside(next,atk)||!Inside((before+next)*.5f,atk))return false;
            for(int j=0;j<PlayerCount;j++)if(j!=i){
                auto other=g.crew[j].p;
                if(std::abs(next.z-other.z)<98&&dist(next,other)<std::min(70.f,dist(before,other)))return false;
            }
            m.p=next;return true;
        };
        V step=move*dt;
        if(step.len2()>0&&!attempt(step)){
            if(step.x==0||!attempt({step.x,0}))if(step.y!=0)attempt({0,step.y});
        }
        m.vel=(m.p-before)*(1.f/dt);
    }
    if(g.spike.Owner>=0)g.spike.Position=g.crew[g.spike.Owner].p;
}
}



