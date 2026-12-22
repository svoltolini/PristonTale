"""Validate final scenes in a clean Blender session before installation."""
from pathlib import Path
import json
import sys
import bpy
sys.path.insert(0,str(Path(__file__).resolve().parent))
from player_clips import clips

source = Path(sys.argv[sys.argv.index('--')+1]).resolve()
for name in ('CourtMage','Knight','Archer','Cleric','Orc','Berserker'):
    scene_file = source/name/(name+'_Rigged.blend')
    bpy.ops.wm.open_mainfile(filepath=str(scene_file),load_ui=False,use_scripts=False)
    scene = bpy.context.scene
    rig, = [o for o in scene.objects if o.type=='ARMATURE']
    assert scene.render.fps==30 and rig['priston_strip']==2 and len(rig.data.bones)==21
    assert all(i.packed_file for i in bpy.data.images if i.source=='FILE')
    assert {a.name:int(a.frame_range[1]) for a in bpy.data.actions}==clips
    with scene_file.with_suffix('.glb').open('rb') as f:
        size = int.from_bytes(f.read(20)[12:16],'little')
        doc = json.loads(f.read(size))
        assert {a['name'] for a in doc['animations']}==set(clips)
        assert len(doc['skins'][0]['joints'])==21
    def positions(t):
        scene.frame_set(t)
        return {b.name:b.head.copy() for b in rig.pose.bones}
    attacks = []
    for clip,end in clips.items():
        rig.animation_data.action = bpy.data.actions[clip]
        start,finish = positions(0),positions(end)
        if clip in ('Idle','Walk','Run','Ready','Sprint','BasicA','BasicB'):
            error = max((finish[b]-start[b]).length for b in start)
            assert error<.00005,(name,clip,error)
        if clip in ('BasicA','BasicB'):
            sample = [positions(i) for i in range(end+1)]
            def excursion(b):
                return round(100*max((p[b]-start[b]).length for p in sample),2)
            assert excursion('pelvis')>3 and max(excursion('hand_l'),excursion('hand_r'))>14
            attacks.append(sample)
            print('PLAYER_ACTION',name,clip,excursion('pelvis'),excursion('hand_l'),excursion('hand_r'))
    delta = max((a[k]-b[k]).length for a,b in zip(*attacks) for k in ['hand_l','hand_r'])
    assert delta>.1,(name,delta)
    print('PLAYER_VERIFIED',name,'21 bones',len(clips),'clips, variant delta cm',round(100*delta,2))
