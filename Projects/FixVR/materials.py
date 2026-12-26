import unreal as u
E=u.EditorAssetLibrary
M=u.MaterialEditingLibrary
a=u.AssetToolsHelpers.get_asset_tools()
dest='/Game/Frostline/VisualFix'
def make(name):
 global mat
 mat=a.create_asset(name,dest,u.Material,u.MaterialFactoryNew())
def node(typ,x=-400,y=0,**kw):
 n=M.create_material_expression(mat,getattr(u,'MaterialExpression'+typ),x,y)
 for k,v in kw.items(): n.set_editor_property(k,v)
 return n
def link(o,n,p='',out=''):
 assert M.connect_material_expressions(o,out,n,p),p
def prop(o,p,out=''):
 assert M.connect_material_property(o,out,getattr(u.MaterialProperty,'MP_'+p)),p
def save():
 M.layout_material_expressions(mat)
 M.recompile_material(mat)
 assert E.save_loaded_asset(mat,False)
make('M_V3Surface')
for kind in ['df','nm','orm']:
 path=dest+'/vandal_'+kind
 if not E.does_asset_exist(path):
  mgr=u.InterchangeManager.get_interchange_manager_scripted()
  src=mgr.create_source_data('D:/VRproject3/Saved/JettBotWebXR_20261215/assets/vandal_'+kind+'.png')
  params=u.ImportAssetParameters()
  params.set_editor_property('is_automated',True)
  assert mgr.import_asset(dest,src,params)
 tex=E.load_asset(path)
 assert tex
 if kind!='df':
  tex.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_NORMALMAP if kind=='nm' else u.TextureCompressionSettings.TC_MASKS)
  tex.set_editor_property('srgb',False)
  assert E.save_loaded_asset(tex,False)
 sample=node('TextureSample',texture=tex,sampler_type=getattr(u.MaterialSamplerType,'SAMPLERTYPE_'+dict(df='COLOR',nm='NORMAL',orm='MASKS')[kind]))
 if kind=='df':
  prop(sample,'BASE_COLOR','RGB')
  low=node('Multiply',const_b=.18)
  link(sample,low,'A','RGB')
  prop(low,'EMISSIVE_COLOR')
 elif kind=='nm':prop(sample,'NORMAL','RGB')
 else:
  for ch,p in zip('RGB',['AMBIENT_OCCLUSION','ROUGHNESS','METALLIC']):prop(sample,p,ch)
save()
u.log('FIX_ASSETS_OK')
