from pathlib import Path
import re, json, hashlib,sys,shutil,struct
root=Path('D:/VRproject3')
p=Path('Plugins/Frostline/Source/Frostline/Private')
def sha(f):return hashlib.sha256(f.read_bytes()).hexdigest() if f.exists() else None
def write(dest,data):
 f=Path('updated')/dest
 f.parent.mkdir(parents=True,exist_ok=True)
 f.write_bytes(data if isinstance(data,bytes) else data.encode())
def load(name):
 dest=p/name if '/' not in name else Path(name)
 b=Path('original')/dest
 if not b.exists():
  b.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(root/dest,b)
 return b.read_text(encoding='utf-8-sig')
def sub(a,b):
 global s
 assert a in s,a
 s=s.replace(a,b)
s=load('RelaySheet.cpp')
ko={}
for row in Path('ko.txt').read_text(encoding='utf8').splitlines():
 a,b=row.split('=')
 assert a in s,a
 ko[a]=b
s=re.sub(r'TEXT\("([^"]+)"\)',lambda m:'TEXT("'+ko.get(m[1],m[1])+'")',s)
print('untranslated',list(dict.fromkeys(x for x in re.findall(r'TEXT\("([^"]+)"\)',s) if re.search('[A-Za-z]{3}',x) and not re.search('[가-힣]',x))))
dyn='''Controller=전략가|Initiator=척후대|Sentinel=감시자|Duelist=타격대|Ghost=고스트|Vandal=밴달|Phantom=팬텀|Operator=오퍼레이터|Echo   /   Light=에코   /   경량|Shard   /   Impact=샤드   /   충격|Veil   /   Rapid=베일   /   속사|Beacon   /   Focus=비컨   /   집중|Ping=탐지|Shield=보호막|Patch=회복|Rush=질주|Offline=사용 불가|Team out=팀 전멸|Time expired=시간 초과|Relay pulse=스파이크 폭발|Spike defused=스파이크 해체|Equipment linked=장비 장착 완료|Spike recovered=스파이크 회수|Site A linked=A 지점 설치 완료|Site B linked=B 지점 설치 완료|Link the spike at A or B=A 또는 B에 스파이크를 설치하세요|Hold both relay sites=두 지점을 방어하세요|Training unit=훈련용 봇|Common=공통|Astra=아스트라|Breach=브리치|Brimstone=브림스톤|Chamber=체임버|Cypher=사이퍼|Fade=페이드|Gekko=게코|Harbor=하버|Jett=제트|KAY/O=케이/오|Killjoy=킬조이|Neon=네온|Omen=오멘|Phoenix=피닉스|Raze=레이즈|Reyna=레이나|Sage=세이지|Skye=스카이|Sova=소바|Viper=바이퍼|Yoru=요루|Orbit=오빗|Ridge=리지|Atlas=아틀라스|Gilt=길트|Cipher=사이퍼|Dusk=더스크|Moss=모스|Tide=타이드|Gale=게일|Ion=아이온|Cobalt=코발트|Flash=플래시|Haze=헤이즈|Ember=엠버|Comet=코멧|Lumen=루멘|Pearl=펄|Pine=파인|Arrow=애로우|Kelp=켈프|Reef=리프'''
sub('return FString(UTF8_TO_TCHAR(str));','''static const TMap<FString,FString> korean={
'''+''.join('    {TEXT("%s"),TEXT("%s")},\n'%tuple(x.split('=')) for x in dyn.split('|'))+'''    };
    const FString key(UTF8_TO_TCHAR(str));
    if(const FString* found=korean.Find(key))return *found;
    return key;''')
write(p/'RelaySheet.cpp',s)
s=load('FrostRuntime.h')
sub('float Yaw=','float TrackingLift=0,CalibrationAge=0,StandingSample=0;\n    float Yaw=')
write(p/'FrostRuntime.h',s)
s=load('FrostRuntime.cpp')
sub('StickDead(Pads.LY)+float','FMath::Max(0.f,StickDead(Pads.LY))+float')
sub('Head.Z-Pawn->GetActorLocation().Z<128','Head.Z-Pawn->GetActorLocation().Z+TrackingLift<128')
sub('float(origin.Z-Pawn->GetActorLocation().Z)','float(origin.Z-Pawn->GetActorLocation().Z)+TrackingLift')
sub('float(Head.Z-base.Z)','float(Head.Z-base.Z)+TrackingLift')
sub('if(offset.Z<54.)base.Z+=164;', '''// Calibrate once so physical crouching never raises the tracking origin.
        if(CalibrationAge<1.2f && UHeadMountedDisplayFunctionLibrary::HasValidTrackingPosition()){
            StandingSample=FMath::Max(StandingSample,float(offset.Z));
            CalibrationAge+=dt;
            TrackingLift=FMath::Clamp(172.f-StandingSample,0.f,172.f);
        }
        base.Z+=TrackingLift;''')
