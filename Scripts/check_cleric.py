"""Validate local paired focus strips and write an attachment/ground trace."""
import bpy
import csv
import sys
from pathlib import Path
from mathutils import Vector

root=Path(sys.argv[sys.argv.index('--')+1])
for grip in ('Cajado','Varinha'):
    bpy.ops.wm.open_mainfile(filepath=str(root/grip/(grip+'.blend')),load_ui=False,use_scripts=False)
    rig=bpy.data.objects['Armature']
    scene=bpy.context.scene
    assert scene.render.fps==30 and scene.frame_end>=642
    a=rig.pose.bones
    assert all(k in a for k in ['hand_l','hand_r','focus_grip','focus_tip','foot_l','foot_r','cloak','hem'])
    start=scene.timeline_markers['DivineRays'].frame
    rows=[]
    for f in range(scene.frame_end+1):
        scene.frame_set(f)
        hand=lambda k: a[k].head+a[k].vector.normalized()*.05
        G=a['focus_grip'].head
        tip=a['focus_tip'].head
        axis=(tip-G).normalized()
        right=(G-hand('hand_r')).length
        left=(hand('hand_l')-G).cross(axis).length
        dist=(tip-G).length
        assert abs(dist-(1.13 if grip=='Cajado' else .57))<.002
        rows.append([f,tip.z,right,left,*a['foot_l'].head,*a['foot_r'].head])
    with (root/grip/'trace.csv').open('w') as fp:
        out=csv.writer(fp)
        out.writerow(['frame','tip_z','right_gap','left_axis_gap','lx','ly','lz','rx','ry','rz'])
        out.writerows(rows)
    peak=rows[start+10][1]
    low=rows[start+18][1]
    assert peak>1.88 and peak-low>.46,(peak,low)
    assert abs(peak-rows[start+14][1])<.04
    assert max(q[2] for q in rows)<.01
    if grip=='Cajado':assert max(q[3] for q in rows)<.01
    print('BELL_RIG_CHECK',grip,len(rows),'apex',round(peak,3),'stroke',round(peak-low,3),
          'max grip error mm',round(1000*max(q[2] for q in rows),3),
          'left clearance or axis gap mm',round(1000*min(q[3] for q in rows),3))
