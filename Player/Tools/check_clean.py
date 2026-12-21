#!/usr/bin/env python3
"""Tools/check_clean.py [folder of a packaged app's content]: fails if anything of the original game is in the project (or that folder).
1. no films, sounds, fonts, models or pack pictures except our own (Content/Ours);  2. whatever lies at a path of the original must be a blank stand-in (tiny);
3. every loose picture must be one of ours, by name;  4. no private paths;  5. if the original's files are on this computer, no file may be equal to one of them."""
import json,os,sys,hashlib,re
P=os.path.dirname(os.path.dirname(os.path.abspath(__file__))); pack=len(sys.argv)>1; C=os.path.abspath(sys.argv[1]) if pack else P+'/Content'
I=json.load(open(P+'/Content/Pack/Index.json')); OWN={'/Game/DG/T_Glow','/Game/DG/T_Beam'}; orig={p for k in ('tex','snd','mesh') for p in I[k]}-OWN; bad=[]; stand=0
PICS={f'Content/Slate/Cursors/MouseCursor_{n}.png' for n in ('Arrow','Hand','Choice')}|{'Art/T_Glow.png','Art/T_Beam.png','Build/Icon/RefluxPlayer.png'}
def walk(d):
    for r,ds,fs in os.walk(d):
        ds[:]=[x for x in ds if x not in ('Intermediate','Saved','Binaries','DerivedDataCache','.git') and os.path.join(r,x) not in (P+'/Build/Mac',P+'/Build/AndroidApp',P+'/Build/IOS',P+'/Private')] # the finished apps are checked on their own when they are packaged
        for f in fs: yield os.path.join(r,f)
L=(lambda x:x.lower()) if pack else (lambda x:x) # an iOS app's staged paths are all lower case
origL={L(x) for x in orig}; OWNL={L(x) for x in OWN}
for f in walk(C):
    rel=os.path.relpath(f,C); e=os.path.splitext(f)[1].lower(); base='/Game/'+rel.split('.')[0]; n=os.path.getsize(f)
    if e in ('.mp4','.mov','.webm','.bk2','.binka','.wav','.ogg','.mp3','.ttf','.otf','.ufont','.glb','.fbx','.dgt') and not L(rel).startswith(L('Ours/')): bad.append('media '+rel)
    if L(base) in origL:
        stand+=e=='.uasset'
        if n>24000: bad.append(f'not a blank stand-in ({n} bytes) {rel}')
    elif L(rel).startswith(tuple(L(x) for x in ('Bacchus/','_Fab/','DG/Num/','DG/Knight/','DG/T_'))) and L(base) not in OWNL: bad.append('unknown '+rel)
if not os.path.exists(C+'/Ours/public.json'): bad.append('Content/Ours/public.json is missing')
if not pack:
    for f in walk(P):
        rel=os.path.relpath(f,P); e=os.path.splitext(f)[1].lower()
        if e in ('.png','.jpg','.jpeg','.tga','.psd','.ico') and rel not in PICS and not re.match(r'Build/(Icon/android|Android/res)/drawable[a-z-]*/icon\.png$',rel): bad.append('unknown picture '+rel)
        if not rel.startswith('Build/') and re.search(rb'/Users/(?!Shared/)',open(f,'rb').read()) and not f.endswith('check_clean.py'): bad.append('private path in '+rel)
    FROM_US={'Art/T_Glow.png','Art/T_Beam.png'}|{f'Content/Ours/Data/UI/{n}.json' for n in ('DG_Movie','DG_Pick','DG_StaffRoll','WB_OverkillBonus')} # made by this project itself; the old project has copies
    for O in (P+'/../dgr-original/_extracted/game_files/Content',P+'/../DrunkenGoddessMac/ImportSource',P+'/../DrunkenGoddessMac/Content/Data'):
        if not os.path.isdir(O): continue
        mine={}; [mine.setdefault(os.path.getsize(f),[]).append(f) for f in walk(P) if os.path.getsize(f)>64]; h=lambda f:hashlib.sha256(open(f,'rb').read()).digest()
        for f in walk(O):
            for g in mine.get(os.path.getsize(f),()):
                if h(f)==h(g) and not (os.path.relpath(g,P) in FROM_US and 'DrunkenGoddessMac' in O): bad.append(f'same file as the original or the old project: {os.path.relpath(g,P)} = {os.path.relpath(f,O)}')
print(f'stand-ins: {stand}; problems: {len(bad)}'); [print('  ',b) for b in bad[:30]]; sys.exit(1 if bad else 0)
