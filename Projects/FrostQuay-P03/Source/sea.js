// Entirely procedural polar harbour, deterministic and independent of gameplay.
function makeBeyond(T,scene,block) {
  let seed=501302;
  const random=()=>((seed=Math.imul(seed,1664525)+1013904223>>>0)/4294967296);
  const TAU=Math.PI*2, pick=a=>a[Math.floor(random()*a.length)];
  const vertices=[], rgb=[], color=new T.Color();
  function triangle(a,b,c,hex){
    vertices.push(...a,...b,...c);
    color.set(hex);
    for(let i=0;i<3;i++)rgb.push(color.r,color.g,color.b);
  }
  function quad(a,b,c,d,s,t=s){triangle(a,b,c,s);triangle(a,c,d,t)}
  function line(a,b,r,hex){
    const start=new T.Vector3(...a),end=new T.Vector3(...b);
    const axis=end.clone().sub(start).normalize();
    const side=new T.Vector3(Math.abs(axis.y)>.95?1:0,Math.abs(axis.y)>.95?0:1,0).cross(axis).normalize().multiplyScalar(r);
    const top=side.clone().cross(axis);
    let p=[],q=[];
    for(const [i,j] of [[1,1],[-1,1],[-1,-1],[1,-1]]){
      const v=side.clone().multiplyScalar(i).addScaledVector(top,j);
      p.push(v.clone().add(start).toArray()); q.push(v.add(end).toArray());
    }
    for(let i=0;i<4;i++)quad(p[i],p[(i+1)%4],q[(i+1)%4],q[i],hex);
  }
  // Far snowy folded ranges, staggered jagged ridges and avalanche chutes.
  for(let range=0;range<2;range++){
    let n=range?105:142,r=range?72:98,sections=[];
    for(let i=0;i<n;i++){
      let a=TAU*i/n, h=(range?12:18)+random()*6+3*Math.cos(8*a)+2*Math.sin(14*a);
      h+=(range?10:17)*Math.pow(Math.max(0,Math.cos(11*a+.7*range)),2);
      let slope=random()*.025-.0125, rr=r+random()*8;
      const pt=(rad,y,v=0)=>[Math.cos(a+v)*rad,y,Math.sin(a+v)*rad];
      sections.push([pt(rr-23,-4),pt(rr-16,h*.37,slope*1.8),pt(rr-9,h*(.57+random()*.26),slope),pt(rr,h,slope*2)]);
    }
    let palette=range?['#758bb0','#7c98bb','#9ab1ce','#899fc3']:['#8495b8','#91a7c7','#99b0d0'];
    let snow=['#bbd4e9','#d1e3f2','#bed2e8','#e2eef6','#c7daee'];
    for(let i=0;i<n;i++){
      let a=sections[i],b=sections[(i+1)%n];
      quad(a[0],a[1],b[1],b[0],pick(palette),pick(palette));
      quad(a[1],a[2],b[2],b[1],random()>.48?pick(palette):pick(snow),pick(palette));
      quad(a[2],a[3],b[3],b[2],random()>.15?pick(snow):pick(palette),pick(snow));
    }
  }
  // Deep water and wind-streaked reflections. All geometry lies below the quay.
  const sea=-1.9;
  quad([-96,sea,-96],[-96,sea,96],[96,sea,96],[96,sea,-96],'#366180');
  for(let i=0;i<440;i++){
    const x=random()*86-43,z=random()*76-36,l=.3+random()*2,y=sea+.012;
    triangle([x-l,y,z],[x+.3*l,y,z+.04+random()*.055],[x+l,y,z],pick(['#4f83a4','#467699','#335777','#81acc6']));
  }
  // A broken glacier front: individual slabs with bevels, fractures and snow crowns.
  function ice(x,z,w,d,base,height,drift,small=false){
    const n=small?6:8, layers=[[],[],[]];
    for(let i=0;i<n;i++){
      const ang=i*TAU/n+.35, k=.79+random()*.3;
      const sx=w*k*Math.cos(ang),sz=d*k*Math.sin(ang);
      let y=base+height*(1-random()*.1);
      layers[0].push([x+sx*1.12,base,z+sz*1.14]);
      layers[1].push([x+sx,y-(small?.07:.35+random()*.5),z+sz+drift]);
      layers[2].push([x+sx*.86,y,z+sz*.83+drift]);
    }
    for(let i=0;i<n;i++){
      let j=(i+1)%n,[l,m,u]=layers;
      const low=pick(['#5383ac','#6796bf','#4f7aa0','#8dbbda']),hi=pick(['#b0d2ea','#9ac6e5','#83b0d0','#c3dcee']);
      quad(l[i],m[i],m[j],l[j],hi,low);
      quad(m[i],u[i],u[j],m[j],'#c8e3f6','#b6d9ef');
      triangle(u[j],u[i],[x,base+height+.022,z+drift],pick(['#f1faff','#f8fbff','#eaf4ff']));
    }
  }
  for(let i=0;i<34;i++){
    const x=-60+3.5*i,z=-42+Math.cos(x*.21)*1.45;
    ice(x,z,3+random()*2.2,4.1,-2.4,11.8+random()*5.1,-.8);
    if(i%3!==1)ice(x+1,z+3.4,1.6+random(),1.8+random(),-2.6,4+random()*4,-.2);
    ice(x,z-6,6.1,8,-3,15.8+random()*2.65,0);
  }
  for(let i=0;i<12;i++)ice(-38+2*Math.sin(i*1.8),-18+4.6*i,4.8,4.5,-2.6,6+random()*7,-.2);
  for(let i=0;i<105;i++){
    let x=-34+random()*68,z=-20+random()*54;
    if((Math.abs(x)<24.8&&z<31.85)||(x<-22&&x>-34&&z<18&&z>-17))continue;
    let w=.55+random()*1.8;
    ice(x,z,w,w*(.4+random()*.45),sea-.32,.4+random()*.28,.1,true);
  }
  const navy='#21394d',steel='#4d697e',orange='#db6838',sun='#ffb948',white='#e5f4ff';
  // Extend the service apron backwards, with structural pile caps above the water.

  block(0,-1.35,-28.5,46,2.52,4.82,steel);
  block(0,-.1,-28.5,46,.09,4.82,'#b7cbe2');
  block(-25,-1.35,-12.6,6.1,2.52,7.3,navy);
  block(-25,-.12,-12.6,6.1,.12,7.3,'#c5d7e3');
  for(let i=0;i<14;i++)block(-27.98,-1,-9.4-i*.55,.22,1.87,.32,navy);
  function container(x,y,z,c,w=4.3,d=2,h=1.95){
    block(x,y+h/2,z,w,h,d,c);
    for(let i=0;i<11;i++)block(x+w*(i-5)/11.4,y+h/2,z+d/2+.022,.058,h*.92,.052,c);
    for(let i of [-1,1]){
      block(x,y+h*.5,z+i*d*.48,w+.04,h*.97,.05,c);
      block(x+w*.505,y+h*.5,z+d*i*.25,.08,h*.89,.047,steel);
    }
    block(x,y+h+.028,z,w+.045,.08,d+.04,white);
    block(x-w*.36,y+h*.7,z+d*.5+.055,.42,.26,.026,'#f4efdf');
  }
  for(let n=0;n<6;n++){
    const x=-16+7.45*n;
    container(x,-.16,-28.6,['#398a90','#3d6396','#d07b3d','#57799d','#299285','#397095'][n]);
    if(n!==1&&n!==4)container(x,1.86,-28.6,n===2?'#2c858e':'#c76739');
  }
  block(-15.8,-1.32,-20.96,14.8,2.48,10.13,steel);
  block(-15.8,-.13,-20.96,14.8,.09,10.13,'#bed5ed');
  block(18.36,-1.33,-21.1,11.04,2.51,9.99,steel);
  block(18.36,-.11,-21.1,11.04,.1,9.99,'#c7dbee');
  // Dockside lattice crane with suspended spreader, paired stays and machinery cabin.
  function crane(x,z,s,sign){
    const point=(a,b,c)=>[x+a*s*sign,b*s-.14,z+c*s];
    const box=(a,b,c,w,h,d,col)=>block(...point(a,b,c),w*s,h*s,d*s,col);
    const bar=(a,b,r,c)=>line(point(...a),point(...b),r*s,c);
    box(0,.46,0,3.5,.92,3.6,navy);
    for(const k of [-1,1]){
      for(const j of [-1,1])bar([1.33*j,.6,1.25*k],[.63*j,6.85,.62*k],.15,steel);
      bar([-1.28,.8,1.22*k],[.78,5,.79*k],.08,orange);
      bar([1.28,.8,1.22*k],[-.78,5,.79*k],.08,orange);
      bar([-.94,7.35,.65*k],[-1.68,10.4,.35*k],.13,orange);
      bar([.65,7.35,.65*k],[-1.68,10.4,.35*k],.11,orange);
      bar([-1.68,10.4,.35*k],[6.7,9.88,.32*k],.032,navy);
      bar([-1.68,10.4,.35*k],[-3.8,7.62,.56*k],.035,navy);
    }
    box(-.85,7,0,5.6,.6,2.5,orange);
    box(-3.3,7.4,0,1.6,1.62,2.4,steel);
    box(-.48,7.98,1.06,1.8,1.44,1.31,orange);
    box(-.48,8.11,1.742,1.56,.77,.04,navy);
    box(-.48,8.74,1.1,2.05,.11,1.46,white);
    for(let k of [-1,1]){
      bar([.62,7.36,.39*k],[8.58,9.58,.39*k],.105,orange);
      bar([.62,8.14,.39*k],[8.58,10.36,.39*k],.09,sun);
      for(let n=0;n<9;n++){
        let a=.62+.884*n,b=7.36+.247*n;
        bar([a,b+(n%2)*.78,.39*k],[a+.884,b+.247+(1-n%2)*.78,.39*k],.05,orange);
      }
    }
    box(8.45,9.8,0,.64,.91,1.07,steel);
    for(const k of [-1,1])bar([8.45+.17*k,9.46,0],[8.45+.72*k,5.12,0],.033,navy);
    box(8.45,5.04,0,1.92,.18,1.08,sun);
    box(8.45,4.25,0,2.55,1.38,1.3,'#418f98');
    for(const k of [-1,1])box(8.45+.72*k,4.27,0,.09,1.48,1.34,navy);
  }
  crane(-24.4,-11.86,1.42,-1);
  crane(-13.3,-25.94,1.52,1);
  crane(15.75,-25.94,1.43,-1);
  // Ice-class coastal freighter, bow facing the open water.
  block(-28.6,-1.16,2.05,5.5,1.75,15.5,'#983f39');
  block(-28.6,-.46,2.05,5.76,.47,15.7,navy);
  block(-28.6,-.18,2.05,5.5,.15,15.6,'#8aabbf');
  for(let i of [-1,1]){
    quad([-28.6+2.83*i,-.22,9.8],[-28.6,0,13.2],[-28.6,-2,12.56],[-28.6+2.72*i,-2,9.8],'#9b4942');
    triangle([-28.6+2.84*i,-.22,9.8],[-28.6,0,13.2],[-28.6,-.18,9.8],'#afcadb');
    for(let j=0;j<8;j++)block(-28.6+i*2.88,-.73,-5+2*j,.18,.62,.35,'#1b3141');
  }
  for(let i=0;i<4;i++)container(-28.6,-.1,-.6+i*2.57,['#267f8a','#dd8132','#376593','#55968b'][i],4.5,2.16,1.56);
  block(-28.6,1.07,-3.98,4.4,2.45,2.7,'#bbd4de');
  block(-28.6,2.36,-3.98,5,.73,3,navy);
  block(-28.6,2.84,-3.98,5.22,.22,3.2,white);
  for(let i=-2;i<=2;i++)block(-28.6+i*.95,2.44,-2.46,.7,.34,.062,'#ffd495');
  block(-28.6,4.23,-4,.16,2.7,.15,steel);
  block(-28.6,4.94,-4,1.88,.12,.12,white);
  block(-27.36,3.54,-4.8,.81,1.56,.83,orange);
  const g=new T.BufferGeometry();
  g.setAttribute('position',new T.Float32BufferAttribute(vertices,3));
  g.setAttribute('color',new T.Float32BufferAttribute(rgb,3));
  g.computeVertexNormals();
  const far=new T.Mesh(g,new T.MeshLambertMaterial({vertexColors:true,side:T.DoubleSide,flatShading:true}));
  far.name='Glacier range and working harbour';scene.add(far);
}
