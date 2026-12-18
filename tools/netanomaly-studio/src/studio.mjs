import * as T from 'three';
import {OrbitControls} from 'three/addons/controls/OrbitControls.js';
import {TransformControls} from 'three/addons/controls/TransformControls.js';
import {GLTFLoader} from 'three/addons/loaders/GLTFLoader.js';
import {GLTFExporter} from 'three/addons/exporters/GLTFExporter.js';
import {RoomEnvironment} from 'three/addons/environments/RoomEnvironment.js';
import {createTemplate,paintVertices,validateGlb,upsertTrack} from './model.mjs';
import {Preview,validate,templateGraph} from './studio_graph.mjs';

const $=(id)=>document.getElementById(id);
const el=(tag,value,className)=>{const a=document.createElement(tag);if(value!==undefined)a.textContent=value;if(className)a.className=className;return a};
const button=(name,fn)=>{const b=el('button',name);b.type='button';b.onclick=()=>attempt(fn);return b};
const row=(...children)=>{const r=el('div',undefined,'row');r.append(...children);return r};
const group=(title)=>{const r=el('section',undefined,'group');r.append(el('h3',title));return r};
const option=(value,label=value)=>{const o=el('option',label);o.value=value;return o};
const status=(s,error=false)=>{$('status').textContent=s;$('status').classList.toggle('error',error)};
function attempt(fn){try{const p=fn();if(p?.then)p.catch(e=>status(e.message,true))}catch(e){status(e.message,true)}}
const on=(id,fn)=>$(id).onclick=()=>attempt(fn);
const fixed=(n)=>n.toFixed(2);
const appState={mode:'model',root:null,clips:[],sel:null,mixer:null,action:null,active:0,playing:false,t:0,brush:null,wire:false,skeleton:false,mat:new Map(),base:new Map(),undo:[],redo:[],graph:null};
let gfx=null, frameNeeded=true, helper=null;
const invalidate=()=>{frameNeeded=true};
const ray=new T.Raycaster();
const initialPositions=new Map();

