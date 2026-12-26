#pragma once
#include "CoreMinimal.h"
#include "Widgets/SLeafWidget.h"
#include "RelayMatch.h"

namespace Deck {
enum Command : int {
    Nothing, Play, Settings, Close, Back, Lock, Market, GoHome, Quit, Continue, Pause, Rules, ConfirmQuit, ConfirmHome,
    Rotate, Music, Visuals, Hand, Volume, Pace, Turn, Watch, Regular, Prep, Length, Level, Debug, NextView,
    Recenter, Help, BackHelp, EndSession, Comfort, Page, YesExit, YesHome, HandOff, BotVersion, QuickAttack, QuickDefense,
    Select=100, Buy=150, ArmorBuy=154, Upgrade=160
};
enum class PageType { Game, Paused, Preferences, Admin, Guide, AskHome, AskExit };
struct Preferences {
    int quality=0,volume=7,speed=1;
    bool smooth=false,southpaw=false,music=true,diagnostics=false,comfort=true,v2=true;
};
struct Region {
    int id;
    float x,y,w,h;
    bool Enabled;
    bool Contains(FVector2D p)const{return p.X>=x&&p.X<=x+w&&p.Y>=y&&p.Y<=y+h;}
    FVector2D Center()const{return FVector2D(x+.5f*w,y+.5f*h);}
};
struct Stroke {
    enum class Kind { Block, Text, Line };
    Kind kind=Kind::Block;
    float x=0,y=0,w=0,h=0,weight=0;
    FLinearColor tint;
    FString str;
    int style=0;
};
struct Sheet {
    TArray<Region> Areas;
    TArray<Stroke> Ink;
    Preferences prefs;
    PageType page=PageType::Game;
    FVector2D mouse{-40,-40};
    bool ice=false;
    bool VR=false,openShop=true,showStats=false,rotating=true,nav=false;
    int hover=Nothing,focus=Nothing,watched=0;
    float t=0,fade=0,feedback=0,fps=0,load=0,blink=0,comfort=0;
    FString error;
    bool IsMenu(const Frost::Match& m)const;
    void Draw(const Frost::Match& m);
    int At(FVector2D p)const;
    FVector2D Center(int id)const;
    int Step(int dir);
private:
    void Block(float x,float y,float w,float h,FLinearColor c);
    void Line(float x,float y,float x2,float y2,FLinearColor c,float weight=1);
    void Text(float x,float y,float w,float size,const FString& str,FLinearColor c,int style=0);
    void Frame(float x,float y,float w,float h,FLinearColor c,float line=1);
    void Brand(float x,float y,float size,FLinearColor c);
    void Diamond(float x,float y,float size,FLinearColor c,float weight=2);
    void Tag(int id,float x,float y,float size,bool full=true);
    void KitIcon(int k,float x,float y,float s,FLinearColor c);
    void Area(int id,float x,float y,float w,float h,bool enabled=true);
    void Button(int id,float x,float y,float w,float h,const FString& name,bool accent=false,bool enabled=true,int size=15);
    void Rail(const FString& label);
    void HomePage(const Frost::Match& m);
    void DraftPage(const Frost::Match& m);
    void ShopPage(const Frost::Match& m);
    void Dialog(const Frost::Match& m);
    void HUD(const Frost::Match& m);
    void Results(const Frost::Match& m);
    void Board(const Frost::Match& m);
    void Radar(const Frost::Match& m);
    void Meter(float x,float y,float w,float h,float ratio,FLinearColor c);
};
class SRelaySheet final:public SLeafWidget {
public:
    SLATE_BEGIN_ARGS(SRelaySheet){}SLATE_END_ARGS()
    void Construct(const FArguments&,TSharedPtr<Sheet> In){Data=In;SetVisibility(EVisibility::HitTestInvisible);}
    virtual FVector2D ComputeDesiredSize(float)const override{return {1280,720};}
    virtual int32 OnPaint(const FPaintArgs&,const FGeometry&,const FSlateRect&,FSlateWindowElementList&,int32,const FWidgetStyle&,bool)const override;
private:
    TSharedPtr<Sheet> Data;
};
}

