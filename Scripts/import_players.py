"""Import local player models, clips and PBR maps. No map or Blueprint edits."""
from pathlib import Path
import sys
import unreal as ue

base = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
sys.path.insert(0, str(base/'Scripts'))
from weather_art import Surface
from player_clips import frames

assets = ue.get_editor_subsystem(ue.EditorAssetSubsystem)
tools = ue.AssetToolsHelpers.get_asset_tools()
edit = ue.MaterialEditingLibrary
library = '/Game/Characters/Players'


def load(folder, file, factory, options=None):
    job = ue.AssetImportTask()
    for key,value in dict(filename=str(file), destination_path=folder, factory=factory, automated=True).items():
        job.set_editor_property(key,value)
    if options:
        job.set_editor_property('options',options)
    tools.import_asset_tasks([job])
    return job.get_objects()


def install_portrait(source):
    name = source.name
    texture, = load(library+'/'+name,source/('T_'+name+'_Portrait.png'),ue.TextureFactory())
    texture.set_editor_property('srgb',True)
    texture.set_editor_property('never_stream',True)
    texture.set_editor_property('compression_settings',ue.TextureCompressionSettings.TC_EDITOR_ICON)
    texture.set_editor_property('lod_group',ue.TextureGroup.TEXTUREGROUP_UI)
    assert assets.save_loaded_asset(texture,False)
    ue.log('PRISTON_PORTRAIT_SAVED '+name)


def install(source):
    name = source.name
    folder = library+'/'+name
    if assets.does_directory_exist(folder) and assets.list_assets(folder):
        raise RuntimeError('Checkpoint and move existing player packages first. '+folder)
    install_portrait(source)
    images = {}
    for key in ('','_N','_RM'):
        file, = list(source.glob('T_'+name+key+'.*'))
        tex, = load(folder,file,ue.TextureFactory())
        tex.set_editor_property('srgb',not key)
        tex.set_editor_property('max_texture_size',2048)
        if key=='_N':
            tex.set_editor_property('compression_settings',ue.TextureCompressionSettings.TC_NORMALMAP)
            tex.set_editor_property('flip_green_channel',True)
        elif key=='_RM':
            tex.set_editor_property('compression_settings',ue.TextureCompressionSettings.TC_MASKS)
        assert assets.save_loaded_asset(tex,False)
        images[key] = tex
    options = ue.FbxImportUI()
    for key,value in dict(automated_import_should_detect_type=False, import_as_skeletal=True,
            mesh_type_to_import=ue.FBXImportType.FBXIT_SKELETAL_MESH, import_mesh=True,
            import_materials=False, import_textures=False, import_animations=True, create_physics_asset=False,
            override_animation_name='A_'+name).items():
        options.set_editor_property(key,value)
    data = options.get_editor_property('skeletal_mesh_import_data')
    data.set_editor_property('normal_import_method',ue.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    data.set_editor_property('vertex_color_import_option',ue.VertexColorImportOption.REPLACE)
    options.get_editor_property('anim_sequence_import_data').set_editor_property('use_default_sample_rate',True)
    result = load(folder,source/('SK_'+name+'.fbx'),ue.FbxFactory(),options)
    mesh, = [o for o in result if isinstance(o,ue.SkeletalMesh)]
    skeleton = mesh.get_editor_property('skeleton')
    motion = ue.load_asset(folder+'/A_'+name)
    assert motion and motion.get_editor_property('skeleton')==skeleton
    assert abs(motion.get_play_length()-(frames-1)/30)<.01,motion.get_play_length()
    for kind in ('Bone','Curve'):
        codec = ue.load_asset('/Engine/Animation/DefaultAnim'+kind+'CompressionSettings')
        assert codec
        motion.set_editor_property(kind.lower()+'_compression_settings',codec)

    slots = list(mesh.get_editor_property('materials'))
    for slot in slots:
        tag = str(slot.get_editor_property('material_slot_name'))
        ue.log('Player slot '+name+' '+tag)
        mat = tools.create_asset('M_'+name+'_'+tag,folder,ue.Material,ue.MaterialFactoryNew())
        mat.set_editor_property('used_with_skeletal_mesh',True)
        # Keep thin sheets visible from below. The shared Inlay slot also carries open collars and stitching.
        mat.set_editor_property('two_sided',tag in ('Garb','Wool','Leather','Lining','Inlay'))
        graph = Surface(mat)
        gem = tag=='Crystal'
        metal = tag=='Inlay'
        if gem or metal:
            graph.output('BASE_COLOR',3,'Pigment','return Pigment.rgb;')
            graph.output('METALLIC',1,'Pigment','return .64;' if metal else 'return .15;')
            graph.output('ROUGHNESS',1,'Pigment','return .32;')
            if gem:
                graph.inputs['Charge'] = graph.node('ScalarParameter',-1250,-180,parameter_name='Charge',default_value=0.)
                graph.output('EMISSIVE_COLOR',3,'Pigment Charge','return Pigment.rgb*(24500.+Charge*42000.);')
            else:
                graph.output('EMISSIVE_COLOR',3,'Pigment','return Pigment.rgb*480.;')
        elif tag=='Lining':
            graph.output('BASE_COLOR',3,'Pigment','return float3(.028,.022,.018);')
            graph.output('ROUGHNESS',1,'Pigment','return .8;')
        else:
            for i,(key,label,kind) in enumerate([('','Dye','COLOR'),('_N','Detail','NORMAL'),('_RM','Finish','MASKS')]):
                graph.inputs[label] = graph.node('TextureSample',-1510,240*i,texture=images[key],
                    sampler_type=getattr(ue.MaterialSamplerType,'SAMPLERTYPE_'+kind))
            graph.output('BASE_COLOR',3,'Dye','return Dye.rgb;')
            graph.output('NORMAL',3,'Detail','return normalize(lerp(float3(0,0,1),Detail.rgb,.36));' if tag=='Skin' else 'return Detail.rgb;')
            graph.output('ROUGHNESS',1,'Finish',
                {'Skin':'return clamp(Finish.g,.53,.74);','Wool':'return clamp(Finish.g,.76,.94);',
                 'Boots':'return clamp(Finish.g,.46,.78);'}.get(tag,'return clamp(Finish.g,.31,.91);'))
            graph.output('METALLIC',1,'Finish','return 0.;' if tag in ('Wool','Skin','Boots') else 'return Finish.b*.8;')
            graph.output('EMISSIVE_COLOR',3,'Dye','return Dye.rgb*530.;')
        graph.finish()
        slot.set_editor_property('material_interface',mat)
    mesh.set_editor_property('materials',slots)
    for obj in (motion,skeleton,mesh):
        assert assets.save_loaded_asset(obj,False)
    ue.log('PRISTON_PLAYER_SAVED '+name+' '+str(motion.get_play_length()))


sources = [base/'Saved/Players'/name for name in ('CourtMage','Knight','Archer','Cleric','Orc','Berserker')]
for source in sources:
    if not (source/('SK_'+source.name+'.fbx')).is_file():
        raise FileNotFoundError('Missing player export in '+str(source))
for source in sources:
    install(source)
ue.log('PRISTON_PLAYERS_COMPLETE '+str(len(sources)))