sub('target.crouched?121.f:164.f','target.crouched?121.f:172.f')
sub('float turn=field?Yaw:0;', '''float turn=field?Yaw:0;
    if(!field&&Art.ice){
        base=FVector(-4420,-2030,100);
        turn=80.f;
    }''')
for a,b in zip(['Unable to save preferences.','Missing port assets. Check the project content.','Unable to load the team or navigation data.','Cannot open the arena. Return and try again.'],['설정을 저장할 수 없습니다.','로비 에셋을 찾을 수 없습니다.','팀 또는 이동 데이터를 불러올 수 없습니다.','경기장을 열 수 없습니다. 돌아가서 다시 시도하세요.']):sub(a,b)
write(p/'FrostRuntime.cpp',s)
d=json.loads((root/'Saved/JettBotWebXR_20261215/assets/vandal.json').read_text())
data=(root/p/'RelayWalkData.inl').read_text()
mag=json.loads((root/'Saved/JettBotWebXR_20261215/assets/vandal_magazine.json').read_text())
d['indices'] += [i+d['vertices'] for i in mag['indices']]
d['corner_uv']+=mag['corner_uv']
assert list(map(int,re.findall(r'\d+',data.split('Indices[]={')[1].split('};')[0])))==d['indices']
uv=d['corner_uv']
assert len(uv)==len(d['indices'])*2
write(p/'RelayVisualUV.inl','static constexpr float UVs[][2]={\n'+''.join('{%.9ff,%.9ff},\n'%(a,1-b) for a,b in zip(uv[::2],uv[1::2]))+'};\nstatic_assert(UE_ARRAY_COUNT(UVs)==UE_ARRAY_COUNT(Indices));\n')
s=load('RelayWalk.inl')
sub('#include "RelayWalkData.inl"','#include "RelayWalkData.inl"\n#include "RelayVisualUV.inl"')
sub('for(FVertexID v:{a,b,c}){','''int corner=i;
        const FVector2f d1(UVs[i+1][0]-UVs[i][0],UVs[i+1][1]-UVs[i][1]);
        const FVector2f d2(UVs[i+2][0]-UVs[i][0],UVs[i+2][1]-UVs[i][1]);
        const float det=d1.X*d2.Y-d1.Y*d2.X;
        if(FMath::Abs(det)>1.e-10f)t=(((pos[b]-pos[a])*d2.Y-(pos[c]-pos[a])*d1.Y)/det).GetSafeNormal();
        for(FVertexID v:{a,b,c}){''')
sub('uv.Set(id,0,FVector2f::ZeroVector);','''uv.Set(id,0,FVector2f(UVs[corner][0],UVs[corner][1]));
            attr.GetVertexInstanceBinormalSigns()[id]=det>0?-1.f:1.f;
            ++corner;''')
write(p/'RelayWalk.inl',s)
s=load('RelayArt.h')
sub('UPoseableMeshComponent* Arms=nullptr;','UPoseableMeshComponent* Arms=nullptr;\n    UPoseableMeshComponent* Rim=nullptr;')
sub('UMaterialInterface* Surface=nullptr;','UMaterialInterface* Surface=nullptr;\n    UMaterialInterface* TeamEdge=nullptr;\n    UMaterialInterface* V3Surface=nullptr;')
write(p/'RelayArt.h',s)
s=load('RelayArt.cpp')
sub('    Sky=Keep','''    TeamEdge=Keep<UMaterialInterface>(Pilot,TEXT("/Game/Frostline/VisualFix/M_TeamEdge"));
    V3Surface=Keep<UMaterialInterface>(Pilot,TEXT("/Game/Frostline/VisualFix/M_V3Surface"));
    Sky=Keep''')
