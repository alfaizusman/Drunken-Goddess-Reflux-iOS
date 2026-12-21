#!/usr/bin/env python3
"""This project's own mouse cursors (Content/Slate/Cursors) and Android launcher icons (from Build/Icon). Nothing from the game."""
import os,glob
from PIL import Image,ImageDraw
P=os.path.dirname(os.path.dirname(os.path.abspath(__file__))); k=16
gold,light,plum=(240,190,90,255),(255,226,150,255),(40,12,44,255)
def new(): im=Image.new('RGBA',(40*k,40*k),(0,0,0,0)); return im,ImageDraw.Draw(im)
def save(im,n): im.resize((40,40),Image.LANCZOS).save(f'{P}/Content/Slate/Cursors/MouseCursor_{n}.png')
def poly(d,pts,fill,w): pts=[(x*k,y*k) for x,y in pts]; d.line(pts+pts[:2],fill=plum,width=int(w*k),joint='curve'); d.polygon(pts,fill=fill)
im,d=new(); poly(d,[(4,3),(4,30),(11,24),(16,35),(21,33),(16,22),(26,22)],gold,3.4); save(im,'Arrow')                # tip 4,3
im,d=new()                                                                                                             # pointing hand, tip 15,2.5
def bar(x,y,X,Y,g,c): d.rounded_rectangle([(x-g)*k,(y-g)*k,(X+g)*k,(Y+g)*k],radius=(3+g)*k,fill=c)
parts=[(12,3,18,24),(18,14,23,26),(23,15,28,27),(28,17,32,28),(12,20,32,35),(6,20,14,27)]
for g,c in ((1.7,plum),(0,gold)):
    for p in parts: bar(*p,g,c)
for x in (18,23,28): d.line([(x*k,18*k),(x*k,24*k)],fill=plum,width=int(.9*k))
save(im,'Hand')
im,d=new()                                                                                                             # choosing: a ring with four marks, centre 20,20
for w,c in ((6,plum),(2.8,gold)):
    r=11+w/2; d.ellipse([(20-r)*k,(20-r)*k,(20+r)*k,(20+r)*k],outline=c,width=int(w*k))
    for a,b in (((20,3),(20,12)),((20,28),(20,37)),((3,20),(12,20)),((28,20),(37,20))): d.line([(a[0]*k,a[1]*k),(b[0]*k,b[1]*k)],fill=c,width=int(w*k))
d.ellipse([18*k,18*k,22*k,22*k],fill=light); save(im,'Choice')
src=Image.open(P+'/Build/Icon/RefluxPlayer.png').convert('RGBA')
for f in glob.glob(P+'/Build/Android/res/drawable*/icon.png'):
    s={'ldpi':36,'mdpi':48,'hdpi':72,'xhdpi':96,'xxhdpi':144,'xxxhdpi':192}.get(os.path.dirname(f).split('-')[-1],48); src.resize((s,s),Image.LANCZOS).save(f)
