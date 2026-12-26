#include "FrostRuntime.h"
#include "Components/StereoLayerComponent.h"
#include "StereoRendering.h"
#include "Engine/TextureRenderTarget2D.h"
#include "FrostPilot.h"
#include "Camera/CameraComponent.h"
#include "MotionControllerComponent.h"
#include "Components/WidgetComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "HeadMountedDisplayFunctionLibrary.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LevelStreamingDynamic.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformProcess.h"
#include "HAL/FileManager.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/Parse.h"
#include "Misc/ConfigCacheIni.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SWeakWidget.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "UnrealClient.h"

namespace {
bool EditorAccess(){
#if WITH_EDITOR && PLATFORM_WINDOWS
    // The editor binary is owner-bound at build time. No creator entry point is compiled into the APK.
    return FParse::Param(FCommandLine::Get(),TEXT("FrostCreator")) &&
        FString(FPlatformProcess::UserName(false)).Equals(TEXT(FL_EDITOR_OWNER),ESearchCase::IgnoreCase) &&
        FString(FPlatformProcess::ComputerName()).Equals(TEXT(FL_EDITOR_HOST),ESearchCase::IgnoreCase);
#else
    return false;
#endif
}
Frost::V XY(FVector p){return {float(p.X),float(p.Y)};}
float StickDead(float a){return FMath::Abs(a)<.16f?0:FMath::Sign(a)*(FMath::Abs(a)-.16f)/.84f;}
}
FFrostRuntime::FFrostRuntime(AFrostPilot* In):Pawn(In),Game(uint32(FPlatformTime::Cycles()),EditorAccess()){
    UI=MakeShared<Deck::Sheet>();
}
void FFrostRuntime::Configure(){
    auto& p=UI->prefs;
    p.quality=PLATFORM_ANDROID?1:0;
    const FString path=Dir/TEXT("Local.ini");
    FString config;
    if(FFileHelper::LoadFileToString(config,*path)){
        int v=0;
        if(FParse::Value(*config,TEXT("Screen="),v))p.quality=FMath::Clamp(v,0,3);
        if(FParse::Value(*config,TEXT("Audio="),v))p.volume=FMath::Clamp(v,0,10);
        if(FParse::Value(*config,TEXT("Pace="),v))p.speed=FMath::Clamp(v,0,2);
        if(FParse::Value(*config,TEXT("Smooth="),v))p.smooth=v==1;
        if(FParse::Value(*config,TEXT("Left="),v))p.southpaw=v==1;
        if(FParse::Value(*config,TEXT("Music="),v))p.music=v==1;
        if(FParse::Value(*config,TEXT("Vignette="),v))p.comfort=v==1;
        if(FParse::Value(*config,TEXT("Bots="),v))p.v2=v!=1;
    }
#if WITH_EDITOR
    if(Auto){p=Deck::Preferences{};p.music=false;}
    int32 BotChoice=0;
    if(FParse::Value(FCommandLine::Get(),TEXT("FrostBots="),BotChoice)&&BotChoice>=1&&BotChoice<=2)p.v2=BotChoice==2;
#endif
}
void FFrostRuntime::Store(){
#if WITH_EDITOR
    if(Auto)return;
#endif
    auto& p=UI->prefs;
    const FString s=FString::Printf(TEXT("Screen=%d\nAudio=%d\nPace=%d\nSmooth=%d\nLeft=%d\nMusic=%d\nVignette=%d\nBots=%d\n"),
        p.quality,p.volume,p.speed,p.smooth,p.southpaw,p.music,p.comfort,p.v2?2:1);
    if(!FFileHelper::SaveStringToFile(s,*(Dir/TEXT("Local.ini"))))UI->error=TEXT("설정을 저장할 수 없습니다.");
}
void FFrostRuntime::Apply(){
    const auto& p=UI->prefs;int k=FMath::Clamp(p.quality,0,3);
    if(p.v2!=(Game.brain!=nullptr))Game.SetBrain(p.v2?&BotDirector:nullptr);
    UE_LOG(LogTemp,Display,TEXT("FL_BOTS version=%d"),Game.brain?2:1);
    Art.detail=k;Art.volume=p.volume*.1f;
    static const float scaler[]={76,100,100,115};
    static const float vrFactor[]={.52f,1.f,.95f,1.1f};
    static const float distance[]={.77f,.85f,1.f,1.25f};
    static const int anisotropy[]={2,4,8,16};
    static const int msaa[]={1,2,2,4};
    auto change=[](const TCHAR* name,float value){
        if(auto* var=IConsoleManager::Get().FindConsoleVariable(name))var->Set(value,ECVF_SetByCode);
    };
    change(TEXT("r.MaxAnisotropy"),float(anisotropy[k]));
    change(TEXT("r.ViewDistanceScale"),distance[k]);
    change(TEXT("r.MSAACount"),float(msaa[k]));
    if(!VR)change(TEXT("r.ScreenPercentage"),scaler[k]);
    if(VR){
        change(TEXT("xr.SecondaryScreenPercentage.HMDRenderTarget"),vrFactor[k]*100);

    }
    if(k==0)change(TEXT("r.Streaming.PoolSize"),384);
    else change(TEXT("r.Streaming.PoolSize"),-1);
    UE_LOG(LogTemp,Display,TEXT("FL_PROFILE requested=%d VR=%d scale=%.2f samples=%d aniso=%d volume=%d"),k,VR,VR?vrFactor[k]:scaler[k]*.01f,msaa[k],anisotropy[k],p.volume);
    if(Art.valid)Art.ApplySound(Art.bInLobby,p.music);
}
void FFrostRuntime::Start(){
    PC=Cast<APlayerController>(Pawn->GetController());
    if(!PC)PC=Pawn->GetWorld()->GetFirstPlayerController();
    if(!PC||!PC->IsLocalController()||!PC->GetWorld()->GetGameViewport())return;
    LoadedAt=FPlatformTime::Seconds();
    Dir=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Frostline"));
    IFileManager::Get().MakeDirectory(*Dir,true);
    Run=Dir/TEXT("LastGame");
    VR=UHeadMountedDisplayFunctionLibrary::IsHeadMountedDisplayEnabled()||(GEngine&&GEngine->IsStereoscopic3D());
#if WITH_EDITOR
    if(Game.granted){auto settings=Game.options;settings.league=true;Game.Configure(settings);}
    InitQA();
#endif
    IFileManager::Get().MakeDirectory(*Run,true);
    UI->VR=VR;Pawn->View->bLockToHmd=VR;
    if(VR){
        UHeadMountedDisplayFunctionLibrary::SetTrackingOrigin(EHMDTrackingOrigin::Stage);
        UHeadMountedDisplayFunctionLibrary::SetClippingPlanes(4,0);
    }
    Configure();Apply();
    RelayXR::SetInGame(true);
    if(!Art.Setup(Pawn)){UI->error=TEXT("로비 에셋을 찾을 수 없습니다.");}
    UI->ice=Art.ice;
    Slate=SNew(Deck::SRelaySheet,UI);
    if(!VR){
        Layer=SNew(SScaleBox).Stretch(EStretch::ScaleToFit).HAlign(HAlign_Center).VAlign(VAlign_Center)
            [SNew(SBox).WidthOverride(1280).HeightOverride(720)[Slate.ToSharedRef()]];
        PC->GetWorld()->GetGameViewport()->AddViewportWidgetContent(Layer.ToSharedRef(),38);
    }else{
        Glass=NewObject<UWidgetComponent>(Pawn,TEXT("RelayPanel"));
        Glass->SetupAttachment(Pawn->GetRootComponent());
        Glass->SetWidgetSpace(EWidgetSpace::World);Glass->SetDrawSize({1280,720});
        Glass->SetBlendMode(EWidgetBlendMode::Transparent);Glass->SetBackgroundColor(FLinearColor::Transparent);
        Glass->SetTwoSided(true);Glass->SetWindowFocusable(false);Glass->SetTickWhenOffscreen(true);
        Glass->SetGenerateOverlapEvents(false);Glass->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Glass->SetCastShadow(false);Glass->SetCanEverAffectNavigation(false);Glass->SetPivot({.5,.5});
        Glass->SetManuallyRedraw(true);Glass->RegisterComponent();
        if(GEngine&&GEngine->StereoRenderingDevice.IsValid()&&GEngine->StereoRenderingDevice->GetStereoLayers()){
            HudLayer=NewObject<UStereoLayerComponent>(Pawn,TEXT("FrostFixedHUD"));
            HudLayer->SetupAttachment(Pawn->View);
            HudLayer->SetRelativeLocation(FVector(120,0,0));
            HudLayer->SetQuadSize(FVector2D(162,91.125));
            HudLayer->SetPriority(20);
            HudLayer->bLiveTexture=true;HudLayer->bSupportsDepth=false;
            HudLayer->SetVisibility(false);HudLayer->RegisterComponent();
        }
        Glass->SetSlateWidget(Slate);Glass->SetAbsolute(true,true,true);
    }
    Started=true;NeedAnchor=true;
    Yaw=0;Pitch=0;Viewpoint(.016f);UI->Draw(Game);
    UpdateMode(true);Audio();
    UE_LOG(LogTemp,Display,TEXT("FL_BOOT ready=%d vr=%d stereo=%d creator=%d user_source=CommonCharacterV1 setup_secs=%.3f"),Art.valid,VR,GEngine?GEngine->IsStereoscopic3D():false,Game.granted,FPlatformTime::Seconds()-LoadedAt);
    Mark(TEXT("start"));
}
void FFrostRuntime::Stop(){
    RelayXR::SetInGame(false);
#if WITH_EDITOR
    if(Auto)WriteTrace();
#endif
    if(HudLayer){HudLayer->DestroyComponent();HudLayer=nullptr;}
    if(Glass){Glass->SetSlateWidget(nullptr);Glass->DestroyComponent();Glass=nullptr;}
    if(Layer.IsValid()&&Pawn->GetWorld()&&Pawn->GetWorld()->GetGameViewport())Pawn->GetWorld()->GetGameViewport()->RemoveViewportWidgetContent(Layer.ToSharedRef());
    if(IsValid(PC)&&VR&&Feedback>0){PC->SetHapticsByValue(0,0,EControllerHand::Left);PC->SetHapticsByValue(0,0,EControllerHand::Right);}
    Art.Shutdown();Started=false;
}
void FFrostRuntime::Audio(){Art.ApplySound(Art.bInLobby,UI->prefs.music);}
void FFrostRuntime::UpdateMode(bool force){
    bool menu=UI->IsMenu(Game)||!UI->error.IsEmpty();
    if(menu==Menu&&!force)return;
    Menu=menu;NeedAnchor=true;UI->nav=false;UI->focus=0;UI->hover=0;UI->mouse={-40,-40};Blocking=true;
    PC->bShowMouseCursor=menu&&!VR;
    if(menu&&!VR){
        FInputModeGameAndUI input;input.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);input.SetHideCursorDuringCapture(false);
        PC->SetInputMode(input);
    }else{
        FInputModeGameOnly input;input.SetConsumeCaptureMouseDown(false);PC->SetInputMode(input);
    }
    UI->Draw(Game);DrawTime=0;OtherTime=0;
}
void FFrostRuntime::Open(Deck::PageType page){
    UI->page=page;UI->feedback=.10f;UI->focus=0;UI->nav=false;UI->hover=0;
    Game.frozen=page!=Deck::PageType::Game&&Game.phase!=Frost::Phase::Home;
    if(Game.frozen)Game.Cancel(0);
    UpdateMode(true);
}
void FFrostRuntime::Back(){
    using namespace Deck;
    if(UI->page==PageType::Paused)Open(PageType::Game);
    else if(UI->page!=PageType::Game)Open(Game.phase==Frost::Phase::Home?PageType::Game:PageType::Paused);
    else if(Game.phase==Frost::Phase::Market&&UI->openShop){UI->openShop=false;UpdateMode();}
    else if(Game.phase==Frost::Phase::Live||Game.phase==Frost::Phase::Market)Open(PageType::Paused);
    else if(Game.phase==Frost::Phase::Home)Open(PageType::AskExit);
    else Return();
}
void FFrostRuntime::Return(){
    Game.Home();UI->error.Reset();UI->page=Deck::PageType::Game;UI->watched=0;UI->openShop=true;UI->nav=false;
    Art.Return();Yaw=0;Pitch=0;IdleTime=0;Height=164;Toy=false;Hands.object=false;
    Shown=0;RoundSeen=0;UpdateMode(true);Audio();
}
void FFrostRuntime::Ping(float n){
    if(VR){
        Feedback=.056f;
        PC->SetHapticsByValue(.54f,n,UI->prefs.southpaw?EControllerHand::Left:EControllerHand::Right);
    }
}
void FFrostRuntime::Action(int cmd){
    using namespace Deck;
    if(cmd==Nothing)return;
#if WITH_EDITOR
    if(Auto){
        double ms=IssuedAt>0?(FPlatformTime::Seconds()-IssuedAt)*1000:-1;
        UE_LOG(LogTemp,Display,TEXT("FL_CLICK id=%d age=%.3f ms_from_request=%.2f xr=%d nav=%d"),cmd,PhaseAge,ms,VR,UI->nav);
        if(VR){++ClickCount;if(UI->nav)++NavHits;}
        IssuedAt=0;
    }
#endif
    Art.Play(FLArt::Click,.55f);Ping(.28f);UI->feedback=.115f;
    if(cmd>=Select&&cmd<Select+Frost::CatalogSize){Game.Select(cmd-Select);UI->rotating=false;return;}
    if(cmd>=Buy&&cmd<Buy+4){
        if(Game.Buy(cmd-Buy)){Art.Play(FLArt::Paid,.8f);Ping(.46f);}
        return;
    }
    if(cmd>=ArmorBuy&&cmd<ArmorBuy+2){
        if(Game.BuyArmor(cmd-ArmorBuy)){Art.Play(FLArt::Paid,.8f);Ping(.46f);DrawTime=0;}
        return;
    }
    if(cmd>=Upgrade&&cmd<Upgrade+4){if(Game.BuySkill(cmd-Upgrade))Art.Play(FLArt::Paid,.8f);return;}
    auto& p=UI->prefs;
    auto o=Game.options;
    switch(cmd){
        case QuickAttack:case QuickDefense:
            if(Game.phase==Frost::Phase::Home&&!Game.options.league&&!Game.pilot&&UI->page==PageType::Game){
                Game.attack=cmd==QuickDefense?1:0;
                DrawTime=0;
            }
            break;
        case Play:Game.Play();break;
        case Help:Open(PageType::Guide);break;
        case Settings:Open(PageType::Preferences);break;
        case Deck::Back:Back();break;
        case Lock:Game.Lock();break;
        case Rotate:UI->rotating=!UI->rotating;break;
        case Pause:Open(PageType::Paused);break;
        case Continue:Open(PageType::Game);break;
        case Close:UI->openShop=false;break;
        case Market:UI->openShop=true;break;
        case GoHome:if(Game.phase==Frost::Phase::Final||!UI->error.IsEmpty())Return();else Open(PageType::AskHome);break;
        case Quit:Open(PageType::AskExit);break;
        case YesHome:Return();break;
        case YesExit:UKismetSystemLibrary::QuitGame(Pawn,PC,EQuitPreference::Quit,false);break;
        case Rules:if(Game.granted)Open(PageType::Admin);break;
        case Recenter:CalibrationAge=StandingSample=0;NeedAnchor=true;Open(PageType::Game);break;
        case Regular:o.league=!o.league;Game.Configure(o);break;
        case Prep:o.buy=o.buy>=45?5:o.buy+5;Game.Configure(o);break;
        case Length:o.round=o.round>=150?30:o.round>=90&&o.round<100?105:o.round+15;Game.Configure(o);break;
        case Level:o.difficulty=(o.difficulty+1)%4;Game.Configure(o);break;
        case Watch:if(Game.granted)Game.pilot=!Game.pilot;break;
        case Debug:if(Game.granted)p.diagnostics=!p.diagnostics;break;
        case Visuals:p.quality=(p.quality+1)%4;break;
        case Volume:p.volume=(p.volume+1)%11;break;
        case Music:p.music=!p.music;break;
        case Hand:p.southpaw=!p.southpaw;HadGrip=false;break;
        case Pace:p.speed=(p.speed+1)%3;break;
        case Turn:p.smooth=!p.smooth;break;
        case Comfort:p.comfort=!p.comfort;break;
        case BotVersion:p.v2=!p.v2;break;
        default:break;
    }
    if(UI->page==PageType::Preferences&&cmd!=Settings){Apply();Store();}
    UpdateMode();
}
void FFrostRuntime::WorldUI(float dt){
    if(!VR||!Glass||!Started)return;
    UI->VR=true;
    const bool field=!Menu;
    if(HudLayer){
        auto* target=Glass->GetRenderTarget();
        const bool overlay=field&&target&&GEngine&&GEngine->IsStereoscopic3D();
        if(overlay&&HudLayer->GetTexture()!=target)HudLayer->SetTexture(target);
        if(HudLayer->IsVisible()!=overlay){
            Glass->SetRenderInMainPass(!overlay);
            HudLayer->SetVisibility(overlay);
        }
    }
    if(NeedAnchor||field){
        FRotator a(field?Look.Pitch:0,Look.Yaw,0);
        float distance=field?115:155;
        float size=field?.151f:.145f;
        float pitch=field?0:-4.0f;
        FRotator normal(-a.Pitch-pitch,a.Yaw+180,0);
        FVector forward=FRotator(a.Pitch+pitch,a.Yaw,0).Vector();
        FVector b=Head+forward*distance;
        if(field){
            normal=(Look.Quaternion()*FQuat(FVector::UpVector,PI)).Rotator();
            size=.1213f;
        }
        Glass->SetWorldTransform(FTransform(normal,b,FVector(size)));
        NeedAnchor=false;
    }
    DrawTime-=dt;
}
void FFrostRuntime::Keyboard(float dt){
    using namespace RelayXR;
    const bool handed=UI->prefs.southpaw;
    const int main=handed?LTrigger:RTrigger,off=handed?RTrigger:LTrigger;
    bool preset=Game.phase==Frost::Phase::Market;
    if(!Down(main)&&!Down(A)&&!PC->IsInputKeyDown(EKeys::Enter)&&!PC->IsInputKeyDown(EKeys::LeftMouseButton))Blocking=false;
    if(PC->WasInputKeyJustPressed(EKeys::Escape)||PC->WasInputKeyJustPressed(EKeys::P)){Back();return;}
    if(preset&&PC->WasInputKeyJustPressed(EKeys::B)&&Game.phase==Frost::Phase::Market&&UI->page==Deck::PageType::Game){
        UI->openShop=!UI->openShop;UpdateMode();return;
    }
    if(Down(RelayXR::Menu))MenuPress+=dt;
    if(Released(RelayXR::Menu)){
        bool tap=MenuPress<.55f;MenuPress=0;
        if(tap&&preset&&UI->page==Deck::PageType::Game){UI->openShop=!UI->openShop;UpdateMode();}
        else Back();
        return;
    }
    if(!Menu){
        if(Art.valid)Art.Laser({}, {},false,false);
        return;
    }
    const auto old=UI->mouse;
    bool ray=false;
    if(VR&&Glass){
        auto* aim=handed?Pawn->RayL.Get():Pawn->RayR.Get();
        auto* grip=handed?Pawn->Left.Get():Pawn->Right.Get();
        if(!aim->IsTracked())aim=grip;
        FVector origin=aim->GetComponentLocation(),dir=aim->GetForwardVector();
        auto tr=Glass->GetComponentTransform();FVector normal=tr.GetUnitAxis(EAxis::X);
        float d=float(FVector::DotProduct(dir,normal));
        float t=FMath::Abs(d)<.001f?-1.f:float(FVector::DotProduct(tr.GetLocation()-origin,normal))/d;
        BeamOrigin=origin;BeamEnd=origin+dir*(t>0&&t<420?t:150);
        if(t>0&&t<420&&aim->IsTracked()){
            FVector v=tr.InverseTransformPosition(BeamEnd);
            FVector2D xy(640-v.Y,360-v.Z);
            ray=xy.X>=0&&xy.X<=1280&&xy.Y>=0&&xy.Y<=720;
            if((PrevMouse-xy).Size()>36&&FMath::Abs(Pads.LY)<.4f)UI->nav=false;
            if(!UI->nav)UI->mouse=xy;
            PrevMouse=xy;
        }else if(!UI->nav)UI->mouse={-100,-100};
        if(Art.valid)Art.Laser(origin,BeamEnd,ray&&UI->At(UI->mouse)!=0,aim->IsTracked()&&!UI->nav);
    }else if(Slate.IsValid()&&FSlateApplication::IsInitialized()){
        FVector2D xy=Slate->GetCachedGeometry().AbsoluteToLocal(FSlateApplication::Get().GetCursorPos());
        if((PrevMouse-xy).Size()>1)UI->nav=false;
        PrevMouse=xy;
        if(!UI->nav)UI->mouse=xy;
    }
    int tick=0;
    if(PC->WasInputKeyJustPressed(EKeys::Tab)||PC->WasInputKeyJustPressed(EKeys::Right)||PC->WasInputKeyJustPressed(EKeys::Down))tick=1;
    if(PC->WasInputKeyJustPressed(EKeys::Left)||PC->WasInputKeyJustPressed(EKeys::Up))tick=-1;
    float axis=FMath::Abs(Pads.LY)>FMath::Abs(Pads.Channel[LStick])?-Pads.LY:Pads.Channel[LStick];
    if(FMath::Abs(axis)<.32f)FocusHeld=false;
    if(FMath::Abs(axis)>.67f&&!FocusHeld){tick=axis>0?1:-1;FocusHeld=true;}
    if(tick){UI->Step(tick);UI->mouse=UI->Center(UI->focus);}
    UI->hover=UI->At(UI->mouse);
    if(UI->hover!=LastHover){
        LastHover=UI->hover;DrawTime=0;
        if(LastHover){Art.Play(FLArt::Hover,.34f);Ping(.065f);}
    }
    if((old-UI->mouse).Size()>2)DrawTime=0;
    if(Pressed(off)||PC->WasInputKeyJustPressed(EKeys::BackSpace)){Back();return;}
    bool confirm=PC->WasInputKeyJustPressed(EKeys::Enter)||Pressed(A);
    if(confirm&&!UI->hover&&UI->Areas.Num()){UI->Step(1);UI->mouse=UI->Center(UI->focus);UI->hover=UI->At(UI->mouse);}
    bool click=Pressed(main)||PC->WasInputKeyJustPressed(EKeys::LeftMouseButton)||confirm;
    if(click&&!Blocking&&UI->hover){
#if WITH_EDITOR
        if(Auto&&VR&&ray&&!UI->nav)++Confirm;
#endif
#if PLATFORM_ANDROID && !UE_BUILD_SHIPPING
        if(VR&&(Pressed(main)||Pressed(A)))++DeviceMenuEvents;
#endif
        Action(UI->hover);Blocking=true;
    }
}
void FFrostRuntime::Assign(int index){
    int last=UI->watched;
    for(int i=0;i<5;i++){int j=(index+i)%5;if(Game.crew[j].alive()){UI->watched=j;break;}}
    if(last!=UI->watched){UI->fade=.8f;NeedAnchor=true;}
}
void FFrostRuntime::Control(float dt,Frost::Input& in){
    using namespace RelayXR;
    auto& p=Game.crew[0];
    auto& pref=UI->prefs;
    const bool left=pref.southpaw;
    int main=left?LTrigger:RTrigger,off=left?RTrigger:LTrigger,grab=left?LGrip:RGrip,other=left?RGrip:LGrip;
    if(!p.alive()||Game.pilot){
        if(!Game.crew[UI->watched].alive())Assign(0);
        if(Pressed(main)||PC->WasInputKeyJustPressed(EKeys::SpaceBar))Assign(UI->watched+1);
        if(!p.alive())UI->showStats=PC->IsInputKeyDown(EKeys::Tab)||Down(off);
        return;
    }
    if(!VR){
        float mx=0,my=0;PC->GetInputMouseDelta(mx,my);
        Yaw+=mx*.125f;Pitch=FMath::Clamp(Pitch-my*.125f,-75.f,76.f);
    }
    float turn=StickDead(Pads.Channel[RStick]);
    if(PC->IsInputKeyDown(EKeys::Right))turn=1;
    if(PC->IsInputKeyDown(EKeys::Left))turn=-1;
    if(pref.smooth)Yaw+=turn*dt*93;
    else if(!TurnHeld&&FMath::Abs(turn)>.63f){
        Yaw+=FMath::Sign(turn)*30;TurnHeld=true;UI->comfort=1;
    }
    if(FMath::Abs(turn)<.3f)TurnHeld=false;
    UI->comfort=FMath::FInterpTo(UI->comfort,pref.smooth?FMath::Abs(turn):0.f,dt,9);
    float heading=FRotator::NormalizeAxis(Yaw+(VR?Pawn->View->GetRelativeRotation().Yaw:0));
    auto move=Frost::V{
        FMath::Max(0.f,StickDead(Pads.LY))+float(PC->IsInputKeyDown(EKeys::W))-float(PC->IsInputKeyDown(EKeys::S)),
        StickDead(Pads.Channel[LStick])+float(PC->IsInputKeyDown(EKeys::D))-float(PC->IsInputKeyDown(EKeys::A))};
    if(move.len2()>1)move=move.norm();
    in.heading=FMath::DegreesToRadians(heading);
    auto f=Frost::facing(in.heading);
    in.move=(f*move.x+Frost::V{-f.y,f.x}*move.y)*(pref.speed==0?.55f:pref.speed==1?.82f:1.f);
    in.crouch=PC->IsInputKeyDown(EKeys::C)||(VR&&Head.Z-Pawn->GetActorLocation().Z+TrackingLift<128);
    bool see=PC->IsInputKeyDown(EKeys::Tab)||(Down(off)&&Down(other));
    UI->showStats=see;
    if(see){if(Down(off))OtherHeld=true;return;}
    if(Down(off))OtherTime+=dt;
    if(Released(off)){
        if(OtherTime<.34f&&!OtherHeld)Game.Switch(1-p.current);
        OtherTime=0;OtherHeld=false;
    }
    if(Pressed(other)&&Game.phase==Frost::Phase::Market&&VR){
        auto& freeHand=left?Hands.Right:Hands.Left;
        if(FVector::Distance(Art.ToyPos,freeHand.GetLocation())<57){Toy=true;Ping(.3f);}
    }
    if(Released(other)&&Toy){Toy=false;Art.ToyPos.Z=FMath::Max(5.,Art.ToyPos.Z-31.);}
    if(Game.phase!=Frost::Phase::Market)Toy=false;
    Hands.object=Toy;
    bool ability=false;
    if(Game.phase==Frost::Phase::Live){
        for(int k=0;k<4;k++){
            const FKey slots[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four};
            if(Pressed(A+k)||PC->WasInputKeyJustPressed(slots[k])){
                ability=true;
                if(Game.UseSkill(k)){Art.Play(FLArt::Ping,.72f);Ping(.38f);}
                else{Game.Report(Game.registry.Get(p.id,k).Enabled?"Slot not ready":"Slot offline");Art.Play(FLArt::Alert,.33f);}
                break;
            }
        }
    }
    if(ability)return;
    bool spikeKey=Pressed(LClick)||PC->WasInputKeyJustPressed(EKeys::F);
    if(spikeKey){
        if(Game.spike.State==Frost::Beacon::Loose&&Game.Attack(0)&&Frost::dist(p.p,Game.spike.Position)<Frost::HoldRange)
            Game.Interact(0,dt,true);
        else if(!Game.ToggleSpike())Game.Report("Spike unavailable");
        Ping(.24f);return;
    }
    bool pressed=!Blocking&&(Down(main)||PC->IsInputKeyDown(EKeys::LeftMouseButton));
    if(Game.spikeOut){in.use=pressed;return;}
    if(Pressed(grab)){
        HadGrip=true;
        if(!p.held){
            auto hand=(left?Hands.Left:Hands.Right).GetLocation();
            if(Game.Grip(true,XY(hand))){Ping(.33f);Art.Play(FLArt::Latch);}
            else Game.Report("Move closer to your tool");
        }
    }
    if(Released(grab)&&HadGrip&&p.held){
        auto hand=(left?Hands.Left:Hands.Right).GetLocation();
        Game.Grip(false,XY(hand));HadGrip=false;
    }
    if(PC->WasInputKeyJustPressed(EKeys::G))Game.Grip(!p.held,p.held?p.p+f*56.f:p.p);
    if(!p.held){
        // A utility return is available at any distance so a dropped tool never strands the player.
        if(PC->WasInputKeyJustPressed(EKeys::R)||Pressed(RClick)){
            p.dropped=p.p;Game.Grip(true,p.p);Art.Play(FLArt::Latch);
        }
        return;
    }
    if(PC->WasInputKeyJustPressed(EKeys::Q)||PC->WasInputKeyJustPressed(EKeys::MouseScrollUp)||
       PC->WasInputKeyJustPressed(EKeys::MouseScrollDown)||PC->WasInputKeyJustPressed(EKeys::RightMouseButton)){
        if(Game.Switch(1-p.current))Art.Play(FLArt::Latch,.58f);
    }
    if((Pressed(RClick)||PC->WasInputKeyJustPressed(EKeys::R))&&Game.Reload())Art.Play(FLArt::Latch);
    if(Game.phase!=Frost::Phase::Live)return;
    if(PC->WasInputKeyJustPressed(EKeys::SpaceBar)&&JumpCooldown<=0&&!VR){JumpTime=.63f;JumpCooldown=.95f;}
    JumpTime=FMath::Max(0.f,JumpTime-dt);JumpCooldown=FMath::Max(0.f,JumpCooldown-dt);p.hop=JumpTime;
    if(VR&&!Hands.tracked)return;
    const auto& primary=left?Hands.Left:Hands.Right;
    const double separation=(Hands.Right.GetLocation()-Hands.Left.GetLocation()).Size();
    const bool support=VR?(Hands.offTracked&&Down(other)&&separation>10&&separation<70):PC->IsInputKeyDown(EKeys::LeftShift);
    Hands.two=support;
    Hands.twoWeight=FMath::Lerp(Hands.twoWeight,support?1.f:0.f,1.f-FMath::Exp(-25.f*dt));
    const FQuat orient=VR?Hands.AimRotation():FRotator(Pitch,Yaw,0).Quaternion();
    const FVector aim=orient.GetForwardVector();
    const FVector origin=VR?primary.GetLocation()+orient.GetUpVector()*7.:Head;
    in.direction=XY(aim).norm();in.pitch=FMath::DegreesToRadians(float(aim.Rotation().Pitch));
    in.originHeight=float(origin.Z-Pawn->GetActorLocation().Z)+TrackingLift;
    in.originOffset=XY(origin)-p.p;
    in.press=pressed;in.support=support;Hands.two=support;
    if(move.len2()>.01f||pressed||spikeKey)IdleTime=0;else IdleTime+=dt;
}
void FFrostRuntime::Viewpoint(float dt){
    bool field=!Art.bInLobby&&Game.num>0;
    int watch=FMath::Clamp(UI->watched,0,9);auto& target=Game.crew[watch];
    bool observer=field&&(watch!=0||Game.pilot);
    FVector base=FVector::ZeroVector;
    float turn=field?Yaw:0;
    if(!field&&Art.ice){
        base=FVector(-4420,-2030,100);
        turn=80.f;
    }
    if(field){
        base=Art.Point(target.p);
        float to=float(base.Z);
        if(FMath::Abs(to-AnchorZ)>96)AnchorZ=to;
        AnchorZ=FMath::FInterpTo(AnchorZ,to,dt,12);
        base.Z=AnchorZ;
        if(observer&&!VR)turn=FMath::RadiansToDegrees(target.ang);
    }
    const float local=VR?0:field?Pitch:-9.6f;
    if(!VR){
        float cameraZ=field?(target.crouched?121.f:172.f):148.f;
        if(!observer&&JumpTime>0)cameraZ+=FMath::Sin(PI*JumpTime/.63f)*38.f;
        Height=FMath::FInterpTo(Height,cameraZ,dt,15);
        Pawn->View->SetRelativeLocationAndRotation(FVector(0,0,Height),FRotator(local,0,0));
    }else{
        // Keep room-scale offsets while constraining the tracked head to the walkable hull.
        FVector offset=FRotator(0,turn,0).RotateVector(Pawn->View->GetRelativeLocation());
        if(field){
            Frost::V head=Game.map.Slide(target.p,XY(offset));
            base.X=head.x-offset.X;base.Y=head.y-offset.Y;
        }
        // Calibrate once so physical crouching never raises the tracking origin.
        if(CalibrationAge<1.2f && UHeadMountedDisplayFunctionLibrary::HasValidTrackingPosition()){
            StandingSample=FMath::Max(StandingSample,float(offset.Z));
            CalibrationAge+=dt;
            const float corrected=FMath::Clamp(172.f-StandingSample,0.f,172.f);
            if(FMath::Abs(TrackingLift-corrected)>1.f)NeedAnchor=true;
            TrackingLift=corrected;
        }
        base.Z+=TrackingLift;
    }
    Pawn->SetActorLocationAndRotation(base,FRotator(0,turn,0));
    Head=Pawn->View->GetComponentLocation();Look=Pawn->View->GetComponentRotation();
    if(VR){
        auto get=[&](UMotionControllerComponent* grip,UMotionControllerComponent* aim,int side){
            FVector v=grip->GetComponentLocation();
            FQuat q=aim->IsTracked()?aim->GetComponentQuat():grip->GetComponentQuat();
            if(!grip->IsTracked()){v=Head+Look.RotateVector({36,side*17.,-30});q=Look.Quaternion();}
            return FTransform(q,v);
        };
        Hands.tracked=(UI->prefs.southpaw?Pawn->Left:Pawn->Right)->IsTracked();
        Hands.offTracked=(UI->prefs.southpaw?Pawn->Right:Pawn->Left)->IsTracked();
        Hands.Left=get(Pawn->Left,Pawn->RayL,-1);
        Hands.Right=get(Pawn->Right,Pawn->RayR,1);
    }else{
        auto fake=[&](bool right){
            bool primary=right!=UI->prefs.southpaw;
            FVector localHand(primary?35:58,(right?1:-1)*(primary?15.:9.),primary?-18.:-19.);
            if(target.reload>0)localHand.Z-=10*FMath::Sin(PI*target.reload/Frost::Gear[target.kind()].Recharge);
            return FTransform(Look,Head+Look.RotateVector(localHand));
        };
        Hands.Left=fake(false);Hands.Right=fake(true);
    }
    if(Menu||!Hands.tracked||!Game.crew[0].held||Game.spikeOut)Hands.twoWeight=0;
    Hands.two=false;Hands.XR=VR;Hands.lefty=UI->prefs.southpaw;
    Hands.gripL=Down(RelayXR::LGrip);Hands.gripR=Down(RelayXR::RGrip);
    Hands.heldHeight=float(Head.Z-base.Z)+TrackingLift;
}
void FFrostRuntime::Mark(const TCHAR* reason){
    auto& m=Game;
#if PLATFORM_ANDROID && !UE_BUILD_SHIPPING
    UE_LOG(LogTemp,Display,TEXT("FL_INPUT tracked=%d confirms=%d move=%.2f turn=%.2f links=%d"),
        int(DeviceBothTracked),DeviceMenuEvents,DeviceMove,DeviceTurn,m.crew[0].plants+m.crew[0].saves);
#endif
    UE_LOG(LogTemp,Display,TEXT("FL_PHASE why=%s phase=%hs round=%d score=%d-%d timer=%.3f player=%d alive=%d/%d state=%d seed=%u"),
        reason,Frost::PhaseNames[int(m.phase)],m.num,m.wins[0],m.wins[1],m.clock,m.pick,m.Alive(0),m.Alive(1),int(m.spike.State),m.randomState);
#if WITH_EDITOR
    if(Auto)Events+=FString::Printf(TEXT("%.3f,%s,%hs,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n"),WallTime,reason,
        Frost::PhaseNames[int(m.phase)],m.num,m.wins[0],m.wins[1],int(m.reason),m.pick,m.Alive(0),m.Alive(1),m.purchases,m.deployments,m.defuses,m.rescues);
#endif
}
void FFrostRuntime::SaveMatch(){
    FString data=FString::Printf(TEXT("{\"schema\":1,\"phase\":\"%hs\",\"rules\":\"%s\",\"round\":%d,\"score\":[%d,%d],\"attack_team\":%d,\"units\":["),
        Frost::PhaseNames[int(Game.phase)],Game.options.league?TEXT("league"):TEXT("quick"),Game.num,Game.wins[0],Game.wins[1],Game.attack);
    for(int i=0;i<10;i++){
        auto& m=Game.crew[i];int id=Game.roster[i];
        data+=FString::Printf(TEXT("%s{\"seat\":%d,\"id\":%d,\"name\":\"%hs\",\"human\":%s,\"kills\":%d,\"deaths\":%d,\"cr\":%d,\"shots\":%d,\"hits\":%d,\"points\":%d,\"links\":%d,\"defuses\":%d}"),
            i?TEXT(","):TEXT(""),i,id,Frost::Profile(id).Name,i==0&&!Game.pilot?TEXT("true"):TEXT("false"),m.kills,m.deaths,m.bank,m.shots,m.hits,m.score,m.plants,m.saves);
    }
    data+=TEXT("]}");
    FString f=Game.phase==Frost::Phase::Final?TEXT("Final"):TEXT("Selected");
#if WITH_EDITOR
    if(Auto)f+=FString::Printf(TEXT("-%02d"),Trips+1);
#endif
    auto file=Run/(f+TEXT(".json"));FString tmp=file+TEXT(".temp");
    if(!FFileHelper::SaveStringToFile(data,*tmp,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)||
        !IFileManager::Get().Move(*file,*tmp,true))UE_LOG(LogTemp,Warning,TEXT("FL_SAVE unable to write %s"),*file);
}
void FFrostRuntime::OnStep(){
    using namespace Frost;
    const auto from=Was;
    Was=Game.phase;
    PhaseAge=0;NeedAnchor=true;UI->focus=0;UI->nav=false;UI->hover=0;UI->feedback=0;
    Mark(TEXT("enter"));
    switch(Was){
        case Phase::Home:
            if(!Art.bInLobby)Return();
            UI->rotating=true;
#if WITH_EDITOR
            if(Auto&&from==Phase::Final){++Trips;UE_LOG(LogTemp,Display,TEXT("FL_TRIP count=%d rounds=%d returned=1"),Trips,ObservedRounds);}
#endif
            break;
        case Phase::Countdown:Art.Play(FLArt::Ping,.54f);break;
        case Phase::Select:UI->rotating=true;break;
        case Phase::Draft:Art.Play(FLArt::Paid,.5f);break;
        case Phase::Ready:SaveMatch();Art.Play(FLArt::Round,.5f);break;
        case Phase::Loading:
            UI->load=0;JoinedAt=FPlatformTime::Seconds();Art.LoadPort();break;
        case Phase::Market:
            if(RoundSeen>0)Art.Reset(Game,!Game.pilot);
            RoundSeen=Game.num;Yaw=FMath::RadiansToDegrees(Game.crew[0].ang);Pitch=0;UI->openShop=!Game.pilot;
            Height=164;TurnHeld=false;HadGrip=false;AnchorZ=0;JumpCooldown=JumpTime=IdleTime=0;Toy=Hands.object=false;
            UI->watched=0;UI->showStats=false;UI->fade=.68f;Audio();Art.Play(FLArt::Round,.67f);
            break;
        case Phase::Live:
            UI->openShop=false;UI->watched=0;Toy=false;Hands.object=false;UI->fade=.4f;
            Blocking=true;Art.Play(FLArt::Alert);break;
        case Phase::Debrief:
            if(Game.brain){
                const auto& S=BotDirector.stats;
                UE_LOG(LogTemp,Display,TEXT("FL_AI observations=%d shared=%d inferred=%d route_overlap=%d/%d gaze_overlap=%d/%d retries=%d"),
                    S.observations,S.shared,S.predictions,S.overlap,S.routeChecks,S.sameGaze,S.gazeChecks,S.retries);
            }
            UE_LOG(LogTemp,Display,TEXT("FL_ROUND number=%d winner=%d reason=%hs score=%d-%d plants=%d saves=%d frames_ik=%d wrist_mean_cm=%.3f wrist_max_cm=%.3f attachment_max_cm=%.3f pose_updates=%d skipped=%d"),
                Game.num,Game.roundWinner,FinishNames[int(Game.reason)],Game.wins[0],Game.wins[1],Game.deployments,Game.defuses,Art.poseCount,
                Art.WristSum/FMath::Max(1,Art.poseCount),Art.MaxWrist,Art.MaxHandGap,Art.Updates,Art.VisSkips);
            Art.Play(Game.reason==Finish::Pulse?FLArt::Storm:Game.roundWinner==0?FLArt::Win:FLArt::Loss,.85f);
#if WITH_EDITOR
            if(Auto)++ObservedRounds;
#endif
            break;
        case Phase::Final:
            SaveMatch();Art.Play(Game.Winner()==0?FLArt::Win:FLArt::Loss,.84f);break;
        default:break;
    }
    UpdateMode(true);
}
void FFrostRuntime::Render(float dt){
    using namespace Frost;
    if(!Art.valid)return;
    if(Art.bInLobby){
        if(Game.phase!=Phase::Loading)Art.LobbyPose(Game.pick<0?8:Game.pick,dt,UI->rotating,Game.phase!=Phase::Home&&Game.phase!=Phase::Countdown,VR,Head,Look);
    }else{
        bool field=!Menu||Game.phase==Phase::Debrief;
        Art.PortPose(Game,dt,Hands,UI->watched,Head,Look,field);
    }
    if(DrawTime<=0||!VR){
        UI->Draw(Game);Slate->Invalidate(EInvalidateWidgetReason::Paint);
        if(Glass){Glass->RequestRenderUpdate();DrawTime=Menu?.033f:.055f;}
    }
}
void FFrostRuntime::Tick(float dt){
    using namespace Frost;
    if(!Started){Start();return;}
    if(!IsValid(PC)||!Pawn->GetWorld()||!FMath::IsFinite(dt)||dt<=0)return;
    float safe=FMath::Min(.25f,dt);
    WallTime+=safe;PhaseAge+=safe;Fresh+=safe;UI->t+=safe;
    UI->fps=FMath::FInterpTo(UI->fps,1.f/dt,safe,3);
    UI->fade=FMath::Max(0.f,UI->fade-safe*3.5f);UI->feedback=FMath::Max(0.f,UI->feedback-safe);
    if(Feedback>0&&((Feedback-=safe)<=0)){
        PC->SetHapticsByValue(0,0,EControllerHand::Left);PC->SetHapticsByValue(0,0,EControllerHand::Right);
    }
    Prev=Pads;Pads=RelayXR::Read();
    Viewpoint(safe);WorldUI(safe);
    Keyboard(safe);
    Input in;
#if PLATFORM_ANDROID && !UE_BUILD_SHIPPING
    const bool testInput=VR&&Game.phase==Phase::Live&&!Menu&&!Game.frozen&&Game.crew[0].alive()&&!Game.pilot;
    const auto beforePos=Game.crew[0].p;
    const float beforeTurn=Yaw;
    if(VR&&Pads.Active&&Pawn->Left->IsTracked()&&Pawn->Right->IsTracked())DeviceBothTracked=true;
#endif
    if(!Menu&&!Game.frozen&&Game.num>0)Control(safe,in);
    if(!(Game.phase==Was))OnStep();
    auto& me=Game.crew[0];int shot=me.shots;int hurt=me.hp;auto before=Game.spike.State;
#if WITH_EDITOR
    if(Auto){
        Profile(dt);
        if(XRCheck)Simulate(safe);
        else AutoStep(safe,in);
        if(Finished)return;
    }
#endif
    if(Game.phase==Phase::Loading){
        UI->load=FMath::Clamp(PhaseAge*.62f,0.f,.95f);
        if(PhaseAge>.8f&&Art.Map&&Art.Map->IsLevelVisible()){
            if(Art.Enter(Game,UI->prefs.southpaw)){
                UE_LOG(LogTemp,Display,TEXT("FL_LOAD stream_seconds=%.3f"),FPlatformTime::Seconds()-JoinedAt);
            }else UI->error=TEXT("팀 또는 이동 데이터를 불러올 수 없습니다.");
        }else if(!Art.Map||PhaseAge>100)UI->error=TEXT("경기장을 열 수 없습니다. 돌아가서 다시 시도하세요.");
    }else{
        float gameDt=safe;
#if WITH_EDITOR
        if(Bench)gameDt=1.f/30;
        else if(Fast&&Game.phase!=Phase::Countdown)gameDt=FMath::Min(.5f,safe*5);
#endif
        Game.Advance(gameDt,in);
#if PLATFORM_ANDROID && !UE_BUILD_SHIPPING
        if(testInput&&Pads.Active){
            if(in.move.len2()>.01f&&(FMath::Abs(Pads.LY)>.2f||FMath::Abs(Pads.Channel[RelayXR::LStick])>.2f))DeviceMove+=dist(beforePos,Game.crew[0].p);
            if(FMath::Abs(Pads.Channel[RelayXR::RStick])>.2f)DeviceTurn+=FMath::Abs(FRotator::NormalizeAxis(Yaw-beforeTurn));
        }
#endif
    }
    if(Game.phase!=Was)OnStep();
    if(before!=Game.spike.State){
        Mark(TEXT("spike"));
        if(Game.spike.State==Beacon::Armed)Art.Play(FLArt::Ping);
    }
    if(me.shots>shot&&!Game.pilot){Ping(.31f);DrawTime=0;}
    if(me.hp<hurt&&!Game.pilot)Ping(.61f);
    if(!me.alive()&&!Game.pilot&&Game.phase==Phase::Live&&UI->watched==0)Assign(1);
    Render(safe);LastHead=Head;
#if WITH_EDITOR
    if(Game.brain&&!Art.bInLobby&&Game.phase==Phase::Live&&WallTime>=NextOverlay&&FLNext::IsDebugRequested()){
        NextOverlay=WallTime+.18f;
        AIDisplay();
    }
#endif
}

