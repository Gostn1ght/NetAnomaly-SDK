"""Static OBJ (+ related MTL textures) to native NetAnomaly SDK .object and .thm.

Entry point: Content Browser [+]. Safe for artist output: no source files edited, no
shell command expansion, no model-embedded operators, no writes into a game install.
"""
from __future__ import annotations
from collections import defaultdict
from pathlib import Path
from struct import pack, unpack_from
import argparse, json, os, re, subprocess, sys, tempfile
import numpy as np
from PIL import Image

CATEGORIES = {
    'props': 'Предметы', 'architecture': 'Постройки', 'vehicles': 'Транспорт',
    'nature': 'Природа', 'furniture': 'Мебель', 'terrain': 'Ландшафт', 'other': 'Другое',
}
EXT = ('.dds', '.png', '.tga', '.jpg', '.jpeg', '.bmp', '.tif', '.tiff')
BAD = {'con', 'nul', 'prn', 'aux', *('com%d' % n for n in range(10)), *('lpt%d' % n for n in range(10))}
def check(ok, text):
    if not ok:
        raise ValueError(text)

def safe_name(s):
    name = re.sub(r'[^a-z0-9_]+', '_', s.strip().lower()).strip('_')[:40]
    return name if name and name not in BAD else 'model'

def infer(name):
    for group, words in {
        'vehicles': 'zaz car sedan truck veh авто газ заз запор',
        'architecture': 'house building wall roof fence дом здани забор',
        'nature': 'tree rock bush grass wood stone дерев куст камень',
        'furniture': 'chair table sofa stool bed стул стол кровать',
        'terrain': 'terrain ground road path рельеф дорог',
    }.items():
        if any(x in name.lower() for x in words.split()):
            return group
    return 'props'

def lines(path):
    check(path.is_file() and path.stat().st_size <= 256 * 1024**2, 'Файл не найден или больше 256 МБ: '+path.name)
    raw = path.read_bytes()
    try:
        s = raw.decode('utf-8-sig')
    except UnicodeError:
        s = raw.decode('cp1251', errors='replace')
    for num, line in enumerate(s.splitlines(),1):
        split = line.partition('#')[0].strip().split(None, 1)
        if len(split) == 2:
            yield num, split[0], split[1]

def local_sibling(base, raw, exts):
    rel = Path(raw.strip(' "\''))
    if rel.drive or rel.root or '..' in rel.parts or ':' in str(rel):
        rel = Path(rel.name)
    if rel.suffix.lower() not in exts or not rel.name:
        return None
    p = (base / rel).resolve()
    return p if p.is_relative_to(base) and p.is_file() else None

def slots(src):
    used = {}
    current_obj = 'default'
    fallback = {}
    for _, op, val in lines(src):
        if op == 'mtllib':
            mtl = local_sibling(src.parent, val, ('.mtl',))
            if not mtl:
                continue
            current = None
            for _, key, value in lines(mtl):
                if key == 'newmtl':
                    current = value
                elif current and key.lower() == 'map_kd':
                    tex = local_sibling(mtl.parent, value, EXT)
                    if tex:
                        fallback[current] = tex
        elif op == 'usemtl':
            current_obj = val
        elif op == 'f':
            used[current_obj] = None
    check(used and len(used) <= 64, 'Нужны грани и от 1 до 64 материалов.')
    for key in used:
        used[key] = fallback.get(key)
        if used[key] is None:
            for ext in EXT:
                trial = local_sibling(src.parent, (src.stem if len(used)==1 else key) + ext, EXT)
                if trial:
                    used[key] = trial
                    break
    return used

