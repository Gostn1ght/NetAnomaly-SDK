import * as T from 'three';
export function createTemplate(kind){
 const root=new T.Group(); root.name=kind==='vehicle'?'Scout vehicle':kind==='npc'?'Field technician':'Prototype mutant';
 const g=(name,parent,x,y,z)=>{const a=new T.Group();a.name=name;a.position.set(x,y,z);parent.add(a);return a};
 const mat=(color,metalness=0,roughness=.72)=>new T.MeshStandardMaterial({color,metalness,roughness});
 const rubber=mat(0x282e30), tan=mat(0x68765b), cloth=mat(0x4a626d), olive=mat(0x505c45,.26), metal=mat(0x78838a,.6), dark=mat(0x374245,.38), hide=mat(0x51483e), scar=mat(0x593b35), bone=mat(0xc9b897), web=mat(0x252928), amber=new T.MeshStandardMaterial({color:0xe9a64a,emissive:0xbe682c,emissiveIntensity:.65,roughness:.48});
 const mesh=(name,p,shape,c,x,y,z,sx=1,sy=1,sz=1)=>{const m=new T.Mesh(shape,c);m.name=name;m.position.set(x,y,z);m.scale.set(sx,sy,sz);m.castShadow=true;m.receiveShadow=true;p.add(m);return m};
 const box=(n,p,c,x,y,z,sx,sy,sz)=>mesh(n,p,new T.BoxGeometry(1,1,1,3,3,3),c,x,y,z,sx,sy,sz);
 const oval=(n,p,c,x,y,z,sx,sy,sz)=>mesh(n,p,new T.IcosahedronGeometry(1,4),c,x,y,z,sx,sy,sz);
 const cyl=(n,p,c,x,y,z,r,h)=>mesh(n,p,new T.CylinderGeometry(r,r,h,28,4),c,x,y,z);
 const nodes={};let names;
 if(kind==='vehicle'){
  nodes.Body=g('Chassis',root,0,.53,0); const b=nodes.Body;
  box('Reinforced hull',b,olive,0,0,0,1.66,.53,2.7);box('Front bumper',b,dark,0,-.12,1.40,1.82,.24,.17);
  box('Armored cab',b,olive,0,.56,-.27,1.42,.78,1.28);box('Windshield',b,dark,0,.65,.38,1.21,.43,.045);
  box('Hood panel',b,tan,0,.25,.96,1.6,.12,.8);box('Roof rack',b,dark,0,1,-.28,1.54,.12,1.23);
  for(const s of [-1,1]){
   oval('Headlamp '+s,b,amber,s*.54,.044,1.37,.16,.12,.038);box('Side rail '+s,b,metal,s*.88,-.15,-.02,.08,.14,1.47);
   const p=g('Door '+s,b,s*.74,.53,.27);box('Door panel '+s,p,tan,s*.01,-.025,-.40,.06,.65,.79);box('Door handle '+s,p,dark,s*.055,.08,-.59,.05,.07,.17);
   if(s===1)nodes.Door=p;
   for(const z of [-.88,.9]){
    const axle=g('Axle '+s+' '+z,b,s*.86,-.11,z);
    for(const [name,c,r,h] of [['Tyre',rubber,.42,.29],['Rim',metal,.218,.323],['Hub',dark,.1,.34]]) cyl(name+' '+s+' '+z,axle,c,0,0,0,r,h).rotation.z=Math.PI/2;
    (nodes.Wheels??=[]).push(axle);
   }
  }names=['Idle','Drive','DoorOpen'];
 }else if(kind==='npc'){
  const b=nodes.Body=g('Pelvis',root,0,.92,0);
  oval('Utility jacket',b,cloth,0,.29,0,.30,.42,.18);box('Chest plate',b,tan,0,.38,.14,.42,.40,.10);
  box('Backpack',b,olive,0,.36,-.21,.36,.52,.19);box('Belt',b,dark,0,.06,0,.51,.09,.38);
  const h=nodes.Head=g('Neck',b,0,.68,0);oval('Helmet',h,olive,0,.14,0,.15,.166,.133);
  oval('Visor',h,dark,0,.141,.107,.116,.067,.042);oval('Filter',h,metal,.05,.055,.116,.057,.051,.056);
  for(const s of [-1,1]){
   const arm=g('Shoulder '+s,b,s*.29,.49,0);arm.rotation.z=s*.13;oval('Sleeve '+s,arm,cloth,s*.02,-.16,0,.083,.22,.082);
   const elbow=g('Elbow '+s,arm,s*.02,-.31,0);oval('Forearm '+s,elbow,cloth,0,-.09,.018,.062,.147,.068);oval('Glove '+s,elbow,rubber,0,-.215,.024,.052,.082,.046);nodes[s===1?'Right':'Left']=arm;
   const hip=g('Hip '+s,b,s*.125,-.09,0);oval('Cargo pants '+s,hip,olive,0,-.19,0,.111,.27,.112);box('Cargo pocket '+s,hip,dark,s*.072,-.18,.02,.1,.17,.13);
   const k=g('Knee '+s,hip,0,-.39,0);oval('Shin '+s,k,olive,0,-.15,0,.084,.205,.091);box('Boot '+s,k,rubber,0,-.39,.047,.155,.14,.30);nodes[s===1?'LegR':'LegL']=hip;
  } names=['Idle','Alert','Run'];
 }else{
  const b=nodes.Body=g('Spine',root,0,.89,0);
  oval('Chest',b,hide,0,.08,.09,.39,.45,.52);oval('Ribs',b,hide,0,-.05,-.28,.32,.32,.60);
  for(let i=0;i<8;i++){const f=oval('Scute '+i,b,scar,0,.50-i*.026,.37-i*.118,.11-i*.005,.072,.077);f.rotation.x=-.30}
  const head=nodes.Head=g('Neck',b,0,.21,.49);oval('Cranium',head,hide,0,0,.14,.23,.22,.27);oval('Muzzle',head,scar,0,-.11,.31,.16,.108,.19);oval('Nose',head,web,0,-.09,.49,.10,.043,.045);
  for(const s of [-1,1]){
   oval('Eye '+s,head,amber,.14*s,.048,.314,.043,.029,.035);oval('Ear '+s,head,scar,s*.17,.17,.055,.066,.094,.035);
   const fore=g('Front leg '+s,b,.287*s,.09,.29);oval('Forearm '+s,fore,hide,0,-.23,-.025,.126,.32,.122);
   const paw=g('Front paw '+s,fore,0,-.56,.04);oval('Paw '+s,paw,hide,0,-.092,.075,.121,.113,.18);
   const rear=g('Rear leg '+s,b,.235*s,-.06,-.55);oval('Haunch '+s,rear,hide,0,-.16,-.02,.154,.26,.18);
   const hock=g('Hock '+s,rear,0,-.28,-.10);oval('Shin '+s,hock,hide,0,-.21,.067,.080,.25,.089);oval('Hind paw '+s,hock,hide,0,-.44,.151,.078,.073,.13);
   for(let j=0;j<3;j++)oval('Claw '+s+' '+j,paw,(new T.MeshStandardMaterial({color:bone.color,roughness:.44})),(j-1)*.063,-.098,.214,.022,.035,.075);
   nodes[s===1?'Right':'Left']=fore;nodes[s===1?'LegR':'LegL']=rear;
  }
  const tail=g('Tail',b,0,-.03,-.74);oval('Tail base',tail,hide,0,-.12,-.20,.12,.11,.31);oval('Tail tip',tail,scar,0,-.22,-.48,.065,.066,.28);nodes.Tail=tail;names=['Idle','Alert','Run'];
 }
 function track(o,xyz){const vals=xyz.flatMap(([x,y,z])=>new T.Quaternion().setFromEuler(new T.Euler(o.rotation.x+x,o.rotation.y+y,o.rotation.z+z)).toArray());return new T.QuaternionKeyframeTrack(o.uuid+'.quaternion',[0,.4,.8],vals)}
 const swing=(o,a)=>track(o,[[a,0,0],[-a,0,0],[a,0,0]]);
 const clips=names.map((n,i)=>{
  let tr=[];
  if(kind==='vehicle'){
   if(i===2)tr=[track(nodes.Door,[[0,0,0],[0,-.95,0],[0,0,0]])];
   else if(i===1)tr=nodes.Wheels.map(w=>track(w,[[0,0,0],[1.55,0,0],[3.1,0,0]]));
   else tr=[swing(nodes.Body,.009)];
  }else if(i===0)tr=[swing(nodes.Body,.016),swing(nodes.Head,.038)];
  else if(i===1)tr=[track(nodes.Head,[[-.09,0,0],[-.27,.20,0],[-.09,0,0]])];
  else tr=[swing(nodes.Left,-.29),swing(nodes.Right,.29),swing(nodes.LegL,kind==='npc'?.42:.28),swing(nodes.LegR,kind==='npc'?-.42:-.28),swing(nodes.Body,.037)];
  return new T.AnimationClip(n,.8,tr);
 });
 return {scene:root,animations:clips};
}

