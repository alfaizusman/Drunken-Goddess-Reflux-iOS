#!/usr/bin/env python3
"""Reflux Player's own icon (nothing from the original): a gold goblet with drops falling into it, on a deep plum tile.
Writes Build/Icon/RefluxPlayer.png (1024), RefluxPlayer.icns (Mac) and Android launcher sizes."""
import os,subprocess,shutil,math
from PIL import Image,ImageDraw,ImageFilter
P=os.path.dirname(os.path.dirname(os.path.abspath(__file__))); O=P+'/Build/Icon'; os.makedirs(O,exist_ok=True)
S=1024; k=4; W=S*k
def tile():
    im=Image.new('RGBA',(W,W),(0,0,0,0)); g=Image.new('RGBA',(W,W))
    top,bot=(74,22,70),(24,8,30)
    d=ImageDraw.Draw(g)
    for y in range(W): t=y/W; d.line([(0,y),(W,y)],fill=tuple(int(top[i]*(1-t)+bot[i]*t) for i in range(3))+(255,))
    m=Image.new('L',(W,W),0); ImageDraw.Draw(m).rounded_rectangle([int(W*.06)]*2+[int(W*.94)]*2,radius=int(W*.2),fill=255)
    im.paste(g,(0,0),m); return im
im=tile(); d=ImageDraw.Draw(im); gold=(240,190,90,255); light=(255,226,150,255); cx=W//2
u=lambda v:int(v*W)
# bowl
d.chord([u(.29),u(.20),u(.71),u(.60)],0,180,fill=gold)
d.rectangle([u(.29),u(.395),u(.71),u(.40)],fill=gold)
# liquid line and shine
d.chord([u(.32),u(.36),u(.68),u(.44)],0,180,fill=(150,30,80,255))
d.arc([u(.33),u(.25),u(.67),u(.57)],110,160,fill=light,width=u(.018))
# stem and foot
d.polygon([(cx-u(.035),u(.59)),(cx+u(.035),u(.59)),(cx+u(.02),u(.73)),(cx-u(.02),u(.73))],fill=gold)
d.ellipse([cx-u(.04),u(.62),cx+u(.04),u(.67)],fill=light)
d.rounded_rectangle([u(.33),u(.73),u(.67),u(.78)],radius=u(.025),fill=gold)
# drops rising back into the cup: the "reflux"
for i,(x,y,r) in enumerate([(.5,.17,.035),(.41,.12,.024),(.59,.10,.02)]):
    X,Y,R=u(x),u(y),u(r); d.ellipse([X-R,Y-R,X+R,Y+R],fill=(230,60,120,255)); d.polygon([(X-R*.85,Y+R*.45),(X+R*.85,Y+R*.45),(X,Y+R*2.2)],fill=(230,60,120,255))
im=im.resize((S,S),Image.LANCZOS); im.save(O+'/RefluxPlayer.png')
# Mac .icns through the system's iconutil
I=O+'/RefluxPlayer.iconset'; shutil.rmtree(I,ignore_errors=True); os.makedirs(I)
for s in (16,32,128,256,512):
    im.resize((s,s),Image.LANCZOS).save(f'{I}/icon_{s}x{s}.png'); im.resize((s*2,s*2),Image.LANCZOS).save(f'{I}/icon_{s}x{s}@2x.png')
subprocess.run(['iconutil','-c','icns',I,'-o',O+'/RefluxPlayer.icns'],check=True); shutil.rmtree(I)
# Android launcher icons
for n,s in (('mdpi',48),('hdpi',72),('xhdpi',96),('xxhdpi',144),('xxxhdpi',192)):
    os.makedirs(f'{O}/android/drawable-{n}',exist_ok=True); im.resize((s,s),Image.LANCZOS).save(f'{O}/android/drawable-{n}/icon.png')
print('icon ok',os.listdir(O))