def read_obj(src, scale):
    verts, uvs, normals = [], [], []
    batches = defaultdict(list)
    material = 'default'
    def idx(s, pool):
        i = int(s)
        if not i or abs(i) > len(pool):
            raise ValueError('Неверный индекс OBJ.')
        return i-1 if i>0 else len(pool)+i
    def vertex(token):
        vals = token.split('/')
        check(len(vals) >= 2 and vals[1], 'Нет UV. При экспорте из Blender включите UV Coordinates.')
        return (idx(vals[0],verts),idx(vals[1],uvs),idx(vals[2],normals) if len(vals)>2 and vals[2] else -1)
    count = 0
    for no, op, val in lines(src):
        try:
            if op in ('v','vn'):
                x,y,z = map(float,val.split()[:3])
                (verts if op == 'v' else normals).append((x,y,-z))
            elif op == 'vt':
                u,v = map(float,val.split()[:2])
                uvs.append((u,1.-v))
            elif op == 'usemtl':
                material = val
            elif op == 'f':
                loop = [vertex(t) for t in val.split()]
                check(len(loop) in (3,4), 'Экспортируйте OBJ из Blender с опцией Triangulate Faces.')
                if len(loop)==4:
                    p = np.array([verts[x[0]] for x in loop])
                    sides = np.roll(p,-1,0)-p
                    crosses = np.cross(sides,np.roll(sides,-1,0))
                    check((crosses@crosses[0] > 0).all(), 'Сложный четырёхугольник: включите Triangulate Faces.')
                for j in range(1,len(loop)-1):
                    batches[material].append((loop[0], loop[j+1], loop[j]))
                    count += 1
                check(count<=500000, 'Для этого импорта разбейте модель на части до 500 000 треугольников.')
        except (ValueError, IndexError) as e:
            raise ValueError(f'Строка OBJ {no}: {e}') from e
    check(count>0 and verts and uvs, 'Нет геометрии или UV.')
    check(0.00001<=scale<=10000, 'Масштаб вне диапазона.')
    v = np.asarray(verts,dtype='f8')*scale
    uv = np.asarray(uvs,dtype='f8')
    n = np.asarray(normals+[(0,0,0)],dtype='f8')
    check(all(np.isfinite(a).all() for a in (v,uv,n)) and abs(v).max()<100000 and abs(uv).max()<1000000, 'Недопустимые координаты модели.')
    out={}
    for name, faces in batches.items():
        ind=np.asarray(faces,dtype=np.int64)
        p=v[ind[...,0]]
        m=n[ind[...,2]]
        face=np.cross(p[:,1]-p[:,0],p[:,2]-p[:,0])
        lengths=np.linalg.norm(face,axis=1)
        check((lengths>1e-11).all(), 'Нулевые грани: примените Merge by Distance и Triangulate в Blender.')
        face/=lengths[:,None]
        nm=np.linalg.norm(m,axis=2,keepdims=True)
        m=np.where(nm>1e-8,m/np.maximum(nm,1e-8),face[:,None,:])
        out[name]=(p,m,uv[ind[...,1]],face)
    return out

def chunk(key, data):
    return pack('<II',key,len(data))+data

def chunks(data):
    pos=0
    out={}
    while pos<len(data):
        k,n=unpack_from('<II',data,pos)
        pos+=8
        check(pos+n<=len(data) and k not in out,'Повреждён контейнер SDK.')
        out[k]=data[pos:pos+n]
        pos+=n
    return out

def ogf_header(v,kind):
    a,b=v.min(0),v.max(0)
    center=(a+b)*.5
    return chunk(1,pack('<BBH10f',4,kind,0,*a,*b,*center,np.linalg.norm(b-center)+0.0001))

def ogf(batches,refs):
    sub=[]
    whole=[]
    for name,(xyz,normals,uv,_) in batches.items():
        for start in range(0,len(xyz),21000):
            sl=slice(start,start+21000)
            pos=xyz[sl].reshape(-1,3)
            whole.extend((pos.min(0),pos.max(0)))
            vb=np.concatenate((xyz[sl],normals[sl],uv[sl]),axis=2).astype('<f4')
            tex=refs[name].encode('ascii')+b'\0default\0'
            sub.append(ogf_header(pos,0)+chunk(2,tex)+chunk(3,pack('<II',0x112,len(pos))+vb.tobytes())+
                       chunk(4,pack('<I',len(pos))+np.arange(len(pos),dtype='<u2').tobytes()))
    if len(sub)==1:
        return sub[0]
    return ogf_header(np.array(whole),1)+chunk(9,b''.join(chunk(i,part) for i,part in enumerate(sub)))

def inspect_object(data,refs):
    obj=chunks(chunks(data)[0x7777])
    u32=lambda b: unpack_from('<I',b)[0]
    check(unpack_from('<H',obj[0x900])[0]==16 and u32(obj[0x903])==0, 'Не удалось создать статический .object v16.')
    mesh=chunks(chunks(obj[0x910])[0])
    check(all(ref.encode('ascii')+b'\0' in obj[0x907] for ref in refs), 'В .object отсутствует привязка текстуры.')
    stats=dict(vertices=u32(mesh[0x1005]),faces=u32(mesh[0x1006]),surfaces=u32(obj[0x907]))
    check(min(stats.values())>0,'Получен пустой объект.')
    return stats

