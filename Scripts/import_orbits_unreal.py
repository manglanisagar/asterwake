"""Build mipmapped orbital textures and a material shared with the chart table."""
from pathlib import Path
import unreal as u

lib=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
edit=u.MaterialEditingLibrary
root=Path(u.Paths.project_saved_dir()).resolve()/'PlanetSources'
folder='/Game/Materials/Orbits'
for name in ('Luna','Mars','Vesper','Orison'):
    job=u.AssetImportTask()
    job.filename=str(root/('T_'+name+'.jpg'))
    job.destination_path=folder
    job.automated=True
    job.replace_existing=True
    job.save=True
    tools.import_asset_tasks([job])
    tex=u.load_asset(folder+'/T_'+name)
    tex.set_editor_property('max_texture_size',8192)
    lib.save_loaded_asset(tex)
path=folder+'/M_Orbit'
m=u.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset('M_Orbit',folder,u.Material,u.MaterialFactoryNew())
edit.delete_all_material_expressions(m)
def node(kind,x,y,**props):
    n=edit.create_material_expression(m,kind,x,y)
    for k,v in props.items():n.set_editor_property(k,v)
    return n
def combine(kind,a,b,x,y):
    value=node(kind,x,y)
    for c,port in [(a,'A'),(b,'B')]:
        assert edit.connect_material_expressions(c,'',value,port)
    return value
surf=node(u.MaterialExpressionTextureSampleParameter2D,-760,-360,parameter_name='Surface',texture=tex)
normal=node(u.MaterialExpressionPixelNormalWS,-980,100)
light=node(u.MaterialExpressionConstant3Vector,-980,270,constant=u.LinearColor(-.55,-.48,.68,1))
dot=combine(u.MaterialExpressionDotProduct,normal,light,-740,120)
half=combine(u.MaterialExpressionAdd,dot,node(u.MaterialExpressionConstant,-740,230,r=.65),-540,110)
positive=combine(u.MaterialExpressionMax,half,node(u.MaterialExpressionConstant,-540,260,r=.08),-360,110)
gain=node(u.MaterialExpressionScalarParameter,-400,330,parameter_name='Projection',default_value=.06)
emit=combine(u.MaterialExpressionMultiply,positive,gain,-180,130)
albedo=combine(u.MaterialExpressionMultiply,emit,surf,20,80)
assert edit.connect_material_property(surf,'RGB',u.MaterialProperty.MP_BASE_COLOR)
assert edit.connect_material_property(albedo,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
assert edit.connect_material_property(node(u.MaterialExpressionConstant,10,280,r=.87),'',u.MaterialProperty.MP_ROUGHNESS)
edit.recompile_material(m)
lib.save_loaded_asset(m)
u.log('ORBIT_ASSETS_READY')
