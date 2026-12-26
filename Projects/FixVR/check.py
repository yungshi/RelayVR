import unreal as u
E=u.EditorAssetLibrary
M=u.MaterialEditingLibrary
for name,pins in [('M_TeamEdge',['OPACITY_MASK','EMISSIVE_COLOR','WORLD_POSITION_OFFSET']),('M_V3Surface',['BASE_COLOR','EMISSIVE_COLOR','ROUGHNESS','METALLIC','AMBIENT_OCCLUSION','NORMAL'])]:
 m=E.load_asset('/Game/Frostline/VisualFix/'+name)
 assert m
 if name=='M_TeamEdge':
  if not m.get_editor_property('used_with_skeletal_mesh'):
   m.set_editor_property('used_with_skeletal_mesh',True)
   M.recompile_material(m)
   assert E.save_loaded_asset(m,False)
  assert m.get_editor_property('used_with_skeletal_mesh')
  u.log('CHECK skeletal usage enabled')
 for pin in pins:
  assert M.get_material_property_input_node(m,getattr(u.MaterialProperty,'MP_'+pin)),pin
 u.log('CHECK '+name+' '+str(pins))
for kind in ['df','orm','nm']:
 t=E.load_asset('/Game/Frostline/VisualFix/vandal_'+kind)
 assert t and t.blueprint_get_size_x()==1024 and t.blueprint_get_size_y()==1024
 u.log('CHECK '+kind+' '+str(t.get_editor_property('compression_settings')))
bot=E.load_asset('/Game/TimeShiftVR/CommonCharacterV1/Meshes/SK_CommonBot_Full')
names=[str(i.get_editor_property('material_slot_name')) for i in bot.get_editor_property('materials')]
for side in ['Left','Right']:
 for part in ['UpperArm','Forearm','Hand']:
  assert any(side+part in x for x in names)
u.log('CHECK arms '+str(names))
u.log('CHECK lods '+str(u.get_editor_subsystem(u.SkeletalMeshEditorSubsystem).get_lod_count(bot)))
u.log('CHECK_OK')
