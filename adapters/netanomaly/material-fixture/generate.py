#!/usr/bin/env python3
"""Original periodic terrain material demo. No input assets, no network.
Run: python -B generate.py. Needs numpy and Pillow. Sheets use display lighting
only. DDS textures contain unlit sRGB albedo, or linear RGB data, as indicated.
"""
from pathlib import Path
import hashlib
import json
import math
import struct
import numpy as np
from PIL import Image, ImageDraw

ROOT = Path(__file__).absolute().parent
assert ROOT.name == "material-fixture" and ROOT.parent.name == "sdk-work"
assert ROOT.resolve() == ROOT
SIZE = 1024
METRES = 1.65
PIXMM = METRES*1000/SIZE
MIP_COUNT = SIZE.bit_length()
TEXTURES = ROOT/"textures"/"brush"
PREVIEW = ROOT/"previews"
for directory in (ROOT/"textures", TEXTURES, PREVIEW):
    assert directory.resolve().is_relative_to(ROOT) and not directory.is_symlink()
    directory.mkdir(exist_ok=True)

def u8(a):
    return np.uint8(np.rint(np.clip(a,0,1)*255))

def smooth(a,b,s):
    t = np.clip((s-a)/(b-a),0,1)
    return t*t*(3-2*t)

def blend(im,c,amount):
    f = amount[...,None]
    return im*(1-f) + np.asarray(c,np.float32)*f

def wrap_fields(rng):
    # Radial band-limited periodic noise, not a square-grid texture or
    # edge-blending trick. FFT makes both axes periodic at every scale.
    white=rng.standard_normal((SIZE,SIZE),dtype=np.float32)
    spectrum=np.fft.rfft2(white)
    fy=np.fft.fftfreq(SIZE)*SIZE
    fx=np.fft.rfftfreq(SIZE)*SIZE
    radius2=(fy[:,None]**2+fx[None,:]**2).astype(np.float32)
    fields=[]
    for n in (4,8,16,32,64,128,256,512):
        f=radius2/((n*.435)**2)
        band=f*np.exp(-f*.65)
        a=np.fft.irfft2(spectrum*band,s=(SIZE,SIZE),axes=(0,1))
        a-=a.mean()
        a/=max(a.std(),.000001)
        fields.append(a)
    return fields+[rng.standard_normal((SIZE,SIZE),dtype=np.float32)]

def grain(rng, im, height, density, micro, n, low, high, palette, strength, aggregate=False):
    """Emboss and colour shallow, irregular, partly buried grains on the torus."""
    xy = rng.random((n,2))*SIZE
    angles = rng.random((n,3))*math.tau
    coeff = rng.random((n,6))
    for k, (cx,cy) in enumerate(xy):
        ix = int(cx)%SIZE
        iy = int(cy)%SIZE
        if coeff[k,0] > density[iy,ix]:
            continue
        r = low + (high-low)*coeff[k,1]**(4.0 if aggregate else 3.2)
        r2 = r*(.53+.47*coeff[k,2])
        angle, facet_a, facet_b = angles[k]
        bound = 1+math.ceil(1.24*r)
        xs = np.arange(ix-bound,ix+bound+1)
        ys = np.arange(iy-bound,iy+bound+1)
        x = (xs+.5-cx)[None,:]
        y = (ys+.5-cy)[:,None]
        s,c = math.sin(angle),math.cos(angle)
        xu = (x*c+y*s)/r
        yv = (y*c-x*s)/r2
        t = np.arctan2(yv,xu)
        # A rounded, angular footprint, not circular spheres.
        shape = 1 + .103*np.cos(5*t+facet_a) + .075*np.sin(3*t+facet_b) + .04*np.cos(7*t+facet_b)
        dist = np.sqrt(xu*xu+yv*yv)/shape
        patch = np.ix_(ys%SIZE,xs%SIZE)
        edge = 1-smooth(.70,1.08,dist)
        dome = np.clip(1-dist*dist,0,1)**.71
        relief = strength*(.25+.75*coeff[k,3])*(r**.64)
        h = relief*dome + edge*np.clip(micro[patch],-2,2)*.10
        height[patch] += h
        # Minerals vary through the deposit; geometry contributes shading later.
        tint = palette[min(int(coeff[k,4]*len(palette)),len(palette)-1)]
        color = tint*(.78+.46*coeff[k,5]) + .022*micro[patch][...,None]
        amount = edge*(.34+.48*coeff[k,3])
        im[patch] = blend(im[patch],color,amount.astype(np.float32))

