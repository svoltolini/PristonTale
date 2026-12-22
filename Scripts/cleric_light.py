"""Author two additive materials and a local-space Niagara ribbon in a private UE editor."""
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
import unreal as ue
from weather_art import Surface, assets, edit
folder='/Game/Characters/Players/SunBell/'
def material(name):
    m=assets.load_asset(folder+name) if assets.does_asset_exist(folder+name) else ue.AssetToolsHelpers.get_asset_tools().create_asset(name,folder.rstrip('/'),ue.Material,ue.MaterialFactoryNew())
    edit.delete_all_material_expressions(m)
    m.set_editor_property("shading_model",ue.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided",True)
    m.set_editor_property("blend_mode",ue.BlendMode.BLEND_ADDITIVE)
    return Surface(m)

# Projected on the camera-facing cross section of world-space tapered strips and grains.
p=material('M_SunSilk')
p.output('EMISSIVE_COLOR',3,'Coord Pigment','''
float r = dot(Coord,Coord);
float s = saturate(1-r);
return 40000.0*Pigment.rgb*(s*s*.42 + 1.45*exp2(-10*r) + 6.1*exp2(-98*r));
''')
p.output('OPACITY',1,'Coord','return saturate(1-dot(Coord,Coord));')
p.finish()
r=material('M_SunThread')
r.mat.set_editor_property("used_with_niagara_ribbons",True)
r.inputs['Shape']=r.node('VectorParameter',-1300,-330,parameter_name='Shape',default_value=ue.LinearColor(24,-12,0,1))
r.inputs['Fade']=r.node('ScalarParameter',-1300,-550,parameter_name='Fade',default_value=0.)
r.output('EMISSIVE_COLOR',3,'Coord Fade','''
float d = abs(Coord.y*2.-1.);
float w = 1.-smoothstep(.08,1.,Coord.x);
return 42000.0*float3(.19,.31,1.)*Fade*w*(.24*exp2(-5*d*d)+2.6*exp2(-64*d*d));
''')
r.output('OPACITY',1,'Coord','return saturate(1.-abs(Coord.y*2.-1.));')
r.output('WORLD_POSITION_OFFSET',3,'Coord Shape','''
float t = saturate(Coord.x);
float a = t*16.+Shape.z;
float2 wave = sin(float2(a*1.4,a)) * 12 + sin(float2(a*4.12,a*3.95))*6 + sin(float2(a*9.27,a*7.37))*3;
return float3(Shape.xy*t + wave*saturate(t*6),0.);
''')
r.finish()
if not assets.does_asset_exist(folder+'NS_SunThread'):
    ue.SystemLibrary.execute_console_command(ue.get_editor_subsystem(ue.UnrealEditorSubsystem).get_editor_world(),'priston.BuildSunThread')
assert isinstance(ue.load_asset(folder+'NS_SunThread'),ue.NiagaraSystem)
ue.log('SUN_THREAD_COMPLETE')
