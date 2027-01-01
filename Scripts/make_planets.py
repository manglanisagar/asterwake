"""Build seamless 2:1 surface maps for the four additional orbits. Requires NumPy."""
from pathlib import Path
import struct
import zlib
import numpy as np

out=Path(__file__).resolve().parents[1]/'Content/RuntimeData'
h,w=1024,2048
y,x=np.mgrid[:h,:w].astype('f')
lat=(y/h-.5)*np.pi
rng=np.random.default_rng(2247)

def noise(n):
    # Cubic interpolation on a periodic longitude grid.
    p=x*n/h
    q=y*n/h
    i,j=p.astype('i'),q.astype('i')
    a,b=p-i,q-j
    a,b=a*a*(3-2*a),b*b*(3-2*b)
    grid=rng.normal(size=(n+1,n*2)).astype('f')
    k=(i+1)%(2*n)
    return ((1-b)*((1-a)*grid[j,i]+a*grid[j,k])+b*((1-a)*grid[j+1,i]+a*grid[j+1,k])).astype('f')

def craters(count):
    bumps=np.zeros((h,w),'f')
    for _ in range(count):
        u,v=rng.integers(w),rng.integers(h)
        radius=min(80,2*rng.pareto(1.45)+2)
        stretch=1/max(.23,np.cos(lat[v,0]))
        a,b=int(radius*stretch*1.6),int(radius*1.6)
        j,i=np.ogrid[max(0,v-b):min(h,v+b+1),u-a:u+a+1]
        r=np.hypot((i-u)/stretch,j-v)/radius
        bumps[j,i%w]+=(np.exp(-((r-.93)*7)**2)*.46-np.clip(1-r*r,0,1))*min(1,radius*.08)
    return bumps

def chunk(name,data):
    return struct.pack('>I',len(data))+name+data+struct.pack('>I',zlib.crc32(name+data))

def save(name,colors,t,terrain):
    shade=np.clip(.94+np.gradient(terrain,axis=0)*1.6+np.gradient(terrain,axis=1)*2.7,.42,1.44)
    pix=np.stack([np.interp(t,np.linspace(0,1,len(c)),c)*shade for c in zip(*colors)],axis=2)
    pix=np.clip(pix,0,255).astype('uint8')
    rows=b''.join(b'\0'+r.tobytes() for r in pix)
    data=b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',w,h,8,2,0,0,0))+chunk(b'IDAT',zlib.compress(rows))+chunk(b'IEND',b'')
    (out/(name+'.png')).write_bytes(data)

for name,colors in [
 ('Luna',[(34,32,39),(76,77,85),(150,148,146),(219,211,192)]),
 ('Mars',[(56,23,23),(113,46,27),(204,95,50),(242,169,102),(246,228,203)]),
 ('Vesper',[(5,24,55),(12,86,114),(92,195,168),(213,206,150),(49,98,75),(240,250,240)]),
 ('Orison',[(43,23,69),(124,70,133),(238,142,107),(253,215,159),(246,245,246)])]:
    f=sum(noise(2**i)*.69**(i-2) for i in range(2,11))
    if name=='Orison':
        bands=lat*36+f*.84
        t=.49+.24*np.sin(bands)+.12*np.sin(bands*3)+.11*f
        save(name,colors,t,t*.13)
    else:
        c=craters(10800 if name=='Luna' else 2600) if name!='Vesper' else 0
        t=.49+f*.14+c*.22
        if name=='Mars': t+=np.clip((abs(lat)-1.31)*3.5,0,.62)
        if name=='Vesper': t+=np.clip((abs(lat)-1.02)*1.4,0,.7)
        save(name,colors,t,c+f*.23)
