const $=id=>document.getElementById(id), buttons=Array.from(document.querySelectorAll('[data-at]'));
const set=(id,on)=>$(id).setAttribute('aria-pressed',String(on));
const views=layout.views;
const objectives=['A · 창고에서 입고 확인','중앙 · 연결교에서 화물 판독','B · 선적장에서 출고 승인','마지막 화물 출고 완료'];
const actions=['입고 확인','스캐너 작동','출고 승인','다시 시작'];
const solids=layout.objects.filter(o=>o.solid&&!['floor','deck','tubeDeck','gallery','stair','nosing','rail','railPost','quayRail'].includes(o.kind));
function ground(x,z){
 return layout.bands.some(([a,b,c,d])=>x>=a&&x<=b&&z>=c&&z<=d)&&!layout.holes.some(([a,b,c,d])=>x>a&&x<b&&z>c&&z<d);
}
const input=new Set();let T,renderer,scene,camera,animate;
let screen='photo',at=-1,free=false,paused=false,elapsed=0,progress=1,step=0,clock=0,raf=0,lastMsg='',grab=null;
let px=15,py=0,pz=1.3,pan=0,pitch=-.13,orbit=-.215,elev=.424,range=58.8;
function blocked(x,y,z){
 return solids.some(o=>o.y+o.h/2>y+.13 && o.y-o.h/2<y+1.83 && Math.abs(x-o.x)<o.w/2+.285 && Math.abs(z-o.z)<o.d/2+.285);
}
// A player below a deck stays below. Only a landing can start an ascent or descent.
function nextLevel(x,z,ox,oy,oz){
 const ax=Math.abs(x),dz=Math.abs(z-5);
 if(!ground(x,z)||layout.edges.some(([a,c,b,d])=>x>a-.36&&x<b+.36&&z>c-.36&&z<d+.36))return null;
 let y=0;
 const enter=oy===0&&Math.abs(ox)>=11.4&&ax<11.4&&dz<=1.017;
 if(oy>0||enter){
    if(ax>=11.4&&dz<=1.017)y=0;
    else if(ax<=11.4&&dz<=1.017)y=Math.min(3,(11.4-ax)/1.8);
    else if((ax<=1.04&&z>=-9.10&&z<4.05)||(ax<=3.43&&z>=-12.06&&z<=-9.02))y=3;
    else return null;
    if(Math.abs(y-oy)>.18)return null;
 }else if(ax>=5.74&&ax<11.4&&dz<1.695)return null;
 return blocked(x,y,z)?null:y;
}
function move(dt){
 const f=Number(input.has('KeyW')||input.has('ArrowUp'))-Number(input.has('KeyS')||input.has('ArrowDown'));
 const s=Number(input.has('KeyD')||input.has('ArrowRight'))-Number(input.has('KeyA')||input.has('ArrowLeft'));
 if(!f&&!s)return;
 const v=dt*3.35/Math.max(1,Math.hypot(f,s));
 const x=px+(Math.sin(pan)*f+Math.cos(pan)*s)*v,z=pz+(-Math.cos(pan)*f+Math.sin(pan)*s)*v;
 const y1=nextLevel(x,pz,px,py,pz);
 if(y1!==null){px=x;py=y1}
 const y2=nextLevel(px,z,px,py,pz);
 if(y2!==null){pz=z;py=y2}
}
function look(i){
 at=i;
 if(i<0){orbit=-.215;elev=.424;range=58.8;return}
 [,px,py,pz,pan,pitch]=views[i];
}
function place(){
 if(at<0)return '부두 전경';
 if(!free)return views[at][0];
 if(py>2.98)return pz<-8.55?'관측실':pz<3.66?'파란 통로':'연결교';
 if(py>.01)return px<0?'서쪽 계단':'동쪽 계단';
 if(pz>17.66)return '남쪽 출발';
 if(pz< -15.95)return '북쪽 출발';
 if(pz< -12.7&&px>=5)return '창고 뒷문';
 if(px>=5)return pz>12.7?'창고 정문':'입고 창고';
 if(Math.abs(px)<2.1&&pz<3.6)return '하부 길';
 if(px<-6)return pz< -3?'녹색 야드':pz>6?'노란 컨테이너':'야외 선적장';
 return pz>3.6&&pz<6.42?'다리 아래':'하역장';
}
function view(){
 const a=camera.aspect;
 if(at===-1){
   camera.fov=52;
   const r=range*Math.max(1,1.5/a);
   camera.position.set(-.55+Math.sin(orbit)*Math.cos(elev)*r,4.16+Math.sin(elev)*r,.5+Math.cos(orbit)*Math.cos(elev)*r);
   camera.lookAt(-.55,4.16,.5);
 }else{
   camera.fov=74;camera.position.set(px,1.66+py,pz);camera.rotation.set(pitch,-pan,0,'YXZ');
 }
 camera.updateProjectionMatrix();
}

