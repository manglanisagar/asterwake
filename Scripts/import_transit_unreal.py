"""Build the unlit bridge projection and transit materials with Unreal Python."""
import unreal as u

folder='/Game/Materials/Transit'
lib=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
edit=u.MaterialEditingLibrary
prop=u.MaterialProperty

def material(name, passes, blend=u.BlendMode.BLEND_ADDITIVE):
    path=folder+'/'+name
    m=u.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(name,folder,u.Material,u.MaterialFactoryNew())
    edit.delete_all_material_expressions(m)
    m.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property('blend_mode',blend)
    m.set_editor_property('two_sided',True)
    sources={}
    for index,(target,args,code) in enumerate(passes):
        inputs=[]
        for key in args:
            custom=u.CustomInput()
            custom.set_editor_property('input_name',key)
            inputs.append(custom)
            if key in sources: continue
            coord=key in ('UV','Seed','Axis')
            kind=u.MaterialExpressionTextureCoordinate if coord else dict(
                Eye=u.MaterialExpressionCameraVectorWS,
                Tint=u.MaterialExpressionVertexColor,
                Drive=u.MaterialExpressionVectorParameter)[key]
            src=edit.create_material_expression(m,kind,-650,180*len(sources))
            if coord: src.set_editor_property('coordinate_index',('UV','Seed','Axis').index(key))
            if key=='Drive': src.set_editor_property('parameter_name','Drive')
            sources[key]=src
        n=edit.create_material_expression(m,u.MaterialExpressionCustom,-180,index*600)
        n.set_editor_property('inputs',inputs)
        n.set_editor_property('code',code)
        output=u.CustomMaterialOutputType
        n.set_editor_property('output_type',output.CMOT_FLOAT1 if target==prop.MP_OPACITY else output.CMOT_FLOAT3)
        for key in args:
            assert edit.connect_material_expressions(sources[key],'',n,key)
        assert edit.connect_material_property(n,'',target)
    edit.recompile_material(m)
    lib.save_loaded_asset(m)

# Drive.x is integrated travel, not time times the instantaneous speed.
# The vertices wrap independently of the camera, after the whole streak
# has passed the eye. Short trips have small particles and no long ribbons.
material('M_TransitDust',[
    (prop.MP_WORLD_POSITION_OFFSET,['UV','Seed','Axis','Drive'],"""
float depth=frac(Seed.x-Drive.x);
float speed=Drive.y;
float stretch=(.0009+.108*speed*speed*Drive.z)*(.26+.74*Seed.y);
float width=(.00019+.00116*depth)*(.46+Seed.y);
float x=depth-Seed.x-.14+UV.x*stretch;
return 100000.*float3(x,Axis.xy*width*(2.*UV.y-1.));
"""),
    (prop.MP_EMISSIVE_COLOR,['UV','Seed','Drive','Tint'],"""
float d=frac(Seed.x-Drive.x);
float fade=smoothstep(.07,.17,d)*(1.-smoothstep(.65,1.,d));
float w=abs(2.*UV.y-1.);
float crossSection=exp2(-12.*w*w)+.13*saturate(1.-w);
float tail=smoothstep(0.,.10,UV.x)*(1.-smoothstep(.1,1.,UV.x));
return Tint.rgb*((14.+22.*(1.-Drive.z))*Drive.y*fade*crossSection*tail);
""")])

# A translucent field at infinity. Sample periodic noise on a cylinder so
# the line where the polar angle wraps is continuous at every octave.
material('M_Slipstream',[(prop.MP_EMISSIVE_COLOR,['Eye','Drive'],"""
float3 ray=-normalize(Eye);
float2 q=ray.yz/max(ray.x,.12);
float r=max(length(q),.0001);
float a=atan2(q.y,q.x)/6.2831853+.5;
float lane=Drive.x;
float travel=log(r+.018)-lane*1.22;
float sum=0.,weight=.55;
float2 p=float2(8.*a+.22*sin(2.6*travel+q.y),1.24*travel);
float period=8.;
[unroll] for (int i=0;i<6;i++) {
    float2 b=floor(p),f=frac(p);
    f=f*f*(3.-2.*f);
    float2 col=frac(float2(b.x,b.x+1.)/period)*period;
    float4 h=col.xyxy+47.*float4(b.y,b.y,b.y+1.,b.y+1.);
    h=frac(h*.1031);
    h*=h+33.33;
    h=frac((h+h)*h);
    sum+=weight*lerp(lerp(h.x,h.y,f.x),lerp(h.z,h.w,f.x),f.y);
    period*=2.;
    p=p*float2(2.,1.33)+float2(1.37,.93);
    weight*=.55;
}
float filaments=pow(saturate(sum-.14),4.);
float halo=exp2(-5.*r);
float3 blue=lerp(float3(.08,.48,1.),float3(.46,.17,.98),saturate(.5+.52*sin(12.566*a+.37*lane)));
float3 dust=blue*filaments*(.4+4.*halo);
float3 light=float3(.20,.59,1.)*(.1*halo+3.*exp2(-87.*r));
float arc=exp2(-44.*abs(r-.058))*(.2+sum)*.41;
return (dust+light+blue*arc)*Drive.y*Drive.y*Drive.z;
""")])
# Darken light from the bridge windows only where the virtual disk is
# projected. Fade the perimeter into the air around the table.
material('M_Projection',[(prop.MP_OPACITY,['UV'],"""
float r=length(UV*2.-1.);
return .92*(1.-smoothstep(.54,1.,r));
"""),(prop.MP_EMISSIVE_COLOR,['UV'],"""
float2 xy=UV*2.-1.;
float r=length(xy);
float grid=abs(frac(r*18.)-.5);
float a=atan2(xy.x,xy.y)*3.8197186;
float spokes=smoothstep(.46,.50,abs(frac(a)-.5))*smoothstep(.1,.7,r);
float halo=exp2(-75.*abs(.87-r));
return float3(.008,.044,.085)+float3(.04,.52,.84)*(.09*spokes+.064*smoothstep(.45,.5,grid)+halo);
""")],u.BlendMode.BLEND_TRANSLUCENT)
u.log('TRANSIT_MATERIALS_READY')
