#include "RelayXR.h"
#include "Modules/ModuleManager.h"
#include "IOpenXRExtensionPlugin.h"
#include "OpenXRCore.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace RelayXR {
static Frame Latest;
static TAtomic<int> NumProjection{0},NumEnd{0};
static bool InGame=false;
Frame Read(){return Latest;}
int Projections(){return NumProjection.Load();}
int Frames(){return NumEnd.Load();}
void SetInGame(bool On){InGame=On;if(!On)Latest=Frame{};}
#if WITH_EDITOR
static Request Test;
void Drive(const Request& R){Test=R;}
#endif
struct Binding {int side; const char* name;const char* route; XrActionType type;};
static constexpr Binding Keys[]{
    {0,"left_grip","squeeze/value",XR_ACTION_TYPE_FLOAT_INPUT},
    {1,"right_grip","squeeze/value",XR_ACTION_TYPE_FLOAT_INPUT},
    {0,"left_select","trigger/value",XR_ACTION_TYPE_FLOAT_INPUT},
    {1,"right_select","trigger/value",XR_ACTION_TYPE_FLOAT_INPUT},
    {0,"move","thumbstick",XR_ACTION_TYPE_VECTOR2F_INPUT},
    {1,"turn","thumbstick",XR_ACTION_TYPE_VECTOR2F_INPUT},
    {1,"slot_alpha","a/click",XR_ACTION_TYPE_BOOLEAN_INPUT},
    {1,"slot_beta","b/click",XR_ACTION_TYPE_BOOLEAN_INPUT},
    {0,"slot_gamma","x/click",XR_ACTION_TYPE_BOOLEAN_INPUT},
    {0,"slot_delta","y/click",XR_ACTION_TYPE_BOOLEAN_INPUT},
    {0,"relay","thumbstick/click",XR_ACTION_TYPE_BOOLEAN_INPUT},
    {1,"refill","thumbstick/click",XR_ACTION_TYPE_BOOLEAN_INPUT},
    {0,"menu","menu/click",XR_ACTION_TYPE_BOOLEAN_INPUT}
};
static_assert(UE_ARRAY_COUNT(Keys)==KeyCount);
class FRelayExtension final: public IModuleInterface, public IOpenXRExtensionPlugin {
    XrInstance Instance=XR_NULL_HANDLE;
    XrPath Profile=0,Hands[2]{},Routes[KeyCount]{};
    XrActionSet Actions=XR_NULL_HANDLE;
    XrAction Handles[KeyCount]{};
    int Bound=0;
    bool bCheck=false;
#if WITH_EDITOR
    XrSpace View=XR_NULL_HANDLE;
    XrPath Aim=0,Grip=0;
    PFN_xrSetInputDeviceActiveEXT SetActive=nullptr;
    PFN_xrSetInputDeviceStateBoolEXT SetBool=nullptr;
    PFN_xrSetInputDeviceStateFloatEXT SetFloat=nullptr;
    PFN_xrSetInputDeviceStateVector2fEXT SetVec=nullptr;
    PFN_xrSetInputDeviceLocationEXT SetPose=nullptr;
    bool bReported=false;
    void InitializeTest(XrSession Session){
        if(!bCheck)return;
        XrInstanceProperties Info{XR_TYPE_INSTANCE_PROPERTIES};
        if(XR_FAILED(xrGetInstanceProperties(Instance,&Info))||!FString(UTF8_TO_TCHAR(Info.runtimeName)).Contains(TEXT("Simulator"))){
            bCheck=false;return;
        }
        auto Load=[this](const char* Name,auto& Ptr){xrGetInstanceProcAddr(Instance,Name,reinterpret_cast<PFN_xrVoidFunction*>(&Ptr));};
        Load("xrSetInputDeviceActiveEXT",SetActive);
        Load("xrSetInputDeviceStateBoolEXT",SetBool);
        Load("xrSetInputDeviceStateFloatEXT",SetFloat);
        Load("xrSetInputDeviceStateVector2fEXT",SetVec);
        Load("xrSetInputDeviceLocationEXT",SetPose);
        xrStringToPath(Instance,"/user/hand/right/input/aim/pose",&Aim);
        xrStringToPath(Instance,"/user/hand/right/input/grip/pose",&Grip);
        XrReferenceSpaceCreateInfo Space{XR_TYPE_REFERENCE_SPACE_CREATE_INFO};
        Space.referenceSpaceType=XR_REFERENCE_SPACE_TYPE_VIEW;Space.poseInReferenceSpace.orientation.w=1;
        xrCreateReferenceSpace(Session,&Space,&View);
        UE_LOG(LogTemp,Display,TEXT("FL_SIM automation=%d pose=%d view=%d"),int(SetActive&&SetFloat&&SetVec&&SetBool),SetPose!=nullptr,View!=XR_NULL_HANDLE);
    }
    void FeedTest(XrSession S){
        if(!bCheck||!SetActive||!SetFloat||!SetVec||!SetBool||!InGame)return;
        for(int i=0;i<2;i++)SetActive(S,Profile,Hands[i],XR_TRUE);
        int Errors=0;
        for(int i=0;i<Bound;i++){
            XrPath H=Hands[Keys[i].side];float v=Test.Values.Channel[i];XrResult r;
            if(Keys[i].type==XR_ACTION_TYPE_FLOAT_INPUT)r=SetFloat(S,H,Routes[i],v);
            else if(Keys[i].type==XR_ACTION_TYPE_VECTOR2F_INPUT)r=SetVec(S,H,Routes[i],{v,i==LStick?Test.Values.LY:Test.Values.RY});
            else r=SetBool(S,H,Routes[i],v>.5f?XR_TRUE:XR_FALSE);
            Errors+=XR_FAILED(r)?1:0;
        }
        if(Test.Pose&&View&&SetPose){
            const XrPosef P=ToXrPose(FTransform(Test.RightAim,Test.RightPosition),100.f);
            const XrResult a=SetPose(S,Hands[1],Aim,View,P);
            const XrResult b=SetPose(S,Hands[1],Grip,View,P);
            if(!bReported){UE_LOG(LogTemp,Display,TEXT("FL_SIM state_errors=%d aim=%d grip=%d"),Errors,int(a),int(b));bReported=true;}
        }
    }
#endif
public:
    virtual void StartupModule()override{
#if WITH_EDITOR
        bCheck=FParse::Param(FCommandLine::Get(),TEXT("FrostXRCheck"));
#endif
        RegisterOpenXRExtensionModularFeature();
    }
    virtual void ShutdownModule()override{UnregisterOpenXRExtensionModularFeature();}
    virtual FString GetDisplayName()override{return TEXT("Frostline Touch");}
    virtual bool GetOptionalExtensions(TArray<const ANSICHAR*>& Out)override{
        if(bCheck)Out.Add(XR_EXT_CONFORMANCE_AUTOMATION_EXTENSION_NAME);
        return true;
    }
    virtual const void* OnCreateSession(XrInstance I,XrSystemId Id,const void* Next) override{Instance=I;return Next;}
    virtual void PostCreateSession(XrSession S)override{
        Bound=0;Latest=Frame{};NumProjection.Store(0);NumEnd.Store(0);
        xrStringToPath(Instance,"/interaction_profiles/oculus/touch_controller",&Profile);
        xrStringToPath(Instance,"/user/hand/left",&Hands[0]);xrStringToPath(Instance,"/user/hand/right",&Hands[1]);
        XrActionSetCreateInfo SetInfo{XR_TYPE_ACTION_SET_CREATE_INFO};
        FCStringAnsi::Strcpy(SetInfo.actionSetName,"frostline");
        FCStringAnsi::Strcpy(SetInfo.localizedActionSetName,"Frostline relay");
        SetInfo.priority=10;
        if(XR_FAILED(xrCreateActionSet(Instance,&SetInfo,&Actions)))return;
        for(const auto& K:Keys){
            XrActionCreateInfo Info{XR_TYPE_ACTION_CREATE_INFO};
            FCStringAnsi::Strcpy(Info.actionName,K.name);
            FCStringAnsi::Snprintf(Info.localizedActionName,sizeof(Info.localizedActionName),"Relay %s",K.name);
            Info.actionType=K.type;
            char Path[112];
            FCStringAnsi::Snprintf(Path,sizeof(Path),"/user/hand/%s/input/%s",K.side?"right":"left",K.route);
            if(XR_FAILED(xrStringToPath(Instance,Path,&Routes[Bound]))||XR_FAILED(xrCreateAction(Actions,&Info,&Handles[Bound])))break;
            ++Bound;
        }
        UE_LOG(LogTemp,Display,TEXT("FL_XR session actions=%d"),Bound);
#if WITH_EDITOR
        InitializeTest(S);
#endif
    }
    virtual bool GetSuggestedBindings(XrPath P,TArray<XrActionSuggestedBinding>& Out)override{
        if(P!=Profile||Bound!=KeyCount)return false;
        for(int i=0;i<Bound;i++)Out.Add(XrActionSuggestedBinding{Handles[i],Routes[i]});
        UE_LOG(LogTemp,Display,TEXT("FL_XR touch bindings=%d"),Out.Num());return true;
    }
    virtual void AttachActionSets(TSet<XrActionSet>& Out)override{if(Bound==KeyCount)Out.Add(Actions);}
    virtual void GetActiveActionSetsForSync(TArray<XrActiveActionSet>& Out)override{
        if(InGame&&Bound==KeyCount)Out.Add(XrActiveActionSet{Actions,XR_NULL_PATH});
    }
    virtual const void* OnSyncActions(XrSession S,const void* Next)override{
#if WITH_EDITOR
        FeedTest(S);
#endif
        return Next;
    }
    virtual void PostSyncActions(XrSession S)override{
        if(Bound!=KeyCount||!InGame)return;
        Frame F;F.Sample=Latest.Sample+1;
        XrActionStateGetInfo Info{XR_TYPE_ACTION_STATE_GET_INFO};
        for(int i=0;i<Bound;i++){
            Info.action=Handles[i];
            if(Keys[i].type==XR_ACTION_TYPE_FLOAT_INPUT){
                XrActionStateFloat V{XR_TYPE_ACTION_STATE_FLOAT};
                if(XR_SUCCEEDED(xrGetActionStateFloat(S,&Info,&V))&&V.isActive){F.Channel[i]=V.currentState;F.Active=true;}
            }else if(Keys[i].type==XR_ACTION_TYPE_BOOLEAN_INPUT){
                XrActionStateBoolean V{XR_TYPE_ACTION_STATE_BOOLEAN};
                if(XR_SUCCEEDED(xrGetActionStateBoolean(S,&Info,&V))&&V.isActive)F.Channel[i]=V.currentState?1.f:0.f;
            }else{
                XrActionStateVector2f V{XR_TYPE_ACTION_STATE_VECTOR2F};
                if(XR_SUCCEEDED(xrGetActionStateVector2f(S,&Info,&V))&&V.isActive){
                    F.Channel[i]=V.currentState.x;
                    (i==LStick?F.LY:F.RY)=V.currentState.y;
                }
            }
        }
        Latest=F;
        if(F.Sample==1||F.Sample%1200==0)UE_LOG(LogTemp,Display,TEXT("FL_XR poll=%llu active=%d submitted_layers=%d xr_frames=%d"),F.Sample,F.Active,Projections(),Frames());
    }
    virtual const void* OnEndProjectionLayer_RHIThread(XrSession S,int32 Index,const void* Next,XrCompositionLayerFlags& Flags)override{
        ++NumProjection;return Next;
    }
    virtual const void* OnEndFrame(XrSession S,XrTime T,const void* Next)override{++NumEnd;return Next;}
    virtual void OnDestroySession(XrSession S)override{
        UE_LOG(LogTemp,Display,TEXT("FL_XR end layers=%d frames=%d samples=%llu"),Projections(),Frames(),Latest.Sample);
#if WITH_EDITOR
        if(View){xrDestroySpace(View);View=XR_NULL_HANDLE;}
#endif
        if(Actions){xrDestroyActionSet(Actions);Actions=XR_NULL_HANDLE;}
        Bound=0;Latest=Frame{};
    }
};
}
IMPLEMENT_MODULE(RelayXR::FRelayExtension,Frostline)

