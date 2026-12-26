"""Assemble a reproducible, standalone distribution target of the integrated plugin.
Only selected project data is copied. The legacy Android app and all previous cook outputs stay intact.
"""
from pathlib import Path
import shutil, json, re, hashlib, os, sys
ROOT=Path(__file__).resolve().parents[2]
assert ROOT==Path('D:/VRproject3')
OUT=ROOT/'Saved/FLQuest'
assert OUT.resolve()==OUT
INDEX=OUT/'SourceManifest.json'
if OUT.exists() and not INDEX.exists():raise RuntimeError("Unrecognized staging area")
OUT.mkdir(parents=True,exist_ok=True)
index=json.loads(INDEX.read_text()) if INDEX.is_file() else {}
if not INDEX.exists():INDEX.write_text('{}')
def sha(data):return hashlib.sha256(data).hexdigest()
def write(rel,data):
    if isinstance(data,str):data=data.encode('utf-8')
    f=OUT/rel
    assert f.resolve()==f and f.is_relative_to(OUT)
    f.parent.mkdir(parents=True,exist_ok=True)
    old=sha(f.read_bytes()) if f.is_file() else None
    if old==sha(data):return
    if old!=index.get(rel):raise RuntimeError("Concurrent stage change "+rel)
    if old:
        bak=OUT/'Saved/Recovery'/old/rel
        bak.parent.mkdir(parents=True,exist_ok=True)
        if not bak.exists():shutil.copy2(f,bak)
    f.write_bytes(data)
    index[rel]=sha(data)
    INDEX.write_text(json.dumps(index,indent=1))
def copy_file(rel):
    f=ROOT/rel
    assert f.is_file(),f
    write(rel,f.read_bytes())
def tree(rel,types):
    src=ROOT/rel
    assert src.is_dir()
    for f in src.rglob('*'):
        if f.is_file() and f.suffix in types:copy_file(f.relative_to(ROOT).as_posix())
