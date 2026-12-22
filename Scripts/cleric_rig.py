"""Blender 5.3, one private output per grip. All dimensions in metres."""
import sys, math, bpy, bmesh
from mathutils import Vector as V, Matrix, Euler
from pathlib import Path
sys.path.insert(0,str(Path(__file__).parent))
from player_clips import clips
out=Path(sys.argv[sys.argv.index('--')+1])
name=out.name
staff=name.startswith('Cajado')
assert staff or name.startswith('Varinha')
out.mkdir(parents=True,exist_ok=True)
scene=bpy.context.scene
rig=bpy.data.objects['Armature']
body=bpy.data.objects['Cleric']
assert bpy.data.filepath!=str(out/(name+'.blend'))
# Cut below the closed right fist, retaining the glove and original UVs.
m=bmesh.new()
m.from_mesh(body.data)
cut=[v for v in m.verts if v.co.x<-.20 and v.co.y<-.071 and .51<v.co.z<.804 and
     abs(v.co.x+.273+(.80-v.co.z)*.27)<.088 and abs(v.co.y+.112+(.80-v.co.z)*.42)<.089]
assert 200<len(cut)<1600,len(cut)
bmesh.ops.delete(m,geom=cut,context='VERTS')
m.to_mesh(body.data)
m.free()
bpy.context.view_layer.objects.active=rig
rig.select_set(True)
bpy.ops.object.mode_set(mode='EDIT')
bones=rig.data.edit_bones
length=1.13 if staff else .57
for key,parent,z in [('focus_grip','chest',0),('focus_tip','focus_grip',length)]:
    b=bones.new(key)
    b.parent=bones[parent]
    b.head=(0,0,z)
    b.tail=(0,0,z+.06)
bpy.ops.object.mode_set(mode='OBJECT')
gold=(.89,.43,.085,1)
rim=(1,.76,.32,1)
plum=(.14,.026,.065,1)
azure=(.09,.62,.75,1)
def part(colour,**kwargs):
    o=bpy.context.object
    mat=bpy.data.materials.new('Brass' if colour==gold else 'Inlay metal')
    mat.diffuse_color=colour
    o.data.materials.append(mat)
    bpy.ops.object.transform_apply(location=True,rotation=True,scale=True)
    o.vertex_groups.new(name='focus_grip').add(list(range(len(o.data.vertices))),1,'REPLACE')
    o.parent=rig
    o.modifiers.new('Bind','ARMATURE').object=rig
def rod(z,h,r,c):
    bpy.ops.mesh.primitive_cone_add(vertices=12,radius1=r,radius2=r*.88,depth=h,location=(0,0,z))
    part(c)
bottom=-.59 if staff else -.13
rod((length+bottom)/2,length-bottom,.018 if staff else .014,plum)
for z in (bottom,bottom+.065,-.06,.07,.092,length-.13,length-.105,length-.09):
    rod(z,.021,.023,gold)
R=.115 if staff else .077
for r in (R,R*.73):
    bpy.ops.mesh.primitive_torus_add(major_radius=r,minor_radius=.009,major_segments=32,minor_segments=6,
        rotation=(math.pi/2,0,0),location=(0,0,length))
    part(gold if r==R else rim)
for i in range(12 if staff else 6):
    a=i*math.pi/(6 if staff else 3)
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=1,radius=1,location=(math.sin(a)*R,0,length+math.cos(a)*R))
    o=bpy.context.object
    o.rotation_euler.y=a
    o.scale=(.019,.016,.069 if i%3==0 else .032)
    part(rim)
for z,r in [(bottom,.038),(length,.045)]:
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=2,radius=r,location=(0,0,z))
    part(azure)
