// Auto Compose: what the user sets for the page itself, the same in every project: how large the
// page is drawn, which key does what, whether a bend is heard while it is pulled, and the scales
// and chords they made themselves. The plugin keeps the text in a small file of the user's
// ({type:'settings', json}); the design preview keeps it in the browser. Nothing here touches the
// page: the browser suite imports this file directly.
import {cleanSteps,cleanChord} from './model.js';
// The size of the page. The page is drawn larger or smaller as a whole (CSS zoom on its root), so
// a length measured on the screen (a pointer position, a rectangle) is that many times a length of
// the page: `local` turns the one into the other.
export const ui={k:1};
export const local=(v)=>v/ui.k;
export const UI_SIZES=[{id:.9,label:'90%'},{id:1,label:'100%'},{id:1.1,label:'110%'},{id:1.25,label:'125%'},{id:1.5,label:'150%'},{id:1.75,label:'175%'},{id:2,label:'200%'}];
// What a single key can do, and the key it has until the user gives it another.
export const ACTIONS=[
 {id:'draw',name:'Pencil',key:'v',group:'Tools'},{id:'listen',name:'Listen',key:'h',group:'Tools'},{id:'point',name:'Bend',key:'p',group:'Tools'},{id:'select',name:'Select',key:'e',group:'Tools'},{id:'cut',name:'Cut',key:'c',group:'Tools'},{id:'brush',name:'Brush',key:'b',group:'Tools'},{id:'stamp',name:'Stamp',key:'s',group:'Tools'},
 {id:'ramp',name:'Ramp',key:'r',group:'Note tools'},{id:'lfo',name:'LFO',key:'l',group:'Note tools'},{id:'strum',name:'Strum',key:'g',group:'Note tools'},{id:'join',name:'Join',key:'j',group:'Note tools'},{id:'chop',name:'Chop',key:'k',group:'Note tools'},{id:'detune',name:'Detune',key:'u',group:'Note tools'},{id:'arp',name:'Arp',key:'a',group:'Note tools'},{id:'quantize',name:'Quantize',key:'q',group:'Note tools'},{id:'vary',name:'Vary',key:'y',group:'Note tools'},
 {id:'erase',name:'Erase while held',key:'x',group:'View'},{id:'fit',name:'Fit the notes',key:'z',group:'View'},{id:'follow',name:'Follow the playhead',key:'f',group:'View'}];
export const DEFAULT_KEYS=Object.fromEntries(ACTIONS.map(a=>[a.id,a.key]));
const isKey=(k)=>typeof k==='string'&&/^[a-z0-9]$/.test(k);
export const defaultSettings=()=>({scale:1,hearBends:true,keys:{},scales:[],chords:[]});
// Settings as they are kept: whatever is not understood falls back to what a new page has.
export const readSettings=(text)=>{const out=defaultSettings();let d=null;try{d=typeof text==='string'?JSON.parse(text||'{}'):text;}catch(e){d=null;}if(!d||typeof d!=='object'||Array.isArray(d))return out;
 if(UI_SIZES.some(s=>s.id===+d.scale))out.scale=+d.scale;
 out.hearBends=d.hearBends!==false;
 if(d.arrange===true||d.arrange===false)out.arrange=d.arrange;
 const taken=new Set();
 if(d.keys&&typeof d.keys==='object')for(const a of ACTIONS){const k=d.keys[a.id];if(isKey(k)&&k!==a.key&&!taken.has(k)){out.keys[a.id]=k;taken.add(k);}}
 // Two actions never share a key. Where a text gives one action the key another still has, what was changed is taken back until none do.
 for(let guard=0;guard<ACTIONS.length;guard++){const keys={...DEFAULT_KEYS,...out.keys};const clash=ACTIONS.find(a=>ACTIONS.some(b=>b.id!==a.id&&keys[b.id]===keys[a.id])&&out.keys[a.id]!==undefined);if(!clash)break;delete out.keys[clash.id];}
 if(Array.isArray(d.scales))for(const s of d.scales){const steps=cleanSteps(s&&s.steps);const name=String(s&&s.name||'').trim().slice(0,24);if(name&&steps.length>=2&&out.scales.length<32&&!out.scales.some(x=>x.name===name))out.scales.push({name,steps});}
 if(Array.isArray(d.chords))for(const c of d.chords){const t=cleanChord(c);if(t&&out.chords.length<24&&!out.chords.some(x=>x.id===t.id))out.chords.push({id:t.id,name:t.name,suffix:t.suffix,semis:t.semis.slice(1)});}
 return out;};
export const writeSettings=(s)=>JSON.stringify({scale:s.scale,hearBends:s.hearBends,...(s.arrange===true||s.arrange===false?{arrange:s.arrange}:{}),keys:s.keys,scales:s.scales,chords:s.chords});
export const keysOf=(settings)=>({...DEFAULT_KEYS,...(settings&&settings.keys||{})});
// The action a key stands for. M was a second key for the pencil: it still is, until it is given to something.
const SECOND={m:'draw'};
export const actionOf=(settings,key)=>{const keys=keysOf(settings);return Object.keys(keys).find(a=>keys[a]===key)||SECOND[key]||null;};
// A key for an action. A key that another action has changes hands: that action gets the key this one had.
export const assignKey=(settings,action,key)=>{if(!isKey(key)||!(action in DEFAULT_KEYS))return {settings,swapped:null};const keys=keysOf(settings);const other=Object.keys(keys).find(a=>a!==action&&keys[a]===key)||null;
 const next={...keys,[action]:key};if(other)next[other]=keys[action];const changed={};for(const a of ACTIONS)if(next[a.id]!==a.key)changed[a.id]=next[a.id];return {settings:{...settings,keys:changed},swapped:other};};