def project():
    desc={'FileVersion':3,'EngineAssociation':'5.7','Category':'VR','Description':'Frostline Relay | Icebox',
        'Modules':[{'Name':'RelayVR','Type':'Runtime','LoadingPhase':'Default'}],
        'Plugins':[{'Name':x,'Enabled':True} for x in ('Frostline','OpenXR','EnhancedInput','XRBase','Niagara')]+
        [{'Name':'AndroidFileServer','Enabled':False}],
        'TargetPlatforms':['Android','Windows']}
    write('RelayVR.uproject',json.dumps(desc,indent=2))
    for suffix,kind in (('','Game'),('Editor','Editor')):
        write('Source/RelayVR'+suffix+'.Target.cs','''using UnrealBuildTool;
public class RelayVR%sTarget : TargetRules
{
    public RelayVR%sTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.%s;
        DefaultBuildSettings = BuildSettingsVersion.V6;
        ExtraModuleNames.Add("RelayVR");
    }
}
'''%(suffix,suffix,kind))
    write('Source/RelayVR/RelayVR.Build.cs','''using UnrealBuildTool;
public class RelayVR : ModuleRules
{
    public RelayVR(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore" });
    }
}
''')
    write('Source/RelayVR/RelayVR.cpp','''#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"
IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, RelayVR, "RelayVR");
''')
def config():
    # Explicit allow-list. Do not carry over signing keys, personal settings or old packaged levels.
    write('Config/DefaultEngine.ini','''[/Script/Engine.RendererSettings]
r.ForwardShading=True
r.MobileHDR=False
r.Mobile.UseHWsRGBEncoding=True
r.MobileMultiView=True
vr.MobileMultiView=True
vr.InstancedStereo=False
r.Mobile.AntiAliasing=3
r.MSAACount=2
r.AntiAliasingMethod=3
r.DefaultFeature.Bloom=False
r.DefaultFeature.AmbientOcclusion=False
r.DefaultFeature.AutoExposure=False
r.DefaultFeature.AutoExposure.Bias=1.0
r.DefaultFeature.MotionBlur=False
r.DefaultFeature.LensFlare=False
r.DefaultFeature.AutoExposure.ExtendDefaultLuminanceRange=True
r.DynamicGlobalIlluminationMethod=0
r.ReflectionMethod=0
r.Nanite.ProjectEnabled=False
r.Shadow.Virtual.Enable=0
r.AllowStaticLighting=False
r.TextureStreaming=True
r.GPUSkin.Support16BitBoneIndex=False
r.Mobile.EnableMovableDirectionalLights=True
r.Mobile.AllowDistanceFieldShadows=False
r.Mobile.NumDynamicPointLights=0
r.AllowOcclusionQueries=True

[/Script/Engine.Engine]
NearClipPlane=4.0

[/Script/HardwareTargeting.HardwareTargetingSettings]
TargetedHardwareClass=Mobile
AppliedTargetedHardwareClass=Mobile
DefaultGraphicsPerformance=Scalable
AppliedDefaultGraphicsPerformance=Scalable

[/Script/EngineSettings.GameMapsSettings]
EditorStartupMap=/Game/Frostline/L_Terminal.L_Terminal
GameDefaultMap=/Game/Frostline/L_Terminal.L_Terminal
GlobalDefaultGameMode=/Script/Frostline.FrostMode
GameInstanceClass=/Script/Engine.GameInstance
bUseSplitscreen=False

[/Script/WindowsTargetPlatform.WindowsTargetSettings]
DefaultGraphicsRHI=DefaultGraphicsRHI_DX11
-D3D11TargetedShaderFormats=PCD3D_SM5
+D3D11TargetedShaderFormats=PCD3D_SM5

[/Script/NavigationSystem.NavigationSystemV1]
bAutoCreateNavigationData=True
bSpawnNavDataInNavBoundsLevel=False
bAllowClientSideNavigation=True
bShouldDiscardSubLevelNavData=False
bGenerateNavigationOnlyAroundNavigationInvokers=False

[/Script/NavigationSystem.RecastNavMesh]
RuntimeGeneration=Dynamic
bForceRebuildOnLoad=True
AgentRadius=36.000000
AgentHeight=174.000000
AgentMaxStepHeight=22.000000

[/Script/AndroidRuntimeSettings.AndroidRuntimeSettings]
PackageName=com.frostline.relayvr
StoreVersion=1
VersionDisplayName=1.0
ApplicationDisplayName=Frostline Relay
MinSDKVersion=32
TargetSDKVersion=35
bEnableGradle=True
bEnableLint=False
bPackageDataInsideApk=True
bUseExternalFilesDir=True
bFullScreen=True
bEnableBundle=False
bPackageForMetaQuest=True
ExtraApplicationSettings=<meta-data android:name="com.oculus.supportedDevices" android:value="quest2|questpro|quest3" />
bBuildForArm64=True
bBuildForX8664=False
bBuildForES31=False
bSupportsVulkan=True
bSupportsVulkanSM5=False
bDetectVulkanByDefault=True
bEnableGooglePlaySupport=False
bSupportAdMob=False
bEnableUniversalAPK=True
Orientation=Landscape

[/Script/AndroidFileServerEditor.AndroidFileServerRuntimeSettings]
bEnablePlugin=False
bAllowNetworkConnection=False
bIncludeInShipping=False
''')
    write('Config/DefaultGame.ini','''[/Script/EngineSettings.GeneralProjectSettings]
ProjectID=E9C881F943BE4B4F8E0907C293B74936
ProjectName=Frostline Relay
bStartInVR=True

[/Script/UnrealEd.ProjectPackagingSettings]
BuildConfiguration=PPBC_Development
Build=IfProjectHasCode
FullRebuild=False
ForDistribution=False
IncludeDebugFiles=False
UsePakFile=True
bUseIoStore=True
bUseZenStore=False
bCompressed=True
bCookAll=False
bSkipEditorContent=True
bSkipMovies=True
InternationalizationPreset=EFIGSCJK
+CulturesToStage=en
+CulturesToStage=ko
+MapsToCook=(FilePath="/Game/Frostline/L_Terminal")
+MapsToCook=(FilePath="/Game/Frostline/L_Breakwater")
+MapsToCook=(FilePath="/Game/Frostline/L_Icebox")
+DirectoriesToAlwaysCook=(Path="/Game/Hands")
+DirectoriesToAlwaysCook=(Path="/Game/NextPass/Icebox/Chunks")
+DirectoriesToAlwaysCook=(Path="/Game/NextPass/Icebox/Surfaces")
+DirectoriesToAlwaysStageAsUFS=(Path="Frostline/Nav")
+DirectoriesToAlwaysCook=(Path="/Game/Frostline")
+DirectoriesToAlwaysCook=(Path="/Game/TimeShiftVR/CommonCharacterV1")
+DirectoriesToAlwaysCook=(Path="/Game/VRTemplate/Input")

[Frostline]
bIceboxVerified=True
''')
    write('Config/DefaultInput.ini','''[/Script/Engine.InputSettings]
DefaultPlayerInputClass=/Script/EnhancedInput.EnhancedPlayerInput
DefaultInputComponentClass=/Script/EnhancedInput.EnhancedInputComponent
bEnableLegacyInputScales=True
bUseMouseForTouch=False
DefaultTouchInterface=None

[/Script/EnhancedInput.EnhancedInputDeveloperSettings]
bEnableDefaultMappingContexts=True
+DefaultMappingContexts=(InputMappingContext="/Game/VRTemplate/Input/IMC_Default.IMC_Default",Priority=0,bAddImmediately=False,bRegisterWithUserSettings=False)
+DefaultMappingContexts=(InputMappingContext="/Game/VRTemplate/Input/IMC_Hands.IMC_Hands",Priority=0,bAddImmediately=False,bRegisterWithUserSettings=False)
''')
    write('Config/Android/AndroidDeviceProfiles.ini','''[Oculus_Quest2 DeviceProfile]
+CVars=r.Mobile.AntiAliasing=3
+CVars=r.MSAACount=2
+CVars=r.MaxAnisotropy=4
+CVars=r.MobileContentScaleFactor=0
''')
def collect():
    copy_file('Plugins/Frostline/Frostline.uplugin')
    tree('Plugins/Frostline/Source',{'.h','.cpp','.cs','.inl'})
    for rel in ['Content/Frostline','Content/TimeShiftVR/CommonCharacterV1','Content/VRTemplate/Input']:
        tree(rel,{'.uasset','.umap','.ubulk','.uexp'})
    for rel in ('Content/NextPass/Icebox/Chunks','Content/NextPass/Icebox/Surfaces'):
        tree(rel,{'.uasset','.ubulk','.uexp'})
    for item in ('QK_CustomHand','QK_CustomHand_Skeleton','QK_CustomHand_PhysicsAsset','lambert2','T_QK_Glove_AORM','T_QK_Glove_BC','T_QK_Glove_N'):
        copy_file('Content/Hands/'+item+'.uasset')
    tree('Content/Hands/Animation',{'.uasset','.ubulk','.uexp'})
    # The QK skeleton has a preview mesh dependency. Keep its material chain available.
    for asset in ('Global/M_Gun_master_material','Guns/Handgun/Meshes/SM_Handgun',
                  'Guns/Handgun/Materials/MI_handgun','Guns/Sub-machine_gun/Texures/SMG_Albedo',
                  'Guns/Sub-machine_gun/Texures/SMG_Normal','Guns/Sub-machine_gun/Texures/SMG_Reflection'):
        copy_file('Content/Guns/'+asset+'.uasset')
    copy_file('Content/Frostline/Nav/IceboxGraph.json')
    tree('Content/Guns/Global/Materials',{'.uasset'})
    tree('Content/Guns/Global/Textures',{'.uasset'})
    tree('Content/Guns/Global/Meshes',{'.uasset'})
    copy_file('Content/Guns/Global/VFX/NS_MuzzleSparks.uasset')
    for f in ['Content/Frostline/VisualFix/'+name+'.uasset' for name in ('M_TeamEdge','M_V3Surface','vandal_df','vandal_nm','vandal_orm')]+[
              'Plugins/Frostline/Source/Frostline/Private/RelayVisualUV.inl','Content/Frostline/L_Terminal.umap','Content/Frostline/L_Breakwater.umap',
              'Content/Frostline/L_Icebox.umap','Content/Frostline/Sound/S_Vandal.uasset',
              'Content/Hands/QK_CustomHand.uasset','Content/Frostline/Nav/IceboxGraph.json',
              'Plugins/Frostline/Source/Frostline/Private/RelayWalkData.inl',
              'Plugins/Frostline/Source/Frostline/Private/RelayGloveData.inl']:
        assert (OUT/f).is_file(),f
    assert len(list((OUT/'Content/Frostline/Sound').glob('S_*.uasset')))==19
    assert len(list((OUT/'Content/TimeShiftVR/CommonCharacterV1/Animations').glob('*.uasset')))==19
    for folder,count in [('Chunks',214),('Surfaces',8)]:
        if len(list((OUT/'Content/NextPass/Icebox'/folder).glob('*.uasset')))<count:
            raise RuntimeError('Incomplete Icebox '+folder)
    graph=json.loads((OUT/'Content/Frostline/Nav/IceboxGraph.json').read_text(encoding='utf-8-sig'))
    if not graph['nodes'] or len(graph['spawns_cm'])!=10 or len(graph['goals_cm'])!=2:
        raise RuntimeError('Invalid Icebox runtime graph')
    assert all(sha((OUT/p).read_bytes())==sig for p,sig in index.items())
if __name__=='__main__':
    project()
    config()
    collect()
    print('Prepared target',OUT,'files',len(index))