function init(){
 if(renderer)return;
 T=loadThree();scene=new T.Scene();camera=new T.PerspectiveCamera(55,1.6,.048,240);
 animate=makeYard(T,scene,layout);
 const r=new T.WebGLRenderer({antialias:true,powerPreference:'low-power',alpha:false});
 r.setPixelRatio(Math.min(1.15,window.devicePixelRatio||1));r.shadowMap.enabled=true;r.shadowMap.type=T.PCFShadowMap;
 r.shadowMap.autoUpdate=false;r.shadowMap.needsUpdate=true;
 $('surface').appendChild(r.domElement);renderer=r;
 const cnv=r.domElement;
 cnv.addEventListener('pointerdown',e=>{cnv.setPointerCapture(e.pointerId);grab=[e.clientX,e.clientY]});
 cnv.addEventListener('pointermove',e=>{
   if(!grab)return;
   const dx=e.clientX-grab[0],dy=e.clientY-grab[1];grab=[e.clientX,e.clientY];
   if(at<0){orbit-=dx*.008;elev=Math.min(1.44,Math.max(.10,elev+dy*.005))}
   else{pan+=dx*.006;pitch=Math.min(1.30,Math.max(-1.35,pitch-dy*.005))}
   paint();
 });
 cnv.addEventListener('lostpointercapture',()=>grab=null);
 cnv.addEventListener('wheel',e=>{if(at<0){e.preventDefault();range=Math.min(86,Math.max(22,range+e.deltaY*.012));paint()}},{passive:false});
}
function fit(){
 if(!renderer||screen!=='live')return;
 const w=$('stage').clientWidth,h=$('stage').clientHeight;
 renderer.setSize(w,h,false);camera.aspect=w/h;paint();
}
function paint(){
 if(!renderer||screen!=='live'||document.hidden)return;
 locator();view();animate(elapsed,step,progress);
 renderer.render(scene,camera);
}
function distance(i){return at<0||i>=views.length?Infinity:Math.hypot(px-views[i][1],py-views[i][2],pz-views[i][3])}
function inPlace(){return screen==='live'&&step<3&&distance(step)<1.15}
function locator(){
 const on=screen==='live'&&at>=0;
 $('radar').hidden=!on;
 if(!on)return;
 $('dot').setAttribute('transform','translate('+px+' '+pz+') rotate('+(pan*180/Math.PI)+')');
}
function update(){
 locator();
 const live=screen==='live';$('cut').hidden=screen!=='cut';
 $('poster').hidden=screen!=='photo';$('map').hidden=screen!=='plan';$('surface').hidden=!live;
 $('caption').hidden=screen==='plan';$('caption').textContent=!live?(screen==='cut'?'지붕을 연 모습  /  북쪽 ↑':'P 03   /   부두 전경'):at<0?'항만 전경  /  3D':place()+'   /   '+py.toFixed(1)+' m';
 $('start').hidden=live;$('pause').hidden=$('fit').hidden=!live;
 $('pause').textContent=paused?'재생':'정지';$('fit').textContent=at<0?'시점 복원':'전체 보기';
 $('hint').textContent=screen==='plan'||screen==='cut'?'원하는 곳을 누르면 가까운 지점에서 3D로 시작합니다.':!live?'3D 시작을 누르면 직접 둘러볼 수 있습니다.':at<0?'드래그로 회전 · 휠로 확대 · M 평면도':free?'WASD 또는 방향키 이동 · 드래그로 시선 변경 · E 조작 · M 평면도':'드래그로 시선 변경 · 버튼으로 위치 이동 · E 조작';
 $('tips').textContent=free?'계단으로 올라가면 중앙 연결교, 계단 사이로 들어가면 하부 길입니다.':'지점을 선택하면 그 위치에서 바로 주위를 둘러볼 수 있습니다.';
 for(const key of ['photo','plan','top','live'])set(key,screen===(key==='top'?'cut':key));set('walk',free);set('jump',!free);
 buttons.forEach((b,i)=>b.setAttribute('aria-pressed',String(live&&(free?distance(i)<1.15:at===i))));
 $('counter').textContent='진행  '+step+' / 3';$('task').textContent=objectives[step];
 document.querySelectorAll('.progress i').forEach((e,i)=>e.className=step>i?'done':step===i?'current':'');
 const rolling=progress<1;const near=inPlace();
 $('action').disabled=rolling&&live&&!paused;
 $('action').textContent=rolling?(paused?'컨베이어 재생':live?'화물 이동 중…':'3D로 돌아가기'):step===3?actions[3]:near?actions[step]:['A 창고로 이동','중앙 연결교로 이동','B 야드로 이동'][step];
 $('status').textContent=rolling?'주황색 상자가 이동하고 있습니다.':step===3?'세 지점을 모두 확인했습니다. 다른 이동 방식으로도 비교해 보세요.':[
 '오른쪽 창고에서 주황색 상자를 보냅니다.','양쪽 계단 중 하나를 올라가 상자를 판독합니다.','왼쪽 선적장에서 출고를 승인합니다.'][step];
 $('notice').hidden=!live||(!near&&!rolling&&step!==3);
 $('notice').textContent=rolling?'화물 이송 중':step===3?'출고 완료':'E   ·   '+actions[step];
}
function loop(now){
 raf=0;if(screen!=='live'||document.hidden||paused)return;
 if(!clock||now-clock>=42){
    const dt=clock?Math.min(.062,(now-clock)*.001):0;clock=now;
    elapsed+=dt;if(at>=0&&free)move(dt);locator();
    const moving=progress<1;progress=Math.min(1,progress+dt/(step===1?4.8:step===2?3.15:1.8));
    const key=[inPlace(),progress===1,place(),py.toFixed(1),...views.map((_,i)=>distance(i)<1.15)].join(',');
    if(lastMsg!==key){lastMsg=key;update()}
    if(moving||Math.floor(elapsed*5)!==Math.floor((elapsed-dt)*5))renderer.shadowMap.needsUpdate=true;
    paint();
 }
 raf=requestAnimationFrame(loop);
}
function wake(){
 if(raf)cancelAnimationFrame(raf);raf=clock=0;
 if(screen==='live'&&!document.hidden&&!paused)raf=requestAnimationFrame(loop);
}
function show(s,i){
 if(s==='live'){
   try{init()}catch(e){
     console.error(e);screen='photo';update();$('hint').textContent='이 환경에서 WebGL 2를 시작하지 못했습니다. 전경과 평면도는 계속 볼 수 있습니다.';return false
   }
   if(typeof i==='number')look(i);paused=false;
 }
 screen=s;input.clear();update();fit();wake();return true
}
function reset(){
 step=0;progress=1;elapsed=0;paused=false;
 if(screen==='live'){renderer.shadowMap.needsUpdate=true;show('live',0)}
 else update();
}
function action(){
 if(progress<1){if(paused||screen!=='live')show('live');return}
 if(step===3){reset();return}
 if(!inPlace()){show('live',step);return}
 paused=false;step++;progress=0;update();wake()
}
$('action').onclick=action;$('reset').onclick=reset;
$('top').onclick=()=>show('cut');$('plan').onclick=()=>show('plan');$('photo').onclick=()=>show('photo');
$('start').onclick=$('live').onclick=$('fit').onclick=()=>show('live',-1);
$('pause').onclick=()=>{paused=!paused;update();wake()};
$('walk').onclick=()=>{free=true;show('live',at<0?9:undefined)};
$('jump').onclick=()=>{free=false;show('live',at<0?9:at)};
buttons.forEach((b,i)=>b.onclick=()=>show('live',i));
window.addEventListener('keydown',e=>{
 if(e.altKey||e.metaKey||e.ctrlKey)return;
 if(!e.repeat&&e.code==='KeyM'){show(screen==='plan'?(renderer?'live':'photo'):'plan');return}
 if(screen!=='live')return;
 if(e.code==='KeyE'&&!e.repeat&&inPlace()&&progress===1){action();return}
 if(e.code==='Escape'){show('live',-1);return}
 if(/^(Key[WASD]|Arrow(Up|Down|Right|Left))$/.test(e.code)){
   e.preventDefault();if(at<0)look(9);if(!free){free=true;update()}input.add(e.code);
 }
});
window.addEventListener('keyup',e=>input.delete(e.code));
window.addEventListener('blur',()=>input.clear());
window.addEventListener('resize',fit);
$('cut').onclick=$('map').onclick=e=>{
 const section=screen==='cut';
 const box=$(section?'cut':'map').getBoundingClientRect(),k=section?Math.min(box.width/51,box.height/60):Math.min(box.width/1470,box.height/1070);
 const u=(e.clientX-box.left-box.width/2)/k,v=(e.clientY-box.top-box.height/2)/k;
 const x=section?u:(u+735-571)/18;
 const z=section?v+1.5:(v+535-508)/18;
 if(Math.abs(x)>23.5||z< -26||z>29)return;
 const marks=[[0,-5.82,4],[0,1.02,6],[0,5.03,1],[-14.1,-6.6,8],[-16.62,6.31,7],[-11.69,10.77,7],[13.45,-14.27,11],[13.42,11.93,3],[14.17,-6.69,0],[-15.49,-13.87,8],[3.2,18.86,9],[0,-10.58,5]];
 if(screen==='plan'){
  const label=marks.find(([a,b])=>Math.abs(x-a)<2.97&&Math.abs(z-b)<.95);
  if(label){show('live',label[2]);return}
 }
 const rank=views.map((v,i)=>[Math.hypot(v[1]-x,v[3]-z),i]).sort((a,b)=>a[0]-b[0]);
 if(rank[0][0]<7||ground(x,z))show('live',rank[0][1]);
};
document.addEventListener('visibilitychange',()=>{input.clear();wake()});
update();

$('over').onclick=()=>show('live',-1);
