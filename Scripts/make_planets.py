"""Bake planetary albedo maps. Run with NumPy and Pillow, then import_orbits_unreal.py.
Source maps from Solar System Scope / INOVE under CC BY 4.0, see Docs/ASSET_CREDITS.md.
"""
from pathlib import Path
import shutil
import urllib.request
import numpy as np
from PIL import Image

root=Path(__file__).resolve().parents[1]/'Saved'/'PlanetSources'
root.mkdir(parents=True,exist_ok=True)

def source(name):
    path=root/(name+'.jpg')
    if not path.exists():
        urllib.request.urlretrieve('https://www.solarsystemscope.com/textures/download/8k_'+name+'.jpg',path)
    return path

shutil.copyfile(source('moon'),root/'T_Luna.jpg')
shutil.copyfile(source('mars'),root/'T_Mars.jpg')
# Reproject radar relief and Jovian weather as fictional continents and storm belts.
# Process in latitude strips so the largest intermediate fields stay off the heap.
w,h=8192,4096
rng=np.random.default_rng(7124)
for name,base in [('Vesper','venus_surface'),('Orison','jupiter')]:
    gas=name=='Orison'
    raw=np.asarray(Image.open(source(base)).convert('L'))
    atlas=Image.new('RGB',(w,h))
    stops=[(29,17,53),(69,46,103),(152,76,93),(233,131,83),(241,197,137),(244,237,228)] if gas else [
        (6,18,45),(6,49,82),(15,97,124),(43,184,165),(218,212,158),(57,124,86),(53,72,61),(170,150,123),(243,248,249)]
    levels=[0,.29,.48,.63,.76,1] if gas else [0,.26,.39,.455,.47,.49,.59,.69,.8]
    fields=[rng.standard_normal((n+1,n*2),dtype='f') for n in [3,6,12,24,48,96,192,384,768,1536,3072]]
    for i in range(0,h,128):
        v,u=np.mgrid[i:i+128,0:w].astype('f')
        v/=h
        u/=w
        def layer(grid):
            n=len(grid)-1
            x,y=u*(2*n),v*n
            a,b=x.astype('i'),y.astype('i')
            p,q=x-a,y-b
            p*=p*(3-2*p)
            q*=q*(3-2*q)
            c=(a+1)%(n*2)
            return ((1-q)*((1-p)*grid[b,a]+p*grid[b,c])+q*((1-p)*grid[b+1,a]+p*grid[b+1,c])).astype('f')
        f=sum(layer(g)*(.64**k) for k,g in enumerate(fields))
        belt=np.cos((v-.5)*np.pi)
        def sample(a,b):
            x,y=(a%1)*raw.shape[1],b.clip(0,.9999)*raw.shape[0]
            j,k=x.astype('i'),y.astype('i')
            p,q=x-j,y-k
            j%=raw.shape[1]
            l=(j+1)%raw.shape[1]
            m=(k+1).clip(max=raw.shape[0]-1)
            return ((1-q)*((1-p)*raw[k,j]+p*raw[k,l])+q*((1-p)*raw[m,j]+p*raw[m,l]))/255
        if gas:
            y=v+.008*belt*f
            t=sample(u+.15*np.sin(19*v)+.01*f,y)*.97-.06+.036*f
            t+=.085*np.sin(y*148+np.sin(370*y))+.033*np.sin(720*y+f)
        else:
            r=sample(1-u+.032*f,v+.051*f*belt)
            t=.13+.12*f+.49*r+.63*np.clip(1-belt*2,0,1)
        pixels=np.stack([np.interp(t,levels,c) for c in zip(*stops)],axis=2)
        relief=(1+np.gradient(t,axis=1)*(.4 if gas else 1.2)).clip(.62,1.35)
        atlas.paste(Image.fromarray((pixels*relief[:,:,None]).clip(0,255).astype('uint8')),(0,i))
    atlas.save(root/('T_'+name+'.jpg'),quality=94,subsampling=0)
