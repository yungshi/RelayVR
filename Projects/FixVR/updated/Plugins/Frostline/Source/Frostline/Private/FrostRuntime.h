#pragma once
#include "CoreMinimal.h"
#include "RelayArt.h"
#include "RelayAI.h"
#include "RelaySheet.h"
#include "RelayXR.h"

class AFrostPilot;
class UWidgetComponent;
class APlayerController;
class SWidget;
class FFrostRuntime final {
public:
    explicit FFrostRuntime(AFrostPilot* In);
    void Start();
    void Tick(float dt);
    void Stop();
private:
    AFrostPilot* Pawn;
    APlayerController* PC=nullptr;
    Frost::RelayDirector BotDirector;
    Frost::Match Game;
    FLArt::FScene Art;
    FLArt::FHandData Hands;
    TSharedPtr<Deck::Sheet> UI;
    TSharedPtr<Deck::SRelaySheet> Slate;
    TSharedPtr<SWidget> Layer;
    class UStereoLayerComponent* HudLayer=nullptr;
    UWidgetComponent* Glass=nullptr;
    RelayXR::Frame Pads,Prev;
#if PLATFORM_ANDROID && !UE_BUILD_SHIPPING
    // Per-session counters only. No controller poses or device identifiers are written.
    int32 DeviceMenuEvents=0;
    bool DeviceBothTracked=false;
    float DeviceMove=0,DeviceTurn=0;
#endif
    FString Dir,Run;
    FVector Head=FVector::ZeroVector,LastHead=FVector::ZeroVector,BeamOrigin=FVector::ZeroVector,BeamEnd=FVector::ZeroVector;
    FRotator Look=FRotator::ZeroRotator;
    FVector2D PrevMouse=FVector2D(-99,-99);
    bool VR=false,Menu=false,Started=false,Targeted=false,Initial=true,NeedAnchor=true,TurnHeld=false,FocusHeld=false;
    bool HadGrip=false,Blocking=false,OtherHeld=false,Toy=false,Applied=false,Watching=false;
    float TrackingLift=0,CalibrationAge=0,StandingSample=0;
    float Yaw=0,Pitch=0,MenuPress=0,Fresh=0,PhaseAge=0,DrawTime=0,StepClock=0,Feedback=0,Height=164,JumpTime=0,JumpCooldown=0;
    float OtherTime=0,WallTime=0,LastSecond=0,LastHit=0,IdleTime=0,AnchorZ=0;
    double LoadedAt=0,JoinedAt=0;
    int LastHover=0,RoundSeen=0,OldPurchases=0,Shown=0;
    Frost::Phase Was=Frost::Phase::Home;
    void UpdateMode(bool force=false);
    void Configure();
    void Store();
    void Apply();
    void WorldUI(float dt);
    void Keyboard(float dt);
    void Action(int cmd);
    void Back();
    void Open(Deck::PageType page);
    void Return();
    void OnStep();
    void Viewpoint(float dt);
    void Control(float dt,Frost::Input& in);
    void Render(float dt);
    void Ping(float n);
    void SaveMatch();
    void Mark(const TCHAR* reason);
    void Audio();
    void Assign(int index);
    bool Down(int k)const{return Pads.Channel[k]>.55f;}
    bool Pressed(int k)const{return Down(k)&&Prev.Channel[k]<=.55f;}
    bool Released(int k)const{return !Down(k)&&Prev.Channel[k]>.55f;}
#if WITH_EDITOR
    bool Auto=false,XRCheck=false,Bench=false,Fast=false,PoseCheck=false,Screen=false;
    int Trips=0,Expected=0,Stage=0,Captured=0,PressIndex=0,Attempts=0,ExpectedRound=0,ObservedRounds=0;
    int Frames=0,XRPolls=0,Tracked=0,LayerCount=0,ClickCount=0,Tools=0,Taps=0,NavHits=0,Confirm=0;
    float CpuMem=0,MemAge=0,DtSum=0,AutoAge=0,ClickAge=0,LastUi=0,LastCommand=0,Peak=0,StartZ=0;
    float HeadTravel=0,LeftTravel=0,RightTravel=0,Travel=0,Rotated=0,TriggerPeak=0,GripPeak=0,StickPeak=0;
    FVector RefHead=FVector::ZeroVector,RefLeft=FVector::ZeroVector,RefRight=FVector::ZeroVector;
    // Editor-only XR evidence: use actual player round origin and turn reference.
    bool XRLiveReference=false;
    Frost::V XRLiveOrigin{};
    float XRLiveYaw=0,XRMoveStickPeak=0,XRTurnStickPeak=0;
    int XRLiveRound=0,XRMoveSamples=0,XRTurnSamples=0;
    double FrameAt=0,StartAt=0,IssuedAt=0,XRDeadline=0;
    FString Csv,Events;
    bool Finished=false,TestPress=false,Logged=false,Found=false,SkipLoad=false,IsLive=false,XRDone=false;
    float NextOverlay=0;
    void AIDisplay();
    void PreviewAnimations(float dt);
    void InitQA();
    void Profile(float dt);
    void WriteTrace();
    void Snapshot(const TCHAR* reason);
    void AutoStep(float dt,Frost::Input& in);
    void Simulate(float dt);
    void CheckClick(int id);
    void ExitCheck(bool ok,const TCHAR* reason);
#endif
};

