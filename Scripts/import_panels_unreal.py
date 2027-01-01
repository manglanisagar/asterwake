"""Import the original ship color/roughness and normal atlases into Unreal."""
from pathlib import Path
import unreal

root=Path(unreal.Paths.project_saved_dir()).resolve()
tools=unreal.AssetToolsHelpers.get_asset_tools()
lib=unreal.EditorAssetLibrary
edit=unreal.MaterialEditingLibrary
folder='/Game/Materials'
def texture(name,normal=False):
    path=folder+'/'+name
    task=unreal.AssetImportTask()
    task.filename=str(root/(name+'.png'))
    task.destination_path=folder
    task.automated=True
    task.save=True
    task.replace_existing=True
    tools.import_asset_tasks([task])
    tex=unreal.load_asset(path)
    tex.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_NORMALMAP if normal else unreal.TextureCompressionSettings.TC_DEFAULT)
    tex.set_editor_property('srgb',not normal)
    lib.save_loaded_asset(tex)
    return tex

color=texture('T_Panels')
normal=texture('T_Panels_N',True)
path=folder+'/M_Panels'
m=unreal.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset('M_Panels',folder,unreal.Material,unreal.MaterialFactoryNew())
edit.delete_all_material_expressions(m)
def node(kind,x,y,**values):
    n=edit.create_material_expression(m,kind,x,y)
    for key,value in values.items():n.set_editor_property(key,value)
    return n
tex=node(unreal.MaterialExpressionTextureSample,-740,-80,texture=color)
bump=node(unreal.MaterialExpressionTextureSample,-740,340,texture=normal,sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
prop=unreal.MaterialProperty
for name,y,target,value in [('Gain',-360,prop.MP_EMISSIVE_COLOR,0.),('Albedo',15,prop.MP_BASE_COLOR,1.)]:
    factor=node(unreal.MaterialExpressionScalarParameter,-460,y,parameter_name=name,default_value=value)
    mix=node(unreal.MaterialExpressionMultiply,-220,y)
    assert edit.connect_material_expressions(tex,'RGB',mix,'A')
    assert edit.connect_material_expressions(factor,'',mix,'B')
    assert edit.connect_material_property(mix,'',target)
metal=node(unreal.MaterialExpressionScalarParameter,-280,240,parameter_name='Alloy',default_value=.27)
assert edit.connect_material_property(metal,'',prop.MP_METALLIC)
assert edit.connect_material_property(tex,'A',prop.MP_ROUGHNESS)
assert edit.connect_material_property(bump,'RGB',prop.MP_NORMAL)
edit.recompile_material(m)
lib.save_loaded_asset(m)
unreal.log('SHIP_ATLAS_READY')
