"""Author a 4x4 ship trim sheet with color, roughness, and tangent-space relief.
Run with Pillow and NumPy before import_panels_unreal.py. Units below are texels.
"""
from pathlib import Path
import math
import numpy as np
from PIL import Image,ImageDraw,ImageFont,ImageFilter,ImageOps

out=Path(__file__).resolve().parents[1]/'Saved'
out.mkdir(exist_ok=True)
rng=np.random.default_rng(3032)
sheet=Image.new('RGBA',(2048,2048))
normals=Image.new('RGB',sheet.size)
fontdir=Path('/System/Library/Fonts/Supplemental')
metal='#27323a'
orange='#e97334'
ivory='#e4e6df'
cyan='#62e9ef'
black='#0e161f'
blue='#275670'

def text(x,y,t,size,ink,face='DIN Alternate Bold'):
    d.text((x,y),t,font=ImageFont.truetype(str(fontdir/(face+'.ttf')),size),fill=ink,anchor='lt')

def panel(x,y,u,v,fill,level,r=8,b=3):
    d.rounded_rectangle((x,y,u,v),r,fill,outline=black,width=b)
    depth.rounded_rectangle((x,y,u,v),r,level,outline=40,width=b)
    if b>1:
        d.line((x+r,y+b,u-r,y+b),fill='#92a2a8',width=1)
        d.line((x+r,v-b,u-r,v-b),fill=metal,width=2)

def bolt(x,y):
    d.ellipse((x-6,y-6,x+6,y+6),fill='#778187',outline=black,width=2)
    d.line((x-3,y+2,x+3,y-2),fill=metal,width=2)
    depth.ellipse((x-6,y-6,x+6,y+6),fill=143,outline=23,width=2)

def slots(x,y,n,w):
    for i in range(n):
        yy=y+10*i
        panel(x,yy,x+w,yy+6,black,18,2,1)
        d.line((x,yy+7,x+w,yy+7),fill='#8e9798',width=1)

def noise(n):
    data=rng.normal(128,32,(n,n)).clip(0,255).astype('uint8')
    return (np.asarray(Image.fromarray(data).resize((512,512),Image.Resampling.BICUBIC),dtype=float)-128)/32

