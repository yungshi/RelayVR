#include "FrostRuntime.h"
#if WITH_EDITOR
#include "FrostPilot.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Components/WidgetComponent.h"
#include "MotionControllerComponent.h"
#include "Camera/CameraComponent.h"
#include "HeadMountedDisplayFunctionLibrary.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMemory.h"
#include "HAL/PlatformTime.h"
#include "HAL/PlatformMisc.h"
#include "DynamicRHI.h"
#include "RHIStats.h"
#include "RenderTimer.h"
#include "UnrealClient.h"
#include "DrawDebugHelpers.h"
#include "EngineUtils.h"
#include "FrostAngleProxy.h"
#include "Components/BoxComponent.h"
#include "HAL/IConsoleManager.h"
#include "Animation/AnimSequence.h"
namespace {
TAutoConsoleVariable<int32> CVarFrostSeat(TEXT("fl.BotSeat"),1,TEXT("Select a simulated member 0..9"));
TAutoConsoleVariable<int32> CVarFrostView(TEXT("fl.BotView"),127,TEXT("1 sight, 2 regions, 4 route, 8 gaze, 16 shared contacts, 32 belief, 64 style, 128 boundaries"));
}
void FFrostRuntime::AIDisplay(){
    auto* World=Pawn->GetWorld();
    int32 mask=CVarFrostView.GetValueOnGameThread();
    int32 i=FMath::Clamp(CVarFrostSeat.GetValueOnGameThread(),0,9);
    if(!mask||!World)return;
    const auto& g=BotDirector.Network();
    const auto& m=Game.crew[i];const auto& info=BotDirector.Inspect(i);
    auto point=[&](int id){
        if(!g.valid(id))return FVector::ZeroVector;
        const auto& p=g.nodes[id].center;
        return Art.Point({p.x,p.y,p.z},14);
    };
    const FVector eye=Art.Point(m.p,m.crouched?108.f:148.f);
    if(mask&1){
        for(int s=-9;s<=9;++s){
            const auto dir=Frost::facing(m.ang+FMath::DegreesToRadians(info.halfFov*s/9.f));
            const float reach=Game.map.Trace(m.p,dir,float(eye.Z),0.f,3580.f);
            DrawDebugLine(World,eye,eye+FVector(dir.x,dir.y,0)*reach,FColor(85,206,231),false,.2f,0,.85f);
        }
    }
    if(mask&2){
        for(int id:info.visible)DrawDebugSphere(World,point(id),16,8,FColor::Green,false,.2f);
        for(int id:info.blocked)DrawDebugSphere(World,point(id),16,8,FColor::Red,false,.2f);
    }
    if(mask&4){
        const auto& path=BotDirector.PlanFor(i).path;
        FVector prev=Art.Point(m.p,13);
        for(int id:path){auto to=point(id);DrawDebugLine(World,prev,to,FColor::Orange,false,.2f,0,4.f);prev=to;}
        DrawDebugSphere(World,Art.Point(m.goal,17),32,8,FColor::Yellow,false,.2f);
    }
    if(mask&8){
        DrawDebugLine(World,eye,Art.Point(info.look,118),FColor::Yellow,false,.2f,0,3.f);
        if(info.preview>=0)DrawDebugLine(World,eye,Art.Point(info.future,118),FColor::Purple,false,.2f,0,3.f);
    }
    if(mask&16){
        auto& team=BotDirector.Team(i/5);
        for(auto& ally:team.allies())if(ally.slot>=0&&ally.alive&&ally.until>=Game.elapsed){
            auto p=Art.Point({ally.position.x,ally.position.y,ally.position.z},205);
            DrawDebugString(World,p,FString::Printf(TEXT("%d  area %d  gaze %d"),ally.slot,ally.assigned,ally.watch),nullptr,FColor::Cyan,.2f,true);
        }
        for(int j=0;j<10;j++)if(auto* o=team.last(j,Game.elapsed)){
            const auto at=Art.Point({o->point.x,o->point.y,o->point.z},102);
            DrawDebugString(World,at,FString::Printf(TEXT("Last %d / %.1fs"),j,Game.elapsed-o->time),nullptr,FColor::Orange,.2f,true);
        }
    }
    if(mask&32){
        int n=0;
        for(auto& pair:info.distribution){
            DrawDebugSphere(World,point(pair.first),7+58*FMath::Sqrt(pair.second),6,FColor::Magenta,false,.2f);
            if(++n>=55)break;
        }
    }
    if(mask&64){
        DrawDebugString(World,eye+FVector(0,0,93),FString::Printf(TEXT("%hs  task %d  evidence %d  %.0f%%"),Frost::StyleNames[info.style],int(m.task),int(info.kind),100*info.confidence),nullptr,FColor::White,.2f,true);
    }
    if(mask&128)for(TActorIterator<AFrostAngleProxy> It(World);It;++It){
        if(const auto* C=It->Boundary.Get())DrawDebugBox(World,C->GetComponentLocation(),C->GetScaledBoxExtent(),C->GetComponentQuat(),FColor::Cyan,false,.2f);
    }
}
void FFrostRuntime::PreviewAnimations(float dt){
    if(Finished||FScreenshotRequest::IsScreenshotRequested())return;
    UI->rotating=false;
    int slot=Stage/2;
    if(slot>=FLArt::ClipCount){
        if(AutoAge<.6f){AutoAge+=dt;return;}
        TArray<FString> files;IFileManager::Get().FindFiles(files,*(Run/TEXT("*_Pose_*.png")),true,false);
        ExitCheck(files.Num()==2*FLArt::ClipCount,TEXT("animation_preview_files"));return;
    }
    auto& motion=Art.Motion[slot];
    if(!motion.Sequence||motion.Length<=0||motion.Samples.Num()<2){ExitCheck(false,TEXT("missing_preview_clip"));return;}
    if(Art.PreviewMotion!=slot){
        Art.PreviewMotion=slot;AutoAge=0;Art.heroPhase=0;
        UE_LOG(LogTemp,Display,TEXT("FL_PREVIEW clip=%d asset=%s length=%.3f samples=%d"),slot,*motion.Sequence->GetName(),motion.Length,motion.Samples.Num());
        return;
    }
    AutoAge+=dt;
    float threshold=FMath::Max(.23f,motion.Length*.25f);
    if((Stage%2)!=0)threshold=FMath::Max(.58f,motion.Length*.71f);
    if(AutoAge<threshold||Art.Hero.anim!=slot)return;
    FString why=FString::Printf(TEXT("Pose_%02d_%c"),slot,Stage%2?'B':'A');
    Snapshot(*why);++Stage;
    if(Stage==2*FLArt::ClipCount)AutoAge=0;
}