function bootGraphics(){
 const render=new T.WebGLRenderer({antialias:true,powerPreference:'default'});
 render.setPixelRatio(Math.min(window.devicePixelRatio,1.5));render.toneMapping=T.ACESFilmicToneMapping;render.toneMappingExposure=1.28;render.shadowMap.enabled=true;render.shadowMap.type=T.PCFShadowMap;
 $('viewport').prepend(render.domElement);
 const scene=new T.Scene();scene.background=new T.Color(0x1b2531);scene.fog=new T.FogExp2(0x1b2531,.025);
 const camera=new T.PerspectiveCamera(39,1,.015,500);
 const control=new OrbitControls(camera,render.domElement);control.enableDamping=true;control.mouseButtons={LEFT:T.MOUSE.ROTATE,MIDDLE:T.MOUSE.DOLLY,RIGHT:T.MOUSE.PAN};
 const room=new RoomEnvironment(), pmrem=new T.PMREMGenerator(render);
 scene.environment=pmrem.fromScene(room,.05).texture;room.dispose();pmrem.dispose();scene.environmentIntensity=.73;
 const key=new T.DirectionalLight(0xffe6c6,3.2);key.position.set(3.2,6,3);key.castShadow=true;key.shadow.mapSize.set(1024,1024);key.shadow.normalBias=.018;key.shadow.camera.left=key.shadow.camera.bottom=-4;key.shadow.camera.right=key.shadow.camera.top=4;key.shadow.camera.far=25;scene.add(key);
 const rim=new T.DirectionalLight(0x83bdff,3.1);rim.position.set(-4,3,-4);scene.add(rim,new T.HemisphereLight(0xa6c8ed,0x423e31,1.2));
 const floor=new T.Mesh(new T.PlaneGeometry(200,200),new T.MeshStandardMaterial({color:0x222a33,roughness:.94}));floor.rotation.x=-Math.PI/2;floor.position.y=-.018;floor.receiveShadow=true;scene.add(floor);
 const grid=new T.GridHelper(12,24,0x526777,0x394550);grid.position.y=-.012;scene.add(grid);
 const gizmo=new TransformControls(camera,render.domElement);scene.add(gizmo.getHelper());gizmo.setSize(.75);
 gizmo.addEventListener('dragging-changed',e=>{control.enabled=!e.value&&!appState.brush;if(e.value){appState.playing=false;syncTimeline()}});
 gizmo.addEventListener('mouseDown',()=>{if(appState.sel)initialPositions.set(appState.sel.uuid,pose(appState.sel))});
 gizmo.addEventListener('mouseUp',()=>{const o=appState.sel,last=o&&initialPositions.get(o.uuid);if(last){const after=pose(o), persistent=appState.mode==='model';if(persistent)appState.base.set(o,after);const set=p=>{restore(o,p);if(persistent)appState.base.set(o,p)};pushUndo(()=>set(last),()=>set(after));initialPositions.delete(o.uuid)}});
 gizmo.addEventListener('objectChange',()=>{syncProps();invalidate()});
 control.addEventListener('change',invalidate);
 gfx={render,scene,camera,control,key,floor,grid,gizmo};
 new ResizeObserver(()=>{const v=$('viewport');if(!v.clientWidth||!v.clientHeight)return;render.setSize(v.clientWidth,v.clientHeight,false);camera.aspect=v.clientWidth/v.clientHeight;camera.updateProjectionMatrix();invalidate()}).observe($('viewport'));
 initPointer(render.domElement);
 let last=performance.now();
 function tick(now){
  const dt=Math.min(.05,(now-last)/1000);last=now;
  if(appState.playing&&appState.action){appState.mixer.update(dt);appState.t=appState.action.time;syncClock();invalidate()}
  control.update();
  if(frameNeeded&&!document.hidden){frameNeeded=false;render.render(scene,camera)}
  requestAnimationFrame(tick);
 }
 requestAnimationFrame(tick);
}
function pose(o){return [o.position.clone(),o.quaternion.clone(),o.scale.clone()]}
function restore(o,p){o.position.copy(p[0]);o.quaternion.copy(p[1]);o.scale.copy(p[2]);o.updateMatrixWorld(true);syncProps();invalidate()}
function pushUndo(undo,redo){appState.undo.push({undo,redo});if(appState.undo.length>15)appState.undo.shift();appState.redo=[]}
function history(redo){const from=redo?appState.redo:appState.undo,to=redo?appState.undo:appState.redo;const entry=from.pop();if(!entry)return status('Нет изменений');entry[redo?'redo':'undo']();to.push(entry);status(redo?'Повторено':'Отменено')}
function frame(){
 if(!gfx||!appState.root)return;
 const b=new T.Box3().setFromObject(appState.root), c=b.getCenter(new T.Vector3()), s=b.getSize(new T.Vector3());
 const d=Math.max(.35,s.length())/(2*Math.tan(T.MathUtils.degToRad(gfx.camera.fov/2)))*1.12 / Math.min(1,gfx.camera.aspect);
 const dir=new T.Vector3(1,.5,1.42).normalize();
 gfx.camera.position.copy(c).addScaledVector(dir,d);gfx.camera.near=Math.max(.001,d*.003);gfx.camera.far=Math.max(150,d*40);gfx.camera.updateProjectionMatrix();gfx.control.target.copy(c);gfx.control.update();
 gfx.floor.position.y=b.min.y-.018;gfx.grid.position.y=b.min.y-.013;gfx.key.target.position.copy(c);gfx.scene.add(gfx.key.target);gfx.key.position.copy(c).add(new T.Vector3(4,6,3).multiplyScalar(Math.max(1,s.length()/2)));gfx.key.shadow.camera.far=Math.max(25,d*5);
 invalidate();
}
function stopToBase(){
 appState.playing=false;appState.action?.stop();appState.mixer?.stopAllAction();appState.action=null;
 for(const [o,p] of appState.base)restoreQuiet(o,p);
 invalidate();
}
function restoreQuiet(o,p){o.position.copy(p[0]);o.quaternion.copy(p[1]);o.scale.copy(p[2])}
function dispose(root){
 const materials=new Set(),textures=new Set(),geometries=new Set();root.traverse(o=>{if(o.geometry)geometries.add(o.geometry);if(o.material)for(const m of [].concat(o.material))materials.add(m)});
 for(const m of materials){for(const v of Object.values(m))if(v?.isTexture)textures.add(v);m.dispose()}
 textures.forEach(t=>t.dispose());geometries.forEach(g=>g.dispose());
}
function install(data,label){
 if(!gfx)throw Error('WebGL недоступен. Проверь драйвер и аппаратное ускорение.');
 if(appState.root){const prev=appState.root;stopToBase();gfx.gizmo.detach();gfx.scene.remove(prev);dispose(prev)}
 appState.root=data.scene;appState.clips=data.animations;appState.base.clear();appState.mat.clear();appState.undo=[];appState.redo=[];appState.t=0;appState.active=0;
 let first=null;
 let triangles=0,bones=0,meshes=0;
 data.scene.traverse(o=>{
  appState.base.set(o,pose(o));
  if(o.isBone){first??=o;bones++}
  if(o.isMesh){meshes++;first??=o;o.castShadow=true;o.receiveShadow=true;triangles+=Math.trunc((o.geometry.index?.count??o.geometry.getAttribute('position')?.count??0)/3);for(const mat of [].concat(o.material))if(!appState.mat.has(mat))appState.mat.set(mat,mat.wireframe)}
 });
 appState.mixer=new T.AnimationMixer(data.scene);gfx.scene.add(data.scene);
 $('assetName').textContent=label;$('stats').textContent=triangles.toLocaleString('ru')+' ▲  /  '+meshes+' меш.  /  '+bones+' кост.  /  '+appState.clips.length+' кл.';
 setWire(appState.wire);reloadBones();select(first??data.scene);frame();syncTimeline(true);status('Открыто: '+label);
}
function reloadBones(){
 if(helper){gfx.scene.remove(helper);helper.dispose();helper=null}
 if(appState.root&&appState.skeleton){helper=new T.SkeletonHelper(appState.root);gfx.scene.add(helper)}invalidate();
}
function setWire(flag){appState.wire=flag;for(const [m,w] of appState.mat)m.wireframe=flag||w;$('wire').classList.toggle('on',flag);invalidate()}
function select(o){appState.sel=o;if(gfx){gfx.gizmo.detach();if(o&&appState.mode!=='graph'&&!appState.brush)gfx.gizmo.attach(o)}drawTree();drawInspector();syncTimeline();invalidate()}
function drawTree(){
 const tree=$('tree');tree.replaceChildren();if(!appState.root)return;
 const frag=document.createDocumentFragment();let count=0;
 function add(o,depth){
  if(count++>=2500)return;
  const marker=o.isBone?'◇':o.isMesh?'△':'▸', b=button(marker+' '+(o.name||o.type),()=>select(o));
  b.title=o.name||o.type;b.className='tree'+(o===appState.sel?' on':'');b.style.paddingLeft=(4+Math.min(16,depth)*11)+'px';frag.append(b);o.children.forEach(c=>add(c,depth+1));
 }
 add(appState.root,0);if(count>=2500)frag.append(el('p','Показаны первые 2500 узлов.'));tree.append(frag);
}
function stat(label,value){const d=el('div',undefined,'prop');d.append(el('span',label),el('span',value));return d}
function num(value,step=.01){const n=el('input');n.type='number';n.step=step;n.value=value;return n}
let propBoxes=[];
function syncProps(){if(!appState.sel)return;for(const [id,p,i] of propBoxes){if(document.activeElement!==id)id.value=Number((p==='rotation'?T.MathUtils.radToDeg(appState.sel[p].getComponent?appState.sel[p].getComponent(i):appState.sel[p]['xyz'[i]]):appState.sel[p]['xyz'[i]]).toFixed(4))}}
function drawInspector(){
 if(appState.mode==='graph'){drawGraphInspector();return}
 propBoxes=[];
 $('insTitle').textContent=appState.mode==='animation'?'Поза и ключи':'Свойства объекта';const ins=$('ins');ins.replaceChildren();
 const o=appState.sel;if(!o){ins.append(el('p','Выбери узел в дереве или в сцене.'));return}
 ins.append(el('strong',o.name||o.type),el('p',o.isBone?'Кость':o.isSkinnedMesh?'Меш со скелетом':o.type));
 const transform=group('Трансформация');
 const buttons=['translate','rotate','scale'].map((m,i)=>{const b=button(['W · Сдвиг','E · Поворот','R · Размер'][i],()=>setTool(m));b.classList.toggle('on',gfx?.gizmo.getMode()===m&&!appState.brush);return b});
 transform.append(row(...buttons));
 for(const [p,label] of [['position','XYZ'],['rotation','Град.'],['scale','Масш.']]){
  const dr=el('div',undefined,'prop'), tri=el('div',undefined,'triple');dr.append(el('span',label),tri);
  for(let i=0;i<3;i++){const n=num(0,p==='rotation'?1:.01);n.setAttribute('aria-label',p+' '+'XYZ'[i]);n.onchange=()=>attempt(()=>{
   const value=n.valueAsNumber;if(!Number.isFinite(value)||Math.abs(value)>1e5||p==='scale'&&Math.abs(value)<1e-5)throw Error('Некорректное значение');
   const prev=pose(o),persistent=appState.mode==='model';appState.playing=false;const k='xyz'[i];o[p][k]=p==='rotation'?T.MathUtils.degToRad(value):value;if(persistent)appState.base.set(o,pose(o));const next=pose(o);
   pushUndo(()=>{restore(o,prev);if(persistent)appState.base.set(o,prev)},()=>{restore(o,next);if(persistent)appState.base.set(o,next)});syncTimeline();invalidate();
  });tri.append(n);propBoxes.push([n,p,i])}
  transform.append(dr);
 }
 ins.append(transform);
 if(appState.mode==='model'){
  const mesh=group('Геометрия');
  mesh.append(row(button('+ Сфера',()=>primitive('sphere')),button('+ Куб',()=>primitive('box')),button('+ Цилиндр',()=>primitive('cylinder'))));
  if(o.isMesh){
   const mat=[].concat(o.material)[0];
   if(mat?.color){const c=el('input');c.type='color';c.value='#'+mat.color.getHexString();c.title='Базовый цвет материала';c.onchange=()=>{mat.color.set(c.value);invalidate()};mesh.append(row(el('span','Цвет'),c))}
   if(!o.isSkinnedMesh&&!o.isInstancedMesh){
    const brushButtons=['inflate','dent'].map((b,i)=>{const x=button(['Кисть +','Кисть −'][i],()=>setBrush(appState.brush===b?null:b));x.classList.toggle('on',appState.brush===b);return x});
    const radius=num(brushSettings.radius,.01);radius.min='.005';radius.max='5';radius.title='Радиус кисти (м)';radius.onchange=()=>brushSettings.radius=Math.max(.005,Math.min(5,radius.valueAsNumber||.15));
    const strength=num(brushSettings.strength,.005);strength.min='.001';strength.max='1';strength.title='Сила кисти';strength.onchange=()=>brushSettings.strength=Math.max(.001,Math.min(1,strength.valueAsNumber||.03));
    mesh.append(row(...brushButtons),row(el('span','Радиус, м'),radius),row(el('span','Сила, м'),strength),el('p','Кисть редактирует вершины. Для давления гладкой кисти нужна плотная сетка.'));
   }else mesh.append(el('p','Меш со скином: редактируй позы через кости во вкладке «Анимация».'));
  }
  ins.append(mesh,row(button('Отменить',()=>history(false)),button('Повторить',()=>history(true))));
 }else ins.append(el('p','Поставь курсор на таймлайне, поверни кость или узел, затем нажми «Ключ».'));
 syncProps();
}
const brushSettings={radius:.19,strength:.038};
function setBrush(b){appState.brush=b;if(!gfx)return;gfx.control.enabled=!b;gfx.gizmo.detach();if(!b&&appState.sel&&appState.mode!=='graph')gfx.gizmo.attach(appState.sel);drawInspector();tips()}
function setTool(t){if(!gfx)return;gfx.gizmo.setMode(t);setBrush(null)}
function primitive(kind){
 if(!appState.root)throw Error('Сначала создай модель');
 const geometry=kind==='sphere'?new T.SphereGeometry(.24,36,24):kind==='box'?new T.BoxGeometry(.4,.4,.4,12,12,12):new T.CylinderGeometry(.17,.17,.48,32,12);
 const mesh=new T.Mesh(geometry,new T.MeshStandardMaterial({color:0x728577,roughness:.78}));mesh.name={sphere:'Сфера',box:'Куб',cylinder:'Цилиндр'}[kind];
 mesh.position.set(0,.35,0);mesh.castShadow=mesh.receiveShadow=true;
 const root=appState.root;root.add(mesh);appState.base.set(mesh,pose(mesh));appState.mat.set(mesh.material,false);
 pushUndo(()=>{root.remove(mesh);select(root)},()=>{root.add(mesh);select(mesh)});
 select(mesh);status('Добавлен примитив. W / E / R для трансформации.');
}
function initPointer(canvas){
 let start=null, tickTime=0, stroke=null;
 function hit(e,restrict){
  const r=canvas.getBoundingClientRect();ray.setFromCamera(new T.Vector2((e.clientX-r.left)*2/r.width-1,1-(e.clientY-r.top)*2/r.height),gfx.camera);
  const target=restrict?appState.sel:appState.root;
  return target&&ray.intersectObject(target,!restrict).find(h=>h.object.isMesh);
 }
 function dab(e){
  const h=hit(e,true);if(!h?.face||!stroke)return;
  const n=h.face.normal.clone().applyNormalMatrix(new T.Matrix3().getNormalMatrix(h.object.matrixWorld)).normalize();
  paintVertices(h.object,h.point,brushSettings.radius,brushSettings.strength*(appState.brush==='inflate'?1:-1),n);invalidate();
 }
 canvas.addEventListener('pointerdown',e=>{
  if(e.button!==0||!appState.root)return;
  start=[e.clientX,e.clientY];
  if(appState.brush&&appState.sel?.isMesh&&!appState.sel.isSkinnedMesh){
   const m=appState.sel;
   if(!m.userData.studioIndependentGeometry){m.geometry=m.geometry.clone();m.userData.studioIndependentGeometry=true}
   const position=m.geometry.getAttribute('position');if(position.count>280000){status('Для кисти нужен меш до 280 000 вершин.',true);return}
   canvas.setPointerCapture(e.pointerId);stroke={geo:m.geometry,before:position.array.slice()};dab(e);tickTime=performance.now();
  }
 });
 canvas.addEventListener('pointermove',e=>{if(stroke&&performance.now()-tickTime>35){dab(e);tickTime=performance.now()}});
 function end(e){
  if(stroke){const {geo,before}=stroke,attr=geo.getAttribute('position'),after=attr.array.slice();const apply=a=>{attr.array.set(a);attr.needsUpdate=true;geo.computeVertexNormals();geo.computeBoundingSphere();geo.computeBoundingBox();invalidate()};
   pushUndo(()=>apply(before),()=>apply(after));stroke=null;
  }else if(start&&e.type==='pointerup'&&!gfx.gizmo.dragging&&!gfx.gizmo.axis&&Math.hypot(start[0]-e.clientX,start[1]-e.clientY)<4){const h=hit(e,false);if(h)select(h.object)}
  start=null;
 }
 canvas.addEventListener('pointerup',end);canvas.addEventListener('pointercancel',end);
}
function tips(){
 $('tips').textContent=appState.brush?'Кисть: ЛКМ · «Отменить» возвращает мазок':appState.mode==='graph'?'Перетащи узел · задавай входы и проверяй переходы':'ЛКМ: орбита · ПКМ: панорама · Колесо: зум · W/E/R: трансформация';
}
function clip(){return appState.clips[appState.active]}
function syncClock(){
 const t=appState.t;$('seek').value=t;$('timecode').textContent=fixed(t)+' / '+fixed(clip()?.duration??0)+' с';
}
function syncTimeline(rebuild=false){
 if(rebuild){const list=$('clips');list.replaceChildren(...appState.clips.map((c,i)=>option(i,c.name)));list.value=String(appState.active)}
 $('play').textContent=appState.playing?'Ⅱ':'▶';
 const c=clip();$('seek').max=Math.max(.001,c?.duration??0);$('seek').disabled=!c;$('play').disabled=!c;$('key').disabled=!c||!appState.sel;$('delkey').disabled=$('key').disabled;syncClock();
 const markers=$('markers');markers.replaceChildren();
 const o=appState.sel, tracks=c&&o?c.tracks.filter(t=>[o.uuid,o.name].some(n=>n&&t.name.startsWith(n+'.'))):[];
 const ts=[...new Set(tracks.flatMap(t=>Array.from(t.times)))].sort((a,b)=>a-b);
 for(const t of ts.slice(0,2000)){const mark=button('',()=>{appState.playing=false;applyTime(t);syncTimeline()});mark.className='marker';mark.style.left=(100*t/Math.max(.001,c.duration))+'%';mark.title='Ключ '+fixed(t)+' с';markers.append(mark)}
 $('keyInfo').textContent=(o?.name??'Нет выбора')+' · '+tracks.length+' дорож. · '+ts.length+' ключ. · Space: играть/пауза';
}
function applyTime(t){
 const c=clip();if(!c||!appState.mixer)return;
 t=T.MathUtils.clamp(t,0,c.duration);appState.t=t;
 const a=appState.action??appState.mixer.clipAction(c);appState.action=a;a.enabled=true;a.play();a.paused=true;a.time=t;appState.mixer.update(0);a.paused=!appState.playing;syncClock();syncProps();invalidate();
}
function chooseClip(index,play=false){
 if(!appState.clips[index])return;
 stopToBase();appState.active=index;appState.t=0;appState.playing=play;applyTime(0);syncTimeline(true);
}
function togglePlay(){if(!clip())return;appState.playing=!appState.playing;applyTime(appState.t);syncTimeline()}
function keyEdit(remove){
 const o=appState.sel,c=clip();if(!o||!c)return;
 const time=appState.t,newPose=pose(o);appState.playing=false;
 appState.action?.stop();appState.mixer.uncacheClip(c);appState.action=null;restoreQuiet(o,newPose);
 for(const prop of ['position','quaternion','scale']){
  if(!remove)upsertTrack(c,o,prop,time);
  else{
   const i=c.tracks.findIndex(t=>t.name===o.uuid+'.'+prop||t.name===o.name+'.'+prop),t=c.tracks[i];if(!t)continue;
   const size=t.getValueSize(),times=[],values=[];
   t.times.forEach((v,j)=>{if(Math.abs(v-time)>=1e-4){times.push(v);values.push(...t.values.slice(j*size,(j+1)*size))}});
   if(times.length)c.tracks[i]=new t.constructor(t.name,times,values,t.getInterpolation());else c.tracks.splice(i,1);
  }
 }
 if(!remove)applyTime(time);syncTimeline();invalidate();status((remove?'Удаление ключей: ':'Поза записана: ')+fixed(time)+' с');
}
function modal(title,spec){
 return new Promise((resolve,reject)=>{
  const d=$('dialog');if(d.open)return reject(Error('Сначала закрой текущее окно'));
  $('dialogTitle').textContent=title;const f=$('fields');f.replaceChildren();let fields={};
  for(const [id,label,config] of spec){
   const l=el('label',label);let input;
   if(Array.isArray(config)){input=el('select');input.append(...config.map(x=>Array.isArray(x)?option(...x):option(x)))}
   else{input=el('input');input.type=config?.type??'text';input.value=config?.value??'';if(config?.pattern)input.pattern=config.pattern;input.required=Boolean(config?.required);if(config?.min!==undefined)input.min=config.min;if(config?.max!==undefined)input.max=config.max;input.step=config?.step??'any';if(config?.maxLength)input.maxLength=config.maxLength}
   input.setAttribute('aria-label',label);l.append(input);f.append(l);fields[id]=input;
  }
  d.returnValue='';d.addEventListener('close',()=>resolve(d.returnValue==='ok'?Object.fromEntries(Object.entries(fields).map(([id,input])=>[id,input.value])):null),{once:true});d.showModal();
 });
}
function download(name,data,type){
 const url=URL.createObjectURL(new Blob([data],{type})),a=el('a');a.href=url;a.download=name;document.body.append(a);a.click();a.remove();setTimeout(()=>URL.revokeObjectURL(url),120000);
}
let graphSelected='idle', preview=null, previewState=null;
function changeGraph(next){
 appState.graph=validate(next);if(!Object.hasOwn(appState.graph.states,graphSelected))graphSelected=appState.graph.entry;
 preview=new Preview(appState.graph);previewState=preview.reset();graphControls();drawGraph();
 if(appState.mode==='graph')drawGraphInspector();
}
const position=(g,k,i)=>{const a=g.states[k].position??[25+(i%5)*200,40+Math.floor(i/5)*65];return [T.MathUtils.clamp(a[0],0,1040),T.MathUtils.clamp(a[1],0,725)]};
const ns='http://www.w3.org/2000/svg';
function svg(t,attributes){const o=document.createElementNS(ns,t);for(const [k,v] of Object.entries(attributes))o.setAttribute(k,v);return o}
function drawEdges(g){
 const edges=$('edges');edges.replaceChildren();
 const defs=svg('defs',{}),marker=svg('marker',{id:'arrow',markerWidth:7,markerHeight:7,refX:6,refY:3.5,orient:'auto',markerUnits:'strokeWidth'});marker.append(svg('path',{d:'M 0 0 L 7 3.5 L 0 7 z',fill:'#82b7e7'}));defs.append(marker);edges.append(defs);
 const keys=Object.keys(g.states), pts=Object.fromEntries(keys.map((k,i)=>[k,position(g,k,i)]));
 for(const tr of g.transitions){
  const [x,y]=pts[tr.from], [u,v]=pts[tr.to];const forward=u>=x, a=x+(forward?148:0),b=u+(forward?-4:152), ya=y+(forward?18:32), yb=v+(forward?18:32);
  const h=Math.min(100,30+Math.abs(a-b)/3),s=forward?1:-1;
  const path=tr.from===tr.to?'M '+(x+135)+' '+(y+12)+' C '+(x+200)+' '+(y-28)+' '+(x+200)+' '+(y+68)+' '+(x+145)+' '+(y+36):
    'M '+a+' '+ya+' C '+(a+h*s)+' '+ya+' '+(b-h*s)+' '+yb+' '+b+' '+yb;
  edges.append(svg('path',{class:'edge',d:path,'marker-end':'url(#arrow)'}));
 }
}
function drawGraph(){
 const g=appState.graph;if(!g)return;const nodes=$('nodes');nodes.replaceChildren();drawEdges(g);
 Object.entries(g.states).forEach(([k,s],i)=>{
  let [x,y]=position(g,k,i);const node=el('button',k+(g.entry===k?'  · START':''),'node');node.type='button';node.append(el('small',s.clip));
  node.classList.toggle('on',graphSelected===k);node.classList.toggle('active',previewState?.state===k);
  node.style.left=x+'px';node.style.top=y+'px';
  let drag=null, moved=false;
  node.addEventListener('pointerdown',e=>{if(e.button!==0)return;drag=[e.clientX,e.clientY,x,y];moved=false;node.setPointerCapture(e.pointerId)});
  node.addEventListener('pointermove',e=>{if(!drag)return;if(Math.hypot(e.clientX-drag[0],e.clientY-drag[1])<3&&!moved)return;moved=true;
   s.position=[x=T.MathUtils.clamp(Math.round(drag[2]+e.clientX-drag[0]),0,1040),y=T.MathUtils.clamp(Math.round(drag[3]+e.clientY-drag[1]),0,725)];node.style.left=x+'px';node.style.top=y+'px';drawEdges(g)
  });
  node.addEventListener('pointerup',()=>{drag=null});node.addEventListener('pointercancel',()=>{drag=null});
  node.onclick=e=>{if(moved&&e.detail>0)return;graphSelected=k;drawGraph();drawGraphInspector()};
  nodes.append(node);
 });
 $('graphResult').textContent=previewState?previewState.state+' · '+fixed(previewState.elapsed)+' с':'';
}
function graphControls(){
 const g=appState.graph;$('kind').value=g.kind;
 const parent=$('graphInputs');parent.replaceChildren();
 for(const [key,data] of Object.entries(g.inputs)){
  const input=el('input');input.type=data.type==='bool'?'checkbox':data.type==='number'?'number':'text';input.step='any';input.dataset.input=key;
  if(data.type==='bool')input.checked=data.default;else input.value=data.default;
  const label=el('label',key);label.append(input);parent.append(label);
 }
}
function graphPreview(reset){
 const known=Object.fromEntries(Array.from($('graphInputs').querySelectorAll('input'),i=>[i.dataset.input,i.type==='checkbox'?i.checked:i.type==='number'?i.valueAsNumber:i.value]));
 if(reset)graphControls();
 const last=previewState?.clip;previewState=reset?preview.reset():preview.tick(known,.25);
 const n=appState.clips.findIndex(c=>c.name===previewState.clip);
 if(n!==-1&&(reset||previewState.transition||last!==previewState.clip||!appState.action))chooseClip(n,true);
 if(n===-1)status('В модели нет клипа «'+previewState.clip+'». Граф проверен без проигрывания.',true);
 else status('Клип блюпринта: '+previewState.clip);
 drawGraph();
}
const idSpec={required:true,pattern:'[a-z][a-z0-9_]{0,47}',maxLength:48};
function clipChoices(){return [...new Set(appState.clips.map(c=>c.name).concat(['Idle','Alert','Run','DoorOpen','Drive']))]}
function drawGraphInspector(){
 propBoxes=[];$('insTitle').textContent='Блюпринт';const ins=$('ins');ins.replaceChildren();
 const g=appState.graph,s=g?.states[graphSelected];if(!s)return;
 ins.append(el('strong',graphSelected));
 const selectClip=el('select');selectClip.append(...[...new Set([s.clip,...clipChoices()])].map(x=>option(x)));selectClip.value=s.clip;selectClip.onchange=()=>attempt(()=>{const n=structuredClone(g);n.states[graphSelected].clip=selectClip.value;changeGraph(n)});
 const settings=group('Состояние');settings.append(el('div','Клип'),row(selectClip),row(button('Сделать входным',()=>changeGraph({...g,entry:graphSelected})),button('Удалить',()=>{
  if(Object.keys(g.states).length<2)throw Error('Нужно хотя бы одно состояние');const d=structuredClone(g);delete d.states[graphSelected];d.transitions=d.transitions.filter(t=>t.from!==graphSelected&&t.to!==graphSelected);if(d.entry===graphSelected)d.entry=Object.keys(d.states)[0];changeGraph(d);
 })));
 const transitions=group('Переходы по приоритету');
 transitions.append(button('+ Переход отсюда',async()=>{
  const data=await modal('Переход из '+graphSelected,[['to','К состоянию',Object.keys(g.states)],['input','Проверять',[['','Без условия'],'elapsed',...Object.keys(g.inputs)]],['op','Сравнение',['==','!=','<','<=','>','>=']],['raw','Значение (true / false / число / текст)',{value:'true'}]]);
  if(!data)return;
  const t={from:graphSelected,to:data.to,when:[]};
  if(data.input){
   const type=g.inputs[data.input]?.type??'number';
   const raw=data.raw;
   if(type==='bool'&&!['true','false'].includes(raw))throw Error('Для bool нужно true или false');
   if(type==='number'&&!raw.trim())throw Error('Нужно число');
   t.when.push({input:data.input,op:data.op,value:type==='bool'?raw==='true':type==='number'?Number(raw):raw});
  }
  changeGraph({...g,transitions:[...g.transitions,t]});
 }));
 g.transitions.forEach((t,i)=>{
  if(t.from!==graphSelected)return;
  const r=el('div',undefined,'edgeitem group'), detail=t.when.map(w=>w.input+' '+w.op+' '+w.value).join(' и ')||'всегда';
  const up=button('↑',()=>{const j=g.transitions.findLastIndex((x,k)=>k<i&&x.from===t.from);if(j<0)return;const a=[...g.transitions];[a[j],a[i]]=[a[i],a[j]];changeGraph({...g,transitions:a})});up.title='Выше по приоритету';
  const remove=button('×',()=>changeGraph({...g,transitions:g.transitions.filter((_,k)=>k!==i)}));remove.title='Удалить переход';
  r.append(el('span','→ '+t.to+' · '+detail),up,remove);transitions.append(r)
 });
 ins.append(settings,transitions,el('p','Граф работает только в предпросмотре Studio. Он не исполняет скрипты Lost Zone.'));
}

