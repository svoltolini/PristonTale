"""High Tempest. Original procedural cloud shader and soft ground penumbra."""
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
import unreal as ue
from weather_art import edit,assets,Surface
folder='/Game/Characters/Players/SunBell'
name='M_TempestCloud'
m=assets.load_asset(folder+'/'+name) if assets.does_asset_exist(folder+'/'+name) else ue.AssetToolsHelpers.get_asset_tools().create_asset(name,folder,ue.Material,ue.MaterialFactoryNew())
edit.delete_all_material_expressions(m)
m.set_editor_property('shading_model',ue.MaterialShadingModel.MSM_UNLIT)
m.set_editor_property('two_sided',True)
m.set_editor_property('blend_mode',ue.BlendMode.BLEND_TRANSLUCENT)
p=Surface(m)
# Approximately spherical billows. Each travels through a different portion
# of a continuous turbulent field. Shared math folds across shader outputs.
shape="""
float2 q=Coord.xy;
float r2=dot(q,q);
float seed=Pigment.b;
float2 x=q*2.75+seed*float2(39.54,16.17)+float2(.25,-.37)*Seconds;
float haze=0.;
float k=.56;
[unroll] for (int i=0;i<4;++i) {
    float2 a=floor(x), b=frac(x); b=b*b*(3.-2.*b);
    float4 h=dot(a,float2(113.,57.))+float4(0.,113.,57.,170.);
    h=frac(h*.1031); h*=h+33.33; h=frac(h*(h+h));
    float2 pair=lerp(h.xz,h.yw,b.x);
    haze+=k*lerp(pair.x,pair.y,b.y);
    x=mul(float2x2(1.69,1.37,-1.37,1.69),x)+float2(.27,.19)*Seconds;
    k*=.505;
}
float fill=.75-r2+(haze-.5)*.7;
float light=Pigment.g;
"""
p.output('EMISSIVE_COLOR',3,'Coord Pigment Seconds',"""
if(Pigment.b<.005)return float3(9,14,42);
"""+shape+"""
float edge=saturate(1.-1.66*fill);
float scatter=saturate(.54+.46*q.y+.28*(haze-.5));
float lint=pow(saturate(.55*edge+.68*scatter),3.);
float3 graphite=float3(30,37,86)+float3(104,135,234)*(haze*.6+lint*2.1);
float3 backlight=float3(113,136,229)*lint;
float3 sheet=lerp(float3(370,190,1820),float3(1480,2260,6730),saturate(haze+edge-.36));
return graphite+backlight+sheet*light*(.16+1.2*lint+.41*haze);
""")
p.output('OPACITY',1,'Coord Pigment Seconds',"""
if(Pigment.b<.005)return Pigment.r*(1.-smoothstep(.34,1.,dot(Coord.xy,Coord.xy)));
"""+shape+"""
return Pigment.r*smoothstep(-.08,.33,fill)*(1.-smoothstep(.71,1.,r2));
""")
p.finish()
ue.log('TEMPEST_CLOUD_SAVED')
