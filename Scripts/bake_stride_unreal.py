"""Bake periodic two-bone strides on the crew's own proportions after relax_crew_idle_unreal.py."""
import math
import unreal

api = unreal.AnimPoseExtensions
library = unreal.EditorAssetLibrary
run_cycles_per_minute = 96
folder = '/Game/Characters/Animations/'
idle = unreal.load_asset(folder+'A_Crew_RelaxedIdle')
rest = api.get_anim_pose_at_time(idle, 0, unreal.AnimPoseEvaluationOptions())

def bone(name, world=True):
    space = unreal.AnimPoseSpaces.WORLD if world else unreal.AnimPoseSpaces.LOCAL
    return api.get_bone_pose(rest, name, space)

def point(name):
    v = bone(name).translation
    return v.x, v.y, v.z

def quat(name, world=True):
    q = bone(name,world).rotation
    return q.x,q.y,q.z,q.w

def plus(a,b): return tuple(x+y for x,y in zip(a,b))
def scale(a,s): return tuple(x*s for x in a)
def sub(a,b): return plus(a,scale(b,-1))
def dot(a,b): return sum(x*y for x,y in zip(a,b))
def length(a): return math.sqrt(dot(a,a))
def unit(a): return scale(a,1/length(a))
def inverse(q): return (-q[0],-q[1],-q[2],q[3])
def product(a,b):
    x,y,z,w=a
    i,j,k,t=b
    return (w*i+x*t+y*k-z*j,w*j-x*k+y*t+z*i,w*k+x*j-y*i+z*t,w*t-x*i-y*j-z*k)

def rotate(a,b):
    x,y,z=unit(a)
    i,j,k=unit(b)
    return unit((y*k-z*j,z*i-x*k,x*j-y*i,1+dot(unit(a),unit(b))))

def swing(angle):
    return (math.sin(angle/2),0,0,math.cos(angle/2))

def solve(side,pelvis,target,roll):
    # The knee bends forward in mesh space (+Y). Keep the original bone twist.
    upper,knee,ankle=[side+n for n in ('UpLeg','Leg','Foot')]
    a,b,c=map(point,(upper,knee,ankle))
    start=plus(a,sub(pelvis,point('Hips')))
    u,v=sub(b,a),sub(c,b)
    r,s=length(u),length(v)
    direction=unit(sub(target,start))
    d=min(length(sub(target,start)),r+s-.15)
    along=(r*r-s*s+d*d)/(2*d)
    pole=unit(sub((0,1,0),scale(direction,direction[1])))
    bend=plus(scale(direction,along),scale(pole,math.sqrt(max(0,r*r-along*along))))
    thigh=product(rotate(u,bend),quat(upper))
    shin=product(rotate(v,sub(scale(direction,d),bend)),quat(knee))
    return {upper:product(inverse(quat('Hips')),thigh),
            knee:product(inverse(thigh),shin),
            ankle:product(inverse(shin),product(swing(roll),quat(ankle)))}

