"""Create materials for the navigation camera. Run with Unreal's Python commandlet."""
from pathlib import Path
from urllib.request import urlretrieve
import unreal as u

root=Path(u.Paths.project_saved_dir()).resolve()/'PlanetSources'
root.mkdir(exist_ok=True)
lib=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
edit=u.MaterialEditingLibrary
folder='/Game/Materials/Atlas'

for name in ['Mercury','Venus','Jupiter','Saturn','Uranus','Neptune','Sun']:
    if lib.does_asset_exist(folder+'/T_'+name): continue
    image='2k_'+('venus_atmosphere' if name=='Venus' else name.lower())+'.jpg'
    if not (root/image).exists():
        urlretrieve('https://www.solarsystemscope.com/textures/download/'+image,root/image)
    job=u.AssetImportTask()
    job.filename=str(root/image)
    job.destination_path=folder
    job.destination_name='T_'+name
    job.automated=True
    job.save=True
    tools.import_asset_tasks([job])
    assert lib.does_asset_exist(folder+'/T_'+name)

def material(name):
    path=folder+'/'+name
    m=u.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(name,folder,u.Material,u.MaterialFactoryNew())
    edit.delete_all_material_expressions(m)
    m.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
    return m

def node(kind,x,y,**props):
    n=edit.create_material_expression(m,kind,x,y)
    for k,v in props.items(): n.set_editor_property(k,v)
    return n

def vector(name,y):
    return node(u.MaterialExpressionVectorParameter,-600,y,parameter_name=name,default_value=u.LinearColor(1,1,1,1))

def shader(code,inputs,target,y):
    args=[]
    for key in inputs:
        arg=u.CustomInput()
        arg.set_editor_property('input_name',key)
        args.append(arg)
    n=node(u.MaterialExpressionCustom,-180,y,code=code,inputs=args,output_type=u.CustomMaterialOutputType.CMOT_FLOAT3)
    for name,src in inputs.items():
        assert edit.connect_material_expressions(src,'',n,name),name
    assert edit.connect_material_property(n,'',target)

def save():
    edit.recompile_material(m)
    lib.save_loaded_asset(m)

prop=u.MaterialProperty
m=material('M_Globe')
day=node(u.MaterialExpressionTextureSampleParameter2D,-610,-820,parameter_name='Day',texture=u.load_asset(folder+'/T_Venus'))
cloud=node(u.MaterialExpressionTextureSampleParameter2D,-610,-460,parameter_name='Clouds',texture=u.load_asset('/Game/ThirdParty/Earth16K/earth16_clouds'),sampler_type=u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
shader("""
float3 n=normalize(Normal);
float mu=dot(n,normalize(KeyDir.xyz));
float rim=pow(1-saturate(dot(n,normalize(Eye))),3.3);
float3 surface=lerp(Day.rgb*Tone.rgb,float3(.89,.93,1),saturate(Cloud.r*Params.x));
float3 sky=Air.rgb*rim*(.24+1.24*saturate(mu+.32));
float3 rock=surface*(.045+pow(saturate(mu+.075),.74)*1.85)+sky;
float3 fire=surface*(1.8+rim*.7)*float3(1.4,1.5,1.35);
return 5.5*lerp(rock,fire,Params.y);
""",dict(Day=day,Cloud=cloud,Normal=node(u.MaterialExpressionPixelNormalWS,-600,-100),
         Eye=node(u.MaterialExpressionCameraVectorWS,-600,30),KeyDir=vector('Key',160),
         Air=vector('Air',360),Tone=vector('Tone',560),Params=vector('Modes',760)),prop.MP_EMISSIVE_COLOR,-260)
save()

# UV1 carries each quad corner's offset in the camera plane. The centers
# are ordinary XYZ positions, so depth and occlusion follow the 3D scene.
m=material('M_Stardust')
m.set_editor_property('blend_mode',u.BlendMode.BLEND_ADDITIVE)
m.set_editor_property('two_sided',True)
shader("return RightAxis.xyz*Corner.x + UpAxis.xyz*Corner.y;",
       dict(Corner=node(u.MaterialExpressionTextureCoordinate,-660,-650,coordinate_index=1),
            RightAxis=vector('RightAxis',-540),UpAxis=vector('UpAxis',-320)),prop.MP_WORLD_POSITION_OFFSET,-580)
shader("""
float2 delta=UV*2-1;
float r2=dot(delta,delta);
float glow=saturate(1-r2);
return Strength.xxx*Tint.rgb*glow*glow*glow;
""",dict(UV=node(u.MaterialExpressionTextureCoordinate,-660,0),Tint=node(u.MaterialExpressionVertexColor,-660,130),
         Strength=node(u.MaterialExpressionScalarParameter,-660,350,parameter_name='Gain',default_value=6.0)),prop.MP_EMISSIVE_COLOR,0)
save()
u.log('ATLAS_ASSETS_READY')