P=rig.pose.bones
extra=['DivineRays','Sunlance','PilgrimsGrace','Frostwake','Bellfall','Dodge','Third','Salute']
# Release fraction, draw and release offsets, focus direction, free palm and turn.
special={
 'Hush':(.40,(-.05,.02,.12),(.063,-.11,.25),(.41,-.93,.10),(-.15,-.21,.40),-9),
 'Sunbrand':(.54,(.08,.02,.19),(-.04,-.113,.326),(.51,-.87,.05),(-.23,-.18,.36),14),
 'WinterCourt':(.583,(.08,.07,.23),(.13,-.111,.08),(.91,-.40,-.14),(-.11,-.24,.20),-26),
 'StormRelay':(.56,(-.10,.05,.11),(.095,-.126,.28),(.63,-.73,.26),(-.06,-.08,.14),19),
 'NoondayRay':(.148,(.04,.04,.22),(.005,-.16,.24),(.53,-.84,0),(-.20,-.25,.32),7),
 'DawnOrbit':(.581,(-.22,.03,.04),(.26,-.065,-.045),(.84,-.43,.04),(-.25,-.175,.2),40),
 'WhiteSquall':(.63,(-.12,.01,-.21),(.084,-.065,.47),(.63,-.24,.73),(-.20,-.176,.54),-19),
 'HighTempest':(.667,(-.19,.01,.51),(.06,-.06,.33),(.41,-.78,-.43),(.22,.05,.72),21),
 'LastLight':(.684,(.06,-.01,.37),(.13,.012,.126),(.23,-.17,.965),(-.24,-.20,.37),-8),
 'LongWinter':(.643,(-.14,.02,.18),(-.06,-.15,.00),(.82,-.36,.39),(-.075,-.12,.75),16),
}
extra+=list(special)+['StepBack','StepLeft','StepRight']
# The private strip uses fixed-length additional takes. Combat retimes each to its action clock.
scene.frame_start=0
scene.render.fps=30
scene.frame_end=394+31*len(extra)
samples=[]
for label,count in list(clips.items())+[(s,30) for s in extra]:
    base=label if label in clips else 'Ready'
    rig.animation_data.action=bpy.data.actions[base]
    for f in range(count+1):
        scene.frame_set(f)
        samples.append((label,f/count,{b.name:b.matrix_basis.copy() for b in P}))
rig.animation_data.action=None
def smooth(t):
    t=max(0,min(1,t))
    return t*t*(3-2*t)
def rot(a,b,c):
    return Euler(tuple(map(math.radians,(a,b,c)))).to_matrix().to_4x4()
def orient(joint,vec):
    b=P[joint]
    b.matrix=Matrix.Translation(b.head)@b.vector.rotation_difference(vec).to_matrix().to_4x4()@b.matrix.to_3x3().to_4x4()
    bpy.context.view_layer.update()
def arm(side,target,pole,hand):
    a,b,c=[n+'_'+side for n in ('upperarm','lowerarm','hand')]
    A=P[a].head.copy()
    l,r=P[a].length,P[b].length
    delta=target-hand*.05-A
    d=min(l+r-.002,max(abs(l-r)+.002,delta.length))
    n=delta.normalized()
    x=(l*l-r*r+d*d)/(2*d)
    elbow=x*n+(pole-pole.dot(n)*n).normalized()*math.sqrt(max(0,l*l-x*x))
    orient(a,elbow)
    orient(b,n*d-elbow)
    orient(c,hand)
    return P[c].head+hand*.05
