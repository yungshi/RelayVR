function makeYard(T,scene,layout){
const cubes=[],lit=[],V=T.Vector3,xyz=new V(),q=new T.Quaternion(),dim=new V(),matrix=new T.Matrix4(),el=new T.Euler();
const ink='#1d2a40',navy='#35465e',sky='#648db4',snow='#e8f3ff',steel='#6d7f9a',iron='#51657e',gold='#ffb533',pap='#e7613d',green='#3ba18b',blue='#2472ac',aqua='#69f5ed',light='#c2edff',warm='#ffe49e';
const b=(x,y,z,w,h,d,c,ry=0,rz=0,rx=0)=>cubes.push([x,y,z,w,h,d,c,ry,rz,rx]);
const l=(x,y,z,w,h,d,c,ry=0,rz=0,rx=0)=>lit.push([x,y,z,w,h,d,c,ry,rz,rx]);
const sun=new T.DirectionalLight(0xffedd7,2.60);sun.position.set(-16,40,24);sun.castShadow=true;sun.shadow.mapSize.set(1536,1536);
Object.assign(sun.shadow.camera,{left:-31,right:31,top:31,bottom:-31,near:.5,far:100});sun.shadow.camera.updateProjectionMatrix();sun.shadow.normalBias=.029;sun.shadow.bias=-.00015;
scene.add(sun,new T.HemisphereLight(0xdbeaff,0xa7b2d2,1.85));
scene.background=new T.Color(0x9cb6df);scene.fog=new T.FogExp2(0xb2c8eb,.009);
makeBeyond(T,scene,b);
const both=[-1,1];
// Raised sign letters are geometry, also readable in a still or portable model.
const glyph={
 A:'111101111101101', B:'111101111101111', C:'111100100100111',
 0:'111101101101111',1:'010110010010111',2:'111001111100111',3:'111001111001111',
 4:'101101111001001',5:'111100111001111',6:'111100111101111',7:'111001010010010',
 8:'111101111101111',9:'111101111001111','-':'000000111000000',
 F:'111100110100100',Q:'111101101111001',N:'101111111111101',S:'111100111001111'
};
function mark(txt,x,y,z,u,c,ry=0){
 for(let n=0;n<txt.length;n++)for(let j=0;j<5;j++){
   const str=glyph[txt[n]].slice(j*3,j*3+3);
   for(const m of str.matchAll(/1+/g)){
     const cut=txt[n]==='B' && (j===0||j===4)?.43:0; const d=(4*n+m.index+(m[0].length-1-cut)/2-(2*txt.length-1))*u;
     b(x+d*Math.cos(ry),y+(2-j)*u,z-d*Math.sin(ry),(m[0].length-cut)*u,u,.019,c,ry);
   }
 }
}
function stripe(x,y,z,len,col=gold){
 b(x,y,z,len,.26,.051,col);
 for(let i=0;i<Math.floor(len/.39)-1;i++)b(x-len*.5+.37+i*.39,y,z+.035,.156,.28,.028,ink,0,-.47);
}
function panels(x,y,z,w,h,d,col,str){
 const angle=w<d,half=angle?d/2:w/2;
 for(const s of both){
   const side=(a,k,v,X,H,D,c,rz=0)=>angle?b(x+s*(w/2+v),y+k,z-s*a,X,H,D,c,s*Math.PI/2,rz):b(x+s*a,y+k,z+s*(d/2+v),X,H,D,c,s===1?0:Math.PI,rz);
   const count=Math.floor(half*5);
   for(let j=1;j<count;j++)side(-half+2*half*j/count,0,.032,.114,h-.27,.07,col);
   for(const v of both){
    side(0,v*(h/2-.095),.034,half*2,.16,.1,navy);
    side((half-.13)*v,0,.044,.16,h,.144,navy);
    for(const k of both)side((half-.13)*v,(h/2-.15)*k,.156,.135,.16,.055,steel);
   }
   side(-half+.92,0,.09,1.36,1.96,.07,col);
   side(half-.86,.77,.085,1.1,.35,.045,snow);
   side(half-.86,.76,.111,.82,.085,.017,ink);
   for(let j=0;j<3;j++)side(half-1.07+j*.24,-.8,.104,.117,.277,.025,gold,-.49);
   const m=-half+.94;
   mark(str,angle?x+s*(w/2+.15):x+s*m,y,angle?z-s*m:z+s*(d/2+.15),.225,snow,angle?s*Math.PI/2:s===1?0:Math.PI);
   for(let a of [-.9,-.25,.25,.9]){
     if(!angle)b(x+s*(half+.04),y,z+a,.085,h-.18,.073,ink);
     else b(x+a,y,z+s*(half+.04),.073,h-.18,.085,ink);
   }
   for(let i of both){
     if(!angle)b(x+s*(half+.085),y-.14,z+.61*i,.07,.075,.43,steel);
     else b(x+.61*i,y-.14,z+s*(half+.085),.43,.075,.07,steel);
   }
 }
}
for(const [x,z,s] of [[0,-23.05,-1],[3.12,26.2,1]]){
 const front=z-1.83*s;
 b(x,3.67,front,6.19,.78,.26,ink);
 b(x,3.68,front-.13*s,2.33,1.19,.13,s>0?pap:green);
 mark(s>0?'S':'N',x,3.68,front-.212*s,.18,snow,s===1?Math.PI:0);
 for(const sign of both){
   b(x+sign*2.83,1.73,front,.45,3.46,.32,steel);
   l(x+sign*2.83,1.89,front-.18*s,.17,2.26,.08,light);
   b(x+sign*2.83,.6,front,.53,1.2,.39,gold);
   l(x+sign*1.72,3.22,front,.87,.076,.42,warm);
   b(x+sign*2.48,.016,z,.062,.021,3.2,light);
 }
 for(let j=0;j<3;j++)for(let sign of both)b(x+sign*.325,.022,z-s*(1.25+j*.6),.81,.018,.16,iron,-sign*s*.59);
}
for(let x of [-1.71,1.71])b(x,.017,-2.05,.12,.02,2.51,gold);
for(let z of [-3.23,-.86])b(0,.024,z,3.59,.026,.074,iron);
for(let j=-2;j<=2;j++)b(0,.013,-2.05+.41*j,3.32,.014,.37,steel);
for(let x of [-2.18,2.18])l(x,1.48,-2.05,.15,.041,1.78,aqua);
for(let x of [0,3.12])for(let j=0;j<5;j++)b(x,.012,x===0?-20.09+.86*j:22.66-.86*j,.11,.018,.5,iron);
for(const it of layout.objects){
 const {kind:k,x,y,z,w,h,d}=it;
 if(k==='floor')b(x,-1.21,z,w,1.7,d,navy);
 if(k==='service'&&h>.1){
  b(x,h*.62,z,w+.066,.19,d+.066,steel);
  b(x,h*.21,z,w+.063,.24,d+.063,h<3?gold:ink);
  for(let s of both){
    for(let j of both)b(x+j*(w/2-.134),y,z+s*d/2,.16,h,.13,ink);
    b(x,h*.785,z+s*(d/2+.04),w*.64,.49,.08,navy);
    for(let j=-3;j<=3;j++)b(x+j*.077*w,h*.785,z+s*(d/2+.11),w*.048,.31,.08,steel);
  }
 }
 if(k==='quayRail'){
   b(x,-.24,z,w+.091,.37,d+.091,ink);
   const len=Math.max(w,d),n=Math.ceil(len/2.3);
   for(let j=0;j<n;j++){
     const off=((j+.5)/n-.5)*len;
     b(x+(w>d?off:0),-1.08,z+(w>d?0:off),.3,1.92,.3,ink);
     b(x+(w>d?off:0),-.49,z+(w>d?0:off),.34,.33,.34,gold);
   }
 }
}

let id=0;
for(const {x,y,z,w,h,d,hex,kind:k} of layout.objects){
 if(k==='quayRail'){
    for(const top of [.53,1.02])b(x,top,z,w,top>.6?.093:.058,d,top>.6?navy:steel);
    const len=Math.max(w,d),n=Math.ceil(len/2.08);
    for(let i=0;i<=n;i++)b(x+(w>d?len*(i/n-.5):0),.51,z+(w<d?len*(i/n-.5):0),.09,1.02,.09,ink);
    continue;
 }
 b(x,y,z,w,h,d,hex);
 if(k==='container')panels(x,y,z,w,h,d,hex,String(1+(id++%9)));
 if(k==='crate'){
   for(let j of both){b(x+j*.34,y,z,.068,h+.025,d+.03,navy);b(x,y+j*.5,z,w+.03,.08,d+.046,'#f1b273')}
   b(x,y+.12,z+d/2+.025,.36,.22,.019,'#eee9e0');b(x,y+.12,z+d/2+.04,.29,.062,.013,ink);
 }
 if(k==='belt'){
   for(let i=0;i<21;i++)b(x-1.89+i*.19,1.013,z,.12,.062,1.39,steel);
   for(let i=0;i<7;i++)b(x-1.72+i*.56,1.012,z+.824,.22,.16,.021,ink,0,-.6);
 }
 if(k==='station'){
    b(x,y+.18,z+.279,.65,.28,.038,steel);l(x,y+.22,z+.302,.46,.079,.021,aqua);
    b(x,y+.66,z,.72,.046,.41,ink);l(x,y+.705,z+.09,.32,.046,.175,aqua);
    b(x,y+.85,z-.13,.77,.377,.08,ink);b(x,y+1.09,z-.16,.16,.24,.064,navy);mark(x===15?'A':x===-15?'B':'02',x,y+.85,z-.069,.056,snow);
    for(let s of both){
       b(x+s*1.05,y-.493,z+1.35,.07,.014,1.75,hex);
       b(x,y-.493,z+1.35+s*.875,2.15,.014,.075,hex);
       b(x+s*.93,y-.481,z+2.2,.36,.017,.129,gold);
    }
 }
 if(k==='hangarDoor'){
    for(let j=0;j<17;j++)b(x,.16+j*.297,z+.17,w-.06,.034,.035,iron);
    for(let s of both)b(x+s*(w*.5+.1),y,z+.2,.29,h,.38,ink);
    b(x,2.96,z+.213,w,.58,.1,ink);stripe(x,.24,z+.184,w-.13);
    for(let j=-2;j<=2;j++)l(x+j*1.13,2.96,z+.28,.94,.32,.04,'#6ea6c1');
    b(x,5.32,z+.18,w+.5,.41,.44,gold);
 }
}

// Upper transfer bridge. Ribbed blue passage over a second, independent path.
for(const s of both){
 for(let z of [3.66,6.34]){
    b(s*8.7,2.51,z,6.23,.095,.091,gold,0,-s*Math.atan(3/5.4));
    b(s*8.7,2.01,z,6.23,.058,.077,ink,0,-s*Math.atan(3/5.4));
    b(s*8.7,1.41,z,6.23,.23,.14,ink,0,-s*Math.atan(3/5.4));
    for(let i=0;i<=6;i++)b(s*(6+i*.89),3.5-i*.495,z,.086,1.05,.096,navy);
 }
 b(0,2.76,5+s*1.395,12,.54,.1,ink);
 b(0,2.68,5+s*1.457,11.85,.097,.037,gold);
 for(let i=-5;i<=5;i++)b(i,2.84,5+s*1.465,.61,.084,.026,steel);
 b(s*1.63,3.12,-2.49,.43,.26,12.16,ink);
 b(s*1.63,5.93,-2.49,.45,.35,12.16,ink);
 b(s*1.476,4.47,-2.49,.085,2.48,12.16,'#83add6');
 b(s*1.4,5.67,-2.49,.15,.48,12.13,navy,0,s*.71);
 b(s*1.418,3.42,-2.49,.13,.29,12.12,iron);
 l(s*1.32,3.23,-2.49,.039,.058,12.03,aqua);
 for(let j=0;j<=6;j++){
    const z=3.52-j*2;
    b(s*1.595,4.55,z,.43,3.38,.125,navy);
    b(s*1.79,4.56,z,.13,3.29,.076,steel);
    b(s*1.367,4.52,z,.12,2.98,.098,iron);
    b(s*1.22,5.69,z,.14,.89,.14,ink,0,s*.77);
    if(s===1){
       b(0,6.24,z,3.83,.27,.16,steel);
       b(0,5.975,z,3.21,.168,.13,navy);
       b(0,3.019,z,3,.037,.067,iron);
       b(0,2.684,z,3.46,.17,.125,navy);
       if(j<6)l(0,5.934,z-.94,1.21,.04,.237,light);
    }
 }
 for(let j=0;j<6;j++){
    b(s*1.736,4.58,2.52-j*2,.094,1.6,1.49,'#4287c7');
    b(s*1.765,5.32,2.52-j*2,.118,.061,1.51,light);
    if(s>0)b(0,6.253,2.52-j*2,3.67,.108,1.79,snow);
 }
 b(s*1.77,4.54,3.69,.35,3.09,.23,blue);
 l(s*1.77,4.54,3.816,.117,2.62,.025,light);
 for(let i=0;i<6;i++)b(s*.79,3.013,2.64-i*1.87,.067,.015,1.22,light);
 for(let z of [-9.18,-10.56,-11.96]){
    b(s*3.819,4.62,z,.123,2.86,.17,steel);
    l(s*2.8,5.96,z,1.23,.057,.2,warm);
 }
 b(s*2.84,4.64,-8.397,2.19,2.38,.18,steel);
 b(s*2.84,5.16,-8.28,2.05,.7,.09,ink);
 l(s*2.84,5.17,-8.22,1.85,.49,.041,'#87c9df');
 b(s*3.83,4.72,-12.54,.23,2.33,.27,steel);
 b(s*1.69,4.72,-12.54,.147,2.33,.27,steel);
 b(s*3.9,6.87,-10.57,.09,1.26,.09,ink);
 l(s*3.9,7.55,-10.57,.14,.2,.14,'#ff6457');
}
b(0,3.91,-12.45,7.72,.13,.44,steel);
b(0,6.45,-10.57,8.56,.14,4.53,snow);
b(0,6.27,3.69,3.98,.53,.25,blue);mark('02',0,6.26,3.839,.082,snow);
b(-3.95,2.86,6.53,1.63,1.14,.17,green);mark('02',-3.95,2.86,6.635,.16,snow);
l(0,2.59,4.99,2.47,.026,.25,light);
l(-3.95,2.74,-2.05,.29,.08,1.72,aqua);
for(const x of [-6,6])for(let i=0;i<7;i++)b(x-2.25+.75*i,.011,1.38,.39,.014,.085,iron);
// Directional markings, snow windrows and paving
const onGround=(x,z)=>layout.floors.some(([a,b,c,d])=>x>=a&&x<=b&&z>=c&&z<=d);
for(let z of [-13.78,-6.99,2.56,7.82,13.75])for(let i=-20;i<=20;i+=2){
 if(onGround(i-.59,z)&&onGround(i+.59,z))b(i,.014,z,1.18,.014,.062,z===2.56?gold:steel);
}
for(const [a,v,c,d] of layout.floors){
 for(let x=Math.ceil(a/4)*4;x<v;x+=4)b(x,.007,(c+d)/2,.026,.008,d-c,Math.abs(x)<5||x<0?'#9db6d0':'#566a83');
 for(let z=Math.ceil(c/4)*4;z<d;z+=4)b((a+v)/2,.007,z,v-a,.008,.026,'#93adc4');
}
for(const x of [-12.8,12.8])for(const z of [3.83,4.32,4.81]){
 for(let s of both)b(x+s*.235,.026,z,.55,.016,.118,ink,-s*.6);
}
// West gantry: turn at the amber number, orange scan bands at dockside.
for(let x of [-17.38,-12.62]){
 
 b(x,1.04,-3.72,.46,2.08,.55,gold);
 b(x,3.98,-3.72,.27,3.31,.56,steel);
 l(x,4.16,-3.41,.111,1.98,.042,warm);
}
b(-15,6.25,-3.72,5.31,.78,.65,ink);stripe(-15,6.02,-3.351,5.27);
b(-15,6.46,-3.32,2.29,1.43,.25,green);mark('B',-15,6.46,-3.163,.213,snow);
b(-15,7.22,-3.34,2.38,.11,.36,snow);
for(let x of [-17,-13])l(x,5.78,-3.57,.65,.094,.61,light);
for(const [x,z] of [[-21.4,11.4],[-6.7,-13.5],[-20.9,-3.7],[4.16,13.91]]){
 b(x,6.43,z,1.68,.18,.22,ink);
 for(let s of both){
    b(x+s*.53,6.46,z+.16,.81,.45,.16,navy);
    l(x+s*.53,6.45,z+.26,.68,.31,.066,light);
 }
}
// Foreground facade, internal equipment bank, angled structural trusses
for(let t of [5.6,21.32]){
 for(let i=-12;i<=12;i+=4){
   b(t,8.16,i,.48,2.73,.32,ink);
   b(t===5.6?t+1.08:t-1.08,8.32,i,3.18,.32,.3,steel,0,t===5.6?.61:-.61);
 }
}
for(let z=-12;z<=12;z+=4){
 b(13.52,9.13,z,16.14,.47,.38,ink);
 b(13.52,8.76,z,14.4,.14,.33,iron);
 for(let x of [8.3,13.45,18.63]){
   b(x,8.54,z,2.56,.31,.59,navy);l(x,8.37,z,2.35,.079,.44,warm);
 }
}
for(let i=0;i<8;i++){
 const z=-11.06+3.16*i;
 b(21.579,4.64,z,.147,8.16,3.07,i%2?'#8c98a7':'#9ca5b1');
 b(21.48,2.69,z,.12,.37,3.16,gold);
 b(21.48,1.16,z,.13,2.47,3.1,iron);
 b(21.46,6.26,z,.18,1.77,2.75,ink);
 l(21.341,6.24,z,.06,1.43,2.42,'#96bdd0');
 b(21.282,6.24,z,.13,.079,2.5,ink);
}
for(let x=10.69;x<20.98;x+=1.6){
 b(x,5.97,-8.411,1.52,1.5,.18,ink);l(x,5.97,-8.301,1.38,1.25,.06,'#6794ac');
 b(x,5.65,-8.25,1.43,.082,.12,steel);
}
b(15.48,4.46,-8.16,11.71,.49,.25,gold);
b(15.48,7.52,-10.49,11.43,.34,4.67,ink);
for(let x of [12.14,15.46,18.83])l(x,3.9,-8.91,1.54,.065,.38,light);
for(let x of [6.17,7.21,8.25]){
 b(x,5.5,-12.06,.43,7.22,.45,steel);
 for(let i=0;i<4;i++)b(x,3.26+1.34*i,-12.06,.48,.25,.52,ink);
}
b(15.46,5.95,-8.126,2.42,2.1,.25,pap);mark('A',15.46,5.95,-7.963,.306,snow);
for(let z of [-11.39,-4.73,8.16,12.43]){
 b(5.27,2.17,z,.76,4.34,.71,steel);b(5.27,.84,z,.88,1.68,.81,ink);
 b(5.27,1.56,z,.9,.32,.82,gold);l(4.89,4.94,z,.09,2.1,.22,warm);
}
for(let x of [7.13,19.76]){
 b(x,4.71,13.04,4.24,8.8,.17,iron);
 for(let i=0;i<10;i++)b(x-1.86+i*.41,4.64,13.17,.09,8.62,.13,steel);
 b(x,5.59,13.25,3.75,2.57,.175,navy);
 if(x===7.13)mark('FQ',x,5.59,13.36,.376,snow);
 else mark('03',x,5.59,13.36,.39,snow);
 b(x,.67,13.19,4.27,1.34,.27,ink);
 for(const s of both)b(x+s*2,4.59,13.22,.34,9.12,.39,ink);
}
for(let x of [9.28,17.51]){
 b(x,3.1,13.1,.48,6.2,.54,ink);b(x,.98,13.08,.63,1.96,.73,pap);
 l(x,4.24,13.416,.151,3.44,.077,warm);
 b(x,5.49,13.15,1.55,.49,.61,ink,0,x<10?.78:-.78);
}
b(13.38,7.67,13.13,8.16,2.73,.29,navy);
b(13.38,7.66,13.3,3.07,2.49,.25,pap);mark('A',13.38,7.67,13.458,.37,snow);
stripe(13.38,6.28,13.24,8.24);
for(let i=0;i<7;i++)l(10.11+i*1.092,6.07,13.16,.87,.099,.58,light);

// Sloped insulated roof, crest vents, enclosed weather dome and radial hoops.
for(let s of both){
 const a=-s*.212;
 b(13.5+s*4.59,10.71,0,9.68,.51,27.43,ink,0,a);
 b(13.5+s*4.59,10.98,0,9.64,.13,27.37,navy,0,a);
 for(let j=0;j<10;j++){
   b(13.5+s*4.59,11.08,-13.45+j*2.98,9.68,.19,.181,steel,0,a);
   if(j%3!==2)b(13.5+s*4.59,11.236,-13.41+j*2.98,9.68,.14,.37,snow,0,a);
 }
 for(let z of [-13.77,13.77]){
    b(13.5+s*4.59,10.71,z,9.81,.73,.35,ink,0,a);
    b(13.5+s*4.59,11.13,z,9.81,.13,.36,snow,0,a);
    b(13.5+s*4.59,10.56,z+.208,9.18,.095,.065,pap,0,a);
 }
 b(13.5+s*9.27,9.9,0,.38,.72,27.9,ink);
 b(13.5+s*9.27,10.3,0,.54,.12,27.9,snow);
 for(let z=-12;z<=12;z+=3)l(13.5+s*9.27,9.519,z,.32,.12,2.1,light);
}
b(13.5,10.01,0,13.2,1.03,27.1,navy);
b(13.5,10.65,0,7.4,.74,27,iron);
b(13.5,11.21,0,3.97,.4,27,navy);
b(13.5,12,0,.53,.44,27.95,pap);
for(let z of [4.25,8.78]){
 b(13.5,12.29,z,2.36,.63,3.15,ink);
 for(let j=0;j<8;j++)b(13.5,12.69,z-1.38+j*.39,2.25,.165,.19,steel);
}
function round(geo,c,x,y,z){
 const o=new T.Mesh(geo,new T.MeshStandardMaterial({color:c,roughness:.76,flatShading:true,side:T.DoubleSide}));
 o.position.set(x,y,z);o.castShadow=o.receiveShadow=true;scene.add(o);return o;
}
round(new T.CylinderGeometry(4.25,4.6,1.9,24),iron,13.5,11.63,-5);
round(new T.CylinderGeometry(4.43,4.43,.31,24),ink,13.5,12.43,-5);
round(new T.SphereGeometry(4.11,32,12,0,Math.PI*2,0,Math.PI*.5),'#fff7e6',13.5,12.48,-5);
for(let j=0;j<8;j++){
 const ring=round(new T.TorusGeometry(4.112,.043,5,28,Math.PI),'#96a6b9',13.5,12.49,-5);
 ring.rotation.y=j*Math.PI/8;
}
for(let [x,z] of [[20.8,7.8],[7.4,-11.25]]){
 b(x,12.6,z,.11,4.68,.11,ink);b(x,12.64,z,2.06,.082,.12,steel);
 l(x,14.98,z,.18,.25,.19,'#ff7750');
}
for(let [entries,mt] of [[cubes,new T.MeshStandardMaterial({roughness:.84,metalness:.05})],[lit,new T.MeshBasicMaterial()]]){
 const group=new T.InstancedMesh(new T.BoxGeometry(1,1,1),mt,entries.length);
 for(let i=0;i<entries.length;i++){
    const [x,y,z,w,h,d,c,ry,rz,rx]=entries[i];
    group.setMatrixAt(i,matrix.compose(xyz.set(x,y,z),q.setFromEuler(el.set(rx,ry,rz)),dim.set(w,h,d)));group.setColorAt(i,new T.Color(c));
 }
 group.name=entries===cubes?'Architecture':'Work lights';
 group.castShadow=group.receiveShadow=entries===cubes;scene.add(group);
}
function moving(x,y,z,w,h,d,color,parent){
 const o=new T.Mesh(new T.BoxGeometry(w,h,d),new T.MeshStandardMaterial({color,roughness:.7}));o.position.set(x,y,z);o.castShadow=true;parent.add(o);return o;
}
const cargo=new T.Group();cargo.name='Freight';scene.add(cargo);
moving(0,0,0,1.03,.91,.88,'#ff7136',cargo);
for(let s of both)moving(.32*s,0,0,.062,.928,.911,ink,cargo);
moving(0,.05,.456,.32,.19,.015,snow,cargo);
const lamps=layout.stations.map(({x,y,z})=>{let l=moving(x,y+1.66,z-1.49,.7,.086,.079,aqua,scene);l.material.emissiveIntensity=.83;return l});
const animateBot=makeBot(T,scene);
const dust=new Float32Array(1590);
for(let i=0;i<dust.length;i+=3){
 let x=Math.sin(24.5*i+1)*987.366%29,z=Math.cos(i*77+2)*1234.88%24;
 if(x>4&&x<23&&Math.abs(z)<14)x=-x;
 if(Math.abs(x)<4.3&&Math.abs(z)<13)x-=9;
 dust[i]=x;dust[i+2]=z;
}
const gg=new T.BufferGeometry();gg.setAttribute('position',new T.BufferAttribute(dust,3));gg.boundingSphere=new T.Sphere(new V(0,6,0),42);
const flakes=new T.Points(gg,new T.PointsMaterial({color:0xf7fdff,size:.048,transparent:true,opacity:.76,depthWrite:false}));scene.add(flakes);
return function(t,stage,progress){
 animateBot(t);
 const f=Math.min(1,Math.max(0,progress));const s=f*f*(3-2*f);
 const cx=stage===0?15:stage===1?15-18.95*s:stage===2?-3.95-11.05*s:-15-2.58*s;
 const sink=1-Math.min(1,Math.max(0,(Math.abs(cx)-2.78)/1.02));
 cargo.position.set(cx,1.517-2.18*sink,-2.05);
 cargo.visible=stage!==3||f<1;
 lamps.forEach((l,i)=>{l.material.emissive.set(i<stage?0x15cab3:i===stage?0xff941f:0x122436);l.material.color.copy(l.material.emissive)});
 for(let i=1;i<dust.length;i+=3)dust[i]=(18+(i*31.35%18)-(t*.76)%18)%18;
 gg.attributes.position.needsUpdate=true;
};
}
