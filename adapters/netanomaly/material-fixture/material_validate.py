from pathlib import Path
from hashlib import sha256
import struct
import numpy as np
from PIL import Image
import json, configparser
stage=Path(__file__).resolve().parent
r=stage.parents[1]
test=r/'build/editor-test'
inputs=test/'gamedata/textures'
manifest=inputs/'terrain/terrain_brush_lab.layers.ltx'
cfg=configparser.ConfigParser(interpolation=None)
cfg.read(manifest,encoding='ascii')
assert cfg['terrain_layers']['mask_channels']=='r,g,b,a'
for i,layer in enumerate(('earth','asphalt')):
 l=cfg[f'layer_{i}']; assert float(l['tile_meters'])==1.65
 assert float(l['height_meters'])==[.016,.012][i]
 for key,sfx in [('albedo',''),('normal','_n'),('height','_h')]:
  assert l[key]==f'brush\\{layer}{sfx}.dds',str(l[key])
  assert (inputs/l[key]).is_file()
p=test/'rawdata/terrain/brush_lab.terrain'
b=p.read_bytes()
ch={}
ofs=0
while ofs<len(b):
 n,count=struct.unpack_from('<II',b,ofs); ofs+=8
 assert n not in ch
 ch[n]=b[ofs:ofs+count];ofs+=count
assert ofs==len(b)
assert ch[1]==struct.pack('<I',1) and ch[8][:8]==struct.pack('<II',1,4)
mask=np.frombuffer(ch[4],dtype=np.uint8).reshape((257,257,4))
assert np.all(mask.sum(2)==255) and np.all(mask[:,:,2:]==0)
assert len(np.unique(mask[:,:,1]))==256
assert np.count_nonzero(np.frombuffer(ch[3],dtype=np.float32))==0
assert np.count_nonzero(np.frombuffer(ch[6][8:],dtype=np.uint8))==0
def digest(p):
 return sha256(p.read_bytes()).hexdigest()
summary={'terrain_version':1,'artwork':'Independent synthetic soil/asphalt sample. No Lost Zone or GAMMA assets.', 'brush_example_sha256':digest(p),'channels':'RGBA','samples':int(mask.size//4),'mixed_samples':int(np.count_nonzero((mask[:,:,1]>0)&(mask[:,:,1]<255))),'mips':[]}
m=manifest.with_name(cfg['terrain_layers']['splat_mask'])
a=manifest.with_name(cfg['terrain_layers']['baked_albedo'])
data=m.read_bytes();base=a.read_bytes()
assert data[:4]==b'DDS ' and struct.unpack_from('<II',data,12)==(1024,1024)
w=1024;ofs=128
for i in range(11):
 count=w*w*4
 bgra=np.frombuffer(data[ofs:ofs+count],dtype=np.uint8).reshape(w,w,4)
 rgba=bgra[:,:,[2,1,0,3]]
 radiance=np.frombuffer(base[ofs:ofs+count],dtype=np.uint8).reshape(w,w,4)
 assert np.all(rgba.sum(2)==255) and np.all(rgba[:,:,2:]==0)
 assert np.all(radiance[:,:,3]==255)
 if i==0:
  assert (rgba[0,0]==[255,0,0,0]).all() and (rgba[512,512]==[0,255,0,0]).all()
  assert len(np.unique(rgba[:,:,1]))==256
  # independently evaluate bilinear splat interpolation; DDS rows run opposite to project rows
  t=np.arange(w,dtype=np.float64)*256/(w-1)
  grid=t.astype(int).clip(0,255)
  f=t-grid
  plane=mask[:,:,1].astype(float)
  horiz=plane[:,grid]*(1-f)+plane[:,grid+1]*f
  interp=(horiz[grid,:]*(1-f[:,None])+horiz[grid+1,:]*f[:,None])[::-1]
  assert np.max(np.abs(interp-rgba[:,:,1]))<.51
  summary['mask_max_error_8bit']=float(np.max(np.abs(interp-rgba[:,:,1])))
 summary['mips'].append({'size':w,'sum_min':int(rgba.sum(2).min()),'sum_max':int(rgba.sum(2).max())})
 ofs+=count;w//=2
assert ofs==len(data)==len(base)
summary['pixels_all_mips']=sum(o['size']**2 for o in summary['mips'])
assert (test/'rawdata/objects/levels/brush_lab/brush_lab_terrain.object').stat().st_size>10000
summary['splat_sha256']=digest(m)
summary['albedo_sha256']=digest(a)
summary['manifest_sha256']=digest(manifest)
summary['terrain_editor_sha256']=digest(test/'TerrainEditor.exe')
q=test/'checks/brush-view.tga';png=stage/'brush-view.png'
with Image.open(q) as native,Image.open(png) as final:
 assert native.size==final.size
 assert native.convert('RGB').tobytes()==final.convert('RGB').tobytes()
 summary['native_render_size']=list(native.size)
 summary['native_render_png_sha256']=digest(png)
 summary['native_rgb_sha256']=sha256(native.convert('RGB').tobytes()).hexdigest()
(stage/'material-verification.json').write_text(json.dumps(summary,indent=2),encoding='utf-8')
print({k:v for k,v in summary.items() if k in ['samples','mixed_samples','pixels_all_mips','mask_max_error_8bit','native_render_size','native_render_png_sha256','native_rgb_sha256']})
