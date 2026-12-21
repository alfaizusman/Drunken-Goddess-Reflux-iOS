#!/usr/bin/env python3
"""Writes Tools/version.txt into the app's settings (Android version name, iOS version, Content/Ours/public.json)."""
import os,re,json
P=os.path.dirname(os.path.dirname(os.path.abspath(__file__))); V=open(P+'/Tools/version.txt').read().strip()
f=P+'/Config/DefaultEngine.ini'; s=open(f).read(); n=re.sub(r'VersionDisplayName=.*','VersionDisplayName='+V,s); n=re.sub(r'VersionInfo=.*','VersionInfo='+V,n)
if n!=s: open(f,'w').write(n)
f=P+'/Content/Ours/public.json'; j=json.load(open(f)); j['version']=V; json.dump(j,open(f,'w')); print('version',V)
