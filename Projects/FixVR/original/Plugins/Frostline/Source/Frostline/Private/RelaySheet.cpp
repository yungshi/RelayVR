#include "RelaySheet.h"
#include "IceReady.h"
#include "Styling/CoreStyle.h"
#include "Rendering/DrawElementTypes.h"
#include "Framework/Application/SlateApplication.h"
#include "Fonts/FontMeasure.h"

namespace Deck {
using namespace Frost;
static FLinearColor Col(unsigned code,float a=1){
    auto c=FLinearColor::FromSRGBColor(FColor((code>>16)&255,(code>>8)&255,code&255));c.A=a;return c;
}
static const auto White=Col(0xf4f8fa),Soft=Col(0xacc5d2),InkDark=Col(0x081521),Night=Col(0x0c1c2b),
    Plate=Col(0x162c3f),Edge=Col(0x385266),Mint=Col(0x54eac8),Red=Col(0xfe4053),Gold=Col(0xffbe6b),
    Ice=Col(0x90deff),Pink=Col(0xff7781);
static FString S(const char* str){return FString(UTF8_TO_TCHAR(str));}
static FString Num(int n){return FString::FromInt(n);}
static FString Time(float v){int secs=FMath::Max(0,FMath::CeilToInt(v));return FString::Printf(TEXT("%02d:%02d"),secs/60,secs%60);}
static FString Callsign(int i){return i<CatalogSize?S(Profile(i).Name).ToUpper():FString::Printf(TEXT("BOT %02d"),i-CatalogSize);}
static FLinearColor Tone(int i){return Col(Profile(i).Color);}
static constexpr float W=1280,H=720;
int32 SRelaySheet::OnPaint(const FPaintArgs&,const FGeometry& g,const FSlateRect&,FSlateWindowElementList& out,int32 base,const FWidgetStyle&,bool)const{
    if(!Data)return base;
    const auto* brush=FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
    const auto& fonts=FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
    auto place=[&](float x,float y,float w,float h){return g.ToPaintGeometry(FVector2f(w,h),FSlateLayoutTransform(FVector2f(x,y)));};
    for(const auto& z:Data->Ink){
        if(z.kind==Stroke::Kind::Text){
            auto f=FCoreStyle::GetDefaultFontStyle((z.style&1)?TEXT("Regular"):TEXT("Bold"),FMath::RoundToInt(z.h));
            FVector2D dims=fonts->Measure(z.str,f);
            if(z.w>0&&dims.X>z.w+1){
                f.Size=FMath::Max(8,FMath::FloorToInt(z.h*z.w/dims.X));dims=fonts->Measure(z.str,f);
            }
            float left=z.x;
            if(z.style&2)left+=(z.w-dims.X)*.5f;
            if(z.style&4)left+=z.w-dims.X;
            FSlateDrawElement::MakeText(out,base+1,place(left,z.y,z.w,dims.Y),z.str,f,ESlateDrawEffect::None,z.tint);
        }else if(z.kind==Stroke::Kind::Block){
            FSlateDrawElement::MakeBox(out,base+1,place(z.x,z.y,z.w,z.h),brush,ESlateDrawEffect::None,z.tint);
        }else{
            TArray<FVector2f> points{{z.x,z.y},{z.w,z.h}};
            FSlateDrawElement::MakeLines(out,base+1,g.ToPaintGeometry(),MoveTemp(points),ESlateDrawEffect::None,z.tint,true,z.weight);
        }
    }
    return base+1;
}
void Sheet::Block(float x,float y,float w,float h,FLinearColor c){
    if(w<=0||h<=0||c.A<=0)return;
    auto& z=Ink.AddDefaulted_GetRef();z.x=x;z.y=y;z.w=w;z.h=h;z.tint=c;
}
void Sheet::Line(float x,float y,float x2,float y2,FLinearColor c,float weight){
    auto& z=Ink.AddDefaulted_GetRef();z.kind=Stroke::Kind::Line;z.x=x;z.y=y;z.w=x2;z.h=y2;z.tint=c;z.weight=weight;
}
void Sheet::Text(float x,float y,float w,float size,const FString& s,FLinearColor c,int style){
    if(s.IsEmpty())return;
    auto& z=Ink.AddDefaulted_GetRef();z.kind=Stroke::Kind::Text;z.x=x;z.y=y;z.w=w;z.h=size;z.str=s;z.style=style;z.tint=c;
}
void Sheet::Frame(float x,float y,float w,float h,FLinearColor c,float l){
    Block(x,y,w,l,c);Block(x,y+h-l,w,l,c);Block(x,y,l,h,c);Block(x+w-l,y,l,h,c);
}
void Sheet::Meter(float x,float y,float w,float h,float r,FLinearColor c){
    Block(x,y,w,h,Edge);Block(x,y,FMath::Clamp(r,0.f,1.f)*w,h,c);
}
void Sheet::Diamond(float x,float y,float s,FLinearColor c,float l){
    Line(x-s,y,x,y-s,c,l);Line(x,y-s,x+s,y,c,l);Line(x+s,y,x,y+s,c,l);Line(x,y+s,x-s,y,c,l);
}
void Sheet::Brand(float x,float y,float s,FLinearColor c){
    Line(x,y+s*.85f,x+s*.48f,y,c,s*.13f);Line(x+s*.48f,y,x+s*.98f,y+s*.85f,c,s*.13f);
    Line(x+s*.27f,y+s*.86f,x+s*.5f,y+s*.46f,c,s*.095f);
    Line(x+s*.48f,y+s*.47f,x+s*.72f,y+s*.87f,c,s*.095f);
    Line(x+s*.01f,y+s*.86f,x+s*.29f,y+s*.86f,c,s*.12f);
    Line(x+s*.69f,y+s*.86f,x+s*.97f,y+s*.86f,c,s*.12f);
}
void Sheet::KitIcon(int k,float x,float y,float s,FLinearColor c){
    float w=(k==0?52:k==3?110:88)*s;
    Block(x,y+14*s,w*.74f,14*s,c);Block(x+w*.72f,y+16*s,w*.28f,6*s,c);
    Line(x+16*s,y+22*s,x+10*s,y+40*s,c,7*s);
    if(k>0){
        Line(x+36*s,y+24*s,x+41*s,y+37*s,c,9*s);
        Block(x-9*s,y+18*s,12*s,14*s,c);
        if(k!=2)Block(x+19*s,y+7*s,(k==3?28:11)*s,6*s,c);
        for(int a=0;a<3;++a)Block(x+(49+a*5)*s,y+17*s,2*s,6*s,InkDark);
    }else Block(x+9*s,y+8*s,19*s,4*s,c);
}
void Sheet::Tag(int id,float x,float y,float s,bool full){
    const auto& p=Profile(id);
    auto c=Tone(id);
    Block(x,y,s,s,Col(p.Color,full?.26f:.09f));
    Frame(x,y,s,s,full?c:Edge,1);
    if(full){
        Block(x+4,y+5,3,s-10,c);Text(x+5,y+s*.19f,s-8,s*.37f,S(p.Code),White,2);
    }else{
        Frame(x+s*.33f,y+s*.42f,s*.36f,s*.28f,Soft,2);
        Frame(x+s*.39f,y+s*.25f,s*.24f,s*.2f,Soft,2);
    }
}
void Sheet::Area(int id,float x,float y,float w,float h,bool enabled){
    if(id==Nothing||!FMath::IsFinite(x)||!FMath::IsFinite(y)||!FMath::IsFinite(w)||!FMath::IsFinite(h)||w<=0.f||h<=0.f)return;
    Areas.Add(Region{id,x,y,w,h,enabled});
}
bool Sheet::IsMenu(const Match& m)const{
    return page!=PageType::Game||!(m.phase==Phase::Live||(m.phase==Phase::Market&&!openShop));
}
int Sheet::At(FVector2D p)const{
    if(!FMath::IsFinite(p.X)||!FMath::IsFinite(p.Y))return Nothing;
    for(int k=Areas.Num()-1;k>=0;k--)if(Areas[k].Contains(p))return Areas[k].Enabled?Areas[k].id:Nothing;
    return Nothing;
}
FVector2D Sheet::Center(int id)const{
    for(auto& r:Areas)if(r.id==id&&r.Enabled)return r.Center();
    return {-1,-1};
}
int Sheet::Step(int dir){
    if(Areas.IsEmpty()||dir==0)return Nothing;
    dir=dir<0?-1:1;
    int old=Areas.IndexOfByPredicate([&](const Region& r){return r.id==focus;});
    if(old<0&&dir<0)old=0;
    for(int i=1;i<=Areas.Num();i++){
        auto& r=Areas[(old+dir*i+Areas.Num()*2)%Areas.Num()];
        if(r.Enabled){focus=r.id;nav=true;return focus;}
    }
    return Nothing;
}
void Sheet::Button(int id,float x,float y,float w,float h,const FString& name,bool primary,bool enabled,int size){
    Area(id,x,y,w,h,enabled);
    bool hi=hover==id&&enabled;
    auto bg=!enabled?Col(0x203040):(primary?(hi?Col(0xff6675):Red):(hi?Col(0x244d5c):Plate));
    Block(x,y,w,h,bg);
    Frame(x,y,w,h,hi?White:primary?Col(0xff697a):Edge,hi?2:1);
    if(hi)Block(x,y,5,h,Mint);
    Text(x+10,y+h*.5f-size*.82f,w-20,size,name,enabled?White:Col(0x8396a8),2);
}
void Sheet::Rail(const FString& label){
    Block(0,0,W,68,Col(0x081521,.95f));Block(0,67,W,1,Edge);
    Brand(38,18,33,Mint);Text(86,17,183,21,TEXT("FROSTLINE"),White);
    Block(268,18,1,32,Edge);
    Text(292,22,555,15,label,Soft);
    Diamond(1060,34,6,Mint,2);
    Text(1079,23,159,13,VR?TEXT("OPENXR   /   VR"):TEXT("LOCAL   /   PC"),White,4);
}
void Sheet::HomePage(const Match& m){
    for(int i=0;i<24;i++)Block(i*29,0,30,H,Col(0x061523,.97f*FMath::Clamp((24-i)/11.f,0.f,1.f)));
    Rail(ice?TEXT("RELAY    /    ICEBOX"):TEXT("RELAY    /    BREAKWATER"));
    Text(65,125,433,15,TEXT("01     /     ARCTIC TRANSMISSION"),Mint);
    Text(57,157,582,68,TEXT("FROSTLINE"),White);
    Text(65,269,530,28,TEXT("R E L A Y"),Mint);
    Block(67,337,58,4,Red);
    Text(67,367,485,19,m.options.league?TEXT("5v5    /    Two sites    /    Regulation"):TEXT("5v5    /    Two sites    /    One round"),White);
    Text(67,408,486,15,m.options.league?TEXT("Swap sides after 12 rounds. Win by two."):m.Attack(0)?TEXT("Take the spike to A or B. Hold the link."):TEXT("Hold both sites. Defuse the spike before time runs out."),Soft,1);
    if(m.phase==Phase::Countdown){
        Text(66,474,398,23,TEXT("CREW SELECTION IN"),White);
        Text(454,453,100,50,Num(FMath::CeilToInt(m.clock)),Mint);
        Meter(67,555,450,6,1-m.clock/3.f,Mint);
        Button(Back,67,588,225,49,TEXT("CANCEL"));
    }else{
        Button(Play,67,470,448,85,TEXT("PLAY"),true,true,31);
        Line(450,503,464,513,White,3);Line(464,513,450,523,White,3);
        Button(Settings,67,576,202,54,TEXT("SETTINGS"));
        Button(Help,281,576,117,54,TEXT("GUIDE"));
        Button(Quit,410,576,105,54,TEXT("EXIT"));
        if(m.granted)Button(Rules,972,91,261,50,TEXT("CREATOR   /   RULES"));
        if(m.options.league||m.pilot){
            Text(67,663,480,13,m.options.league?TEXT("REGULATION    /    FIRST TO 13"):TEXT("SPECTATOR    /    BOT MATCH"),Soft);
        }else{
            Button(QuickAttack,67,644,218,51,m.Attack(0)?TEXT("ATTACK   /   ON"):TEXT("ATTACK"),m.Attack(0));
            Button(QuickDefense,297,644,218,51,m.Attack(0)?TEXT("DEFEND"):TEXT("DEFEND   /   ON"),!m.Attack(0));
        }
    }
    Block(953,621,280,57,Col(0x081521,.89f));Block(953,621,4,57,Mint);
    Text(972,630,243,13,TEXT("NORTH PORT    /    07"),White);
    Text(972,653,243,11,ice?TEXT("ICEBOX   /   POLAR STATION"):TEXT("BREAKWATER   +   72° 14' N"),Mint);
}
void Sheet::DraftPage(const Match& m){
    bool choose=m.phase==Phase::Select;
    Rail(choose?TEXT("02    /    SELECT YOUR UNIT"):TEXT("03    /    ASSEMBLING CREWS"));
    Block(26,90,449,608,Col(0x081521,.965f));Block(26,90,449,3,Mint);
    Text(48,108,260,22,TEXT("CREW INDEX"),White);
    int count=0;for(bool a:m.available)count+=a;
    Text(301,114,152,13,Num(count)+TEXT(" / 21   ONLINE"),Mint,4);
    for(int j=0;j<CatalogSize;j++){
        int x=47+(j%3)*138,y=157+(j/3)*65;
        bool on=m.available[j],active=m.pick==j;
        auto c=Tone(j);
        bool hi=choose&&hover==Select+j;
        if(choose)Area(Select+j,x,y,130,57,on);
        Block(x,y,130,57,active?Col(Profile(j).Color,.38f):hi?Col(0x28455a):on?Plate:Col(0x101f2c));
        Frame(x,y,130,57,active?c:hi?Mint:Edge,active||hi?2:1);
        Tag(j,x+7,y+10,37,on);
        Text(x+50,y+7,74,12,Callsign(j),on?White:Soft);
        Text(x+50,y+31,75,10,on?S(Profile(j).Origin):TEXT("LOCKED"),on?c:Soft,1);
    }
    Button(Back,47,625,405,48,TEXT("BACK TO PORT"));
    int chosen=m.pick==-1?8:m.pick;
    auto c=Tone(chosen);
    Block(496,528,415,170,Col(0x081521,.95f));Block(496,528,415,3,c);
    Text(516,542,201,23,Callsign(chosen),White);
    Text(697,552,194,14,S(Roles[int(Profile(chosen).TeamRole)]).ToUpper(),c,4);
    static const TCHAR* About[]={TEXT("Control space with scans and shielding."),TEXT("Scout a route and patch damage."),TEXT("Protect the link with a shield."),TEXT("Reach the next relay with a burst of speed.")};
    Text(516,589,377,14,About[int(Profile(chosen).TeamRole)],Soft,1);
    if(choose){
        Button(Lock,514,627,282,51,TEXT("LOCK IN"),true,m.pick>=0,17);
        Button(Rotate,805,627,88,51,rotating?TEXT("STOP"):TEXT("SPIN"),false,true,12);
    }else{
        Text(514,625,366,15,m.draft==9?TEXT("10 / 10    READY"):TEXT("LINKING    ")+Num(m.draft+1)+TEXT(" / 10"),Mint);
        Meter(514,663,377,6,(m.draft+1)/10.f,Mint);
    }
    Block(932,90,322,608,Col(0x081521,.96f));
    for(int side=0;side<2;side++){
        int top=105+side*294;auto tint=side?Pink:Mint;
        Text(953,top,236,17,side?TEXT("RIVAL CREW"):TEXT("YOUR CREW"),tint);
        for(int i=0;i<5;i++){
            int slot=i+5*side,v=m.roster[slot];
            if(slot==0&&choose)v=m.pick;
            int y=top+42+48*i;
            Block(953,y,280,42,Plate);
            if(v<0){Text(969,y+10,201,13,slot==0?TEXT("SELECT A UNIT"):TEXT("OPEN    /    0")+Num(i+1),Soft);continue;}
            Tag(v,959,y+4,33);
            Text(1002,y+9,103,14,Callsign(v),White);
            Text(1096,y+12,126,11,slot==0?TEXT("YOU"):v>=CatalogSize?TEXT("Training"):S(Roles[int(Profile(v).TeamRole)]),slot==0?Mint:Soft,4);
        }
    }
}
void Sheet::ShopPage(const Match& m){
    const auto& p=m.crew[0];
    Block(0,0,W,H,Col(0x050e1b,.62f));Rail(TEXT("EQUIPMENT    /    ROUND ")+Num(m.num));
    Block(56,91,1168,558,Col(0x0a1927,.98f));Frame(56,91,1168,558,Edge);
    Text(88,114,470,28,TEXT("PREPARATION"),White);
    Text(614,117,285,21,Num(p.bank)+TEXT("   CR"),Mint,4);
    Text(973,106,210,31,Time(m.clock),m.clock<=5?Pink:White,4);
    Text(88,178,378,13,TEXT("LOADOUT     /     CHOOSE A TOOL"),Soft);
    Text(818,178,354,13,TEXT("ABILITY SLOTS"),Soft);
    for(int j=0;j<4;j++){
        int x=88+(j%2)*351,y=211+(j/2)*151;
        auto& k=Gear[j];
        bool got=j==0?p.inventory[0].owned:p.primary==j;
        bool can=m.CanBuy(j);
        auto c=got?Mint:can?White:Soft;
        Area(Buy+j,x,y,337,136,can);
        Block(x,y,337,136,hover==Buy+j?Col(0x285366):got?Col(0x174644):Plate);
        Frame(x,y,337,136,hover==Buy+j?White:got?Mint:Edge,2);
        Text(x+16,y+9,187,20,S(k.Name).ToUpper(),c);
        Text(x+192,y+15,127,14,got?TEXT("OWNED"):k.Cost==0?FString(TEXT("FREE")):Num(k.Cost)+TEXT(" CR"),got?Mint:can?Gold:Soft,4);
        KitIcon(j,x+25,y+51,1.25f,c);
        Text(x+15,y+103,156,11,S(k.Style),c,1);
        Text(x+152,y+57,165,13,Num(k.Mag)+TEXT(" / ")+Num(k.Spare)+TEXT("   CELL"),Soft,4);
        Text(x+130,y+96,189,13,got?TEXT("IN GEAR"):can?(k.Cost==0?TEXT("EQUIP"):TEXT("BUY   +")):p.bank<k.Cost?TEXT("LOW CREDIT"):TEXT("ALREADY BOUGHT"),c,4);
    }
    static const TCHAR* slots[]={TEXT("A"),TEXT("B"),TEXT("X"),TEXT("Y")};
    for(int k=0;k<4;k++){
        auto& s=m.registry.Get(p.id,k);int y=211+k*76;
        bool can=s.Enabled&&p.charges[k]<s.Limit&&p.bank>=s.Cost;
        Area(Upgrade+k,818,y,366,62,can);
        Block(818,y,366,62,hover==Upgrade+k?Col(0x24505b):s.Enabled?Plate:Col(0x102334));
        Frame(832,y+11,40,40,s.Enabled?Mint:Edge);
        Text(832,y+17,40,16,slots[k],s.Enabled?Mint:Soft,2);
        Text(888,y+9,132,15,S(s.Name),s.Enabled?White:Soft);
        Text(888,y+34,117,11,s.Enabled?Num(p.charges[k])+TEXT(" / ")+Num(s.Limit):TEXT("UNAVAILABLE"),Soft,1);
        if(s.Enabled)Text(988,y+19,177,15,p.charges[k]==s.Limit?TEXT("FULL"):Num(s.Cost)+TEXT(" CR  +"),can?Gold:Soft,4);
    }
    for(int tier=0;tier<2;tier++){
        const int x=88+tier*351,y=516,id=ArmorBuy+tier;
        const auto& offer=ArmorShop[tier];
        const bool owned=p.armor==offer.points,lower=p.armor>offer.points,can=m.CanBuyArmor(tier);
        const int cost=p.ArmorPrice(tier);
        const auto tint=owned?Mint:can?White:Soft;
        Area(id,x,y,337,91,can);
        Block(x,y,337,91,hover==id?Col(0x285366):owned?Col(0x174644):Plate);
        Frame(x,y,337,91,hover==id?White:owned?Mint:Edge,2);
        Text(x+16,y+10,185,16,tier?TEXT("HEAVY ARMOR"):TEXT("LIGHT ARMOR"),tint);
        Text(x+197,y+12,124,14,owned?FString(TEXT("EQUIPPED")):lower?FString(TEXT("LOCKED")):Num(cost)+TEXT(" CR"),owned?Mint:can?Gold:Soft,4);
        Text(x+16,y+40,150,21,Num(offer.points)+TEXT(" AP"),tint);
        Text(x+146,y+49,175,13,owned?TEXT("ACTIVE"):lower?TEXT("HEAVY ACTIVE"):!can?TEXT("LOW CREDIT"):p.armorPaid?TEXT("UPGRADE  +"):TEXT("BUY   +"),tint,4);
    }
    Text(88,616,690,13,TEXT("IN HAND   /   ")+S(Gear[p.kind()].Name).ToUpper()+TEXT("      ARMOR   /   ")+Num(int(p.armor)),Mint);

    Button(Close,818,536,366,73,TEXT("RETURN TO FIELD"),true);
    Text(59,663,1113,14,VR?TEXT("Menu opens the shop during preparation. Purchases carry over if you survive."):TEXT("B opens the shop during preparation. Purchases carry over if you survive."),White,1);
}
void Sheet::Dialog(const Match& m){
    Block(0,0,W,H,Col(0x06121f,.62f));
    Block(262,60,756,595,Col(0x0b1a2a,.985f));Frame(262,60,756,595,Edge,2);Block(262,60,756,4,Mint);
    bool main=m.phase==Phase::Home;
    auto heading=[&](const TCHAR* str){Text(310,87,650,27,str,White);};
    auto row=[&](int j,int id,const TCHAR* label,const FString& value){
        int y=page==PageType::Preferences?137+53*j:149+58*j;
        Text(312,y+9,316,17,label,Soft);
        Button(id,660,y,309,47,value,false,true,15);
    };
    switch(page){
    case PageType::Preferences:{
        heading(TEXT("SETTINGS"));
        static const TCHAR* modes[]={TEXT("Simulator  /  Low"),TEXT("Quest 2"),TEXT("PC VR"),TEXT("PC VR  /  High")};
        row(0,Visuals,TEXT("Graphics"),modes[prefs.quality]);
        row(1,Volume,TEXT("Output level"),Num(prefs.volume*10)+TEXT("%"));
        row(2,Music,TEXT("Menu music"),prefs.music?TEXT("On"):TEXT("Off"));
        row(3,Hand,TEXT("Dominant hand"),prefs.southpaw?TEXT("Left"):TEXT("Right"));
        row(4,Turn,TEXT("Turning"),prefs.smooth?TEXT("Continuous"):TEXT("Snap 30 deg"));
        row(5,Pace,TEXT("Movement"),prefs.speed==1?TEXT("Standard"):prefs.speed==2?TEXT("Fast"):TEXT("Gentle"));
        row(6,Comfort,TEXT("Turn vignette"),prefs.comfort?TEXT("On"):TEXT("Off"));
        row(7,BotVersion,TEXT("Bot behavior"),prefs.v2?TEXT("V2   /   Adaptive"):TEXT("V1   /   Classic"));
        break;
    }
    case PageType::Admin:
        heading(TEXT("CREATOR    /    EDITOR ONLY"));
        if(m.granted){
            row(0,Regular,TEXT("Rules"),m.options.league?TEXT("Regulation"):TEXT("One round"));
            row(1,Prep,TEXT("Preparation"),Time(m.options.buy));
            row(2,Length,TEXT("Round time"),Time(m.options.round));
            row(3,Level,TEXT("Bot level"),Num(1+m.options.difficulty)+TEXT(" / 4"));
            row(4,Watch,TEXT("Player seat"),m.pilot?TEXT("Autopilot"):TEXT("Human"));
            row(5,Debug,TEXT("Diagnostics"),prefs.diagnostics?TEXT("On"):TEXT("Off"));
            Text(312,517,660,14,TEXT("Regulation swaps after 12. At 12-12, alternate sides until a two-round lead."),Mint,1);
        }
        break;
    case PageType::Guide:{
        heading(TEXT("FIELD GUIDE"));
        static const TCHAR* keys[]={TEXT("WASD  /  mouse"),TEXT("Click  /  right click"),TEXT("G  /  mouse wheel or Q"),TEXT("R  /  F"),TEXT("1  2  3  4"),TEXT("B  /  P"),TEXT("Tab  /  C")};
        static const TCHAR* touch[]={TEXT("Left  /  right stick"),TEXT("Main  /  other trigger"),TEXT("Grip  /  other trigger tap"),TEXT("Right  /  left stick click"),TEXT("A  B  X  Y"),TEXT("Menu  /  hold Menu"),TEXT("Other trigger + grip")};
        static const TCHAR* info[]={TEXT("Move  /  turn"),TEXT("Select or fire  /  change tool"),TEXT("Drop or recover  /  switch"),TEXT("Recharge  /  spike"),TEXT("Abilities, if available"),TEXT("Shop  /  pause"),TEXT("Scoreboard  /  crouch")};
        for(int i=0;i<7;i++){
            Block(311,152+i*49,660,42,i%2?Night:Plate);
            Text(323,160+i*49,280,14,VR?touch[i]:keys[i],Mint);
            Text(622,160+i*49,335,14,info[i],White,1);
        }
        Text(312,510,657,14,TEXT("In the site ring, select the spike. Hold the main trigger to link or defuse."),Soft,1);
        Text(312,538,657,14,TEXT("Release to cancel. A dropped spike can be picked up by your crew."),Soft,1);
        break;
    }
    case PageType::AskExit:case PageType::AskHome:
        heading(page==PageType::AskExit?TEXT("EXIT FROSTLINE?"):TEXT("LEAVE MATCH?"));
        Text(312,201,663,19,TEXT("Current round progress will be lost."),Soft,1);
        Button(page==PageType::AskExit?YesExit:YesHome,312,334,655,73,page==PageType::AskExit?TEXT("EXIT"):TEXT("LEAVE MATCH"),true);
        break;
    default:
        heading(TEXT("PAUSED"));
        Button(Continue,312,164,655,66,TEXT("RESUME"),true);
        Button(Settings,312,245,315,60,TEXT("SETTINGS"));
        Button(Help,651,245,316,60,TEXT("GUIDE"));
        Button(Recenter,312,321,655,60,TEXT("RECENTER MENU"));
        Button(GoHome,312,398,655,60,TEXT("RETURN TO PORT"));
        Button(Quit,312,475,655,60,TEXT("EXIT GAME"));
        break;
    }
    Button(Back,312,578,655,51,main?TEXT("BACK TO PORT"):TEXT("BACK"));
}
void Sheet::Radar(const Match& m){
    int x=VR?94:28,y=VR?136:26;const float s=m.map.world?.0172f:.043f;
    Block(x,y,218,169,Col(0x081523,.86f));Frame(x,y,218,169,Edge);
    const bool iceMap=ReadyZone::Applies(m);
    auto place=[&](V p){if(iceMap)return FVector2f(x+109-(p.x+2550)*s,y+84-(p.y-1180)*s);
        return FVector2f(x+109+(p.x+(m.map.world?2480:0))*s,y+84+(p.y-(m.map.world?1210:0))*s);};
    if(iceMap){
        static constexpr uint8 tiles[][3]={
#include "HudIceSpans.inl"
        };
        for(const auto& tile:tiles)Block(x+tile[0],y+tile[1],tile[2],3,Col(0x8197a4,.62f));
        auto area=[&](ReadyZone::Rect r,unsigned tint,float opacity){
            auto a=place({r.right,r.top}),b=place({r.left,r.bottom});
            Block(a.X,a.Y,b.X-a.X,b.Y-a.Y,Col(tint,opacity));
        };
        if(m.phase==Phase::Market){
            for(auto r:ReadyZone::AttackArea)area(r,ReadyZone::BlueLine,.42f);
            for(auto r:ReadyZone::DefendArea)area(r,ReadyZone::RedLine,.38f);
        }
        for(auto r:ReadyZone::SitesAB)area(r,ReadyZone::YellowLine,.65f);
    }
    if(!m.map.world)for(auto& b:Blocks){
        auto v=place({float(b.x),float(b.y)});Block(v.X-b.w*s*.5f,v.Y-b.d*s*.5f,b.w*s,b.d*s,Edge);
    }
    for(int i=0;i<2;i++){
        auto v=place(m.map.SitePoint(i));
        Diamond(v.X,v.Y,11,Gold,1);
        Text(v.X-8,v.Y-8,16,10,i?TEXT("B"):TEXT("A"),Gold,2);
    }
    for(int i=9;i>=0;i--){
        auto& p=m.crew[i];if(!p.alive()||(i>=5&&p.reveal<=0))continue;
        auto v=place(p.p);auto c=i?(i<5?Mint:Pink):White;
        Block(v.X-3,v.Y-3,6,6,c);
        if(i==0){V dir=facing(p.ang)*(iceMap?-1.f:1.f);Line(v.X,v.Y,v.X+dir.x*13,v.Y+dir.y*13,c,2);}
    }
    if(m.spike.Active()||m.Attack(0)||m.spike.State==Beacon::Loose){
        auto v=place(m.spike.Position);Diamond(v.X,v.Y,7,m.spike.Active()?Pink:Gold);
    }
}
void Sheet::Board(const Match& m){
    Block(160,148,960,386,Col(0x081421,.967f));Frame(160,148,960,386,Edge,2);
    for(int side=0;side<2;side++){
        int left=184+side*477;auto c=side?Pink:Mint;
        Text(left,167,220,18,side?TEXT("RIVAL CREW"):TEXT("YOUR CREW"),c);
        Text(left+184,175,50,11,TEXT("K"),Soft,2);Text(left+242,175,50,11,TEXT("D"),Soft,2);
        Text(left+292,175,77,11,TEXT("HIT %"),Soft,2);Text(left+369,175,57,11,TEXT("PTS"),Soft,4);
        for(int n=0;n<5;n++){
            int idx=side*5+n;auto& a=m.crew[idx];int y=210+n*60;
            Block(left,y,433,52,idx==0?Col(0x204b50):Plate);
            Tag(a.id,left+7,y+7,38);
            Text(left+58,y+15,117,15,Callsign(a.id),White);
            Text(left+184,y+14,50,15,Num(a.kills),White,2);
            Text(left+242,y+14,50,15,Num(a.deaths),Soft,2);
            Text(left+292,y+14,77,15,a.shots?Num(100*a.hits/a.shots)+TEXT("%"):TEXT("--"),Soft,2);
            Text(left+369,y+14,57,15,Num(a.score),c,4);
        }
    }
}
void Sheet::HUD(const Match& m){
    auto& me=m.crew[0];auto& p=m.crew[watched];
    bool live=m.phase==Phase::Live;
    const int top=VR?55:20,bottom=VR?564:616;
    Radar(m);
    if(prefs.comfort&&comfort>.01f){
        for(int i=0;i<9;i++){
            auto tint=Col(0x020914,comfort*(9-i)*.054f);
            Block(i*12,0,12,H,tint);Block(W-(i+1)*12,0,12,H,tint);
            Block(0,i*7,W,7,tint);Block(0,H-(i+1)*7,W,7,tint);
        }
    }
    const auto ink=Col(0x07131e,.86f);
    const auto muted=Col(0x94a7b5);
    const auto warning=m.spike.Active()||m.Remaining()<=10?Pink:White;
    Block(566,top,148,68,ink);
    Text(568,top+1,144,27,Time(m.Remaining()),warning,2);
    FString phaseText=m.spike.Active()?TEXT("SPIKE"):!live?TEXT("BUY"):m.Attack(0)?TEXT("ATK"):TEXT("DEF");
    Text(568,top+42,144,12,phaseText+TEXT("   /   R")+Num(m.num),Soft,2);
    for(int side=0;side<2;side++){
        const auto tint=side?Pink:Mint;
        const int start=side?775:295,scoreX=side?718:512;
        Block(scoreX,top,50,46,ink);
        Text(scoreX,top+4,50,22,Num(m.wins[side]),tint,2);
        for(int seat=0;seat<5;seat++){
            const auto& member=m.crew[side*5+seat];
            const int cx=start+seat*43;
            const bool alive=member.alive();
            Block(cx,top,39,45,ink);
            Block(cx,top+41,39,4,alive?tint:Edge);
            Text(cx,top+7,39,15,S(Profile(member.id).Code),alive?White:muted,2);
            if(!alive){
                Line(cx+4,top+3,cx+35,top+37,muted,2);
                Line(cx+4,top+37,cx+35,top+3,muted,2);
            }else if(!side&&seat==watched)Frame(cx,top,39,45,White,1);
        }
        Block(start,top+47,211,21,ink);
        Text(start,top+48,211,11,FString(side?TEXT("RIVALS   "):TEXT("ALLIES   "))+Num(m.Alive(side))+TEXT(" / 5"),tint,2);
    }
    if(!live)Button(Market,507,top+88,266,52,VR?TEXT("MENU   /   SHOP"):TEXT("B    /    SHOP"));
    else if(m.announced>0){
        Block(421,top+81,438,39,Col(0x0b1a2a,.92f));
        Text(434,top+88,412,15,S(m.hint),White,2);
    }
    auto& token=m.spike;
    FString state=token.Active()?FString(TEXT("LINKED  /  "))+FString(token.Zone?TEXT("B"):TEXT("A")):
        token.State==Beacon::Loose?TEXT("SPIKE DOWN"):me.carried?TEXT("SPIKE   /   YOU"):m.Attack(0)?TEXT("SPIKE   /   ALLY"):TEXT("HOLD A + B");
    Block(488,bottom-55,304,40,Col(0x081523,.92f));
    Text(500,bottom-47,280,14,state,token.Active()?Pink:Gold,2);
    if(token.User>=0){
        Block(457,415,366,64,Col(0x081523,.94f));
        bool off=token.State==Beacon::Defusing;
        Text(464,424,352,14,off?TEXT("DEFUSING"):TEXT("LINKING"),White,2);
        Meter(472,460,336,6,token.Progress/(off?DefuseTime:PlantTime),off?Ice:Gold);
    }else if(live&&me.alive()&&(m.spikeOut||(!me.held)||me.reload>0||
        (me.carried&&m.Site(me.p)>=0)||(!m.Attack(0)&&token.Active()&&dist(me.p,token.Position)<=HoldRange))){
        FString guide=m.spikeOut?(m.Attack(0)&&m.Site(me.p)<0?TEXT("ENTER A OR B"):VR?TEXT("HOLD TRIGGER"):TEXT("HOLD CLICK")):!me.held?
            (VR?TEXT("GRIP NEAR TOOL TO RECOVER"):TEXT("G    /    RECOVER")):me.reload>0?TEXT("RECHARGING"):VR?TEXT("CLICK LEFT STICK FOR SPIKE"):TEXT("F    /    SPIKE");
        Block(460,427,360,44,Col(0x081523,.93f));Text(471,434,338,16,guide,Gold,2);
        if(me.reload>0)Meter(463,466,354,4,1-me.reload/Gear[me.kind()].Recharge,Mint);
    }
    if(!VR&&me.alive()&&me.held&&!m.pilot&&!m.spikeOut&&m.spike.User!=0&&me.reload<=0&&!m.frozen){
        Line(631,360,649,360,ink,5);Line(640,351,640,369,ink,5);
        Line(631,360,649,360,Mint,2);Line(640,351,640,369,Mint,2);
    }
    if(!VR&&m.marker>0)for(int i:{-1,1})for(int j:{-1,1})Line(640+i*9,360+j*9,640+i*15,360+j*15,Mint,2);
    for(int k=0;k<4;k++){
        auto& f=m.feed[k];
        if(f.ttl<=0)continue;
        int x=VR?911:964,y=top+80+k*39;
        Block(x,y,266,34,Col(0x081523,.92f));
        Text(x+10,y+7,96,13,Callsign(m.crew[f.from].id),f.from<5?Mint:Pink);
        Text(x+107,y+10,52,10,S(Gear[f.kind].Name),Soft,2);
        Text(x+166,y+7,88,13,Callsign(m.crew[f.to].id),f.to<5?Mint:Pink,4);
    }
    if(me.hit>0&&me.alive())Frame(3,3,W-6,H-6,Col(0xff3949,me.hit*2.7f),7);
    const int healthX=VR?110:43,ammoX=1280-healthX-246;
    const auto vitality=p.hp<=35?Pink:Mint;
    Block(healthX,bottom,246,76,ink);
    Text(healthX+14,bottom+3,82,31,Num(p.hp),p.hp<=35?Pink:White);
    Text(healthX+101,bottom+11,129,14,p.Protection()>0?TEXT("SHIELD +")+Num(p.Protection()):TEXT("HP"),vitality,4);
    Text(healthX+101,bottom+34,129,12,Num(p.bank)+TEXT(" CR"),Gold,4);
    Meter(healthX+14,bottom+60,216,6,p.hp*.01f,vitality);
    static const TCHAR* taps[]={TEXT("A"),TEXT("B"),TEXT("X"),TEXT("Y")};
    for(int k=0;k<4;k++){
        auto& def=m.registry.Get(p.id,k);int x=450+k*96;
        bool can=m.CanSkill(k,watched);
        Block(x,bottom,92,76,ink);Block(x,bottom+70,92,4,can?Mint:Edge);
        Text(x+4,bottom+8,84,15,def.Enabled?S(def.Name):TEXT("OFF"),can?White:Soft,2);
        FString key=VR?FString(taps[k]):Num(k+1);
        Text(x+4,bottom+37,84,15,def.Enabled?(p.cooldown[k]>0?Num(FMath::CeilToInt(p.cooldown[k]))+TEXT("s"):key+TEXT("   x")+Num(p.charges[k])):key,can?Mint:Soft,2);
    }
    Block(ammoX,bottom,246,76,ink);
    const auto& ammo=p.tool();
    Text(ammoX+12,bottom+3,220,28,Num(ammo.magazine)+TEXT(" / ")+Num(ammo.reserve),ammo.magazine<=5?Pink:White,4);
    Text(ammoX+13,bottom+47,111,12,p.kind()>=0?S(Gear[p.kind()].Name).ToUpper():TEXT("--"),Soft);
    Text(ammoX+120,bottom+47,112,12,p.reload>0?TEXT("RELOAD"):!p.held?TEXT("DROPPED"):p.support?TEXT("LINKED"):TEXT("READY"),Mint,4);
    if(!me.alive()||m.pilot){
        Block(423,bottom-108,434,43,Col(0x081523,.96f));
        Text(432,bottom-100,416,14,TEXT("WATCHING   /   ")+Callsign(p.id)+(m.pilot?TEXT("    [AUTO]"):TEXT("    [NEXT]")),White,2);
    }
    if(showStats)Board(m);
}
void Sheet::Results(const Match& m){
    bool full=m.phase==Phase::Final;
    bool won=(full?m.Winner():m.roundWinner)==0;
    Block(0,0,W,H,Col(0x061320,.71f));Rail(full?TEXT("MATCH REPORT"):TEXT("ROUND REPORT   /   ")+Num(m.num));
    if(full){
        Text(180,78,920,32,(won?FString(TEXT("VICTORY")):FString(TEXT("DEFEAT")))+TEXT("     /     ")+Num(m.wins[0])+TEXT("   -   ")+Num(m.wins[1]),won?Mint:Pink,2);
        Board(m);
        Button(GoHome,417,559,446,69,TEXT("RETURN TO PORT"),true,true,19);
        Text(340,650,600,14,TEXT("Automatic return in ")+Num(FMath::CeilToInt(m.clock))+TEXT(" s"),Soft,2);
    }else{
        Block(222,173,836,367,Col(0x081523,.96f));Block(222,173,836,5,won?Mint:Red);
        Text(245,204,790,37,won?TEXT("ROUND WON"):TEXT("ROUND LOST"),won?Mint:Pink,2);
        Text(245,282,790,29,Num(m.wins[0])+TEXT("    /    ")+Num(m.wins[1]),White,2);
        Text(245,351,790,18,S(FinishNames[int(m.reason)]).ToUpper(),White,2);
        auto& me=m.crew[0];
        Text(252,403,776,16,Num(me.roundFrags)+TEXT(" KO      /      ")+Num(me.roundPower)+TEXT(" DAMAGE      /      ")+Num(me.bank)+TEXT(" CR"),Soft,2);
        Text(254,472,772,14,(m.Finished()?FString(TEXT("MATCH REPORT")):FString(TEXT("NEXT ROUND")))+TEXT(" IN ")+Num(FMath::CeilToInt(m.clock)),Mint,2);
    }
}
void Sheet::Draw(const Match& m){
    Ink.Reset();Areas.Reset();
    if(page!=PageType::Game)Dialog(m);
    else switch(m.phase){
        case Phase::Home:case Phase::Countdown:HomePage(m);break;
        case Phase::Select:case Phase::Draft:case Phase::Ready:DraftPage(m);break;
        case Phase::Loading:
            Block(0,0,W,H,Night);Brand(605,178,70,Mint);
            Text(123,298,1034,39,ice?TEXT("ICEBOX"):TEXT("BREAKWATER"),White,2);
            Text(135,389,1010,16,TEXT("DEPLOYING    /    5 + 5    /    NORTH PORT"),Soft,2);
            Meter(377,466,526,5,load,Mint);break;
        case Phase::Market:if(openShop)ShopPage(m);else HUD(m);break;
        case Phase::Live:HUD(m);break;
        case Phase::Debrief:case Phase::Final:Results(m);break;
    }
    if(prefs.diagnostics&&m.granted){
        Block(8,3,340,23,InkDark);
        Text(15,5,320,12,FString::Printf(TEXT("FPS  %.1f   /   AI %d   /   Path retries %d"),fps,m.pilot?10:9,m.stalls),Gold);
    }
    if(!error.IsEmpty()){
        Areas.Reset(); // modal: no click-through into the page behind the message
        Block(251,305,778,109,Night);Frame(251,305,778,109,Red,2);
        Text(269,328,742,17,error,White,2);Button(GoHome,440,373,400,38,TEXT("RETURN TO PORT"));
    }
    if(IsMenu(m)&&mouse.X>=0&&mouse.X<=W&&mouse.Y>=0&&mouse.Y<=H&&(VR||nav)){
        Diamond(mouse.X,mouse.Y,feedback>0?14:9,hover?Mint:White,2);
        Block(mouse.X-2,mouse.Y-2,4,4,White);
    }
    if(fade>0)Block(0,0,W,H,Col(0x071422,FMath::Min(fade,1.f)));
}
} // namespace Deck