def finish(i,rough,grain=4):
    height=np.asarray(z.filter(ImageFilter.GaussianBlur(1.3)),dtype=float)/42
    wear=noise(28)*.55+noise(10)*.7+noise(120)*.4
    hairs=noise(512)
    normalfield=height+.018*hairs+.025*wear
    base=np.asarray(c,dtype=float)
    if i<12:
        edge=np.maximum(0,height-np.asarray(z.filter(ImageFilter.GaussianBlur(6)),dtype=float)/42)
        dirt=np.minimum(0,wear-.5)*9
        albedo=base+((edge*30+dirt+hairs*grain+wear*5)[:,:,None])
        for _ in range(200):
            x,y=rng.integers(6,465,2)
            if height[y,x]<2: continue
            ln=rng.integers(4,40)
            albedo[y,x:x+ln]+=rng.uniform(-28,25)
        if i in [6,7]:
            weave=np.sin(X*1.52+np.sin(Y*1.46))*np.cos(Y*1.46)
            albedo+=weave[:,:,None]*11
            normalfield+=.15*weave
    else:
        albedo=base*(.91+.09*np.cos(Y*1.5))[:,:,None]
    dy,dx=np.gradient(normalfield)
    vec=np.stack((-dx,-dy,np.ones_like(dx)),axis=2)
    rgb=vec/np.linalg.norm(vec,axis=2)[:,:,None]
    alpha=rough+wear*19+hairs*5
    a=Image.fromarray(np.dstack((albedo,alpha)).clip(0,255).astype('uint8'))
    b=Image.fromarray(((rgb+1)*127.5).clip(0,255).astype('uint8'))
    origin=(512*(i%4),512*(i//4))
    sheet.paste(a,origin);normals.paste(b,origin)

Y,X=np.mgrid[:512,:512]
for i in range(16):
    c=Image.new('RGB',(512,512),metal if i<12 else '#06121b')
    d=ImageDraw.Draw(c)
    z=Image.new('L',c.size,110)
    depth=ImageDraw.Draw(z)
    if i in (0,1,2,3):
        # Pressed enamel service doors, lined hatch, acoustic ceiling and gunmetal bay.
        paint=[ivory,'#697579','#839099','#505e67'][i]
        panel(9,9,502,502,paint,146,24,6)
        for x in [31,481]:
            for y in [34,257,478]: bolt(x,y)
        if i==0:
            panel(58,42,453,354,'#ced4d2',117,28,3)
            panel(75,59,436,337,ivory,147,19,2)
            text(104,87,'A   /   07',32,metal)
            text(105,129,'PRESSURE   •   101.3 KPA',13,metal)
            d.rectangle((105,153,209,159),fill=orange)
            slots(322,92,4,80)
            for x in [113,351]: panel(x,302,x+47,322,metal,78,3)
            slots(80,388,7,187)
            text(320,393,'ACCESS',22,metal)
            text(320,425,'PUSH  TO  RELEASE',12,metal)
        if i==1:
            panel(43,47,468,466,'#4e595f',91,16)
            panel(50,54,461,459,'#7a8588',122,10)
            for y in range(80,450,18):
                for x in range(79,452,19):
                    if 180<x<335 and 213<y<295:continue
                    d.line((x,y,x+6,y+6),fill='#606d70',width=3)
                    depth.line((x,y,x+6,y+6),fill=101,width=3)
            panel(201,227,314,289,metal,88)
            panel(217,242,298,273,'#849194',112)
            for x in [90,399]:panel(x,19,x+33,39,orange,88,2,1)
        if i==2:
            for x in (50,321):
                panel(x,39,x+140,472,metal,81,13)
                slots(x+12,58,40,115)
            for x in (207,254):panel(x,66,x+41,446,'#a6b1b6',139)
        if i==3:
            for y in (57,349):
                for x in (54,276):
                    panel(x,y,x+177,y+98,metal,91)
                    slots(x+12,y+11,8,150)
            panel(55,181,455,315,'#384956',122)
            for x in range(80,440,19):
                panel(x,196,x+8,299,black,57,2,1)
    if i in (4,5):
        paint=orange if i==4 else '#526b6d'
        panel(10,10,502,502,paint,147,15,6)
        for x in [48,390]:
            panel(x,44,x+74,463,metal,71,14)
            panel(x+11,60,x+63,444,paint,132,6)
        panel(145,44,367,462,paint,121,23)
        text(175,90,'C9' if i==4 else 'O2',107,ivory,'DIN Condensed Bold')
        text(176,211,'SEALED   /   038',20,ivory)
        panel(174,290,334,400,ivory,124,1,1)
        for x in range(190,318,5):
            d.line((x,310,x,357),fill=black,width=int(rng.integers(1,5)))
        text(192,367,'018   44    2901',15,black)
        for x in [29,482]:
            for y in [30,256,479]:bolt(x,y)
    if i in (6,7):
        paint=('#99513a' if i==6 else '#465f78')
        for j in range(5):
            panel(4,2+j*102,508,100+j*102,paint,148,21,2)
            for x in range(20,496,11):
                for y in [15,88]:d.line((x,y+102*j,x+6,y+102*j),fill='#b5a98c')
        for x in (35,458):panel(x,12,x+19,499,metal,163,2)
    if i in (8,9):
        panel(8,8,503,503,'#293744',90,12)
        for j in range(4):
            panel(19+j*120,26,135+j*120,485,'#49535b',121,8)
            for y in range(55,460,40):
                x=33+j*120
                panel(x,y,x+86,y+31,black,67,4)
                for k in range(5):
                    panel(x+6+k*16,y+4,x+15+k*16,y+22,[metal,'#91a4a4',orange][int(rng.choice(3,p=[.67,.27,.06]))],138,1,1)
        if i==9:
            for x in range(8,509,14):
                d.line((x,8,x,502),fill='#18273c',width=7)
    if i==10:
        panel(7,7,505,505,metal,123,9)
        for x in [16,431]:
            for y in range(20,473,52):
                d.polygon([(x,y),(x+64,y+21),(x+64,y+47),(x,y+26)],fill=orange)
        panel(96,47,414,467,'#9ba6a3',109,17)
        text(137,122,'08',174,black,'DIN Condensed Bold')
        text(139,333,'LOCK  /  RELEASE',23,black)
        slots(140,382,4,227)
    if i==11:
        panel(6,6,506,506,'#bdc4c1',128,18)
        for x in (24,266):
            for y in (24,266):
                panel(x,y,x+222,y+222,'#899396',86,10)
                panel(x+7,y+7,x+215,y+215,'#c7cfcb',131,6)
                for a in (23,198):bolt(x+a,y+24)
                panel(x+77,y+170,x+147,y+184,metal,71,3)
    if i>=12:
        accent=[cyan,'#ffac5a','#93f7c4','#a5ceff'][i-12]
        for j in range(30,500,25):
            d.line((j,74,j,456),fill='#102d38')
            d.line((24,j+50,487,j+50),fill='#102d38')
        d.rectangle((18,19,494,63),fill=accent)
        text(33,30,['ORBIT   /   VECTOR','FUSION   /   CORE','MED   /   VITALS','ARRAY   /   SCAN'][i-12],23,black)
        text(401,30,'0'+str(i-11),23,black)
        if i in (12,15):
            for r in range(35,182,34):
                d.ellipse((226-r,253-r,226+r,253+r),outline=blue,width=3)
                d.arc((226-r,253-r,226+r,253+r),r,2*r,fill=accent,width=3)
            for n in range(39):
                x,y=rng.integers(85,388,2)
                d.ellipse((x,y,x+4,y+4),fill=ivory)
            d.line((89,363,219,245,356,208),fill=orange,width=3)
            for j in range(13):
                d.rectangle((429,111+j*22,470,125+j*22),fill=accent if j>3 else blue)
        else:
            for n in range(4):
                y=126+n*87
                d.line([(x,y+10*math.sin(x*.09+n)+28*math.exp(-((x%102-55)/6)**2)) for x in range(36,353)],fill=accent,width=3)
                text(385,y-17,str(78+5*n),39,ivory)
        text(26,467,'LINK    01   /   NOMINAL',18,ivory)
        text(384,467,'SYNC',18,accent)
    finish(i,194 if i in [6,7] else 121 if i<12 else 61)
sheet.save(out/'T_Panels.png')
normals.save(out/'T_Panels_N.png')