function mode(name){
 appState.mode=name;document.querySelectorAll('nav button').forEach(b=>b.classList.toggle('on',b.dataset.mode===name));$('timeline').hidden=name!=='animation';$('blueprint').hidden=name!=='graph';
 if(name==='model')stopToBase();if(name==='animation'&&appState.root)applyTime(appState.t);
 setBrush(null);if(name==='graph')drawGraph();tips();
}
on('frame',frame);on('grid',()=>{if(gfx){gfx.grid.visible=!gfx.grid.visible;$('grid').classList.toggle('on',gfx.grid.visible);invalidate()}});
on('wire',()=>setWire(!appState.wire));on('bones',()=>{appState.skeleton=!appState.skeleton;$('bones').classList.toggle('on',appState.skeleton);if(gfx)reloadBones()});
on('play',togglePlay);on('newclip',async()=>{
 const v=await modal('Новый клип',[['name','Имя клипа',{required:true,maxLength:96,value:'NewClip'}],['duration','Длительность, с',{type:'number',required:true,value:2,min:.1,max:120}]]);
 if(!v)return;const name=v.name.trim();if(!name||appState.clips.some(c=>c.name===name))throw Error('Имя клипа пустое или уже используется');
 appState.clips.push(new T.AnimationClip(name,Number(v.duration),[]));chooseClip(appState.clips.length-1);status('Добавляй ключи на новом клипе.');
});
on('key',()=>keyEdit(false));on('delkey',()=>keyEdit(true));
$('seek').oninput=()=>{appState.playing=false;applyTime(Number($('seek').value));$('play').textContent='▶'};
$('clips').onchange=()=>chooseClip(Number($('clips').value));
on('template',async()=>{
 const d=await modal('Сцена из шаблона',[['kind','Тип',[['mutant','Мутант'],['npc','NPC'],['vehicle','Транспорт']]]]);
 if(d){install(createTemplate(d.kind),'Шаблон / '+d.kind);changeGraph(templateGraph(d.kind))}
});
on('import',()=>$('file').click());
$('file').onchange=()=>attempt(async()=>{
 const f=$('file').files[0];$('file').value='';if(!f)return;if(f.size>192*1024*1024)throw Error('Лимит файла 192 МБ');
 status('Загрузка '+f.name+'…');const bytes=await f.arrayBuffer();validateGlb(bytes);
 const data=await new GLTFLoader().parseAsync(bytes,'');install(data,f.name);
});
on('export',async()=>{
 if(!appState.root)throw Error('Нет модели для экспорта');
 const before=appState.t,was=appState.playing,wire=appState.wire;stopToBase();setWire(false);status('Готовлю GLB…');
 try{
  const c=appState.clips.filter(c=>c.tracks.length);const out=await new GLTFExporter().parseAsync(appState.root,{binary:true,animations:c,trs:true,onlyVisible:false,maxTextureSize:4096});
  const name=($('assetName').textContent.replace(/\.glb$/i,'').replace(/[^a-zA-Z0-9а-яА-ЯёЁ._ -]/g,'').trim()||'Asset')+'-studio.glb';
  download(name,out,'model/gltf-binary');status('GLB готов: '+fixed(out.byteLength/1048576)+' МБ, '+c.length+' клип.');
 }finally{setWire(wire);if(appState.mode!=='model'){appState.playing=was;applyTime(before)}syncTimeline()}
});
on('addstate',async()=>{
 const d=await modal('Добавить состояние',[['id','ID (латиница, например patrol)',idSpec],['clip','Клип',clipChoices()]]);if(!d)return;
 const g=appState.graph;if(Object.hasOwn(g.states,d.id))throw Error('Состояние уже есть');
 graphSelected=d.id;changeGraph({...g,states:{...g.states,[d.id]:{clip:d.clip}}});
});
on('addinput',async()=>{
 const d=await modal('Добавить вход',[['id','ID (латиница, например danger)',idSpec],['type','Тип',['bool','number','string']]]);
 if(!d)return;const g=appState.graph;if(Object.hasOwn(g.inputs,d.id))throw Error('Вход уже есть');
 changeGraph({...g,inputs:{...g.inputs,[d.id]:{type:d.type,default:{bool:false,number:0,string:''}[d.type]}}});
});
on('graphOpen',()=>$('graphFile').click());$('graphFile').onchange=()=>attempt(async()=>{
 const f=$('graphFile').files[0];$('graphFile').value='';if(!f)return;if(f.size>1024*1024)throw Error('Лимит блюпринта 1 МБ');changeGraph(JSON.parse(await f.text()));status('Блюпринт открыт: '+f.name);
});
on('graphSave',()=>{download('lost-zone.blueprint.json',JSON.stringify(validate(appState.graph),null,2)+'\n','application/json');status('Блюпринт проверен и выгружен в JSON')});
on('graphReset',()=>graphPreview(true));on('graphTick',()=>graphPreview(false));$('kind').onchange=()=>changeGraph({...appState.graph,kind:$('kind').value});
document.querySelectorAll('nav button').forEach(b=>b.onclick=()=>attempt(()=>mode(b.dataset.mode)));
window.addEventListener('keydown',e=>{
 if(e.target.matches('input,select,textarea,button')||$('dialog').open)return;
 if((e.ctrlKey||e.metaKey)&&e.code==='KeyZ'){e.preventDefault();history(e.shiftKey);return}
 if(e.ctrlKey||e.metaKey||e.altKey||appState.mode==='graph')return;
 if(e.code==='Space'&&appState.mode==='animation'){e.preventDefault();togglePlay()}
 if(['KeyW','KeyE','KeyR'].includes(e.code))setTool({KeyW:'translate',KeyE:'rotate',KeyR:'scale'}[e.code]);
});
changeGraph(templateGraph('mutant'));
try{bootGraphics();install(createTemplate('mutant'),'Шаблон / мутант');mode('model');$('grid').classList.add('on')}
catch(e){status('3D не запустилось: '+e.message,true);$('tips').textContent='WebGL недоступен. Блюпринты можно редактировать отдельно.';console.error(e)}
