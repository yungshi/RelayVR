from pathlib import Path
import re,base64,json
src=Path('../NextBuildReview')
exec((src/'preview.py').read_text(encoding='utf8').split("js=Path")[0].replace("Path('RelayGloveData.inl')","(src/'RelayGloveData.inl')"))
uv=list(map(float,re.findall(r'(-?[\d.]+)f',(Path('updated/Plugins/Frostline/Source/Frostline/Private/RelayVisualUV.inl')).read_text())))
assert len(uv)==len(art[1])*2
art.extend([uv,base64.b64encode((web/'vandal_df.png').read_bytes()).decode(),base64.b64encode((web/'glove.jpg').read_bytes()).decode()])
js=(src/'preview.js').read_text().replace('0x475768','0xffffff').replace('k?0x56cab9:0xd7ac6c','0xffffff')
js=js.replace('const parents=',"""const loader=new T.TextureLoader();
const diffuse=await loader.loadAsync('data:image/png;base64,'+art[3]);
diffuse.colorSpace=T.SRGBColorSpace;diffuse.flipY=false;
prop.geometry=prop.geometry.toNonIndexed();
prop.geometry.setAttribute('uv',new T.Float32BufferAttribute(art[2],2));
prop.material.map=diffuse;
const glove=await loader.loadAsync('data:image/jpeg;base64,'+art[4]);
glove.colorSpace=T.SRGBColorSpace;glove.flipY=false;
const texIndex=doc.meshes[0].primitives[0].attributes.TEXCOORD_0;
if(texIndex!==undefined)for(const hand of hands){
 hand.geometry.setAttribute('uv',new T.Float32BufferAttribute(read(texIndex),2));
 hand.material.map=glove;
}
const parents=""").replace('VEC3:3','VEC2:2,VEC3:3').replace('110,40,55','87,29,45')
print(doc['meshes'][0]['primitives'][0]['attributes'],js.splitlines()[1])
exec("Path('Gloves.html')"+(src/'preview.py').read_text(encoding='utf8').split("Path('Gloves.html')")[1])
Path('snap.py').write_text((src/'snap.py').read_text().replace('[(0,0),(0,.5),(0,1),(1,1)]','[(0,1)]').replace('14000','35000'))

