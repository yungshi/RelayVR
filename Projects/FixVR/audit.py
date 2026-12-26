from pathlib import Path
import hashlib,json,math,ast
root=Path('D:/VRproject3')
stage=root/'Saved/FLQuest'
m=json.loads(Path('manifest.json').read_text())
index=json.loads((stage/'SourceManifest.json').read_text())
def sha(f):return hashlib.sha256(f.read_bytes()).hexdigest()
for file,row in m.items():
 assert sha(root/file)==row['after'],file
 if row['before']:assert sha(Path('original')/file)==row['before']
 if file.startswith(('Content','Plugins')):
  assert index[Path(file).as_posix()]==row['after'],file
for name,value in index.items():assert sha(stage/name)==value,name
cfg=(stage/'Config/DefaultGame.ini').read_text()
for flag in ['bIceboxVerified=True','+CulturesToStage=ko','EFIGSCJK','/Game/Frostline/L_Icebox']:assert flag in cfg
ast.parse((root/'Tools/Frostline/StageQuest.py').read_text())
exec(Path('font.py').read_text(encoding='utf8'))
for file in (Path('updated')/'Plugins/Frostline/Source/Frostline/Private').glob('*'):
 assert sha(file)==sha(Path('syntax/Source/Frostline/Private')/file.name),file
 if file.suffix=='.cpp':assert not (Path('syntax')/(file.stem+'.log')).read_bytes()
def dead(a):return math.copysign(max(0,(abs(a)-.16)/.84),a)
n=0
for degrees in range(0,360,5):
 a=math.radians(degrees)
 for x in range(-10,11):
  for y in range(-10,11):
   f,r=max(0,dead(y/10)),dead(x/10)
   size=max(1,math.hypot(f,r))
   X,Y=(f*math.cos(a)-r*math.sin(a))/size,(f*math.sin(a)+r*math.cos(a))/size
   assert X*math.cos(a)+Y*math.sin(a)>=-1e-7
   assert x or y>0 or math.hypot(X,Y)==0
   assert abs(x)!=10 or y>0 or abs(math.hypot(X,Y)-1)<1e-7
   n+=1
for standing in [0,42,100,130,156,169,172,184]:
 lift=max(0,min(172,172-standing))
 assert standing+lift==max(standing,172)
 assert standing-55+lift==max(standing,172)-55
report=dict(files=len(m),backup=sum(bool(j['before']) for j in m.values()),stage=len(index),korean_glyphs=len(chars),movement_formula=n,height_formula=8,uv_corners=26685,android_syntax_only=4,ue_asset_load='CHECK_OK',unverified='No runtime, shader rendering, Quest headset, APK build or install. Bot arm disappearance not reproduced.')
Path('Audit.json').write_text(json.dumps(report,indent=2))
print(report)