def bake(run):
    src=unreal.load_asset(folder+('A_Crew_Run' if run else 'A_Crew_Walk'))
    path=folder+('A_DeckRun' if run else 'A_DeckWalk')
    clip=unreal.load_asset(path) if library.does_asset_exist(path) else library.duplicate_asset(src.get_path_name().split('.')[0],path)
    model=clip.get_editor_property('data_model_interface')
    ctrl=clip.get_editor_property('controller') or unreal.new_object(unreal.AnimDataController,outer=clip)
    ctrl.set_model(model)
    count=model.get_number_of_keys()
    # At 3.8 m/s, lengthen the airborne portion rather than speeding up
    # a jogging loop. Ground contact still covers about 72 cm per foot.
    speed,stance,lift=(380,.302,38) if run else (160,.51,12)
    period=60/run_cycles_per_minute if run else clip.get_play_length()
    travel=period*speed*stance
    hips=point('Hips')
    poses=[]
    for i in range(count):
        phase=i/(count-1)
        bob=math.cos(4*math.pi*(phase-stance/2))
        drop=(8.6+2.9*bob) if run else (5-3.5*bob)
        pelvis=plus(hips,((1.1 if run else 2)*math.sin(math.tau*phase),0,-drop))
        rotations={}
        if run:
            # Incline the torso, counter-rotate shoulders and stabilize the eyes.
            yaw=-.14*math.cos(math.tau*(phase-.02))
            twist=(0,0,math.sin(yaw/2),math.cos(yaw/2))
            def tilt(b,q):
                return product(quat(b,False),product(inverse(quat(b)),product(q,quat(b))))
            rotations['Spine']=tilt('Spine',swing(-.235+.012*bob))
            rotations['Spine2']=tilt('Spine2',twist)
            rotations['Neck']=tilt('Neck',product(inverse(twist),swing(.195)))
        for side,offset in [('Left',0),('Right',.5)]:
            t=(phase+offset)%1
            foot=point(side+'Foot')
            if t<=stance:
                y=travel*(.5-t/stance)
                z=0
                roll=0
            else:
                f=(t-stance)/(1-stance)
                # Cubic Hermite with the belt speed at both ground contacts.
                y=travel*(f*f*(3-2*f)-.5)-speed*period*(1-stance)*f*(1-f)*(1-2*f)
                z=lift*math.sin(math.pi*f)**2
                roll=-.42*math.sin(math.tau*f)*math.sin(math.pi*f)
            if run:
                # Short forefoot landing, rolling push-off and early heel recovery.
                y-=7
                if t<=stance:
                    push=max(0,(t/stance-.53)/.47)
                    roll=-.62*push**2
                    z=9*push**2
                else:
                    y-=10*math.sin(math.tau*f)*math.sin(math.pi*f)
                    z=9*(1-f)**3+lift*math.sin(math.pi*f)**2*(1+.52*math.cos(math.pi*f))
                    roll=-.62*(1-f)**2-.69*math.sin(math.tau*f)*math.sin(math.pi*f)
            target=(foot[0]*(.43 if run else .67),y,foot[2]+z)
            rotations.update(solve(side,pelvis,target,roll))
            shoulder=side+'Shoulder'
            arm=side+'Arm'
            arc=-(.56 if run else .32)*math.cos(math.tau*(t+.01))-(.09 if run else 0)
            rotations[arm]=product(inverse(quat(shoulder)),product(swing(arc),quat(arm)))
            fore=side+'ForeArm'
            rotations[fore]=product(inverse(quat(arm)),product(swing(1.11+.18*math.sin(math.tau*t) if run else .14),quat(fore)))
        poses.append((pelvis,rotations))
    ctrl.open_bracket('Bake closed contact cycles',False)
    for name in ['Hips','Spine','Spine1','Spine2','Neck','Head']+[s+n for s in ('Left','Right') for n in ('Shoulder','Arm','ForeArm','Hand','UpLeg','Leg','Foot','ToeBase')]:
        local=bone(name,False)
        pos=[unreal.Vector(p[1],-p[0],p[2]) if name=='Hips' else local.translation for p,_ in poses]
        rot=[unreal.Quat(*unit(q.get(name,quat(name,False)))) for _,q in poses]
        if not ctrl.set_bone_track_keys(name,pos,rot,[local.scale3d]*count,False):
            raise RuntimeError(name)
    ctrl.close_bracket(False)
    if run:
        unreal.log(f'DECK_RUN {count} keys, {clip.get_play_length()} seconds, rate {clip.get_play_length()/period}')
    library.save_loaded_asset(clip)
    return clip

path=folder+'BS_DeckStride'
blend=unreal.load_asset(path) if library.does_asset_exist(path) else library.duplicate_asset(folder+'BS_Crew_Locomotion',path)
samples=list(blend.get_editor_property('sample_data'))
for sample,animation in zip(samples,[idle,bake(False),bake(True)]):
    sample.set_editor_property('animation',animation)
    sample.set_editor_property('rate_scale',animation.get_play_length()*run_cycles_per_minute/60 if animation.get_name()=='A_DeckRun' else 1)
blend.set_editor_property('sample_data',samples)
blend.set_editor_property('target_weight_interpolation_speed_per_sec',10.0)
unreal.OrbitalAssetLibrary.finalize_blend_space(blend)
library.save_loaded_asset(blend)
unreal.log('DECK_STRIDE_READY')
