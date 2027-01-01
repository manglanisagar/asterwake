"""Bake a repeatable brushed finish and link it to the deck's metal material."""
from pathlib import Path
import random, math, struct, zlib
import unreal

def chunk(name,data):
    return struct.pack('>I',len(data))+name+data+struct.pack('>I',zlib.crc32(name+data))

def finish(n=512):
    rng=random.Random(4231)
    rows=[]
    grain=[rng.gauss(0,6) for _ in range(n)]
    flecks={}
    for _ in range(450):
        x,y=rng.randrange(n),rng.randrange(n)
        slope=rng.uniform(-1,1)
        length=rng.randint(3,44)
        alpha=rng.uniform(-69,32)
        for i in range(length):
            flecks[(x+i)%n,(y+int(i*slope))%n]=alpha*math.sin(math.pi*i/length)
    for y in range(n):
        row=bytearray([0])
        for x in range(n):
            f=grain[y]+rng.gauss(0,8)+flecks.get((x,y),0)
            a=math.tau*x/n
            b=math.tau*y/n
            f+=6*math.sin(5*a+2*math.sin(3*b))+3*math.cos(21*b+7*math.cos(5*a))
            v=max(0,min(255,int(219+f)))
            row.extend((v,v,v,min(255,max(0,int(166+2*f)))))
        rows.append(row)
    return b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',n,n,8,6,0,0,0))+chunk(b'IDAT',zlib.compress(b''.join(rows)))+chunk(b'IEND',b'')

tools=unreal.AssetToolsHelpers.get_asset_tools()
library=unreal.EditorAssetLibrary
editing=unreal.MaterialEditingLibrary
folder='/Game/Materials/'
if not library.does_asset_exist(folder+'T_Brushed'):
    tmp=Path(unreal.Paths.project_saved_dir()).resolve()/'T_Brushed.png'
    tmp.write_bytes(finish())
    task=unreal.AssetImportTask()
    task.filename=str(tmp)
    task.destination_path=folder.rstrip('/')
    task.automated=True
    task.save=True
    tools.import_asset_tasks([task])
texture=unreal.load_asset(folder+'T_Brushed')
if not library.does_asset_exist(folder+'M_Deck'):
    m=library.duplicate_asset(folder+'M_Base',folder+'M_Deck')
    tex=editing.create_material_expression(m,unreal.MaterialExpressionTextureSample,-770,-290)
    tex.set_editor_property('texture',texture)
    for name,channel,prop,y in [('BaseColor','RGB',unreal.MaterialProperty.MP_BASE_COLOR,0),('Roughness','A',unreal.MaterialProperty.MP_ROUGHNESS,180)]:
        param=next(e for e in editing.get_material_expressions(m) if isinstance(e,(unreal.MaterialExpressionVectorParameter,unreal.MaterialExpressionScalarParameter)) and str(e.get_editor_property('parameter_name'))==name)
        product=editing.create_material_expression(m,unreal.MaterialExpressionMultiply,-190,y)
        assert editing.connect_material_expressions(param,'',product,'A')
        assert editing.connect_material_expressions(tex,channel,product,'B')
        assert editing.connect_material_property(product,'',prop)
    editing.recompile_material(m)
    library.save_loaded_asset(m)
