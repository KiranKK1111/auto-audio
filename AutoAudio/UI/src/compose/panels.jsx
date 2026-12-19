// Auto Compose: what stands around the roll. The expression lanes under the roll (velocity,
// pressure, slide, pan), the stamp card, the side tools with their few choices, and the MIDI-out
// and help popovers. (The chord panel is in wheel.jsx, the instrument rack in rack.jsx.)
import React,{useRef,useState,useEffect} from 'react';
import {X,Upload,Download,ChevronLeft} from 'lucide-react';
import {Dropdown,Segmented,Toggle} from '../system/components.jsx';
import {clamp,sortPoints,pitchName,chordFamilies,stampOf,stampChord,SHAPES,STRUMS,CHOPS,ARPS,ARP_RATES,RANGES,SWINGS,VARY_VEL,VARY_TIME} from './model.js';
import {local} from './settings.js';
import {SettingsBlock} from './extras.jsx';
// ------------------------------------------------------------------ the Stamp tool's card
// Which chord a click stamps: a family, a chord of that family, and how it is turned. The wheel
// over the roll changes the same three (plain, with Ctrl, with Shift).
export function StampCard({doc,st,setSt,root}){
 const {fam,type}=stampOf(st);const chord=stampChord(doc,root??60,st);const families=chordFamilies();
 return <div className="stamp-card" role="group" aria-label="Chord to stamp">
  <b className="stamp-name" title={chord.pitches.map(pitchName).join(' · ')}>{chord.name}</b>
  <Dropdown id="family" label="" compact value={Math.max(0,families.indexOf(fam))} choices={families.map(f=>f.name)} onChange={i=>setSt({family:families[i].id,type:families[i].types[0].id,inv:0})}/>
  <Dropdown id="chordType" label="" compact value={fam.types.indexOf(type)} choices={fam.types.map(t=>t.name)} onChange={i=>setSt({...st,type:fam.types[i].id,inv:0})}/>
  <button type="button" className="text-button" data-id="inversion" title="Turn the chord: its lowest note goes to the top (Shift + wheel)" onClick={()=>setSt({...st,inv:((st.inv||0)+1)%chord.inversions})}>{['Root','1st','2nd','3rd','4th'][st.inv||0]}</button>
 </div>;
}
// ------------------------------------------------------------------ side tools
// A small drawing of what each ready-made line does.
export function ShapeGlyph({id}){
 const d={scoop:'M2,15 C8,15 8,6 14,6 L22,6',fall:'M2,7 L12,7 C17,7 19,11 22,16',fromPrev:'M2,16 C9,16 9,6 15,6 L22,6',toNext:'M2,14 L9,14 C15,14 15,5 22,5',bend:'M2,15 C6,15 6,6 10,6 L14,6 C18,6 18,15 22,15',shake:'M2,13 C4,13 4,6 7,6 S10,13 12,13 15,6 17,6 20,13 22,13'}[id];
 return <svg viewBox="0 0 24 20" aria-hidden="true"><path d={d}/></svg>;
}
// The few choices of a side tool. Choosing one applies the tool with it, and it is what the
// tool's button does from then on.
export function ToolChoices({id,opts,run,mpe}){
 const row=(label,items,value,change)=><div className="choice-row"><span>{label}</span><Segmented ariaLabel={label} size="sub" value={value} onChange={change} items={items}/></div>;
 if(id==='ramp')return <div className="shapes">{SHAPES.map(sh=><button key={sh.id} type="button" className={'shape'+(opts.ramp===sh.id?' on':'')} data-shape={sh.id} title={sh.hint} onClick={()=>run('ramp',sh.id)}><ShapeGlyph id={sh.id}/><span>{sh.name}</span></button>)}</div>;
 if(id==='strum')return <>{row('Strum',STRUMS.map(s=>({id:s.id,label:s.name})),opts.strum.dir,v=>run('strum',{...opts.strum,dir:v}))}{row('Spread',[{id:.0625,label:'Tight'},{id:.125,label:'Medium'},{id:.25,label:'Wide'}],opts.strum.step,v=>run('strum',{...opts.strum,step:v}))}</>;
 if(id==='chop')return row('Pieces of',CHOPS.map(c=>({id:c.beats,label:c.name})),opts.chop,v=>run('chop',v));
 if(id==='detune')return <>{row('Voices',[2,3,5].map(v=>({id:v,label:String(v)})),opts.detune.voices,v=>run('detune',{...opts.detune,voices:v}))}{row('Spread',[8,15,30].map(v=>({id:v,label:`${v} cents`})),opts.detune.cents,v=>run('detune',{...opts.detune,cents:v}))}{!mpe&&<p className="hint warn">The piano and instruments set to MPE or to copies play these voices apart. For the host and the MIDI file they need one channel per note: choose MPE there.</p>}</>;
 if(id==='quantize')return <>{row('Swing',SWINGS,opts.quantize.swing,v=>run('quantize',{swing:v}))}<p className="hint">With swing, every second step of the grid comes late: 66% is close to a triplet feel.</p></>;
 if(id==='vary')return <>{row('Velocity',VARY_VEL,opts.vary.vel,v=>run('vary',{...opts.vary,vel:v}))}{row('Timing',VARY_TIME,opts.vary.time,v=>run('vary',{...opts.vary,time:v}))}<p className="hint">Every press makes other differences. Undo takes them back.</p></>;
 if(id==='arp')return <>{row('Pattern',ARPS.map(a=>({id:a.id,label:a.name})),opts.arp.pattern,v=>run('arp',{...opts.arp,pattern:v}))}{row('Step',ARP_RATES.map(a=>({id:a.beats,label:a.name})),opts.arp.rate,v=>run('arp',{...opts.arp,rate:v}))}</>;
 return null;
}
export function SideTools({tools,open,setOpen,opts,run,can,mpe,keys,top}){
 return <div className="side-tools" style={top?{top}:undefined} role="toolbar" aria-label="Note tools" aria-orientation="vertical">{tools.map(t=>{const Icon=t.icon;const off=!can(t.id);return <div key={t.id} className={'side-tool'+(open===t.id?' open':'')}>
   {t.pop&&<button type="button" className="side-more" aria-label={`${t.name}: choices`} aria-expanded={open===t.id} disabled={off} onClick={()=>setOpen(open===t.id?null:t.id)}><ChevronLeft size={10}/></button>}
   <button type="button" className="side-main" data-side={t.id} aria-label={t.name} title={`${t.name}: ${t.tip} (${keys[t.id]})`} disabled={off} onClick={()=>run(t.id)}><Icon size={15}/></button>
   {open===t.id&&<div className="side-pop" role="group" aria-label={`${t.name} choices`}><ToolChoices id={t.id} opts={opts} run={run} mpe={mpe}/></div>}
  </div>;})}</div>;
}
// ------------------------------------------------------------------ expression lanes
// Velocity is one value per note (a stem). Pressure, slide and pan are lines over the note: a
// click adds a point to the selected notes under the pointer (or to the note there, when none is
// selected), a drag paints points, a right-click removes a point and a right-drag wipes them.
const FIELD={pressure:'press',slide:'slide',pan:'pan',cc:'cc'};
export function Lane({kind,name,doc,sel,H,W,xOf,zoom,grid,patch,endGesture,setSel}){
 const drag=useRef(null);const top=4,span=H-8;
 const pos=(e)=>{const r=e.currentTarget.getBoundingClientRect();return {beat:local(e.clientX-r.left)/zoom.x,v:clamp(1-(local(e.clientY-r.top)-top)/span,0,1)};};
 const Y=(v)=>top+(1-v)*span;
 const lines=[.25,.5,.75].map(v=><line key={v} x1="0" x2={W} y1={Y(v)} y2={Y(v)} className={'lane-line'+(v===.5&&kind!=='velocity'&&kind!=='pressure'?' mid':'')}/>);
 if(kind==='velocity'){
  const move=(e)=>{if(!drag.current)return;const m=pos(e);let best=null;for(const n of doc.notes)if(Math.abs(n.s-m.beat)*zoom.x<10&&(!best||Math.abs(n.s-m.beat)<Math.abs(best.s-m.beat)))best=n;if(best){const ids=sel.includes(best.id)?sel:[best.id];if(!sel.includes(best.id))setSel([best.id]);patch(ids,n=>({...n,v:clamp(m.v,.01,1)}),{commit:false});}};
  const down=(e)=>{if(e.button!==0)return;e.currentTarget.setPointerCapture(e.pointerId);drag.current=true;move(e);};
  const up=()=>{drag.current=null;endGesture();};
  return <svg className="lane-svg velocity" width={W} height={H} role="group" aria-label="Velocity" onPointerDown={down} onPointerMove={move} onPointerUp={up} onPointerCancel={up}>{lines}{doc.notes.map(n=>{const y=Y(n.v);return <g key={n.id} className={sel.includes(n.id)?'selected':''}><line x1={xOf(n.s)+2.5} x2={xOf(n.s)+2.5} y1={H-4} y2={y} className="stem"/><circle cx={xOf(n.s)+2.5} cy={y} r="3.5" className="head"/></g>;})}</svg>;
 }
 const f=FIELD[kind];const step=Math.max(grid||0,1/16);
 const under=(beat)=>{const own=doc.notes.filter(n=>sel.includes(n.id)&&beat>=n.s-1e-6&&beat<=n.s+n.l+1e-6);if(own.length)return own;for(let i=doc.notes.length-1;i>=0;i--){const n=doc.notes[i];if(beat>=n.s&&beat<=n.s+n.l){setSel([n.id]);return [n];}}return [];};
 const near=(e,m)=>{for(const n of doc.notes)if(sel.includes(n.id))for(let i=0;i<n[f].length;i++)if(Math.abs(xOf(n.s+n[f][i].t)-m.beat*zoom.x)<7&&Math.abs(Y(n[f][i].v)-Y(m.v))<9)return {id:n.id,index:i};return null;};
 const put=(ids,beat,v)=>patch(ids,n=>{const t=clamp(Math.round((beat-n.s)/step)*step,0,n.l);return {...n,[f]:sortPoints([...n[f].filter(q=>Math.abs(q.t-t)>1e-6),{t,v:Math.round(v*100)/100}])};},{commit:false});
 const wipe=(ids,b0,b1)=>patch(ids,n=>{const kept=n[f].filter(q=>n.s+q.t<b0||n.s+q.t>b1);return kept.length===n[f].length?n:{...n,[f]:kept};},{commit:false});
 const down=(e)=>{const m=pos(e);const hit=near(e,m);e.currentTarget.setPointerCapture(e.pointerId);
  if(e.button===2){if(hit)patch([hit.id],n=>({...n,[f]:n[f].filter((_,i)=>i!==hit.index)}),{commit:false});drag.current={kind:'wipe',beat:m.beat,ids:sel.slice()};return;}
  if(e.button!==0)return;
  if(hit){drag.current={kind:'point',...hit};return;}
  const notes=under(m.beat);if(!notes.length){drag.current=null;return;}const ids=notes.map(n=>n.id);put(ids,m.beat,m.v);drag.current={kind:'paint',ids};};
 const move=(e)=>{const d=drag.current;if(!d)return;const m=pos(e);
  if(d.kind==='paint')put(d.ids,m.beat,m.v);
  else if(d.kind==='wipe'){if(Math.abs(m.beat-d.beat)*zoom.x>3)wipe(d.ids,Math.min(d.beat,m.beat),Math.max(d.beat,m.beat));}
  else patch([d.id],n=>{const pts=n[f];const lo=d.index>0?pts[d.index-1].t:0,hi=d.index<pts.length-1?pts[d.index+1].t:n.l;return {...n,[f]:pts.map((q,i)=>i===d.index?{t:clamp(m.beat-n.s,lo,hi),v:Math.round(m.v*100)/100}:q)};},{commit:false});};
 const up=()=>{if(drag.current){drag.current=null;endGesture();}};
 const path=(n)=>{const pts=n[f];return `M${xOf(n.s)},${Y(pts[0].v)} `+pts.map(q=>`L${xOf(n.s+q.t)},${Y(q.v)}`).join(' ')+` L${xOf(n.s+n.l)},${Y(pts[pts.length-1].v)}`;};
 const any=doc.notes.some(n=>n[f].length);const picked=doc.notes.filter(n=>sel.includes(n.id));
 return <svg className={'lane-svg curve '+kind} width={W} height={H} role="group" aria-label={name||kind} onPointerDown={down} onPointerMove={move} onPointerUp={up} onPointerCancel={up} onContextMenu={e=>e.preventDefault()}>
  {lines}
  {picked.map(n=><rect key={'s'+n.id} x={xOf(n.s)} y="0" width={Math.max(2,n.l*zoom.x)} height={H} className="lane-span"/>)}
  {doc.notes.map(n=>n[f].length?<path key={n.id} d={path(n)} className={'lane-curve'+(sel.includes(n.id)?' selected':'')}/>:null)}
  {picked.map(n=>n[f].map((q,i)=><circle key={n.id+':'+i} cx={xOf(n.s+q.t)} cy={Y(q.v)} r="4" className="lane-point"/>))}
  {!any&&<text x="12" y={H/2+4} className="lane-hint">Click under a note to draw its {(name||kind).toLowerCase()}. Drag to paint, right-drag to wipe.</text>}
 </svg>;
}
// ------------------------------------------------------------------ MIDI and help
// MIDI: files in and out, and (folded away) what the host is sent while the clip plays. Notes go
// onto a track of the host by being dragged out of the window; the file that travels is always
// one track on one channel, so the host shows one clip with the notes as they stand in the roll.
export function MidiPanel({doc,setClip,message,overRange,importMidi,exportMidi,newClip,onClose}){
 const [live,setLive]=useState(false);
 return <div className="popover output" role="dialog" aria-label="MIDI">
  <div className="panel-head"><h3>MIDI</h3><button type="button" className="icon-button small" aria-label="Close" onClick={onClose}><X size={12}/></button></div>
  <p className="hint">To put notes on a track of your DAW, select them (Ctrl + A for all) and drag them out of this window onto the track. They arrive as one clip, as they stand here.</p>
  <div className="file-row"><button type="button" className="text-button" data-id="readMidi" onClick={importMidi}><Upload size={13}/> Read a MIDI file</button><button type="button" className="text-button" data-id="saveMidi" onClick={exportMidi}><Download size={13}/> Save as a MIDI file</button><button type="button" className="text-button" data-id="newClip" title="An empty clip in the same key and tempo. Ctrl + Z brings this one back." onClick={newClip}>New clip</button></div>
  <div className="toggles"><Toggle id="legato" label="Glides join notes" hint="a note that glides into the next plays on, without a new attack" value={doc.legato!==false} onChange={v=>setClip({legato:v?undefined:false})}/>
   <Toggle id="thru" label="Pass my playing on to the host" value={doc.thru} onChange={v=>setClip({thru:!!v})}/></div>
  <button type="button" className={'text-link'+(live?' on':'')} data-id="liveMidi" aria-expanded={live} onClick={()=>setLive(v=>!v)}>What the host is sent while the clip plays</button>
  {live&&<>
   <Segmented ariaLabel="How the notes are sent" size="sub" value={doc.mode} onChange={m=>setClip({mode:m})} items={[{id:'single',label:'Any instrument',title:'One channel and the pitch wheel: works with every instrument. When notes overlap, the newest one sets the bend for all of them.'},{id:'mpe',label:'MPE instrument',title:'Every note on its own channel, so the notes of a chord can bend apart. Only for instruments that support MPE, with MPE switched on.'}]}/>
   <div className="choice-row"><span>Bend range</span><Segmented ariaLabel="Bend range" size="sub" value={doc.autoRange===false?doc.range:'auto'} onChange={v=>setClip(v==='auto'?{autoRange:true}:{autoRange:false,range:v})} items={[{id:'auto',label:'Auto',title:'The range follows the widest bend in the clip'},...RANGES.map(r=>({id:r,label:`±${r}`}))]}/></div>
   {doc.mode==='single'&&<div className="choice-row"><span>Channel</span><Dropdown id="channel" label="" compact value={doc.channel-1} choices={Array.from({length:16},(_,i)=>String(i+1))} onChange={i=>setClip({channel:i+1})}/></div>}
   <p className={'hint '+(overRange?'warn':'')}>{overRange?`Some bends go further than ${doc.range} semitones and stop there. Choose Auto or a wider range.`:'This is for a host that takes MIDI from an instrument, live. The instruments in this plugin and the MIDI file are not affected by it.'}</p></>}
  {message&&<p className="hint" data-id="message">{message}</p>}
 </div>;
}
// What the hands do, a page for each kind of work, and the settings of the page.
export function HelpPanel({gestures,settings,change,follow,setFollow,onKey,onResetKeys,onClose}){
 const [tab,setTab]=useState(gestures[0].id);const group=gestures.find(g=>g.id===tab);
 return <div className="popover help" role="dialog" aria-label="Keys and gestures"><div className="panel-head"><h3>Keys and gestures</h3><button type="button" className="icon-button small" aria-label="Close" onClick={onClose}><X size={12}/></button></div>
  <Segmented ariaLabel="What to show" size="sub" value={tab} onChange={setTab} items={[...gestures.map(g=>({id:g.id,label:g.label})),{id:'settings',label:'Settings'}]}/>
  {tab==='settings'?<SettingsBlock settings={settings} change={change} follow={follow} setFollow={setFollow} onKey={onKey} onResetKeys={onResetKeys}/>:<dl className="gestures">{group.rows.map(([a,b])=><React.Fragment key={a}><dt>{a}</dt><dd>{b}</dd></React.Fragment>)}</dl>}</div>;
}