def fissure(depth, xys, width, mm, detail, start_fade=True, tail_fade=True):
    """Tapered weathering crack with a lightly broken shoulder; no polygon grid."""
    edges = np.array(xys,dtype=np.float64)*SIZE
    out = depth
    seg_n = len(edges)-1
    for i, (a,b) in enumerate(zip(edges[:-1], edges[1:])):
        margin = math.ceil(width*2.7)+2
        xs = np.arange(math.floor(min(a[0],b[0]))-margin,math.ceil(max(a[0],b[0]))+margin+1)
        ys = np.arange(math.floor(min(a[1],b[1]))-margin,math.ceil(max(a[1],b[1]))+margin+1)
        x,y = (xs+.5-a[0])[None,:], (ys+.5-a[1])[:,None]
        d = b-a
        u = np.clip((d[0]*x + d[1]*y)/np.dot(d,d),0,1)
        q = (i+u)/seg_n
        f = np.ones_like(u)
        if start_fade: f *= smooth(0,.18,q)
        if tail_fade: f *= 1-smooth(.72,1,q)
        dst = np.sqrt((x-u*d[0])**2+(y-u*d[1])**2)
        p = np.ix_(ys%SIZE,xs%SIZE)
        radius = width*(.33+.67*f)*np.clip(1+detail[p]*.21,.49,1.68)
        core = 1-smooth(radius*.33,radius*1.22,dst)
        shoulder = 1-smooth(radius*.21,radius*2.06,dst)
        out[p] = np.maximum(out[p], mm*f*(.76*core+.24*shoulder))

def earth(seed):
    rng = np.random.default_rng(seed)
    n4,n8,n16,n32,n64,n128,n256,n512,n1k = wrap_fields(rng)
    moist = smooth(-1.2,1.35,n4*.35+n8*.53+n16*.71+n32*.22)
    packed = smooth(-.95,1.15,n16*.40+n32*.72+n64*.35)
    ground = np.empty((SIZE,SIZE,3),np.float32)
    ground[...] = [.368,.294,.209]
    ground = blend(ground,[.240,.199,.151],moist*.83)
    ground = blend(ground,[.422,.358,.272],(1-moist)*packed*.28)
    ground += (.017*n32+.011*n64+.018*n128+.019*n256+.010*n512+.005*n1k)[...,None]
    height = .76*n16 + .57*n32 + .38*n64 + .40*n128 + .21*n256 + .16*n512 + .085*n1k
    # Subdued sandy crumbs in the tighter pores between embedded rocks.
    palette = np.float32([[.40,.33,.23],[.45,.38,.28],[.29,.27,.25],[.38,.36,.29],[.46,.42,.33],[.27,.23,.19]])
    grain(rng,ground,height,.68-.37*moist+.13*packed,n512,11300,.66,3.8,palette,.47)
    grain(rng,ground,height,.55-.36*moist+.21*packed,n256,405,1.6,13,palette,.97)
    return np.clip(ground,.07,.63),height

def asphalt(seed):
    rng = np.random.default_rng(seed)
    n4,n8,n16,n32,n64,n128,n256,n512,n1k = wrap_fields(rng)
    worn = smooth(-1.38,1.22,n4*.30+n8*.53+n16*.79+n32*.37)
    fines = smooth(-.86,1.3,n64*.42+n128*.59+n256*.62)
    tar = np.empty((SIZE,SIZE,3),np.float32)
    tar[...] = [.195,.190,.182]
    tar = blend(tar,[.319,.311,.291],(.21+.60*worn)*(.78+.18*fines))
    tar += (.005*n16 + .014*n64 + .011*n128 + .018*n256 + .017*n512 + .009*n1k)[...,None]
    height = .40*n16 + .37*n32 + .28*n64 + .28*n128 + .31*n256 + .19*n512 + .13*n1k
    palette=np.float32([[.377,.369,.341],[.33,.342,.349],[.48,.453,.399],[.278,.273,.254],
                        [.33,.315,.292],[.414,.419,.415],[.330,.287,.265],[.276,.292,.293]])
    grain(rng,tar,height,.41+.50*worn,n512,28500,.69,4.35,palette,.52,True)
    grain(rng,tar,height,.52+.35*worn,n128,940,1.75,7.5,palette,.69,True)
    cracks = np.zeros_like(height)
    fissure(cracks,[(-.06,.37),(-.012,.388),(.019,.378),(.050,.400),(.084,.410),(.112,.441),
                    (.142,.447),(.176,.478),(.198,.482),(.212,.518),(.247,.527),(.267,.551)],1.5,2.2,n512)
    fissure(cracks,[(.112,.442),(.122,.408),(.151,.386),(.163,.358),(.196,.341),(.209,.321)],.96,1.25,n512,False)
    fissure(cracks,[(.612,.735),(.625,.710),(.640,.712),(.652,.676),(.685,.672),(.696,.651)],.82,1.2,n512)
    height -= cracks
    tar=blend(tar,[.143,.136,.119],smooth(.32,2.44,cracks)*.49)
    return np.clip(tar,.08,.64),height