sub('BuildSet(Lobby,true);MakeUnit','if(ice)LoadPort();else BuildSet(Lobby,true);\n    MakeUnit')
sub('if(Map)Map->SetShouldBeVisible(false);','if(Map)Map->SetShouldBeVisible(ice);')
sub('Hero.Root->SetActorHiddenInGame(false);','Hero.Root->SetActorHiddenInGame(true);')
sub('    if(Hero.id!=id)', '    if(!roster)return;\n    Hero.Root->SetActorHiddenInGame(false);\n    if(Hero.id!=id)')
sub('v.Z=vr?FMath::Max(2.,head.Z-95.):5.;','v.Z=ice?head.Z-(vr?95.:143.):vr?FMath::Max(2.,head.Z-95.):5.;')
sub('vr?view.Yaw:0','(vr||ice)?view.Yaw:0')
sub('if(vr){p.x','if(vr||ice){p.x')
sub('if(u.Spark&&detail>=2&&range<810)','if(u.Spark&&(first||(detail>=2&&range<810)))')
sub('u.Flash->SetVisibility(firing);','u.Flash->SetVisibility(firing&&!(u.hasWalkArt&&u.Spark&&first));')
sub('if(!raw&&!important&&u.next>0)', 'if(!raw&&u.seen&&!important&&u.next>0)')
write(p/'RelayArt.cpp',s)
s=load('RelayPose.cpp')
sub('    u.Body=addMesh(first?Self:Full);','''    u.Body=addMesh(first?Self:Full);
    if(first)u.Body->SetVisibility(false);
    if(!first){
        u.Body->SetForcedLOD(1);
        if(TeamEdge && &u!=&Hero){
            u.Rim=addMesh(Full);
            u.Rim->SetForcedLOD(1);
            u.Rim->SetLeaderPoseComponent(u.Body);
            auto* edge=UMaterialInstanceDynamic::Create(TeamEdge,u.Rim);
            edge->SetVectorParameterValue(TEXT("TeamTint"),blue?FLinearColor(.015f,.17f,2.f):FLinearColor(2.f,.012f,.008f));
            for(int slot=0;slot<u.Rim->GetNumMaterials();++slot)u.Rim->SetMaterial(slot,edge);
        }
    }''')
sub('for(auto*& hand:u.qk)hand=addMesh(PlayerHands);','''for(auto*& hand:u.qk)hand=addMesh(PlayerHands);
            u.Arms->SetVisibility(false);
        ''')
sub('}else UE_LOG(LogTemp,Warning,TEXT("FL_GLOVE missing QK joints; retaining common hands"));','''}else{
            for(int slot=0;slot<Gloves->GetMaterials().Num();++slot){
                const auto name=Gloves->GetMaterials()[slot].MaterialSlotName.ToString();
                u.Arms->ShowMaterialSection(slot,slot,name.Contains(TEXT("Hand")),0);
            }
        }''')
sub('if(u.Arms)u.Arms->SetWorldTransform(model);','if(u.Arms)u.Arms->SetWorldTransform(model);\n    if(u.Rim)u.Rim->SetWorldTransform(model);')
sub('    // Preserve the common forearms but avoid drawing a second set of fingers inside QK.\n    if(first&&u.qk[0]&&u.qk[1])for(auto& arm:j.Arm)u.Bones[arm.Hand].SetScale3D(FVector(.0001));','''    // Reject collapsed arm chains before submitting a frame to the shared mesh.
    if(!first&&alive){
        bool repair=false;
        for(const auto& arm:j.Arm){
            for(int idx:{arm.Upper,arm.Lower,arm.Hand}){
                const auto& t=u.Bones[idx];
                const double len=ref[idx].GetTranslation().Size();
                const double actual=t.GetTranslation().Size();
                if(t.ContainsNaN()||t.GetScale3D().GetAbsMin()<1.e-5||
                   (idx!=arm.Upper&&len>.001&&(actual<.55*len||actual>1.55*len))){
                    u.Bones[idx]=ref[idx];repair=true;
                }
            }
        }
        if(repair){
            rig.Rebuild();
            for(int side=0;side<2;side++){
                const auto& chain=j.Arm[side];
                rig.Solve(chain,model.InverseTransformPosition(wrist[side]),model.InverseTransformVectorNoScale(yawQ.RotateVector(FVector(-.15,side?.63:-.63,-1))));
                u.Snap[side]=model.TransformPosition(rig.P(chain.Hand));
            }
        }
    }''')
sub('commit(u.Body);commit(u.Arms);','if(!first)commit(u.Body);\n    else if(!u.qk[0])commit(u.Arms);')
sub('visual->SetStaticMesh(WalkArt);','visual->SetStaticMesh(WalkArt);\n            if(V3Surface)visual->SetMaterial(0,V3Surface);')
a=s.index('    if(VFX&&detail>=2){')
b=s.index('\n}',a)
fx=s[a:b].replace('if(VFX&&detail>=2)','auto attachBurst=[&](const FVector& at)').replace('FVector(reach+3,0,7)','at').replace('        auto* burst','        if(!VFX||(!u.first&&detail<2))return;\n        auto* burst')+';'
s=s[:a]+'    attachBurst(FVector(reach+3,0,7));'+s[b:]
sub('    // Four stylized',fx+'\n    // Four stylized')
sub('u.hasWalkArt=true;','u.hasWalkArt=true;attachBurst(fx);')
write(p/'RelayPose.cpp',s)

