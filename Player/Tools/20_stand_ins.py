"""Unreal Python: makes a blank stand-in for every picture and model of the game that our materials and the bar map name, at the same path and with the
same settings (Content/Pack/Index.json). The pack's real ones replace them when the app starts. Also builds our own T_Glow and T_Beam from Art/.
Run: Tools/stand_ins.sh"""
import unreal,json,os,re,struct,zlib
P=unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()).rstrip('/'); C=P+'/Content'; J=json.load(open(C+'/Pack/Index.json'))
A=unreal.AssetToolsHelpers.get_asset_tools(); EAL=unreal.EditorAssetLibrary; T='/tmp/reflux_blank'; os.makedirs(T,exist_ok=True)
unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.PNG 0')
need=set()
for b in ('DG/Materials','Maps'):
    for d,_,f in os.walk(C+'/'+b):
        for n in f: need|={m.decode() for m in re.findall(rb'/Game/[A-Za-z0-9_/\-]+',open(os.path.join(d,n),'rb').read())}
OWN={'/Game/DG/T_Glow','/Game/DG/T_Beam'}
def png(name,c):
    raw=(b'\0'+bytes(c)*4)*4; ch=lambda t,d:struct.pack('>I',len(d))+t+d+struct.pack('>I',zlib.crc32(t+d)); f=f'{T}/{name}.png'
    open(f,'wb').write(b'\x89PNG\r\n\x1a\n'+ch(b'IHDR',struct.pack('>2I5B',4,4,8,6,0,0,0))+ch(b'IDAT',zlib.compress(raw))+ch(b'IEND',b'')); return f
def enum(E,s,d): return getattr(E,s.split(':')[0].strip(),d)
def tex(p,s,f):
    t=unreal.AssetImportTask(); t.filename=f; t.destination_path,t.destination_name=p.rsplit('/',1); t.automated=True; t.replace_existing=True; t.save=False; t.factory=unreal.TextureFactory()
    A.import_asset_tasks([t]); x=unreal.load_asset(p); assert isinstance(x,unreal.Texture2D),p
    for k,v in (('srgb',s['srgb']),('compression_settings',enum(unreal.TextureCompressionSettings,s['comp'],unreal.TextureCompressionSettings.TC_DEFAULT)),
        ('mip_gen_settings',enum(unreal.TextureMipGenSettings,s['mips'],unreal.TextureMipGenSettings.TMGS_FROM_TEXTURE_GROUP)),('lod_group',enum(unreal.TextureGroup,s['group'],unreal.TextureGroup.TEXTUREGROUP_WORLD)),
        ('address_x',enum(unreal.TextureAddress,s['ax'],unreal.TextureAddress.TA_WRAP)),('address_y',enum(unreal.TextureAddress,s['ay'],unreal.TextureAddress.TA_WRAP)),('filter',enum(unreal.TextureFilter,s['filter'],unreal.TextureFilter.TF_DEFAULT))): x.set_editor_property(k,v)
    d=x.get_editor_property('asset_import_data'); d.scripted_add_filename('',0,''); assert EAL.save_asset(p,False),p
def cube(p): # a plain box of 1 m, made here
    d,nm=p.rsplit('/',1); x=A.create_asset(nm,d,unreal.StaticMesh,None); assert x,p
    x.add_material(None); D=x.create_static_mesh_description(); g=D.create_polygon_group(); D.set_polygon_group_material_slot_name(g,'Blank')
    D.create_cube(unreal.Vector(0,0,0),unreal.Vector(50,50,50),g); x.build_from_static_mesh_descriptions([D],False); return x
n=m=0
for p in sorted(need):
    if p in OWN: continue
    if p in J['tex']:
        s=J['tex'][p]; tex(p,s,png('normal',(128,128,255,255)) if s['comp'].startswith('TC_NORMALMAP') else png('grey',(128,128,128,255))); n+=1
    elif p in J['mesh']:
        if EAL.does_asset_exist(p): EAL.delete_asset(p)
        x=cube(p); assert EAL.save_asset(p,False),p; m+=1
for p in sorted(OWN): tex(p,J['tex'][p],f'{P}/Art/{p.rsplit("/",1)[1]}.png')
unreal.log_warning(f'STANDINS {n} pictures, {m} models, {len(OWN)} own pictures')
