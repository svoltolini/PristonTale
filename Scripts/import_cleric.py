"""Install complete new local focus packages. Never mutate the original Cleric."""
from pathlib import Path
import os
import unreal as ue

root=Path(os.environ['PRISTON_CLERIC'])
assets=ue.get_editor_subsystem(ue.EditorAssetSubsystem)
tools=ue.AssetToolsHelpers.get_asset_tools()
base='/Game/Characters/Players/'
for name in ['Cajado','Varinha']:
    folder=base+name
    if assets.does_directory_exist(folder) and assets.list_assets(folder):
        raise RuntimeError('Checkpoint and move '+folder+' first')
    options=ue.FbxImportUI()
    for key,value in dict(automated_import_should_detect_type=False,import_as_skeletal=True,
            mesh_type_to_import=ue.FBXImportType.FBXIT_SKELETAL_MESH,import_mesh=True,
            import_materials=False,import_textures=False,import_animations=True,create_physics_asset=False,
            override_animation_name='A_'+name).items():
        options.set_editor_property(key,value)
    data=options.get_editor_property('skeletal_mesh_import_data')
    data.set_editor_property('normal_import_method',ue.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    data.set_editor_property('vertex_color_import_option',ue.VertexColorImportOption.REPLACE)
    options.get_editor_property('anim_sequence_import_data').set_editor_property('use_default_sample_rate',True)
    job=ue.AssetImportTask()
    for key,value in dict(filename=str(root/name/('SK_'+name+'.fbx')),destination_path=folder,
                          factory=ue.FbxFactory(),automated=True,options=options).items():
        job.set_editor_property(key,value)
    tools.import_asset_tasks([job])
    mesh,=[o for o in job.get_objects() if isinstance(o,ue.SkeletalMesh)]
    skel=mesh.get_editor_property('skeleton')
    motion=ue.load_asset(folder+'/A_'+name)
    assert motion and motion.get_editor_property('skeleton')==skel
    assert abs(motion.get_play_length()*30-1045)<.1
    for kind in ('Bone','Curve'):
        codec=ue.load_asset('/Engine/Animation/DefaultAnim'+kind+'CompressionSettings')
        motion.set_editor_property(kind.lower()+'_compression_settings',codec)
    slots=list(mesh.get_editor_property('materials'))
    for slot in slots:
        mat=ue.load_asset(base+'Cleric/M_Cleric_'+str(slot.get_editor_property('material_slot_name')))
        assert mat
        slot.set_editor_property('material_interface',mat)
    mesh.set_editor_property('materials',slots)
    for obj in (motion,skel,mesh):
        assert assets.save_loaded_asset(obj,False)
    ue.log('CLERIC_SAVED '+name+' '+str(motion.get_play_length()))
path=base+'SunBell/NS_IonDust'
if not assets.does_asset_exist(path):
    dust=assets.duplicate_asset('/Niagara/DefaultAssets/Templates/Systems/DirectionalBurstLightweight',path)
    assert dust and assets.save_loaded_asset(dust,False)
assert isinstance(ue.load_asset(path),ue.NiagaraSystem)
ue.log('CLERIC_IMPORT_COMPLETE')
