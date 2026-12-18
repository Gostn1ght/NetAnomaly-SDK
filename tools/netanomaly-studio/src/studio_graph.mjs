// Data-only blueprint preview. No scripts or game execution.
const kinds=['npc','mutant','vehicle'], types=['bool','number','string'];
const own=(o,k)=>Object.hasOwn(o,k);
function bad(p,s){throw new TypeError(p+': '+s)}
function obj(o,p){if(!o||typeof o!=='object'||![null,Object.prototype].includes(Object.getPrototypeOf(o)))bad(p,'expected object');return o}
function keys(o,allowed,p){for(const k of Object.keys(o))if(!allowed.includes(k))bad(p,'unknown field '+k)}
function id(s,p){if(typeof s!=='string'||!/^[a-z][a-z0-9_]{0,47}$/.test(s)||['constructor','prototype'].includes(s))bad(p,'invalid ID');return s}
function array(a,n,p){if(!Array.isArray(a)||a.length>n)bad(p,'expected array (maximum '+n+')');return Array.from(a)}
function typed(v,t,p){if(t==='bool'&&typeof v==='boolean'||t==='number'&&Number.isFinite(v)||t==='string'&&typeof v==='string'&&v.length<=256)return v;bad(p,'expected '+t)}
export function validate(document){
 const d=obj(document,'blueprint');keys(d,['version','kind','entry','inputs','states','transitions'],'blueprint');
 if(d.version!==1)bad('version','expected 1');if(!kinds.includes(d.kind))bad('kind','expected npc, mutant or vehicle');
 const inputs={},states={},rawInputs=Object.entries(obj(d.inputs,'inputs')),rawStates=Object.entries(obj(d.states,'states'));
 if(rawInputs.length>32)bad('inputs','maximum 32');if(!rawStates.length||rawStates.length>128)bad('states','expected 1 to 128 entries');
 for(const [k,v] of rawInputs){const p='inputs.'+id(k,'input ID'),s=obj(v,p);keys(s,['type','default'],p);if(k==='elapsed'||!types.includes(s.type))bad(p,'reserved input or invalid type');inputs[k]={type:s.type,default:typed(s.default,s.type,p+'.default')}}
 for(const [k,v] of rawStates){const p='states.'+id(k,'state ID'),s=obj(v,p);keys(s,['clip','position'],p);if(typeof s.clip!=='string'||!s.clip.trim()||s.clip.length>128)bad(p+'.clip','expected nonempty clip name');states[k]={clip:s.clip};if(own(s,'position')){const a=array(s.position,2,p+'.position');if(a.length!==2||!a.every(n=>Number.isFinite(n)&&Math.abs(n)<=100000))bad(p+'.position','expected [x, y] in range ±100000');states[k].position=a}}
 function state(k,p){if(!own(states,id(k,p)))bad(p,'unknown state '+k);return k}
 const entry=state(d.entry,'entry');
 const transitions=array(d.transitions,512,'transitions').map((raw,i)=>{const p='transitions['+i+']',t=obj(raw,p);keys(t,['from','to','when'],p);return {from:state(t.from,p+'.from'),to:state(t.to,p+'.to'),when:array(own(t,'when')?t.when:[],16,p+'.when').map((rawTest,j)=>{const w=p+'.when['+j+']',s=obj(rawTest,w);keys(s,['input','op','value'],w);const input=id(s.input,w+'.input');if(input!=='elapsed'&&!own(inputs,input))bad(w,'unknown input '+input);const type=input==='elapsed'?'number':inputs[input].type;if(!(type==='number'?['==','!=','<','<=','>','>=']:['==','!=']).includes(s.op))bad(w,'invalid comparator for '+type);return {input,op:s.op,value:typed(s.value,type,w+'.value')}})}});
 return {version:1,kind:d.kind,entry,inputs,states,transitions};
}
function compare(a,op,b){switch(op){case '==':return a===b;case '!=':return a!==b;case '<':return a<b;case '<=':return a<=b;case '>':return a>b;case '>=':return a>=b;default:throw new Error('Unvalidated comparator')}}
export class Preview{
 #d;#values;#state;#elapsed;
 constructor(document){this.#d=validate(document);this.reset()}
 #snapshot(transition=null){return {state:this.#state,clip:this.#d.states[this.#state].clip,elapsed:this.#elapsed,transition}}
 reset(){this.#values=Object.fromEntries(Object.entries(this.#d.inputs).map(([k,v])=>[k,v.default]));this.#state=this.#d.entry;this.#elapsed=0;return this.#snapshot()}
 tick(updates={},dt=0){
  if(!Number.isFinite(dt)||dt<0)bad('dt','expected nonnegative seconds');const elapsed=this.#elapsed+dt;if(elapsed>86400)bad('dt','state elapsed exceeds one day');
  const values={...this.#values};for(const [k,v] of Object.entries(obj(updates,'updates'))){if(!own(this.#d.inputs,k))bad('updates','unknown input '+k);values[k]=typed(v,this.#d.inputs[k].type,'updates.'+k)}
  const index=this.#d.transitions.findIndex(t=>t.from===this.#state&&t.when.every(s=>compare(s.input==='elapsed'?elapsed:values[s.input],s.op,s.value)));
  let transition=null;this.#values=values;this.#elapsed=elapsed;if(index>=0){const {from,to}=this.#d.transitions[index];transition={from,to,index};this.#state=to;this.#elapsed=0}return this.#snapshot(transition);
 }
}
export function templateGraph(kind){
 const vehicle=kind==='vehicle', second=vehicle?'door':'alert', third=vehicle?'drive':'run';
 return {version:1,kind,entry:'idle',inputs:{trigger:{type:'bool',default:false},speed:{type:'number',default:0}},
 states:{idle:{clip:'Idle',position:[28,86]},[second]:{clip:vehicle?'DoorOpen':'Alert',position:[226,32]},[third]:{clip:vehicle?'Drive':'Run',position:[422,144]}},
 transitions:[{from:'idle',to:second,when:[{input:'trigger',op:'==',value:true}]},
 {from:second,to:'idle',when:[{input:'trigger',op:'==',value:false}]},
 {from:second,to:third,when:[{input:'elapsed',op:'>=',value:.5},{input:'speed',op:'>',value:1}]},
 {from:third,to:'idle',when:[{input:'trigger',op:'==',value:false}]}]};
}