def thumbnail(batches, palette, stats):
    # 3x supersampled orthographic viewport. Resolve visibility per pixel, not
    # by sorting triangle centres. Texture reads repeat outside the [0,1] tile.
    side=384
    view=np.array([.58,.44,.68])
    view/=np.linalg.norm(view)
    x=np.cross([0,1,0],view)
    x/=np.linalg.norm(x)
    axes=np.stack((x,-np.cross(view,x),view),axis=1)
    projected={name:values[0]@axes for name,values in batches.items()}
    lo=np.min([p[:,:,:2].min((0,1)) for p in projected.values()],axis=0)
    hi=np.max([p[:,:,:2].max((0,1)) for p in projected.values()],axis=0)
    factor=320/max((hi-lo).max(),1e-9)
    target=np.zeros((side*side,3),dtype='u1')
    target[:]=[35,40,49]
    depth=np.full(side*side,-np.inf)
    work=0
    for name,(_,_,tex,face) in batches.items():
        pts=projected[name]
        xy=(pts[:,:,:2]-(lo+hi)/2)*factor+side/2
        samples=np.asarray(palette[name])
        brightness=.54+.57*np.abs(face@np.array([.48,.78,.37]))
        low=np.floor(xy.min(1)).astype(np.int32).clip(0,side-1)
        high=np.ceil(xy.max(1)).astype(np.int32).clip(0,side)
        size=high-low
        areas=size[:,0]*size[:,1]
        work+=int(areas.sum())
        check(work<=80000000,'Слишком много перекрывающихся граней для предпросмотра. Разделите модель на части.')
        cumulative=np.cumsum(areas,dtype=np.int64)
        start=0
        while start<len(pts):
            base=cumulative[start-1] if start else 0
            stop=int(np.searchsorted(cumulative,base+180000,side='right'))
            stop=max(stop,start+1)
            idx=np.repeat(np.arange(start,stop),areas[start:stop])
            start=stop
            if not len(idx):
                continue
            offset=np.arange(len(idx))+base-(cumulative[idx]-areas[idx])
            px=low[idx,0]+offset%size[idx,0]
            py=low[idx,1]+offset//size[idx,0]
            a,b,c=xy[idx].transpose(1,2,0)
            ab,ac=b-a,c-a
            ox=px+.5-a[0]
            oy=py+.5-a[1]
            den=ab[0]*ac[1]-ab[1]*ac[0]
            den[np.abs(den)<1e-10]=np.nan
            u=(ox*ac[1]-oy*ac[0])/den
            v=(oy*ab[0]-ox*ab[1])/den
            w=1-u-v
            hit=(u>=-1e-7)&(v>=-1e-7)&(w>=-1e-7)
            if not hit.any():
                continue
            pix=(py[hit]*side+px[hit]).astype(int)
            tri=idx[hit]
            bary=np.stack((w[hit],u[hit],v[hit]),axis=1)
            z=(pts[tri,:,2]*bary).sum(1)
            np.maximum.at(depth,pix,z)
            front=z>=depth[pix]
            tri=tri[front]
            coords=(tex[tri]*bary[front,:,None]).sum(1)
            uv=np.floor((coords%1.)*samples.shape[0]).astype(int)%samples.shape[0]
            rgb=samples[uv[:,1],uv[:,0],:3]*brightness[tri,None]+6
            target[pix[front]]=np.clip(rgb,0,255).astype('u1')
    image=Image.fromarray(target.reshape(side,side,3)).convert('RGBA')
    image=image.resize((128,128),Image.Resampling.LANCZOS)
    return chunk(0x810,pack('<H',0x12))+chunk(0x811,image.tobytes('raw','BGRA'))+chunk(0x813,pack('<I',0))+chunk(0x816,pack('<II',stats['faces'],stats['vertices']))