def revise(name):
 return (Path('updated')/p/name).read_text(encoding='utf8')
s=revise('RelayArt.cpp')
sub('u.poseAge=0;++Updates;','u.seen=true;u.poseAge=0;++Updates;')
sub('    Hero.Root->SetActorHiddenInGame(true);\n    if(!roster)return;','    if(!roster){Hero.Root->SetActorHiddenInGame(true);return;}')
write(p/'RelayArt.cpp',s)
s=revise('RelayPose.cpp')
sub('if(k==1 && &u!=&Hero &&','if(k==1 &&')
sub('    u.Body=addMesh(first?Self:Full);','    u.Body=addMesh(first?Self:Full);')
sub('        u.Body->SetForcedLOD(1);\n','')
sub('            u.Rim->SetForcedLOD(1);\n','')
sub('u.Arms->SetVisibility(false);\n        \n','u.Arms->SetVisibility(false);\n')
sub('    if(first)u.Body->SetVisibility(false);','    if(first){u.Body->SetVisibility(false);u.Body->SetHiddenInGame(true);}')
sub('u.Arms->SetVisibility(false);','u.Arms->SetVisibility(false);u.Arms->SetHiddenInGame(true);')
sub('    if(!first)commit(u.Body);','    if(!first)commit(u.Body);')
write(p/'RelayPose.cpp',s)
s=load('RelayGlove.inl')
sub('        const bool off=side!=primary;', '''        if(!c)continue;
        bool complete=true;
        for(int joint=0;joint<17;++joint)complete &= c->BoneSpaceTransforms.IsValidIndex(u.qkIndex[joint]);
        if(!complete){u.qkReady=false;return;}
        const bool off=side!=primary;''')
write(p/'RelayGlove.inl',s)
s=revise('FrostRuntime.cpp')
sub('case Recenter:NeedAnchor=true;', 'case Recenter:CalibrationAge=StandingSample=0;NeedAnchor=true;')
sub('TrackingLift=FMath::Clamp(172.f-StandingSample,0.f,172.f);','''const float corrected=FMath::Clamp(172.f-StandingSample,0.f,172.f);
            if(FMath::Abs(TrackingLift-corrected)>1.f)NeedAnchor=true;
            TrackingLift=corrected;''')
sub('if(!field&&Art.ice){','if(!field&&Art.ice){')
write(p/'FrostRuntime.cpp',s)
for path in ['Config/DefaultGame.ini','Tools/Frostline/StageQuest.py']:
 s=load(path)
 sub('InternationalizationPreset=English','InternationalizationPreset=EFIGSCJK')
 sub('+CulturesToStage=en','+CulturesToStage=en\n+CulturesToStage=ko')
 if path.endswith('.py'):
  sub("for f in ['Content/Frostline/L_Terminal.umap',","""for f in ['Content/Frostline/VisualFix/'+name+'.uasset' for name in ('M_TeamEdge','M_V3Surface','vandal_df','vandal_nm','vandal_orm')]+[
              'Plugins/Frostline/Source/Frostline/Private/RelayVisualUV.inl','Content/Frostline/L_Terminal.umap',""")
 write(path,s)
assets=list(Path('Content/Frostline/VisualFix').glob('*.uasset'))
assert len(assets)==5
assert 'CHECK_OK' in Path('Saved/Logs/FixVR.log').read_text(encoding='utf8',errors='ignore')
for file in assets:write(file,file.read_bytes())
manifest={}
for f in Path('updated').rglob('*'):
 if not f.is_file():continue
 rel=f.relative_to('updated')
 dst=root/rel
 backup=Path('original')/rel
 manifest[str(rel)]={'before':sha(backup),'after':sha(f)}
 assert sha(dst) in [sha(backup),sha(f)],dst
Path('manifest.json').write_text(json.dumps(manifest,indent=2))
if 'apply' in sys.argv:
 for rel in manifest:
  dst=root/rel
  if sha(dst)==manifest[rel]['after']:continue
  dst.parent.mkdir(parents=True,exist_ok=True)
  shutil.copy2(Path('updated')/rel,dst)
  assert sha(dst)==manifest[rel]['after']
 print('Applied',len(manifest))