export function paintVertices(mesh,point,radius,strength,normal){
 const a=mesh.geometry.getAttribute('position');
 if(!a||mesh.isSkinnedMesh||mesh.isInstancedMesh||!Number.isFinite(radius)||radius<=0||!Number.isFinite(strength))return 0;
 const v=new T.Vector3(),w=new T.Vector3(),direction=new T.Vector3(),destination=new T.Vector3();
 mesh.updateWorldMatrix(true,false);const inv=mesh.matrixWorld.clone().invert();let count=0;
 for(let i=0;i<a.count;i++){v.fromBufferAttribute(a,i);w.copy(v).applyMatrix4(mesh.matrixWorld);const f=1-w.distanceTo(point)/radius;if(f<=0)continue;
  direction.copy(normal).multiplyScalar(strength*f*f*(3-2*f));destination.copy(w).add(direction).applyMatrix4(inv);a.setXYZ(i,destination.x,destination.y,destination.z);count++;
 }
 if(count){a.needsUpdate=true;mesh.geometry.computeVertexNormals();mesh.geometry.computeBoundingSphere();mesh.geometry.computeBoundingBox()}
 return count;
}

export function validateGlb(buffer){
 if(!(buffer instanceof ArrayBuffer)||buffer.byteLength<20||buffer.byteLength>192*1024*1024)throw Error('Размер GLB вне диапазона (до 192 МБ)');
 const v=new DataView(buffer);
 if(v.getUint32(0,true)!==0x46546c67||v.getUint32(4,true)!==2||v.getUint32(8,true)!==buffer.byteLength)throw Error('Нужен корректный GLB версии 2');
 const size=v.getUint32(12,true);
 if(size===0||size>16*1024*1024||20+size>buffer.byteLength||v.getUint32(16,true)!==0x4e4f534a)throw Error('Неверный JSON-заголовок GLB');
 const meta=JSON.parse(new TextDecoder().decode(new Uint8Array(buffer,20,size)));
 for(const {uri} of [...(meta.buffers??[]),...(meta.images??[])])if(uri!==undefined&&(typeof uri!=='string'||!/^data:[^,]*,/i.test(uri)))throw Error('Текстуры и буферы должны быть встроены в GLB');
 if(!Array.isArray(meta.scenes)||!meta.scenes.length)throw Error('В GLB нет сцены');
}

export function upsertTrack(clip,object,property,time){
 if(!['position','quaternion','scale'].includes(property)||!Number.isFinite(time)||time<0)throw Error('Некорректный ключ');
 const key=object.uuid+'.'+property, cls=property==='quaternion'?T.QuaternionKeyframeTrack:T.VectorKeyframeTrack, data=object[property].toArray();
 const rows=[];const track=clip.tracks.find(t=>t.name===key||t.name===object.name+'.'+property);
 if(track&&track.getValueSize()!==data.length)throw Error('Этот трек нельзя редактировать. Создай новый клип.');
 if(track)for(let i=0;i<track.times.length;i++){if(Math.abs(track.times[i]-time)>1e-4)rows.push([track.times[i],Array.from(track.values.slice(i*data.length,(i+1)*data.length))])}
 rows.push([time,data]);rows.sort((a,b)=>a[0]-b[0]);const next=new cls(key,rows.map(r=>r[0]),rows.flatMap(r=>r[1]),track?.getInterpolation());
 if(track)clip.tracks.splice(clip.tracks.indexOf(track),1,next);else clip.tracks.push(next);
 clip.duration=Math.max(.001,clip.duration,time);
}