prev={}
for frame,(label,t,pose) in enumerate(samples):
    scene.frame_set(frame)
    for b in P:b.matrix_basis=pose[b.name]
    def rise(a,b):return smooth((t-a)/(b-a))
    grip=V((-.135,-.335,1.155)) if staff else V((-.324,-.233,1.029))
    axis=V((.85,-.09,.52)) if staff else V((-.31,-.72,.62))
    palm=V((.31,-.17,.98))
    bend=twist=0
    if label=='DivineRays':
        lift=rise(0,.333)-rise(.466,.578)
        cut=rise(.466,.578)-rise(.68,1)
        grip+=V((.04 if staff else .12,.086,.526 if staff else .804))*lift+V((.02,-.13,-.056))*cut
        axis=axis.lerp(V((.44,-.12,.89) if staff else (-.06,-.09,1)),lift).lerp(V((.48,-.86,.21) if staff else (.24,-.92,-.31)),cut)
        palm+=V((-.13,-.19,.55))*lift+V((.03,-.15,.14))*cut
        bend=-10*lift+18*cut
        twist=(6 if staff else 14)*(lift-cut)
    elif label in ('BasicA','BasicB','Third','Sunlance','Bellfall','Salute','Cast','PilgrimsGrace','Frostwake'):
        peak={'Sunlance':.565,'Bellfall':.625,'Frostwake':.633,'PilgrimsGrace':.55,'Cast':.6,'Salute':.50}.get(label,.25)
        draw=rise(0,peak*.67)-rise(peak*.67,peak)
        thrust=rise(peak*.61,peak)-rise(peak+.07,.99)
        wide=label in ('Bellfall','Frostwake')
        sweep=1 if label=='BasicB' else -1
        grip+=V((-.14 if wide else .055,.034,.493 if label in ('Bellfall','Salute') else .194))*draw
        grip+=V((.18 if wide else sweep*.072,-.154,.51 if label in ('Cast','Salute') else -.14 if label=='Frostwake' else .19))*thrust
        axis=axis.lerp(V((.70 if staff else -.25,0,.78)),draw).lerp(V((.59 if staff else .11,-.82,.7 if label in ('Cast','Salute') else .05)),thrust)
        palm+=V((-.21,-.18,.445 if label in ('Third','PilgrimsGrace','Salute') else .24))*(draw+thrust)
        if label=='PilgrimsGrace':grip+=V((.062,.13,.14))*thrust
        bend=-6*draw+10*thrust
        twist=(29 if wide else 11)*(draw-thrust)
    elif label in special:
        peak,draw,finish,angle,openhand,turn=special[label]
        hold=.89 if label=='NoondayRay' else peak+.045
        a=rise(0,peak*.68)-rise(peak*.68,peak)
        b=rise(peak*.65,peak)-rise(hold,.992)
        grip+=V(draw)*a+V(finish)*b
        axis=axis.lerp(V(angle).normalized(),b)
        if not staff:axis.x-=.30*b
        palm+=V(openhand)*(b+a*.75)
        twist=turn*(b-a)
        bend=11*b-7*a
        if label=='NoondayRay':grip.z+=.025*b*math.sin(2*math.pi*5*t)
        if label=='DawnOrbit':grip.y-=.05*math.sin(math.pi*t)
    elif label.startswith('Step') or label=='Dodge':
        bend=22*math.sin(math.pi*t)
        direction={'Dodge':1,'StepBack':-1,'StepLeft':.62,'StepRight':-.62}[label]
        bend*=direction
        twist=-26*direction*math.sin(math.pi*t)
        for side,k in [('l',1),('r',-1)]:
            P['thigh_'+side].matrix_basis=P['thigh_'+side].matrix_basis@rot(20*k*direction*math.sin(math.pi*t),0,0)
            P['shin_'+side].matrix_basis=P['shin_'+side].matrix_basis@rot(-24*math.sin(math.pi*t),0,0)
        grip.z-=.18*math.sin(math.pi*t)
    else:
        stride=math.sin(2*math.pi*t)
        grip.z+=.032*stride
        grip.x+=.016*stride
    P['spine'].matrix_basis=P['spine'].matrix_basis@rot(bend,twist,0)
    P['hem'].matrix_basis=P['hem'].matrix_basis@rot(-.42*bend,0,-.56*twist)
    bpy.context.view_layer.update()
    axis.normalize()
    right=arm('r',grip,V((-1,.26,-.85)),V((.05,-.86,-.51)).normalized())
    if staff:
        left=arm('l',right+.267*axis,V((1,.14,-.9)),V((-.2,-.79,-.55)).normalized())
        axis=(left-right).normalized()
    else:
        arm('l',palm,V((1,.2,-1)),V((-.25,-.9,.24)).normalized())
    P['focus_grip'].matrix=Matrix.Translation(right)@V((0,0,1)).rotation_difference(axis).to_matrix().to_4x4()@rig.data.bones['focus_grip'].matrix_local
    bpy.context.view_layer.update()
    if label=='DivineRays' and frame-395 in (0,10,14,17,30):
        print('DOWNSTROKE',name,frame-395,tuple(round(x,3) for x in P['focus_tip'].head))
    for b in P:
        q=b.matrix_basis.to_quaternion()
        if b.name in prev and q.dot(prev[b.name])<0:q.negate()
        prev[b.name]=q
        b.rotation_mode='QUATERNION'
        b.rotation_quaternion=q
        for key in ('location','rotation_quaternion'):b.keyframe_insert(data_path=key,frame=frame)
rig.animation_data.action.name='A_'+name
for n,label in enumerate(extra):scene.timeline_markers.new(label,frame=395+31*n)
scene.frame_set(0)
bpy.ops.object.select_all(action='SELECT')
bpy.ops.wm.save_as_mainfile(filepath=str(out/(name+'.blend')))
trim=bpy.data.materials.new('Inlay')
body.data.materials[0].name='Garb'
for o in list(scene.objects):
    if o==body or o.type!='MESH':continue
    mesh=o.data
    colours=mesh.color_attributes.new(name='Tint',type='BYTE_COLOR',domain='CORNER')
    for face in mesh.polygons:
        mat=mesh.materials[face.material_index]
        for i in face.loop_indices:colours.data[i].color=mat.diffuse_color
    mesh.materials.clear()
    mesh.materials.append(trim)
rig.select_set(False)
bpy.context.view_layer.objects.active=body
bpy.ops.object.join()
rig.select_set(True)
bpy.context.view_layer.objects.active=rig
rig.name='PlayerRoot'
bpy.ops.export_scene.fbx(filepath=str(out/('SK_'+name+'.fbx')),use_selection=True,object_types={'ARMATURE','MESH'},
    add_leaf_bones=False,mesh_smooth_type='FACE',bake_anim_use_nla_strips=False,bake_anim_use_all_actions=False,
    bake_anim_simplify_factor=0,axis_forward='-Y',axis_up='Z',path_mode='STRIP')
print('CLERIC_RIG',name,scene.frame_end)