def to_linear(s):
    return np.where(s<=.04045, s/12.92, ((s+.055)/1.055)**2.4)

def to_srgb(s):
    s=np.maximum(s,0)
    return np.where(s<=.0031308, 12.92*s, 1.055*s**(1/2.4)-.055)

def down(a):
    return (a[::2,::2]+a[1::2,::2]+a[::2,1::2]+a[1::2,1::2])*.25

def normal_mm(height, pixelscale):
    # Internal image coordinates: +U right and +V down; previews use this basis.
    du = (np.roll(height,-1,1)-np.roll(height,1,1))/(2*pixelscale)
    dv = (np.roll(height,-1,0)-np.roll(height,1,0))/(2*pixelscale)
    n = np.stack((-du,-dv,np.ones_like(du)),2)
    return n / np.sqrt(np.square(n).sum(2,keepdims=True))

def dds(path, levels):
    flags=0x1|0x2|0x4|0x8|0x1000|0x20000
    pf=(32,0x41,0,32,0xff0000,0xff00,0xff,0xff000000)
    head=b"DDS "+struct.pack("<31I",124,flags,SIZE,SIZE,4*SIZE,0,MIP_COUNT,*([0]*11),*pf,0x401008,0,0,0,0)
    assert path.resolve().is_relative_to(ROOT) and not path.is_symlink()
    with path.open("wb") as f:
        f.write(head)
        count=0
        for i,rgb in enumerate(levels):
            size=SIZE>>i
            assert rgb.shape==(size,size,3) and rgb.dtype == np.uint8
            argb=np.empty((size,size,4),np.uint8)
            argb[...,:3]=rgb[...,::-1]
            argb[...,3]=255
            f.write(argb.tobytes())
            count+=1
        assert count==MIP_COUNT

def mips(data,mode,offset,scale):
    for i in range(MIP_COUNT):
        if mode=="color": v=to_srgb(data)
        elif mode=="normal": v=(normal_mm(data,PIXMM*(2**i))+1)*.5
        else: v=np.repeat(((data-offset)/scale)[...,None],3,2)
        rgb = u8(v)
        if mode == "normal":
            # Invert the encoded green axis for the engine's y-up tangent basis.
            rgb[...,1] = 255-rgb[...,1]
        yield rgb
        if i+1<MIP_COUNT: data=down(data)

def validate(path,reference,kind):
    blob=path.read_bytes()
    components=struct.unpack_from("<31I",blob,4)
    assert blob[:4]==b"DDS " and components[:7]==(124,0x2100f,SIZE,SIZE,4*SIZE,0,MIP_COUNT)
    assert components[18:26]==(32,0x41,0,32,0xff0000,0xff00,0xff,0xff000000)
    assert len(blob)==128+4*sum((SIZE>>i)**2 for i in range(MIP_COUNT))
    rgba=np.asarray(Image.open(path).convert("RGBA"))
    im=rgba[:,:,:3]
    assert np.all(rgba[:,:,3]==255) and np.array_equal(im,reference)
    if kind=="normal":
        decoded=im.astype(np.float32)/127.5-1
        assert np.min(decoded[:,:,2]) > .25 # steeper edges allowed on embedded grains
        assert np.max(np.abs(np.linalg.norm(decoded,axis=-1)-1)) < .007
    if kind=="height":
        assert np.array_equal(im[:,:,0],im[:,:,1]) and np.array_equal(im[:,:,1],im[:,:,2])
    a=im.astype(np.float32)
    ratios=[]
    for axis in (0,1):
        diff=np.abs(np.roll(a,-1,axis)-a)
        seam=np.take(diff,-1,axis=axis).mean()
        ratio=float(seam/max(diff.mean(),1e-10))
        ratios.append(round(ratio,4))
    # Boundary differences should have the same scale as internal texel changes.
    assert all(.62<x<1.38 for x in ratios),(path.name,ratios)
    return {"bytes":len(blob),"sha256":hashlib.sha256(blob).hexdigest(),
            "format":"A8R8G8B8","mip_levels":MIP_COUNT,"seam_to_internal_mean_diff_xy":ratios[::-1]}

