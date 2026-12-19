// Auto Compose: the small editors for what the user makes themselves. The wave of a drawn LFO, a
// scale of their own, a chord of their own, and the settings of the page (its size, whether a bend
// is heard while it is pulled, which key does what).
import React,{useState,useRef,useEffect} from 'react';
import {X,Trash2,Plus} from 'lucide-react';
import {Segmented,Toggle} from '../system/components.jsx';
import {clamp,KEYS,defaultWave,WAVE_STEPS,scaleOf,cleanSteps,cleanChord,customChords,CHORD_TYPES} from './model.js';
import {local,UI_SIZES,ACTIONS,keysOf} from './settings.js';
// ------------------------------------------------------------------ the wave of a drawn LFO
// One cycle as sixteen values. A drag draws them; the buttons start from a shape that is known.
const READY={Sine:()=>defaultWave(),Triangle:()=>Array.from({length:WAVE_STEPS},(_,i)=>{const p=i/WAVE_STEPS;return Math.round((p<.25?4*p:p<.75?2-4*p:4*p-4)*100)/100;}),Saw:()=>Array.from({length:WAVE_STEPS},(_,i)=>Math.round((i<WAVE_STEPS/2?2*i/WAVE_STEPS:2*i/WAVE_STEPS-2)*100)/100),Square:()=>Array.from({length:WAVE_STEPS},(_,i)=>i<WAVE_STEPS/2?1:-1),Steps:()=>Array.from({length:WAVE_STEPS},(_,i)=>[0,.5,1,.5,0,-.5,-1,-.5][Math.floor(i/2)])};
export function WaveEditor({note,patch,endGesture,onClose}){
 const W=256,H=96;const wave=note.vib&&note.vib.wave&&note.vib.wave.length?note.vib.wave:defaultWave();const n=wave.length;const bw=W/n;const work=useRef(null);
 const write=(next,commit)=>patch([note.id],x=>x.vib?{...x,vib:{...x.vib,shape:4,wave:next}}:x,{commit});
 const at=(e)=>{const r=e.currentTarget.getBoundingClientRect();return {i:clamp(Math.floor(local(e.clientX-r.left)/bw),0,n-1),v:clamp(Math.round((1-2*local(e.clientY-r.top)/H)*20)/20,-1,1)};};
 const paint=(e)=>{const d=work.current;if(!d)return;const m=at(e);const a=Math.min(d.last,m.i),b=Math.max(d.last,m.i);// a fast drag fills the bars it passed over
  for(let i=a;i<=b;i++)d.wave[i]=d.last===m.i?m.v:Math.round((d.v+(m.v-d.v)*(i-d.last)/(m.i-d.last))*20)/20;d.last=m.i;d.v=m.v;write([...d.wave],false);};
 const down=(e)=>{if(e.button!==0)return;e.currentTarget.setPointerCapture(e.pointerId);const m=at(e);work.current={wave:[...wave],last:m.i,v:m.v};paint(e);};
 const up=()=>{if(work.current){work.current=null;endGesture();}};
 const nudge=(i,by)=>write(wave.map((v,k)=>k===i?clamp(Math.round((v+by)*20)/20,-1,1):v),true);
 return <div className="popover wave-editor" role="dialog" aria-label="The wave of the LFO">
  <div className="panel-head"><h3>LFO wave <small>one cycle</small></h3><button type="button" className="icon-button small" aria-label="Close" onClick={onClose}><X size={12}/></button></div>
  <svg className="wave-draw" viewBox={`0 0 ${W} ${H}`} width={W} height={H} role="group" aria-label="Draw one cycle of the LFO" onPointerDown={down} onPointerMove={paint} onPointerUp={up} onPointerCancel={up}>
   <line x1="0" x2={W} y1={H/2} y2={H/2} className="wave-mid"/>
   {wave.map((v,i)=>{const y=H/2-v*(H/2-3);return <g key={i}><rect x={i*bw+1} y={Math.min(y,H/2)} width={bw-2} height={Math.max(1,Math.abs(y-H/2))} className="wave-bar"/>
    <rect x={i*bw} y="0" width={bw} height={H} className="wave-hit" role="slider" tabIndex={0} aria-label={`Step ${i+1}`} aria-valuemin={-1} aria-valuemax={1} aria-valuenow={v} data-step={i} onKeyDown={e=>{if(e.key==='ArrowUp'){nudge(i,.05);e.preventDefault();e.stopPropagation();}else if(e.key==='ArrowDown'){nudge(i,-.05);e.preventDefault();e.stopPropagation();}}}/></g>;})}
   <path className="wave-line" d={wave.map((v,i)=>`${i?'L':'M'}${(i*bw+bw/2).toFixed(1)},${(H/2-v*(H/2-3)).toFixed(1)}`).join('')+`L${W+bw/2},${(H/2-wave[0]*(H/2-3)).toFixed(1)}`}/>
  </svg>
  <div className="wave-ready" role="group" aria-label="Start from">{Object.keys(READY).map(k=><button key={k} type="button" className="text-button" data-wave={k} onClick={()=>write(READY[k](),true)}>{k}</button>)}</div>
  <p className="hint">Drag across the bars to draw one cycle. The depth, the number of cycles and where the LFO runs are set on the note, as for the other shapes.</p>
 </div>;
}
// ------------------------------------------------------------------ a scale of the user's own
// Twelve notes above the key note, each in the scale or not. A scale can be used in this clip only,
// or saved by name so that it stands in the list of scales in every project.
export function ScalePanel({doc,mine,onUse,onSave,onDelete,onClose}){
 const now=scaleOf(doc);const [steps,setSteps]=useState(()=>now.steps.length===12?[0,2,4,5,7,9,11]:now.steps);const [name,setName]=useState(()=>doc.scale==='custom'?now.name:'');const key=doc.key||0;
 const toggle=(i)=>{if(i===0)return;setSteps(s=>cleanSteps(s.includes(i)?s.filter(x=>x!==i):[...s,i]));};
 const ok=steps.length>=2;const known=mine.find(s=>s.name===name.trim());
 return <div className="popover scale-panel" role="dialog" aria-label="Your scales">
  <div className="panel-head"><h3>Your scales</h3><button type="button" className="icon-button small" aria-label="Close" onClick={onClose}><X size={12}/></button></div>
  <div className="step-row" role="group" aria-label="Notes of the scale">{Array.from({length:12},(_,i)=><button key={i} type="button" className={'step'+(steps.includes(i)?' on':'')+(i===0?' root':'')} aria-pressed={steps.includes(i)} aria-label={`${KEYS[(key+i)%12]}${i===0?', the key note':''}`} data-step={i} disabled={i===0} onClick={()=>toggle(i)}>{KEYS[(key+i)%12]}</button>)}</div>
  <p className="hint">{steps.length} notes, shown in {KEYS[key]}. {steps.length===7?'Chords of the key are built from it.':'Chords of the key need seven notes: with this scale they come from the major or minor scale it is closest to.'}</p>
  <div className="saved-new"><span className="num-box"><input type="text" aria-label="Name of the scale" placeholder="Name" maxLength={24} value={name} onChange={e=>setName(e.target.value)} onKeyDown={e=>{if(e.key==='Enter'&&ok&&name.trim())onSave(name.trim(),steps);e.stopPropagation();}}/></span>
   <button type="button" className="text-button" data-id="scaleSave" disabled={!ok||!name.trim()} title={known?`Replace "${known.name}"`:'Keep it in the list of scales, in every project'} onClick={()=>onSave(name.trim(),steps)}>{known?'Replace':'Save'}</button>
   <button type="button" className="text-button" data-id="scaleUse" disabled={!ok} title="Use it in this clip without saving it" onClick={()=>onUse(name.trim()||'Your scale',steps)}>Use</button></div>
  {mine.length>0&&<ul className="saved-list">{mine.map(s=><li key={s.name}><button type="button" className="saved-item" data-scale={s.name} title="Use this scale, and show it above" onClick={()=>{setSteps(s.steps);setName(s.name);onUse(s.name,s.steps);}}><b>{s.name}</b><small>{s.steps.map(x=>KEYS[(key+x)%12]).join(' ')}</small></button><button type="button" className="icon-button small" aria-label={`Delete ${s.name}`} onClick={()=>onDelete(s.name)}><X size={10}/></button></li>)}</ul>}
 </div>;
}
// ------------------------------------------------------------------ a chord of the user's own
// What is written after the root, and the notes above the root. It joins the kinds of chord: on
// the wheel, in the stamp, and among the chords found from notes.
const INTERVALS=[[1,'♭2'],[2,'2'],[3,'♭3'],[4,'3'],[5,'4'],[6,'♭5'],[7,'5'],[8,'♯5'],[9,'6'],[10,'♭7'],[11,'7'],[13,'♭9'],[14,'9'],[15,'♯9'],[17,'11'],[18,'♯11'],[20,'♭13'],[21,'13']];
export function ChordMaker({picked,root,onAdd,onDelete}){
 const [semis,setSemis]=useState([4,7]);const [suffix,setSuffix]=useState('');const list=customChords();
 const toggle=(x)=>setSemis(s=>s.includes(x)?s.filter(y=>y!==x):[...s,x].sort((a,b)=>a-b));
 const made=cleanChord({suffix,semis});const clash=made&&list.some(t=>t.id===made.id);
 // The same notes as a chord there is already: it would be found under that name, so it is not added twice.
 const known=CHORD_TYPES.find(t=>t.semis.length===semis.length+1&&t.semis.slice(1).every((x,i)=>x===semis[i]));
 // The selected notes as a chord: everything above the lowest of them.
 const fromNotes=()=>{const low=Math.min(...picked);const got=[...new Set(picked.map(p=>p-low).filter(x=>x>0).map(x=>x>21?12+x%12:x))].filter(x=>INTERVALS.some(i=>i[0]===x));if(got.length)setSemis(got.sort((a,b)=>a-b));};
 return <div className="saved chord-maker" role="group" aria-label="Your chords">
  <div className="interval-row" role="group" aria-label="Notes above the root">{INTERVALS.map(([x,label])=><button key={x} type="button" className={'step'+(semis.includes(x)?' on':'')} aria-pressed={semis.includes(x)} aria-label={`${label} above the root`} data-interval={x} onClick={()=>toggle(x)}>{label}</button>)}</div>
  <div className="saved-new"><span className="num-box"><em>{KEYS[root]}</em><input type="text" aria-label="What is written after the root" placeholder="name, as in sus2add6" maxLength={12} value={suffix} onChange={e=>setSuffix(e.target.value)} onKeyDown={e=>{if(e.key==='Enter'&&made&&!clash)onAdd(made);e.stopPropagation();}}/></span>
   <button type="button" className="text-button" data-id="chordSave" disabled={!made||clash||!!known||list.length>=24} title={known?`These notes are the chord ${KEYS[root]}${known.suffix||' major'} already`:clash?'You have this chord already':'Keep this chord: it joins the wheel, the stamp and the chords found from notes'} onClick={()=>{onAdd(made);setSuffix('');}}><Plus size={12}/> Add</button></div>
  {known&&<p className="hint" data-id="chordKnown">These notes are {KEYS[root]}{known.suffix||' major'} already{known.own?', one of yours':''}.</p>}
  {picked.length>1&&<button type="button" className="text-link" data-id="chordFromNotes" onClick={fromNotes}>Take the notes selected in the roll</button>}
  {list.length?<ul className="saved-list">{list.map(t=><li key={t.id}><span className="saved-item" data-own={t.id}><b>{KEYS[root]}{t.suffix}</b><small>{[0,...t.semis].map(x=>KEYS[(root+x)%12]).join(' ')}</small></span><button type="button" className="icon-button small" aria-label={`Delete the chord ${t.suffix}`} onClick={()=>onDelete(t.id)}><Trash2 size={10}/></button></li>)}</ul>:<p className="hint">A chord you add here stands on the last turn of the wheel's second ring, in every project.</p>}
 </div>;
}
// ------------------------------------------------------------------ the settings of the page
export function SettingsBlock({settings,change,follow,setFollow,onKey,onResetKeys}){
 const keys=keysOf(settings);const [waiting,setWaiting]=useState(null);
 // The next key pressed becomes the key of the action that waits for one.
 useEffect(()=>{if(!waiting)return;const on=(e)=>{e.preventDefault();e.stopPropagation();if(e.key==='Escape'){setWaiting(null);return;}const k=e.key.length===1?e.key.toLowerCase():'';if(/^[a-z0-9]$/.test(k)&&!e.ctrlKey&&!e.metaKey&&!e.altKey){onKey(waiting,k);setWaiting(null);}};
  window.addEventListener('keydown',on,true);return()=>window.removeEventListener('keydown',on,true);},[waiting,onKey]);
 const groups=[...new Set(ACTIONS.map(a=>a.group))];const changed=Object.keys(settings.keys||{}).length>0;
 return <div className="settings" role="group" aria-label="Settings">
  <div className="choice-row"><span>Size of the page</span><Segmented ariaLabel="Size of the page" size="sub" value={settings.scale} onChange={v=>change({scale:v})} items={UI_SIZES}/></div>
  <div className="toggles"><Toggle id="hearBends" label="Hear a bend while I drag it" value={settings.hearBends} onChange={v=>change({hearBends:!!v})}/><Toggle id="follow" label="Follow the playhead" value={follow} onChange={v=>setFollow(!!v)}/></div>
  <div className="keys-head"><h4>Keys</h4>{changed&&<button type="button" className="text-link" data-id="resetKeys" onClick={onResetKeys}>Back to the usual keys</button>}</div>
  {groups.map(g=><div key={g} className="key-group" role="group" aria-label={g}><span className="key-group-name">{g}</span><div className="key-grid">{ACTIONS.filter(a=>a.group===g).map(a=><button key={a.id} type="button" className={'key-set'+(waiting===a.id?' waiting':'')+(keys[a.id]!==a.key?' changed':'')} data-action={a.id} aria-label={`${a.name}: key ${keys[a.id].toUpperCase()}. Press to change it.`} title={waiting===a.id?'Press a letter or a digit (Esc: leave it)':'Press, then press the key it should have'} onClick={()=>setWaiting(waiting===a.id?null:a.id)}><span>{a.name}</span><kbd>{waiting===a.id?'…':keys[a.id].toUpperCase()}</kbd></button>)}</div></div>)}
  <p className="hint">A key that another action has changes hands with it. Keys with Ctrl, Shift or Alt, the arrows, Space and Esc stay as they are.</p>
 </div>;
}
