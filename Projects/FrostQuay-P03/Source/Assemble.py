from pathlib import Path
import json,base64,re,shutil
W=Path(__file__).resolve().parent
O=W.parent
def get(p):return p.read_text('utf8').strip()
def foto(p):return base64.b64encode(p.read_bytes()).decode('ascii')
v=get(W/'view.html')
for k,t in dict(RADAR=get(W/'radar.svg'),CUT=foto(O/'수직조감도.png'),PHOTO=foto(O/'항만전경.png'),MAP=foto(O/'평면도.png'),
   THREE=get(W/'three.txt'),LAYOUT=get(O/'FrostQuay'/'Warehouse.json'),BOT=get(W/'bot.js'),
   BEYOND=get(W/'sea.js'),YARD=get(W/'port.js'),APP=get(W/'app.js')).items():
   assert v.count('@'+k+'@')==1,k
   v=v.replace('@'+k+'@',t)
assert not re.findall(r'@[A-Z]{3,}@@?',v)
assert v.count('</script>')==1 and v.count('<script>')==1
assert ' src="http' not in v and 'type="module"' not in v
if '--check' in __import__('sys').argv:
    assert (O/'빙점부두.html').read_text('utf8')==v
    print('Preview matches sources')
else:
    with (O/'FrostQuay_local.html').open('x',encoding='utf8') as f:f.write(v)
    print('FrostQuay_local.html')