def preview(lin,n,h,name):
    light=np.array([-.57,-.44,.69],dtype=np.float32)
    light/=np.linalg.norm(light)
    ndl=np.clip((n*light).sum(2),0,1)
    occ=np.zeros_like(h)
    for dx,dy,radius in [(3,0,4),(0,3,4),(-3,0,4),(0,-3,4),(6,6,9),(-6,6,9),(6,-6,9),(-6,-6,9)]:
        occ+=np.maximum(np.roll(h,(dy,dx),(0,1))-h-PIXMM*.075*radius,0)/(PIXMM*radius)
    diffuse = .64 + .66*ndl -.36*np.minimum(occ,1)
    half=(light+np.array((0,0,1),np.float32))* .5
    half/=np.linalg.norm(half)
    spec=np.clip((n*half).sum(2),0,1)**(25 if name=="earth" else 16)
    rgb=u8(to_srgb(lin*diffuse[...,None]+spec[...,None]*(.012 if name=="earth" else .007)))
    return Image.fromarray(rgb)

report={"purpose":"Original neutral procedural QA materials only. Not Lost Zone content.","size":SIZE,
        "suggested_repeat_metres":METRES,"normal_convention":"+U right, +Y image up, +Z outward (OpenGL)",
        "note":"Load brush/earth and brush/asphalt in Terrain Editor. Companion _n and _h DDS are assets only; assigning colour by itself does not enable bump/parallax.",
        "materials": {}}
sheets=[]
for name,seed,generator in [("earth",8749,earth),("asphalt",28568,asphalt)]:
    albedo,height=generator(seed)
    lin=to_linear(albedo)
    n=normal_mm(height,PIXMM)
    origin=math.floor(float(height.min())-0.01)
    span=math.ceil(float(height.max())+0.01)-origin
    records={}
    for mode,suffix,data in [("color","",lin),("normal","_n",height),("height","_h",height)]:
        p=TEXTURES/(name+suffix+".dds")
        ref=next(mips(data,mode,origin,span))
        dds(p,mips(data,mode,origin,span))
        records[str(p.relative_to(ROOT)).replace("\\","/")]=validate(p,ref,mode)
    report["materials"][name]={"seed":seed,"height_offset_mm":origin,
                                "height_scale_mm":span,"files":records}
    img=preview(lin,n,height,name)
    sheets.append((name,img,Image.fromarray(u8(albedo))))
    print(f"{name}: 3 DDS files, {MIP_COUNT} mip levels each, height mm {float(height.min()):.3f}..{float(height.max()):.3f}",flush=True)

p=ROOT/"material-manifest.json"
assert not p.is_symlink()
p.write_text(json.dumps(report,indent=2)+"\n",encoding="utf-8")
panel=Image.new("RGB",(1280,800),(19,22,22))
draw=ImageDraw.Draw(panel)
size_big=432
for i,(name,shaded,albedo) in enumerate(sheets):
    x=20+i*630
    draw.text((x,15),"DAMP COMPACTED SOIL" if i==0 else "WORN ASPHALT",fill=(235,235,227),font_size=25)
    panel.paste(shaded.resize((size_big,size_big),Image.Resampling.LANCZOS),(x,55))
    panel.paste(shaded.crop((95,221,263,389)).resize((156,156),Image.Resampling.LANCZOS),(x+444,74))
    draw.text((x+444,55),"DETAIL AT NATIVE SCALE",fill=(181,187,182))
    panel.paste(albedo.resize((156,156),Image.Resampling.LANCZOS),(x+444,269))
    draw.text((x+444,250),"ALBEDO / UNLIT",fill=(181,187,182))
    draw.text((x,498),"WRAPPED TILE GRID: 2 X 2 / NO GUTTER",fill=(181,187,182))
    thumb=shaded.resize((126,126),Image.Resampling.LANCZOS)
    for u in range(2):
        for v in range(2):
            panel.paste(thumb,(x+126*u,519+126*v))
    panel.paste(shaded.crop((500,550,750,800)),(x+286,520))
out=PREVIEW/"material-sheet.jpg"
assert out.resolve().is_relative_to(ROOT) and not out.is_symlink()
panel.save(out,quality=93,optimize=True)
print("PASS: verified all DDS, mips, normals, grayscale height and both tile boundaries")