def texture(path, staging, base):
    check(path.is_file() and path.suffix.lower() in EXT, 'Не найдена текстура: '+str(path))
    with Image.open(path) as src:
        check(1<=src.width<=8192 and 1<=src.height<=8192 and src.width*src.height<=33554432, 'Слишком большая текстура: '+path.name)
        pic=src.convert('RGBA')
    def limit(n):
        return min(4096, max(4,1<<(n-1).bit_length()))
    size=tuple(map(limit,pic.size))
    if size!=pic.size:
        pic=pic.resize(size,Image.Resampling.LANCZOS)
    alpha=pic.getextrema()[3][0]!=255
    if not alpha:
        pic=pic.convert('RGB')
    pic.save(staging/(base+'.tga'))
    fmt='DXT5' if alpha else 'DXT1'
    dds=staging/(base+'.dds')
    pic.save(dds,pixel_format=fmt)
    with dds.open('rb') as f:
        hdr=f.read(88)
    check(hdr[:4]==b'DDS ' and hdr[84:88]==fmt.encode(), 'Для DXT нужна современная версия Pillow.')
    return pic.convert('RGB').resize((256,256),Image.Resampling.BOX)

def sdk_root():
    root=Path(__file__).resolve().parents[2]
    check((root/'fs.ltx').is_file() and (root/'xrOGFConverter.exe').is_file() and
          (root/'LevelEditor.exe').is_file(),'Запустите импорт из распакованного SDK рядом с LevelEditor.exe.')
    return root