void FFrostRuntime::InitQA(){
    const auto* args=FCommandLine::Get();
    XRCheck=FParse::Param(args,TEXT("FrostXRCheck"));
    Bench=FParse::Param(args,TEXT("FrostBench"));
    Screen=FParse::Param(args,TEXT("FrostScreens"));
    Fast=FParse::Param(args,TEXT("FrostFast"));
    PoseCheck=FParse::Param(args,TEXT("FrostPoses"));
    Auto=XRCheck||Bench||Screen||PoseCheck||FParse::Param(args,TEXT("FrostFlow"));
    if(!Auto)return;
    Art.raw=FParse::Param(args,TEXT("FrostReference"));
    Expected=1;FParse::Value(args,TEXT("FrostTrips="),Expected);Expected=FMath::Clamp(Expected,1,40);
    FString label;
    if(!FParse::Value(args,TEXT("FrostLabel="),label))label=FDateTime::Now().ToString(TEXT("%m%d-%H%M%S"));
    label=FPaths::MakeValidFileName(label);label.ReplaceInline(TEXT(".."),TEXT("_"));
    Run=Dir/TEXT("Runs")/label;
    Game.randomState=8421;
    Game.pilot=Bench;
    if(Game.granted&&FParse::Param(args,TEXT("FrostLeague"))){
        Frost::Options options;options.league=true;options.buy=5;options.round=60;options.result=2;options.final=7;
        Game.Configure(options);
    }
    StartAt=FrameAt=FPlatformTime::Seconds();
    Csv=TEXT("wall_s,frame,phase,round,frame_ms,game_ms,render_ms,gpu_ms,draw_calls,ram_mib,xr_layers,xr_ends,xr_input,pose_updates,pose_skips,live_actors\n");
    Events=TEXT("game_s,event,phase,round,w0,w1,finish,pick,alive0,alive1,purchases,plants,defuses,recoveries\n");
    UE_LOG(LogTemp,Display,TEXT("FL_TEST begin dir=%s xr=%d desktop=%d bench=%d reference=%d accelerated=%d trips=%d"),
        *Run,XRCheck,!XRCheck,Bench,Art.raw,Fast,Expected);
}
void FFrostRuntime::Profile(float dt){
    const double now=FPlatformTime::Seconds();
    float ms=float((now-FrameAt)*1000);
    FrameAt=now;
    ++Frames;MemAge-=FMath::Min(dt,.35f);
    if(MemAge<=0){CpuMem=float(FPlatformMemory::GetStats().UsedPhysical/1048576.);MemAge=1;Peak=FMath::Max(Peak,CpuMem);}
    const float cpu=FPlatformTime::ToMilliseconds(GGameThreadTime);
    const float rt=FPlatformTime::ToMilliseconds(GRenderThreadTime);
    const float gpu=FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles());
    Csv+=FString::Printf(TEXT("%.4f,%d,%hs,%d,%.4f,%.4f,%.4f,%.4f,%d,%.1f,%d,%d,%llu,%d,%d,%d\n"),
        now-StartAt,Frames,Frost::PhaseNames[int(Game.phase)],Game.num,ms,cpu,rt,gpu,GNumDrawCallsRHI[0],CpuMem,
        RelayXR::Projections(),RelayXR::Frames(),Pads.Sample,Art.Updates,Art.VisSkips,Game.Alive(0)+Game.Alive(1));
    if(Frames%300==0){
        WriteTrace();
        UE_LOG(LogTemp,Display,TEXT("FL_TELEMETRY frames=%d ms=%.2f game=%.2f render=%.2f gpu=%.2f draws=%d ram=%.1f age=%.2f phase=%hs"),
            Frames,ms,cpu,rt,gpu,GNumDrawCallsRHI[0],CpuMem,PhaseAge,Frost::PhaseNames[int(Game.phase)]);
    }
    if(!Art.valid||!UI->error.IsEmpty())ExitCheck(false,TEXT("asset_or_scene_error"));
    if((now-StartAt)>3600+1100*Expected)ExitCheck(false,TEXT("timeout"));
}
void FFrostRuntime::WriteTrace(){
    if(Run.IsEmpty())return;
    if(!Csv.IsEmpty()){
        if(FFileHelper::SaveStringToFile(Csv,*(Run/TEXT("frames.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM,&IFileManager::Get(),FILEWRITE_Append))Csv.Reset();
    }
    if(!Events.IsEmpty()){
        if(FFileHelper::SaveStringToFile(Events,*(Run/TEXT("events.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM,&IFileManager::Get(),FILEWRITE_Append))Events.Reset();
    }
}
void FFrostRuntime::Snapshot(const TCHAR* reason){
    if(FScreenshotRequest::IsScreenshotRequested()||Bench)return;
    FString path=Run/FString::Printf(TEXT("%02d_%02d_%s.png"),Trips+1,++Captured,reason);
    FScreenshotRequest::RequestScreenshot(path,!VR&&!PoseCheck,false);
    UE_LOG(LogTemp,Display,TEXT("FL_SHOT %s"),*path);
}
void FFrostRuntime::ExitCheck(bool ok,const TCHAR* reason){
    if(Finished)return;
    Finished=true;
    const FString summary=FString::Printf(TEXT("status=%s reason=%s trips=%d rounds=%d layers=%d end=%d tracked=%d inputs=%d pointer=%d nav=%d head_delta=%.3f left_delta=%.3f right_delta=%.3f move=%.2f turn=%.2f grip=%.3f trigger=%.3f stick=%.3f frames=%d peak_ram=%.1f sounds=%d wrist_mean=%.3f wrist_max=%.3f pivot_gap=%.3f navmesh=%d\n"),
        ok?TEXT("PASS"):TEXT("PARTIAL"),reason,Trips,ObservedRounds,RelayXR::Projections(),RelayXR::Frames(),Tracked,XRPolls,Confirm,NavHits,HeadTravel,LeftTravel,RightTravel,Travel,Rotated,GripPeak,TriggerPeak,StickPeak,Frames,Peak,Art.SoundsIssued,
        Art.WristSum/FMath::Max(1,Art.poseCount),Art.MaxWrist,Art.MaxHandGap,Art.bNavReady);
    UE_LOG(LogTemp,Display,TEXT("FL_TEST end %s"),*summary);
    WriteTrace();FFileHelper::SaveStringToFile(summary,*(Run/TEXT("result.txt")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    if(VR)RelayXR::Drive({});
    FPlatformMisc::RequestExit(false);
}
void FFrostRuntime::CheckClick(int id){
    auto cursor=UI->Center(id);
    int hit=UI->At(cursor);
    if(hit!=id){UE_LOG(LogTemp,Warning,TEXT("FL_CHECK miss id=%d actual=%d"),id,hit);return;}
    UI->mouse=cursor;UI->hover=hit;IssuedAt=FPlatformTime::Seconds();Action(hit);
}
void FFrostRuntime::AutoStep(float dt,Frost::Input& in){
    using namespace Frost;
    if(Finished)return;
    if(PoseCheck){PreviewAnimations(dt);return;}
    if(Was!=Game.phase)return;
    if(PhaseAge>125&&Game.phase!=Phase::Live){ExitCheck(false,TEXT("phase_timeout"));return;}
    if(Game.phase==Phase::Home&&Trips==Expected){
        if(PhaseAge>.48f&&Stage!=120){Snapshot(TEXT("Return"));Stage=120;}
        if(PhaseAge>1.45f)ExitCheck(Game.options.league?ObservedRounds>=13*Trips:ObservedRounds==Trips,TEXT("desktop_flow"));
        return;
    }
    if(Game.phase==Phase::Home){
        if(Stage==0&&PhaseAge>1.2f){Snapshot(TEXT("Home"));Stage=1;}
        if(Stage==1&&PhaseAge>2.3f){
            if(Screen&&Trips==0){CheckClick(Deck::Settings);Stage=2;}
            else if(!Game.options.league&&!Game.pilot&&(Trips%2)){
                CheckClick(Deck::QuickDefense);
                if(Game.Attack(0)){ExitCheck(false,TEXT("quick_defense"));return;}
                Stage=203;return;
            }else{CheckClick(Deck::Play);Stage=10;}
        }
        if(Stage==203&&PhaseAge>2.6f){CheckClick(Deck::Play);Stage=10;}
        if(Stage==2&&PhaseAge>2.65f){
            bool prior=Game.brain!=nullptr;
            CheckClick(Deck::BotVersion);
            if(prior==(Game.brain!=nullptr)){ExitCheck(false,TEXT("ai_switch"));return;}
            Stage=201;return;
        }
        if(Stage==201&&PhaseAge>3.0f){
            bool prior=Game.brain!=nullptr;CheckClick(Deck::BotVersion);
            if(prior==(Game.brain!=nullptr)){ExitCheck(false,TEXT("ai_restore"));return;}
            Stage=202;return;
        }
        if(Stage==202&&PhaseAge>3.25f){Snapshot(TEXT("Preferences"));Stage=3;}
        if(Stage==3&&PhaseAge>3.8f){CheckClick(Deck::Back);Stage=4;}
        if(Stage==4&&PhaseAge>4.4f){CheckClick(Deck::Help);Stage=5;}
        if(Stage==5&&PhaseAge>5.2f){Snapshot(TEXT("Guide"));Stage=6;}
        if(Stage==6&&PhaseAge>6.0f){CheckClick(Deck::Back);Stage=7;}
        if(Stage==7&&PhaseAge>6.7f){CheckClick(Deck::Play);Stage=10;}
        return;
    }
    if(Game.phase==Phase::Countdown){
        if(Stage==10&&PhaseAge>.52f){Snapshot(TEXT("Countdown"));Stage=11;}
        return;
    }
    if(Game.phase==Phase::Select){
        if(Stage<12&&PhaseAge>.68f){const int ids[]={8,10,16};CheckClick(Deck::Select+ids[Trips%3]);Stage=12;}
        if(Stage==12&&PhaseAge>1.22f){Snapshot(TEXT("Select"));Stage=13;}
        if(Stage==13&&PhaseAge>2.21f){CheckClick(Deck::Lock);Stage=14;}
        return;
    }
    if(Game.phase==Phase::Ready&&Stage==14&&PhaseAge>.12f){Snapshot(TEXT("Crew"));Stage=15;}
    if(Game.phase==Phase::Loading&&Stage==15&&PhaseAge>.12f){Snapshot(TEXT("Loading"));Stage=16;}
    if(Game.phase==Phase::Market){
        if(Bench)return;
        if(PhaseAge>.23f&&Stage<20){
            auto& me=Game.crew[0];
            int k=Game.num==1?1+Trips%2:Game.num==2?3:2;
            if(Game.CanBuy(k))CheckClick(Deck::Buy+k);
            if(Game.CanBuy(0))CheckClick(Deck::Buy);
            if(me.bank>=200&&me.charges[0]<2)CheckClick(Deck::Upgrade);
            Stage=20;
        }
        if(Stage==20&&PhaseAge>.71f){Snapshot(TEXT("Market"));Stage=21;}
        if(Stage==21&&PhaseAge>1.25f){CheckClick(Deck::Close);Stage=22;}
        if(Stage==22&&PhaseAge>1.82f){
            Snapshot(TEXT("Field"));
            auto& me=Game.crew[0];V pt=me.p+facing(me.ang)*44;
            bool released=Game.Grip(false,pt),held=Game.Grip(true,pt);
            UE_LOG(LogTemp,Display,TEXT("FL_TEST desktop_grip drop=%d recover=%d"),released,held);
            Stage=23;
        }
        if(Stage==23&&PhaseAge>2.6f&&Screen&&Game.num==1){Open(Deck::PageType::Paused);Stage=24;}
        if(Stage==24&&PhaseAge>3.3f){Snapshot(TEXT("Pause"));Stage=25;}
        if(Stage==25&&PhaseAge>4.1f){Open(Deck::PageType::Game);Stage=26;}
        return;
    }
    if(Game.phase==Phase::Live){
        if(Bench)return;
        auto& p=Game.crew[0];if(!p.alive())return;
        if(Stage<30&&PhaseAge>.35f){
            Game.UseSkill(0);Stage=30;
        }
        V goal=(Game.spike.Active()||Game.spike.State==Beacon::Loose)?Game.spike.Position:Game.map.SitePoint(Game.preferred);
        V next=Game.map.Waypoint(p.p,goal);
        in.move=(next-p.p).norm();
        bool place=Game.Attack(0)&&p.carried&&Game.Site(p.p)>=0;
        bool off=!Game.Attack(0)&&Game.spike.Active()&&dist(p.p,goal)<90;
        if(place||off){
            if(!Game.spikeOut)Game.ToggleSpike();
            in.move={};in.use=true;
            if(Stage==30&&Game.spike.Progress>1){Snapshot(TEXT("Link"));Stage=31;}
        }else{
            if(Game.spike.State==Beacon::Loose&&dist(p.p,goal)<100&&Game.Attack(0))in.use=true;
            if(Game.spikeOut)Game.ToggleSpike();
            V direction=in.move;
            int nearest=-1;float range=9999;
            for(int i=5;i<10;i++){
                auto& t=Game.crew[i];float d=dist(p.p,t.p);
                if(t.alive()&&d<range&&Game.map.Visible(p.p,t.p)){nearest=i;range=d;}
            }
            if(nearest>=0){
                direction=(Game.crew[nearest].p-p.p).norm();
                in.press=Game.cycle%5!=0;in.support=true;
                in.pitch=std::atan2(Game.map.Height(Game.crew[nearest].p)+108-Game.map.Height(p.p)-146,range);
            }
            if(Game.spike.Active()&&Game.Attack(0)&&dist(goal,p.p)<235)in.move={};
            in.direction=direction;in.originHeight=146;in.heading=yaw(direction);
            Yaw=FMath::RadiansToDegrees(in.heading);Pitch=FMath::RadiansToDegrees(in.pitch);
        }
        if(Stage==30&&PhaseAge>4){Snapshot(TEXT("Combat"));Stage=32;}
        if(Game.spike.Active()&&Stage!=33){Snapshot(TEXT("Linked"));Stage=33;}
        return;
    }
    if(Game.phase==Phase::Debrief&&Stage!=17&&PhaseAge>.15f){Snapshot(TEXT("Round"));Stage=17;}
    if(Game.phase==Phase::Final&&Stage!=0&&PhaseAge>.24f){Snapshot(TEXT("Final"));Stage=0;}
}
void FFrostRuntime::Simulate(float dt){
    using namespace Frost;
    using namespace RelayXR;
    if(Finished)return;
    if(Game.phase!=Phase::Live)XRLiveReference=false;
    Request request{};
    auto& keys=request.Values;
    auto set=[&](int key,float v=1){keys.Channel[key]=v;};
    auto aim=[&](int id){
        if(!Glass)return;
        auto pt=UI->Center(id);if(pt.X<0)return;
        auto local=FVector(0,640-pt.X,360-pt.Y);
        auto at=Glass->GetComponentTransform().TransformPosition(local);
        request.Pose=true;
        request.RightPosition=FVector(36,18,-22);
        auto dir=Look.UnrotateVector(at-Head)-request.RightPosition;
        request.RightAim=dir.Rotation();
    };
    if(Game.phase==Phase::Home&&Trips>=Expected){
        if(PhaseAge>.7f&&!XRDone){Snapshot(TEXT("XRReturn"));XRDone=true;}
        if(PhaseAge>2){
            bool verified=Confirm>=3&&Tracked>20&&XRPolls>10&&RelayXR::Projections()>20&&GripPeak>.55f&&TriggerPeak>.6f&&Travel>12&&Rotated>15&&XRMoveStickPeak>.55f&&XRTurnStickPeak>.55f&&XRMoveSamples>=2&&XRTurnSamples>=2&&ObservedRounds==Trips;
            UE_LOG(LogTemp,Display,TEXT("FL_XR_MEASURE move_cm=%.3f yaw_deg=%.3f move_stick=%.3f turn_stick=%.3f move_samples=%d turn_samples=%d"),Travel,Rotated,XRMoveStickPeak,XRTurnStickPeak,XRMoveSamples,XRTurnSamples);
            ExitCheck(verified,TEXT("xr_flow"));
        }
        return;
    }
    if(!VR||!Glass){
        if(PhaseAge>5)ExitCheck(false,TEXT("no_stereo_session"));
        return;
    }
    auto one=Pawn->Left->GetComponentLocation(),two=Pawn->Right->GetComponentLocation();
    if(Pawn->Right->IsTracked()&&Pawn->Left->IsTracked()){
        if(Tracked++==0){RefHead=Head;RefLeft=one;RefRight=two;}
        if(Game.phase==Phase::Home||Game.phase==Phase::Select){
            HeadTravel=FMath::Max(HeadTravel,float(FVector::Distance(Head,RefHead)));
            LeftTravel=FMath::Max(LeftTravel,float(FVector::Distance(one,RefLeft)));
            RightTravel=FMath::Max(RightTravel,float(FVector::Distance(two,RefRight)));
        }
    }
    if(Pads.Active)++XRPolls;
    GripPeak=FMath::Max(GripPeak,Pads.Channel[RGrip]);
    TriggerPeak=FMath::Max(TriggerPeak,Pads.Channel[RTrigger]);
    StickPeak=FMath::Max(StickPeak,FMath::Max(FMath::Abs(Pads.LY),FMath::Abs(Pads.Channel[RStick])));
    if(Frames%60==1||Frames==5||Frames==15){
        UE_LOG(LogTemp,Display,TEXT("FL_SIM observed phase=%hs age=%.2f sample=%llu tracked=%d head=%s left=%s right=%s aim=%s cursor=%s hover=%d want=%d nav=%d grip=%.2f select=%.2f ly=%.2f rx=%.2f layers=%d"),
            PhaseNames[int(Game.phase)],PhaseAge,Pads.Sample,Tracked,*Head.ToString(),*one.ToString(),*two.ToString(),
            *Pawn->RayR->GetComponentRotation().ToString(),*UI->mouse.ToString(),UI->hover,PressIndex,UI->nav,Pads.Channel[RGrip],Pads.Channel[RTrigger],Pads.LY,Pads.Channel[RStick],Projections());
    }
    if(PhaseAge>65&&(Game.phase==Phase::Home||Game.phase==Phase::Select)){
        Snapshot(TEXT("XRBlocked"));ExitCheck(false,TEXT("controller_menu_timeout"));return;
    }
    if(Game.phase==Phase::Home&&Stage==0&&PhaseAge>.91f){Snapshot(TEXT("XRHome"));Stage=1;}
    if(Game.phase==Phase::Select&&PhaseAge>.64&&Stage==1){Snapshot(TEXT("XRSelect"));Stage=2;}
    if(Game.phase==Phase::Ready&&PhaseAge>.05&&Stage==2){Snapshot(TEXT("XRCrew"));Stage=3;}
    if(Game.phase==Phase::Market&&PhaseAge>.31f&&Stage<4){Snapshot(TEXT("XRMarket"));Stage=4;}
    int want=0;
    if(Game.phase==Phase::Home&&PhaseAge>1.6f)want=Deck::Play;
    else if(Game.phase==Phase::Select&&PhaseAge>1)want=Game.pick==8?Deck::Lock:Deck::Select+8;
    else if(Game.phase==Phase::Market&&UI->openShop&&PhaseAge>.7f){
        want=Game.CanBuy(1)&&Game.crew[0].primary<0?Deck::Buy+1:Deck::Close;
    }
    if(PressIndex!=want){PressIndex=want;ClickAge=0;AutoAge=0;LastCommand=0;}
    if(want){
        aim(want);
        ClickAge+=dt;AutoAge+=dt;
        if(UI->hover==want){
            if(ClickAge>.44f&&!Blocking){
                if(LastCommand==0){LastCommand=ClickAge;IssuedAt=FPlatformTime::Seconds();}
                if(ClickAge-LastCommand<.27f)set(RTrigger,.98f);
                else if(ClickAge-LastCommand>.7f){LastCommand=0;ClickAge=0;}
            }
        }else{
            LastCommand=0;
            if(AutoAge>3.2f&&dt>0){
                // A second accessible path if the runtime does not implement location injection.
                if(!FocusHeld&&FMath::Abs(Pads.LY)<.12f&&FMath::Fmod(AutoAge,.51f)<.22f)keys.LY=-1.f;
            }
        }
    }else if(Game.phase==Phase::Market&&!UI->openShop){
        const float t=PhaseAge;
        request.Pose=true;
        request.RightPosition=FVector(36,18,-24);
        if(t<5||t>6)set(RGrip,.9f);
        if(t>3&&t<4)set(LGrip,.87f);
        if(t>6.7f&&Stage==4){Snapshot(TEXT("XRGrip"));Stage=5;}
        if(t>7&&t<7.5f)set(LTrigger,.85f);
        if(t>8&&t<8.4f)set(LTrigger,.85f);
    }else if(Game.phase==Phase::Live){
        const float t=PhaseAge;
        request.Pose=true;request.RightPosition=FVector(37,15,-25);
        set(RGrip,.86f);
        bool manual=Game.crew[0].alive();
        if(manual){
            auto& p=Game.crew[0];
            if(t<1.2f){keys.LY=.92f;set(RStick,.9f);}
            else if(t<2.2f)set(LStick,-.8f);
            else if(t<3.2f)set(RStick,-.9f);
            if(t>.25f&&t<1.5f)set(RTrigger,.95f);
            if(t>1.85f&&t<2.22f)set(RClick);
            if(t>4.8f&&t<5.3f)set(A);
            if(t>5.65f&&t<6.15f)set(LClick);
            if(t>6.25&&t<6.68f)set(LClick);
            if(t>3.4f&&Stage==5){Snapshot(TEXT("XRLive"));Stage=6;}
            if(t>3.5f){
                V target=Game.spike.Active()||Game.spike.State==Beacon::Loose?Game.spike.Position:Game.map.SitePoint(Game.preferred);
                V dir=(Game.map.Waypoint(p.p,target)-p.p).norm();
                V front=facing(FMath::DegreesToRadians(float(Look.Yaw)));
                V lateral{-front.y,front.x};
                keys.LY=dir.dot(front);set(LStick,dir.dot(lateral));
                if(p.carried&&Game.Site(p.p)>=0){
                    keys.LY=0;set(LStick,0);
                    if(!Game.spikeOut)set(LClick);else set(RTrigger,.92f);
                    if(Game.spike.Progress>.6f&&Stage!=7){Snapshot(TEXT("XRLink"));Stage=7;}
                }else if(Game.spike.State==Beacon::Loose&&dist(p.p,target)<90)set(LClick);
                else if(t>7.2f){
                    if(Game.spikeOut)set(LClick);
                    else set(RTrigger,.88f);
                }
            }
            if(!XRLiveReference||XRLiveRound!=Game.num){
                XRLiveReference=true;XRLiveRound=Game.num;XRLiveOrigin=p.p;XRLiveYaw=Yaw;
                UE_LOG(LogTemp,Display,TEXT("FL_XR_ORIGIN round=%d x=%.3f y=%.3f z=%.3f yaw=%.3f"),Game.num,p.p.x,p.p.y,p.p.z,Yaw);
            }
            if(Pads.Active){
                const float MoveStick=FMath::Max(FMath::Abs(Pads.LY),FMath::Abs(Pads.Channel[LStick]));
                const float TurnStick=FMath::Abs(Pads.Channel[RStick]);
                XRMoveStickPeak=FMath::Max(XRMoveStickPeak,MoveStick);
                XRTurnStickPeak=FMath::Max(XRTurnStickPeak,TurnStick);
                if(MoveStick>.55f)++XRMoveSamples;
                if(TurnStick>.55f)++XRTurnSamples;
            }
            Travel=FMath::Max(Travel,dist(p.p,XRLiveOrigin));
            Rotated=FMath::Max(Rotated,FMath::Abs(float(FRotator::NormalizeAxis(Yaw-XRLiveYaw))));
        }
    }else if(Game.phase==Phase::Debrief){
        if(Stage!=3){Snapshot(TEXT("XRRound"));Stage=3;}
    }else if(Game.phase==Phase::Final){
        if(Stage!=0){Snapshot(TEXT("XRFinal"));Stage=0;}
    }
    Drive(request);
}
#endif

