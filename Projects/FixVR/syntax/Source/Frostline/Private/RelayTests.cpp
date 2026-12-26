#include "RelayMatch.h"
#include "RelayAI.h"
#include "FrostAngleProxy.h"
#include "Components/BoxComponent.h"
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"
#include "RelaySheet.h"
#include "FrostVisualAudit.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/Skeleton.h"
#include "Animation/AnimSequence.h"
#include "AssetRegistry/AssetData.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Modules/ModuleManager.h"
#include "RelayArt.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRelayFullMatch,"Frostline.Model.ThreeMatches",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRelayFullMatch::RunTest(const FString& Parameters){
    using namespace Frost;
    for(int n=0;n<3;++n){
        Match M(421+n*785);M.pilot=true;
        TestTrue(TEXT("Open"),M.Play());M.Advance(3.03f);
        TestTrue(TEXT("Lock handling"),!M.Select(2)&&M.Select(8)&&M.Lock());
        M.Advance(4);TestTrue(TEXT("Ready"),M.Loaded());
        int Rounds=0;
        for(int s=0;s<19000&&M.phase!=Phase::Home;s++){
            auto Old=M.phase;M.Advance(1.f/30);
            if(M.phase==Phase::Debrief&&Old==Phase::Live)++Rounds;
        }
        TestEqual(TEXT("Single-round match"),Rounds,1);TestTrue(TEXT("Home"),M.phase==Phase::Home);
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRelayOT,"Frostline.Model.Overtime",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRelayOT::RunTest(const FString& Parameters){
    using namespace Frost;
    Options O;O.league=true;O.buy=5;
    Match User,Admin(78,true);
    TestFalse(TEXT("Restricted"),User.Configure(O));
    TestTrue(TEXT("Authorized"),Admin.Configure(O));
    Admin.Play();Admin.Advance(3.2f);Admin.Select(8);Admin.Lock();Admin.Advance(4);Admin.Loaded();
    for(int n=0;n<26;n++){
        TestEqual(TEXT("Side"),Admin.attack,n<12?0:n<24?1:n%2);
        Admin.Advance(5.1f);Admin.Resolve(n<24?n%2:0,Finish::Eliminated);Admin.Advance(5.1f);
    }
    TestTrue(TEXT("14:12"),Admin.phase==Phase::Final&&Admin.wins[0]==14&&Admin.wins[1]==12);
    Admin.Advance(14.1f);
    TestTrue(TEXT("Creator returns to the lobby with regulation still selected"),Admin.phase==Phase::Home&&Admin.options.league&&Admin.num==0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRelayUIContracts,"Frostline.Model.MenuFocus",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRelayUIContracts::RunTest(const FString& Parameters)
{
    Frost::Match match(8421);
    Deck::Sheet ui;
    for (bool spatial : {false, true})
    {
        match.Home();
        ui.VR = spatial;
        ui.page = Deck::PageType::Game;
        ui.Draw(match);
        const auto play = ui.Center(Deck::Play);
        TestEqual(TEXT("PLAY center"), ui.At(play), int(Deck::Play));
        TestEqual(TEXT("Attack side button"),ui.At(ui.Center(Deck::QuickAttack)),int(Deck::QuickAttack));
        TestEqual(TEXT("Defense side button"),ui.At(ui.Center(Deck::QuickDefense)),int(Deck::QuickDefense));
        match.attack=spatial?1:0;
        ui.Areas.Add(Deck::Region{Deck::Lock, float(play.X)-5, float(play.Y)-5, 10, 10, false});
        TestEqual(TEXT("Disabled overlay intercepts press"), ui.At(play), int(Deck::Nothing));
        ui.error = TEXT("Test modal");
        ui.Draw(match);
        TestEqual(TEXT("Only modal receives input"), ui.Areas.Num(), 1);
        TestEqual(TEXT("Modal navigation"), ui.Step(-10), int(Deck::GoHome));
        TestEqual(TEXT("Disabled movement"), ui.Step(0), int(Deck::Nothing));
        TestEqual(TEXT("Modal exit center"), ui.At(ui.Center(Deck::GoHome)), int(Deck::GoHome));
        ui.error.Reset();
        TestTrue(TEXT("Start once"), match.Play() && !match.Play());
        match.Advance(2.95f);
        TestTrue(TEXT("Countdown not skipped"), match.phase == Frost::Phase::Countdown);
        match.Advance(.1f);
        ui.Draw(match);
        TestEqual(TEXT("Lock waits for pick"), ui.At({640,650}), int(Deck::Nothing));
        for (int n=0; n<Frost::CatalogSize; ++n)
        {
            const int actual=ui.At({112.+138.*(n%3), 185.+65.*(n/3)});
            TestEqual(TEXT("Roster hit test"), actual, match.available[n]?int(Deck::Select)+n:int(Deck::Nothing));
        }
        TestTrue(TEXT("Enabled roster card"), match.Select(8));
        ui.Draw(match);
        TestEqual(TEXT("Lock active"), ui.At(ui.Center(Deck::Lock)), int(Deck::Lock));
        TestTrue(TEXT("Double lock"), match.Lock() && !match.Lock());
        match.Advance(4);
        if (!TestTrue(TEXT("Market opened"), match.Loaded())) return false;
        TestTrue(TEXT("Selected side and carrier"),match.Attack(0)!=spatial&&match.spike.Owner==(spatial?5:0));
        ui.Draw(match);
        const auto card=ui.Center(Deck::Buy+1);
        TestEqual(TEXT("Affordable item"),ui.At(card),int(Deck::Buy)+1);
        const int funds=match.crew[0].bank;
        TestTrue(TEXT("Free Vandal once"),match.Buy(1)&&!match.Buy(1)&&match.crew[0].bank==funds);
        for(int tier=0;tier<2;tier++){
            ui.Draw(match);
            const int cmd=Deck::ArmorBuy+tier;
            const auto button=ui.Center(cmd);
            TestEqual(TEXT("Armor button"),ui.At(button),cmd);
            TestTrue(TEXT("Armor purchase"),match.BuyArmor(tier)&&!match.BuyArmor(tier));
            TestEqual(TEXT("Armor debit"),match.crew[0].bank,funds-Frost::ArmorShop[tier].price);
            ui.Draw(match);
            TestEqual(TEXT("Armor disabled"),ui.At(button),int(Deck::Nothing));
        }
        ui.Draw(match);
        TestEqual(TEXT("Owned item disabled"),ui.At(card),int(Deck::Nothing));
        for (auto page : {Deck::PageType::Paused, Deck::PageType::Guide,
                         Deck::PageType::Preferences, Deck::PageType::AskHome, Deck::PageType::AskExit})
        {
            ui.page=page;
            ui.Draw(match);
            TestFalse(TEXT("Dialog interactive"),ui.Areas.IsEmpty());
            if(page==Deck::PageType::Preferences){
                TestEqual(TEXT("Bot version selection"),ui.At(ui.Center(Deck::BotVersion)),int(Deck::BotVersion));
                TestEqual(TEXT("Separate back button"),ui.At(ui.Center(Deck::Back)),int(Deck::Back));
            }
            for (const auto& region : ui.Areas)
            {
                if (region.Enabled) TestEqual(TEXT("Dialog focus and hit test agree"),ui.At(region.Center()),region.id);
                TestTrue(TEXT("Dialog shields market"),region.id < int(Deck::Buy));
            }
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRelayAwareness,"Frostline.Model.Awareness",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRelayAwareness::RunTest(const FString& Parameters){
    using namespace Frost;
    Match g(931);
    RelayDirector ai;
    g.pilot=true;g.SetBrain(&ai);
    TestTrue(TEXT("Start"),g.Play());g.Advance(3.1f);
    if(!TestTrue(TEXT("Configure teams"),g.Select(8)&&g.Lock()))return false;
    g.Advance(4);if(!TestTrue(TEXT("Loaded"),g.Loaded()))return false;g.Advance(20.1f);
    for(int n=6;n<10;n++)g.crew[n].hp=0;
    auto& self=g.crew[1];auto& other=g.crew[5];
    self.p={-2000,0};self.ang=0;
    other.p={-2120,0};other.reveal=1;other.flash=1;
    TestFalse(TEXT("Close rear ignored"),ai.Direct(g,1,5));
    other.p={-900,0};
    TestFalse(TEXT("Wall occludes"),ai.Direct(g,1,5));
    g.Hurt(5,1,2);
    TestEqual(TEXT("Hit has no automatic contact"),self.memory,0.f);
    other.p={-1710,0};self.think=0;g.Bot(1,1.f/30);
    TestEqual(TEXT("Direct observation"),self.target,5);
    TestTrue(TEXT("Team zero observation"),ai.Recent(0,5,g.elapsed));
    TestFalse(TEXT("Never crosses teams"),ai.Recent(1,5,g.elapsed));
    TestFalse(TEXT("Old sightings expire"),ai.Recent(0,5,g.elapsed+9.));
    other.p={-2150,0};self.wait=self.aimTimer=0;g.Bot(1,1.f/30);
    TestEqual(TEXT("Stale target cleared without next scan"),self.target,-1);
    TestEqual(TEXT("No action from memory"),self.shots,0);
    g.SetBrain(nullptr);
    TestFalse(TEXT("Legacy switch"),g.brain!=nullptr);
    g.SetBrain(&ai);
    TestFalse(TEXT("No stale contacts after switch"),ai.Recent(0,5,g.elapsed));
    for(int team=0;team<2;team++){
        TSet<int> Styles;
        for(int i=team*5;i<team*5+5;i++)Styles.Add(ai.StyleIndex(i));
        TestEqual(TEXT("Five independent styles"),Styles.Num(),5);
    }
    const auto* Proxy=GetDefault<AFrostAngleProxy>();
    if(!TestNotNull(TEXT("Proxy"),Proxy)||!TestNotNull(TEXT("Boundary"),Proxy->Boundary.Get()))return false;
    TestFalse(TEXT("No physical contact"),Proxy->Boundary->IsCollisionEnabled());
    TestFalse(TEXT("No navigation influence"),Proxy->Boundary->CanEverAffectNavigation());
    TestFalse(TEXT("No continuous proxy tick"),Proxy->PrimaryActorTick.bCanEverTick);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRelayRigs,"Frostline.Model.CommonRig",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRelayRigs::RunTest(const FString& Parameters)
{
    const FString base=TEXT("/Game/TimeShiftVR/CommonCharacterV1/");
    USkeletalMesh* full=nullptr;
    for (const TCHAR* suffix : {TEXT("Full"),TEXT("BodySelfView"),TEXT("FP")})
    {
        auto* mesh=LoadObject<USkeletalMesh>(nullptr,*(base+TEXT("Meshes/SK_CommonBot_")+suffix));
        if (!TestNotNull(TEXT("Common mesh"),mesh)) return false;
        if (!full) full=mesh;
        const auto check=FLNext::InspectCommonRig(mesh);
        AddInfo(FString::Printf(TEXT("FL_VERIFY model=%s bones=%d missing=%d invalid=%d"),suffix,check.BoneCount,check.MissingBones.Num(),check.InvalidTransforms.Num()));
        TestTrue(TEXT("All required joints found"),check.IsValid());
        TestTrue(TEXT("Same skeleton"),mesh->GetSkeleton()==full->GetSkeleton());
        const auto& ref=mesh->GetRefSkeleton();
        const auto& skeleton=full->GetSkeleton()->GetReferenceSkeleton();
        TestEqual(TEXT("Skeleton size"),ref.GetNum(),skeleton.GetNum());
        for (int32 i=0;i<ref.GetNum();++i)
        {
            auto name=ref.GetBoneName(i);
            TestEqual(*name.ToString(),skeleton.FindBoneIndex(name),i);
        }
        for (FName point : {FName(TEXT("L_WeaponPoint")),FName(TEXT("R_WeaponPoint"))})
            TestTrue(TEXT("Hand attachment bone"),ref.FindBoneIndex(point)!=INDEX_NONE);
    }
    auto& registry=FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
    TArray<FAssetData> motions;
    registry.GetAssetsByPath(FName(*(base+TEXT("Animations"))),motions,true);
    int32 valid=0;
    for (const auto& asset:motions)
    {
        if (auto* clip=Cast<UAnimSequence>(asset.GetAsset()))
        {
            FString why;
            if (!FLNext::CheckAnimation(clip,full,why)){AddError(asset.AssetName.ToString()+TEXT(" ")+why);continue;}
            // Avoid caching the reference pose while a cold editor is still compressing a clip.
            clip->WaitOnExistingCompression();
            FLArt::FSampleBank bank;
            bank.Sequence=clip;
            bank.Length=float(clip->GetPlayLength());
            bank.Samples.SetNum(FMath::CeilToInt(bank.Length*24.f)+1);
            const auto& reference=full->GetRefSkeleton().GetRefBonePose();
            TArray<FTransform> first,frame;
            bool changed=false,usable=true;
            int32 checked=0;
            for(int32 step=0;step<=16;++step){
                bank.Sample(frame,reference,bank.Length*float(step)/16.f,false);
                if(frame.Num()!=reference.Num()){usable=false;break;}
                if(!step)first=frame;
                for(int32 k=0;k<frame.Num();++k){
                    const auto& t=frame[k];
                    if(t.ContainsNaN()||!t.GetRotation().IsNormalized()||t.GetScale3D().IsNearlyZero())usable=false;
                    if(!t.Equals(first[k],1.e-5))changed=true;
                    ++checked;
                }
            }
            bank.Sample(frame,reference,bank.Length,true);
            if(frame.Num()!=first.Num())usable=false;
            else for(int32 k=0;k<first.Num();++k)if(!first[k].Equals(frame[k],1.e-4))usable=false;
            AddInfo(FString::Printf(TEXT("FL_MOTION clip=%s seconds=%.3f bones_checked=%d changed=%d usable=%d"),*asset.AssetName.ToString(),bank.Length,checked,int(changed),int(usable)));
            if(usable&&changed)++valid;
            else AddError(asset.AssetName.ToString()+TEXT(" has invalid or static sampled motion."));
        }
    }
    TestEqual(TEXT("Playable tracks"),valid,19);
    return true;
}

// Synchronous editor tests also run in PythonScript commandlets. This path uses
// the registered cases directly and never synthesizes a viewport or an XR device.
namespace {
void RunFrostModelCases(){
    if(!IsRunningCommandlet())return;
    auto& Suite=FAutomationTestFramework::Get();
    if(Suite.GetCurrentTest()!=nullptr){UE_LOG(LogTemp,Error,TEXT("FL_MODEL nested automation"));return;}
    auto& Registry=FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
    Registry.ScanPathsSynchronous({TEXT("/Game/TimeShiftVR/CommonCharacterV1/Animations")},true);
    const TCHAR* Cases[]={TEXT("FRelayFullMatch"),TEXT("FRelayOT"),TEXT("FRelayUIContracts"),TEXT("FRelayAwareness"),TEXT("FRelayRigs")};
    TArray<TSharedPtr<FJsonValue>> CasesRun;
    int32 Passed=0;
    for(const TCHAR* Name:Cases){
        FAutomationTestExecutionInfo Info;
        Suite.StartTestByName(Name,0);
        if(!Suite.GetCurrentTest()){UE_LOG(LogTemp,Error,TEXT("FL_MODEL case not registered %s"),Name);return;}
        const bool Ok=Suite.StopTest(Info)&&Info.GetErrorTotal()==0;
        if(Ok)++Passed;
        auto Case=MakeShared<FJsonObject>();
        Case->SetStringField(TEXT("case"),Name);
        Case->SetBoolField(TEXT("passed"),Ok);
        Case->SetNumberField(TEXT("errors"),Info.GetErrorTotal());
        Case->SetNumberField(TEXT("warnings"),Info.GetWarningTotal());
        TArray<TSharedPtr<FJsonValue>> Messages;
        for(const auto& Entry:Info.GetEntries()){
            Messages.Add(MakeShared<FJsonValueString>(Entry.Event.Message));
        }
        Case->SetArrayField(TEXT("messages"),Messages);
        CasesRun.Add(MakeShared<FJsonValueObject>(Case));
        UE_LOG(LogTemp,Display,TEXT("FL_MODEL case=%s passed=%d errors=%d warnings=%d"),Name,int(Ok),Info.GetErrorTotal(),Info.GetWarningTotal());
    }
    auto Report=MakeShared<FJsonObject>();
    Report->SetNumberField(TEXT("passed"),Passed);
    Report->SetArrayField(TEXT("cases"),CasesRun);
    FString Text;
    const auto Writer=TJsonWriterFactory<>::Create(&Text);
    if(!FJsonSerializer::Serialize(Report,Writer)||!FFileHelper::SaveStringToFile(Text,*(FPaths::ProjectSavedDir()/TEXT("NextPassAudit/ModelCases.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)){
        UE_LOG(LogTemp,Error,TEXT("FL_MODEL failed to save results"));
    }
}
FAutoConsoleCommand GFrostCheckModelCases(TEXT("Frost.CheckModel"),TEXT("Run the five synchronous Frostline.Model cases in an editor commandlet."),FConsoleCommandDelegate::CreateStatic(&RunFrostModelCases));
}
#endif