def run_import(src,category,name,paths,scale):
    root=sdk_root()
    src=Path(src).resolve()
    check(src.suffix.lower()=='.obj','Для статической модели выберите Wavefront OBJ.')
    check(name==safe_name(name) and category in CATEGORIES,'Имя: a–z, цифры и подчёркивания, максимум 40 символов.')
    work=root/'temp'
    check(work.resolve()==work,'Каталог временных файлов не должен быть ссылкой.')
    work.mkdir(exist_ok=True)
    bymat=read_obj(src,scale)
    check(1<=len(bymat)<=64,'Нужно от 1 до 64 материалов.')
    objdir=root/'rawdata/objects/imports'/category
    refdir=Path('imports')/category/name
    dest=objdir/(name+'.object')
    check(not dest.exists(),'Такое имя уже занято. Выберите другое, чтобы не менять существующие модели.')
    with tempfile.TemporaryDirectory(prefix='asset_',dir=work) as t:
        temp=Path(t)
        check(temp.resolve().parent==work,'Неожиданный временный каталог.')
        outputs=[]
        refs={}
        palette={}
        done={}
        for mat in bymat:
            path=paths.get(mat) or paths.get('*')
            check(path, 'Укажите текстуру для материала «'+mat+'».')
            filename=Path(path).resolve()
            if filename not in done:
                base=f'm{len(done)+1:02d}_'+safe_name(filename.stem)[:28]
                preview=texture(filename,temp,base)
                for parent,ext in [('rawdata','.tga'),('gamedata','.dds')]:
                    outputs.append((temp/(base+ext),root/parent/'textures'/refdir/(base+ext)))
                done[filename]=(str(refdir/base).replace('/','\\'),preview)
            refs[mat],palette[mat]=done[filename]
        model=temp/(name+'.ogf')
        model.write_bytes(ogf(bymat,refs))
        args=[str(root/'xrOGFConverter.exe'),str(model),str(temp),'-static']
        p=subprocess.run(args,cwd=temp,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=140,
                         creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
        result=temp/(name+'.object')
        check(p.returncode==0 and result.is_file(),'Ошибка xrOGFConverter: '+p.stdout.decode('utf-8','replace')[-350:])
        stats=inspect_object(result.read_bytes(),set(refs.values()))
        thumb=temp/(name+'.thm')
        thumb.write_bytes(thumbnail(bymat,palette,stats))
        outputs.extend([(thumb,objdir/thumb.name),(result,dest)])
        for _,target in outputs:
            check(target.resolve()==target and target.is_relative_to(root) and len(str(target))<245,'Некорректный, перенаправленный или слишком длинный путь: '+str(target))
            check(not target.exists(),'Файл существует: '+target.name+'. Задайте другое имя модели.')
        # Publish only completed validated files, always the .object last. No overwrite.
        created=[]
        try:
            for generated,target in outputs:
                target.parent.mkdir(parents=True,exist_ok=True)
                check(target.parent.resolve()==target.parent,'Путь назначения изменился.')
                os.link(generated,target)
                created.append((generated,target))
        except BaseException:
            for generated,target in reversed(created):
                if target.is_file() and not target.is_symlink() and target.resolve()==target and target.samefile(generated):
                    target.unlink()
            raise
    return dict(reference=str(refdir).replace('/','\\'),textures=len(done),category=category,**stats)

def gui(ui_check=False):
    import tkinter as tk
    from tkinter import ttk, filedialog, messagebox
    win=tk.Tk()
    win.title('NetAnomaly SDK  •  Статическая модель')
    win.geometry('770x535')
    win.minsize(630,430)
    win.configure(background='#1e232b')
    style=ttk.Style(win)
    style.theme_use('clam')
    style.configure('.',background='#1e232b',foreground='#e6ecef',font=('Segoe UI',10))
    style.configure('TButton',background='#333e4b',padding=(12,7),borderwidth=0)
    style.map('TButton',background=[('active','#41556c'),('disabled','#2c323b')])
    style.configure('Main.TButton',background='#146c59',foreground='white')
    style.map('Main.TButton',background=[('active','#188875'),('disabled','#36434d')])
    style.configure('Treeview',background='#282f39',fieldbackground='#282f39',foreground='#e6ecef',rowheight=27,borderwidth=0)
    style.configure('Treeview.Heading',background='#333e4b',foreground='#e6ecef')
    style.map('Treeview',background=[('selected','#295e77')])
    style.map('TEntry',fieldbackground=[('readonly','#282f39')],foreground=[('readonly','#e6ecef')])
    style.configure('TEntry',fieldbackground='#282f39',insertcolor='#ffffff',padding=5)
    style.map('TCombobox',fieldbackground=[('readonly','#282f39')],foreground=[('readonly','#e6ecef')])
    style.configure('TCombobox',background='#33465a',arrowcolor='white',padding=5)
    frame=ttk.Frame(win,padding=18)
    frame.pack(fill='both',expand=True)
    frame.columnconfigure(0,weight=1)
    frame.rowconfigure(5,weight=1)
    ttk.Label(frame,text='Импорт в библиотеку',font=('Segoe UI Semibold',17)).grid(row=0,column=0,sticky='w')
    ttk.Label(frame,text='Статический OBJ • UV • треугольники и выпуклые четырёхугольники • 1 единица = 1 метр',foreground='#aab9c5').grid(row=1,column=0,sticky='w',pady=(4,13))
    row=ttk.Frame(frame)
    row.grid(row=2,column=0,sticky='ew')
    row.columnconfigure(1,weight=1)
    path=tk.StringVar()
    name=tk.StringVar()
    scale=tk.StringVar(value='1')
    group=tk.StringVar(value=CATEGORIES['props'])
    status=tk.StringVar(value='Выберите модель. Текстуры из соседнего MTL будут подставлены автоматически.')
    mapping={}
    result={'code':2}
    def open_obj():
        s=filedialog.askopenfilename(parent=win,title='Статическая модель',filetypes=[('Wavefront OBJ','*.obj')])
        if not s:
            return
        obj=Path(s).resolve()
        try:
            mats=slots(obj)
        except Exception as e:
            messagebox.showerror('Импорт OBJ',str(e),parent=win)
            return
        path.set(str(obj))
        name.set(safe_name(obj.stem))
        group.set(CATEGORIES[infer(obj.stem)])
        mapping.clear()
        mapping.update(mats)
        show()
    ttk.Button(row,text='Выбрать OBJ…',command=open_obj).grid(row=0,column=0)
    ttk.Entry(row,textvariable=path,state='readonly').grid(row=0,column=1,sticky='ew',padx=(10,0))
    props=ttk.Frame(frame)
    props.grid(row=3,column=0,sticky='ew',pady=(12,15))
    props.columnconfigure(0,weight=1)
    for i,txt in enumerate(('Имя в SDK  (a–z, 0–9, _)','Папка','Масштаб')):
        ttk.Label(props,text=txt,foreground='#bac7d0').grid(row=0,column=i,sticky='w',padx=(0,12),pady=(0,4))
    ttk.Entry(props,textvariable=name).grid(row=1,column=0,sticky='ew',padx=(0,14))
    ttk.Combobox(props,textvariable=group,values=list(CATEGORIES.values()),state='readonly',width=19).grid(row=1,column=1,padx=(0,14))
    ttk.Entry(props,textvariable=scale,width=10).grid(row=1,column=2)
    ttk.Label(frame,text='Материалы  •  двойной щелчок меняет текстуру',font=('Segoe UI Semibold',10)).grid(row=4,column=0,sticky='w',pady=(0,6))
    holder=ttk.Frame(frame)
    holder.grid(row=5,column=0,sticky='nsew')
    tree=ttk.Treeview(holder,columns=('mat','file'),show='headings',selectmode='browse',height=5)
    tree.heading('mat',text='Материал OBJ')
    tree.heading('file',text='Цвет / albedo')
    tree.column('mat',width=155,minwidth=100)
    tree.column('file',width=390,minwidth=190)
    scroll=ttk.Scrollbar(holder,command=tree.yview)
    tree.configure(yscrollcommand=scroll.set)
    scroll.pack(side='right',fill='y')
    tree.pack(side='left',fill='both',expand=True)
    def show():
        tree.delete(*tree.get_children())
        missing=0
        for i,(mat,tex) in enumerate(mapping.items()):
            tree.insert('',tk.END,iid=str(i),values=(mat,tex.name if tex else 'Выбрать текстуру…'))
            missing+=not tex
        if mapping:
            tree.selection_set('0')
        status.set(f'Материалов: {len(mapping)}. Без текстуры: {missing}.   Исходные файлы не изменятся.')
        go.configure(state='normal' if mapping and not missing else 'disabled')
    def assign(all_mats=False):
        if not mapping or not tree.selection():
            return
        chosen=filedialog.askopenfilename(parent=win,title='Текстура цвета',filetypes=[('Изображения',' '.join('*'+e for e in EXT))])
        if chosen:
            index=int(tree.selection()[0])
            for i,mat in enumerate(mapping):
                if i==index or all_mats:
                    mapping[mat]=Path(chosen)
            show()
            tree.selection_set(str(min(index+1,len(mapping)-1)))
    tree.bind('<Double-1>',lambda e:assign())
    def start():
        go.configure(state='disabled')
        status.set('Конвертация и проверка модели…')
        win.update_idletasks()
        try:
            category=next(k for k,v in CATEGORIES.items() if v==group.get())
            info=run_import(path.get(),category,name.get(),mapping,float(scale.get().replace(',','.')))
        except Exception as e:
            status.set('Не опубликовано. Проверьте модель и текстуры.')
            messagebox.showerror('Импорт не завершён',str(e),parent=win)
            go.configure(state='normal')
            return
        result['code']=20+list(CATEGORIES).index(category)
        messagebox.showinfo('Модель добавлена',f"{info['reference']}\nТреугольников: {info['faces']}. Текстур: {info['textures']}.\nПеретащите карточку из Content Browser на карту.",parent=win)
        win.destroy()
    bar=ttk.Frame(frame)
    bar.grid(row=6,column=0,sticky='ew',pady=12)
    ttk.Button(bar,text='Назначить…',command=assign).pack(side='left')
    ttk.Button(bar,text='Одна для всех…',command=lambda:assign(True)).pack(side='left',padx=8)
    go=ttk.Button(bar,text='Добавить в SDK',style='Main.TButton',command=start,state='disabled')
    go.pack(side='right')
    ttk.Label(frame,textvariable=status,foreground='#98b8c2',wraplength=630).grid(row=7,column=0,sticky='w')
    if ui_check:
        win.withdraw()
        win.after(60,win.destroy)
    win.mainloop()
    return 0 if ui_check else result['code']

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--obj',type=Path)
    parser.add_argument('--category',choices=CATEGORIES)
    parser.add_argument('--name')
    parser.add_argument('--scale',type=float,default=1.)
    parser.add_argument('--texture',action='append',default=[],metavar='MATERIAL=FILE')
    parser.add_argument('--check-ui',action='store_true')
    a=parser.parse_args()
    if not a.obj:
        return gui(a.check_ui)
    source=a.obj.resolve()
    mapping=slots(source)
    for option in a.texture:
        key,sep,path=option.partition('=')
        check(sep and key in mapping,'Unknown material: '+key)
        mapping[key]=Path(path)
    print(json.dumps(run_import(source,a.category or infer(source.stem),a.name or safe_name(source.stem),mapping,a.scale),ensure_ascii=True))
    return 0
if __name__=='__main__':
    sys.exit(main())
