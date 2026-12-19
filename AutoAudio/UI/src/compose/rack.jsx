// Auto Compose: the instrument rack, the dock on the right of the roll. It lists what makes the
// clip sound: Auto Compose's own piano and the VST3 instruments the user loaded into the plugin.
// A layer shows its name, its level as it plays, mute and solo, and its volume. What is set once
// stands in a card under the layer, one click away: its side, its transposition, how it bends, the
// output it leaves by, its keys. The plugin owns the rack: the page shows what it is told
// (`state.rack`) and asks for changes ({type:'rack', op, ...}).
// Adding an instrument opens the instruments on this computer grouped by maker, one box to a row;
// files that are not instruments are not in it (the plugin reads what each file holds, once).
import React,{useState,useEffect,useRef,useMemo} from 'react';
import {X,Plus,Search,ChevronDown,AppWindow,Piano,RefreshCw,Trash2,Replace,TriangleAlert,Ear} from 'lucide-react';
import {Segmented,Dropdown} from '../system/components.jsx';
import {clamp,pitchName,RANGES} from './model.js';
// The six colours of the suite (tokens.css), as the parts use them: a maker's instruments share one.
const TINTS=['242,180,94','99,207,224','169,156,247','238,141,185','98,208,160','235,221,130'];
// A level on the scale of a layer's volume (-60 to +12 dB), so the fill and the thumb of the volume can be read against each other.
const toMeter=(peak,top=12)=>{const db=peak>1e-5?20*Math.log10(peak):-100;return clamp((db+60)/(60+top),0,1)*100;};
const fmtDb=(v)=>v<=-59.9?'Off':`${v>0?'+':''}${v.toFixed(1)} dB`;
const fmtPan=(v)=>Math.abs(v)<.02?'Centre':`${Math.round(Math.abs(v)*100)} ${v<0?'left':'right'}`;
const fmtMb=(v)=>v>=1024?`${(v/1024).toFixed(1)} GB`:`${Math.max(1,Math.round(v))} MB`;
const BEND_TEXT={wheel:'Pitch wheel',mpe:'MPE',copies:'A copy per note'};
const BENDS=[{id:'wheel',label:'Together'},{id:'mpe',label:'Each note (MPE)'},{id:'copies',label:'Each note (copies)'}];
const OUT_NAMES=['Main output','Out 2','Out 3','Out 4','Out 5','Out 6','Out 7','Out 8'];
// The range a layer bends by: what was chosen, what the instrument was heard to keep, or what the clip needs.
const rangeOf=(l)=>l.autoRange===false?l.range:l.wheel>0?l.wheel:l.needed||2;
// One short line on how the bends of a layer will sound, from what listening to the instrument said.
const bendNote=(l)=>{
 if(l.bend==='mpe')return l.mpe==='yes'?['ok','Every note bends by itself.']:l.mpe==='no'?['warn','This instrument moved all its notes with one bend. Switch MPE on in it and press Listen, or choose copies.']
  :l.mpe==='first'?['warn','This instrument is silent on the channels MPE uses. Switch MPE on in it and press Listen, or choose another way.']
  :l.mpe==='range'?['warn',`Its notes bend by themselves, but only ±${l.mpeRange||'?'}. Set its bend range for MPE to 48 and press Listen.`]:['','Switch MPE on in the instrument, then press Listen to check it.'];
 if(l.bend==='copies')return ['',`${Math.max(2,l.running||l.copies)} notes can bend at once, each by itself.`];
 if(l.autoRange!==false&&l.wheel>0&&(l.needed||2)>l.wheel)return ['warn',`This instrument bends ±${l.wheel} at most, and the clip has wider glides. Raise the bend range in the instrument, then press Listen.`];
 if(l.autoRange!==false&&l.wheel===0)return ['ok','Notes that sound together share one bend. Glides of any width play.'];
 if(l.autoRange!==false&&l.wheel>0)return ['ok',`Notes that sound together share one bend. It bends ±${l.wheel}.`];
 return ['',`Notes that sound together share one bend. It is sent a range of ±${rangeOf(l)}; if glides sound too small, set the same range in the instrument or press Listen.`];};
// A note or a number typed for a key ("C3", "60").
const readKey=(text)=>{const t=String(text).trim();if(/^\d+$/.test(t))return clamp(+t,0,127);const m=/^([a-gA-G])([#♯b♭]?)(-?\d)$/.exec(t);if(!m)return null;const base={c:0,d:2,e:4,f:5,g:7,a:9,b:11}[m[1].toLowerCase()];return clamp(base+(m[2]==='#'||m[2]==='♯'?1:m[2]?-1:0)+12*(+m[3]+1),0,127);};
// A small field that keeps what is typed until Enter or leaving it.
function Field({label,value,show,read,onCommit,unit}){
 const [own,setOwn]=useState(null);const commit=()=>{if(own===null)return;const v=read(own);if(v!==null&&v!==undefined&&isFinite(v))onCommit(v);setOwn(null);};
 return <span className="num-box"><input type="text" aria-label={label} value={own!==null?own:show(value)} onChange={e=>setOwn(e.target.value)} onFocus={e=>e.target.select()} onBlur={commit} onKeyDown={e=>{if(e.key==='Enter'){commit();e.currentTarget.blur();}else if(e.key==='Escape'){setOwn(null);e.currentTarget.blur();}e.stopPropagation();}}/>{unit&&<em>{unit}</em>}</span>;
}
function Meter({left,right}){
 return <div className="layer-meter" role="img" aria-label="Level"><div className="meter-track h"><i className="meter-fill" style={{width:`${toMeter(left)}%`}}/></div><div className="meter-track h"><i className="meter-fill" style={{width:`${toMeter(right)}%`}}/></div></div>;
}
function Layer({layer,open,setOpen,send,onReplace,lone,outs}){
 const set=(key,value)=>send({op:'set',id:layer.id,key,value});const [keys,setKeys]=useState(false);
 const piano=layer.kind==='piano',ready=layer.status==='ready',loading=layer.status==='loading',broken=layer.status==='failed'||layer.status==='missing';
 const sub=loading?(layer.running?'Making copies…':'Loading…'):broken?(layer.status==='missing'?'Not found on this computer':'Could not be loaded'):piano?'Built in':[layer.maker,layer.bend==='copies'?`${layer.running} copies`:BEND_TEXT[layer.bend]].filter(Boolean).join(' · ');
 const [tone,note]=piano?['','']:bendNote(layer);const narrow=layer.lo>0||layer.hi<127||layer.vlo>1||layer.vhi<127;
 return <li className={'layer'+(layer.mute?' muted':'')+(open?' open':'')+(broken?' broken':'')+(loading?' loading':'')} data-layer={layer.id}>
  <div className="layer-top">
   <button type="button" className="layer-name" aria-expanded={open} title={open?'Hide the settings of this instrument':'Its side, its transposition, how it bends, its output'} onClick={()=>setOpen(open?null:layer.id)}>
    <span className="layer-icon" style={!piano&&!broken?{'--part-rgb':tint(layer.maker||layer.name)}:undefined}>{piano?<Piano size={15}/>:broken?<TriangleAlert size={15}/>:<span className="layer-mono">{initials(shownName(layer))}</span>}{!broken&&<i className="layer-dot"/>}</span>
    <span className="layer-words"><b>{piano?layer.name:shownName(layer)}</b><small>{sub}</small></span><ChevronDown size={12} className="layer-chevron"/></button>
   <button type="button" className={'ms'+(layer.mute?' on mute':'')} aria-pressed={!!layer.mute} aria-label={`Mute ${layer.name}`} title="Mute" onClick={()=>set('mute',!layer.mute)}>M</button>
   <button type="button" className={'ms'+(layer.solo?' on solo':'')} aria-pressed={!!layer.solo} aria-label={`Solo ${layer.name}`} title="Solo: only the layers on solo play" onClick={()=>set('solo',!layer.solo)}>S</button>
   {!piano&&<button type="button" className={'icon-button small'+(layer.open?' on':'')} aria-label={`Open ${layer.name}`} title="Open the instrument's own window" disabled={!layer.running} onClick={()=>send({op:'edit',id:layer.id})}><AppWindow size={12}/></button>}
  </div>
  {broken?<p className="hint warn layer-error">{layer.error||'The instrument is not available.'} Its settings are kept with the project.</p>
  :<div className="layer-level"><Meter left={layer.mute?0:layer.peakL} right={layer.mute?0:layer.peakR}/>
    <label className="range-field level"><span className="sr">Volume</span><input type="range" min="-60" max="12" step="0.5" value={layer.gain} aria-label={`Volume of ${layer.name}`} aria-valuetext={fmtDb(layer.gain)} onChange={e=>set('gain',+e.target.value)} onDoubleClick={()=>set('gain',0)}/></label>
    <span className="num layer-db">{fmtDb(layer.gain)}</span></div>}
  {open&&<div className="layer-card">
   {!broken&&<div className="set-grid">
    <span className="set-label">Side</span><label className="range-field plain"><input type="range" min="-1" max="1" step="0.02" value={layer.pan} aria-label="Side" aria-valuetext={fmtPan(layer.pan)} onChange={e=>set('pan',+e.target.value)} onDoubleClick={()=>set('pan',0)}/><b className="num">{fmtPan(layer.pan)}</b></label>
    <span className="set-label">Transpose</span><span className="stepper"><button type="button" aria-label="An octave down" title="An octave down" onClick={()=>set('transpose',layer.transpose-12)}>−8</button><button type="button" aria-label="A semitone down" onClick={()=>set('transpose',layer.transpose-1)}>−</button><b className="num">{layer.transpose>0?'+':''}{layer.transpose}</b><button type="button" aria-label="A semitone up" onClick={()=>set('transpose',layer.transpose+1)}>+</button><button type="button" aria-label="An octave up" title="An octave up" onClick={()=>set('transpose',layer.transpose+12)}>+8</button></span>
    {!piano&&<><span className="set-label">Notes bend</span><Dropdown id={`bend${layer.id}`} label="" compact value={Math.max(0,BENDS.findIndex(b=>b.id===layer.bend))} choices={BENDS.map(b=>b.label)} onChange={i=>set('bend',BENDS[i].id)}/>
     {layer.bend!=='mpe'&&<><span className="set-label">Bend range</span><Segmented ariaLabel="Bend range of the instrument" size="sub" value={layer.autoRange===false?layer.range:'auto'} onChange={v=>set('range',v)} items={[{id:'auto',label:'Auto',title:'What the clip needs, or what the instrument was heard to keep'},...RANGES.map(r=>({id:r,label:`±${r}`}))]}/></>}
     {layer.bend==='copies'&&<><span className="set-label">Copies</span><span className="stepper"><button type="button" aria-label="One copy fewer" disabled={layer.copies<=2} onClick={()=>set('copies',layer.copies-1)}>−</button><b className="num">{Math.max(2,layer.copies)}</b><button type="button" aria-label="One copy more" disabled={layer.copies>=8} onClick={()=>set('copies',Math.max(2,layer.copies)+1)}>+</button></span></>}
     <p className={'set-note '+tone} data-id="bendNote" data-mpe={layer.mpe||'none'}>{note}</p></>}
    <span className="set-label">Output</span><Dropdown id={`out${layer.id}`} label="" compact value={clamp(layer.out||0,0,7)} choices={OUT_NAMES} onChange={i=>set('out',i)}/>
    {layer.out>0&&!outs.includes(layer.out+1)&&<p className="set-note warn" data-id="outNote">{OUT_NAMES[layer.out]} is off in the host, so this still plays on the main output. Switch it on in the host's mixer.</p>}
    {(keys||narrow)?<><span className="set-label">Keys</span><span className="pair"><Field label="Lowest key" value={layer.lo} show={pitchName} read={readKey} onCommit={v=>set('lo',Math.min(v,layer.hi))}/><i>to</i><Field label="Highest key" value={layer.hi} show={pitchName} read={readKey} onCommit={v=>set('hi',Math.max(v,layer.lo))}/></span>
     <span className="set-label">Velocity</span><span className="pair"><Field label="Lowest velocity" value={layer.vlo} show={String} read={t=>clamp(Math.round(+t),1,127)} onCommit={v=>set('vlo',Math.min(v,layer.vhi))}/><i>to</i><Field label="Highest velocity" value={layer.vhi} show={String} read={t=>clamp(Math.round(+t),1,127)} onCommit={v=>set('vhi',Math.max(v,layer.vlo))}/></span></>
     :<button type="button" className="text-link set-more" data-id="keyRange" onClick={()=>setKeys(true)}>Limit its keys or velocities</button>}
   </div>}
   {!broken&&<div className="layer-use"><span>Processor <b className="num">{(layer.load*100).toFixed(layer.load<.1?1:0)} %</b></span>{layer.memory>=0&&<span data-id="memory" title="What the plugin held more in memory after loading this instrument than before.">Memory <b className="num">about {fmtMb(layer.memory)}</b></span>}</div>}
   <div className="layer-actions">{!piano&&!broken&&<button type="button" className="text-button" data-id="probe" disabled={!ready} title="Plays the instrument a few notes where nobody hears them and listens how it bends: how far, and whether each note by itself. It takes a second or two and ends the notes that sound." onClick={()=>send({op:'probe',id:layer.id})}><Ear size={13}/> Listen</button>}
    {!piano&&<button type="button" className="text-button" data-id="replace" onClick={()=>onReplace(layer.id)}><Replace size={13}/> {broken?'Choose another':'Replace'}</button>}<button type="button" className="text-button" data-id="remove" disabled={lone} title={lone?'The rack keeps one instrument':undefined} onClick={()=>send({op:'remove',id:layer.id})}><Trash2 size={13}/> Remove</button></div>
  </div>}
 </li>;
}
// Choosing an instrument: the instruments of this computer grouped by their maker (every Waves
// instrument under Waves). A group opens to its instruments, one box to a row, each with what is
// known of it: its kind, its version, the file it is in and when that was installed. Only
// instruments are listed; a file is read once to find out what it holds, in the background.
const tint=(name)=>{let h=0;for(const ch of name)h=(h*31+ch.charCodeAt(0))>>>0;return TINTS[h%TINTS.length];};
const initials=(name)=>{const w=String(name||'?').replace(/[^\p{L}\p{N} ]/gu,' ').split(/\s+/).filter(Boolean);return (w.length>1?w[0][0]+w[1][0]:(w[0]||'?').slice(0,1)).toUpperCase();};
// Waves names its instruments "Clavinet Stereo": the channels are shown as a tag, not as part of the name.
const shownName=(p)=>String(p.name||'').replace(/\s+(Stereo|Mono)$/i,'');
const tagsOf=(p)=>{const t=String(p.types||p.sub||'').split('|').filter(x=>x&&x!==p.maker&&x!=='Waves');const ch=/\s(Stereo|Mono)$/i.exec(p.name||'');if(ch)t.push(ch[1][0].toUpperCase()+ch[1].slice(1).toLowerCase());return t.length?t.slice(0,3):['Instrument'];};
const fmtDate=(ms)=>{if(!(ms>0))return '';const d=new Date(ms);return d.toLocaleDateString('en-GB',{day:'numeric',month:'short',year:'numeric'});};
const fmtVersion=(v)=>{const t=String(v||'').trim();return t?(/^\d/.test(t)?'v'+t:t):'';};
const makerOf=(p)=>String(p.maker||'').trim()||'Other makers';
let openedMakers=new Set();// the groups that were open stay open the next time the list is opened
export function Picker({plugins,scanning,onPick,onClose,onRescan,replacing,loaded=[]}){
 const [q,setQ]=useState('');const [open,setOpen]=useState(()=>new Set(openedMakers));useEffect(()=>{openedMakers=open;},[open]);const input=useRef(null);useEffect(()=>{if(input.current)input.current.focus();},[]);
 const term=q.trim().toLowerCase();
 const groups=useMemo(()=>{const by=new Map();for(const p of plugins||[]){if(term&&!(p.name+' '+(p.maker||'')+' '+(p.types||p.sub||'')).toLowerCase().includes(term))continue;const m=makerOf(p);if(!by.has(m))by.set(m,[]);by.get(m).push(p);}
  return [...by.entries()].map(([maker,list])=>({maker,list,kinds:[...new Set(list.flatMap(tagsOf).filter(t=>t!=='Stereo'&&t!=='Mono'&&t!=='Instrument'))].slice(0,3)})).sort((a,b)=>a.maker==='Other makers'?1:b.maker==='Other makers'?-1:a.maker.localeCompare(b.maker));},[plugins,term]);
 const all=groups.flatMap(g=>g.list);
 // While searching every group with a match is open; otherwise the groups the user opened.
 const isOpen=(m)=>!!term||groups.length===1||open.has(m);
 const toggle=(m,e)=>{const was=open.has(m);setOpen(s=>{const n=new Set(s);if(n.has(m))n.delete(m);else n.add(m);return n;});
  if(!was){const li=e.currentTarget.closest('.pick-group');requestAnimationFrame(()=>li&&li.scrollIntoView({block:'nearest',behavior:matchMedia('(prefers-reduced-motion: reduce)').matches?'auto':'smooth'}));}};
 const inRack=(p)=>loaded.includes(p.which||p.name);
 return <div className="picker" role="dialog" aria-label={replacing?'Replace the instrument':'Add an instrument'} onKeyDown={e=>{if(e.key==='Escape'){onClose();e.stopPropagation();}}}>
  <div className="panel-head"><h3>{replacing?'Replace with':'Add an instrument'}</h3><button type="button" className="icon-button small" aria-label="Close" onClick={onClose}><X size={12}/></button></div>
  <span className="num-box search"><Search size={13}/><input ref={input} type="text" aria-label="Search the instruments" placeholder="Search by name, maker or kind" value={q} onChange={e=>setQ(e.target.value)} onKeyDown={e=>{if(e.key==='Enter'&&all.length===1)onPick(all[0]);if(e.key!=='Escape')e.stopPropagation();}}/></span>
  {!plugins?<p className="hint">Looking for your instruments…</p>:!all.length?<p className="hint">{plugins.length?'No instrument by that name.':scanning>0?'Reading your plugins for the first time…':'No VST3 instrument was found on this computer.'}</p>:
   <ul className="pick-groups">{groups.map(g=>{const on=isOpen(g.maker);return <li key={g.maker} className={'pick-group'+(on?' open':'')} style={{'--part-rgb':tint(g.maker)}}>
    <button type="button" className="pick-maker" aria-expanded={on} data-maker={g.maker} onClick={e=>toggle(g.maker,e)} title={on?`Hide the instruments of ${g.maker}`:`Show the instruments of ${g.maker}`}>
     <i className="pick-mark" aria-hidden="true">{initials(g.maker)}</i>
     <span className="pick-words"><b>{g.maker}</b><small>{g.list.length} instrument{g.list.length===1?'':'s'}{g.kinds.length?' · '+g.kinds.join(', '):''}</small></span>
     <ChevronDown size={14} className="pick-chevron"/></button>
    {on&&<ul className="pick-list">{g.list.map((p,i)=>{const tags=tagsOf(p),here=inRack(p),ver=fmtVersion(p.version),date=fmtDate(p.date);return <li key={p.path+'|'+(p.which||p.name)} style={{'--i':Math.min(i,8)}}>
     <button type="button" className={'pick-card'+(here?' here':'')} data-plugin={p.name} onClick={()=>onPick(p)} title={`${replacing?'Replace with':'Add'} ${p.name}\n${p.path}`}>
      <i className="pick-mark small" aria-hidden="true">{initials(shownName(p))}</i>
      <span className="pick-body">
       <span className="pick-title"><b>{shownName(p)}</b>{here&&<em className="pick-here">In the rack</em>}</span>
       <span className="pick-tags">{tags.map(t=><span key={t} className="pick-tag">{t}</span>)}</span>
       <span className="pick-meta num">{[ver,date,p.file||''].filter(Boolean).join(' · ')}</span>
      </span>
      <Plus size={14} className="pick-add" aria-hidden="true"/></button></li>;})}</ul>}
   </li>;})}</ul>}
  <div className="foot-row links"><button type="button" className="text-link" onClick={onRescan}><RefreshCw size={11}/> Look again</button><span className="hint" data-id="scanning">{scanning>0?`Reading ${scanning} more plugin${scanning>1?'s':''}…`:plugins?`${plugins.length} instrument${plugins.length===1?'':'s'} from ${new Set(plugins.map(makerOf)).size} maker${new Set(plugins.map(makerOf)).size===1?'':'s'}`:''}</span></div>
 </div>;
}
export function Rack({rack,plugins,scanning=0,volume,peak,meters,send,askPlugins,setVolume,outs=[],onClose}){
 // Levels and processor load arrive with the audio, many times a second; only the rack redraws for them.
 const [live,setLive]=useState(null);const quiet=useRef(true);
 useEffect(()=>{if(!meters)return;const f=(v)=>{const loud=(v.peak||0)>1e-4||(v.rack||[]).some(l=>l.peakL>1e-4||l.peakR>1e-4);if(loud||!quiet.current)setLive({rack:v.rack,peak:v.peak||0});quiet.current=!loud;};meters.fns.add(f);return()=>meters.fns.delete(f);},[meters]);
 const now=(l)=>{const m=live&&live.rack&&live.rack.find(x=>x.id===l.id);return m?{...l,peakL:m.peakL,peakR:m.peakR,load:m.load}:l;};const out=live?live.peak:peak;
 const [open,setOpen]=useState(null);const [picking,setPicking]=useState(null);// null, 0 (add) or the id of the layer to replace
 const full=rack.length>=8;const sounding=rack.filter(l=>l.status==='ready'&&(rack.some(x=>x.solo)?l.solo:!l.mute)).length;const hasPiano=rack.some(l=>l.kind==='piano');
 const pick=(p)=>{send({op:'add',path:p.path,which:p.which||'',...(picking?{id:picking}:{})});setPicking(null);};
 const start=(id)=>{setPicking(id);askPlugins(false);};
 return <aside className="rack" aria-label="Instruments">
  <div className="panel-head"><h3>Instruments <small>{sounding===0?'none sounds':sounding===1?'1 sounds':`${sounding} sound together`}</small></h3><button type="button" className="icon-button small" aria-label="Close the instruments" onClick={onClose}><X size={12}/></button></div>
  <ul className="layers">{rack.map(l=><Layer key={l.id} layer={now(l)} open={open===l.id} setOpen={setOpen} send={send} onReplace={start} lone={rack.length<2} outs={outs}/>)}</ul>
  <div className="rack-add"><button type="button" className="text-button wide add" data-id="addInstrument" disabled={full} title={full?'The rack holds eight instruments':'Load a VST3 instrument of yours; it plays the clip together with the others'} onClick={()=>start(0)}><Plus size={13}/> Add an instrument</button>
   {!hasPiano&&<button type="button" className="text-button" data-id="addPiano" disabled={full} title="Auto Compose's own piano" onClick={()=>send({op:'piano'})}><Piano size={13}/> Piano</button>}</div>
  <div className="rack-out"><label className="range-field"><span>Volume <b>{fmtDb(volume)}</b></span><input type="range" min="-60" max="6" step="0.5" value={volume} aria-label="Volume of Auto Compose" aria-valuetext={fmtDb(volume)} onChange={e=>setVolume(+e.target.value)} onDoubleClick={()=>setVolume(0)}/></label>
   <div className="meter-track h out-meter" role="img" aria-label="Output level"><i className="meter-fill" style={{width:`${toMeter(out,6)}%`}}/></div></div>
  {picking!==null&&<Picker plugins={plugins} scanning={scanning} replacing={!!picking} loaded={rack.map(l=>l.name)} onPick={pick} onClose={()=>setPicking(null)} onRescan={()=>askPlugins(true)}/>}
 </aside>;
}
// The rack of the design preview (no plugin): the piano, and what choosing an instrument does there.
export const PREVIEW_RACK=[{id:1,kind:'piano',name:'Piano',maker:'Auto Compose',status:'ready',error:'',mute:false,solo:false,gain:0,pan:0,lo:0,hi:127,vlo:1,vhi:127,transpose:0,bend:'mpe',range:2,autoRange:true,wheel:-1,needed:2,sendRange:true,copies:1,running:0,peakL:0,peakR:0,load:.004,open:false,out:0,mpe:'yes',memory:-1}];
const pv=(name,maker,types,version,file,date)=>({name,which:name,path:file,file,kind:'instrument',maker,sub:types.split('|')[0]||'',types,version,date:Date.parse(date),folder:''});
export const PREVIEW_PLUGINS=[pv('Kontakt 8','Native Instruments','Sampler','8.13.1','Kontakt 8.vst3','2026-12-05'),pv('Massive XL','Native Instruments','Synth','2.0.0','Massive XL.vst3','2026-10-26'),pv('Nexus','reFX','','5.5.21','Nexus.vst3','2026-10-05'),pv('Omnisphere','Spectrasonics','Synth','3.0.2','Omnisphere.vst3','2026-03-28'),pv('Grand Rhapsody Piano Stereo','Waves','Waves','17.1.42.50','WaveShell1-VST3 17.1_x64.vst3','2026-11-06'),pv('Electric88 Stereo','Waves','Waves','17.1.42.50','WaveShell1-VST3 17.1_x64.vst3','2026-11-06'),pv('SwarPlug','Swar Systems','Synth','4.7.0','SwarPlug.vst3','2024-03-06')];
export const previewRack=(rack,a)=>{
 if(a.op==='set')return rack.map(l=>l.id===a.id?(a.key==='range'?{...l,autoRange:a.value==='auto',range:a.value==='auto'?l.range:a.value}:{...l,[a.key]:a.value,...(a.key==='copies'||a.key==='bend'?{running:(a.key==='bend'?a.value:l.bend)==='copies'?Math.max(2,a.key==='copies'?a.value:l.copies):1,copies:a.key==='copies'?a.value:Math.max(2,l.copies)}:{})}):l);
 if(a.op==='probe')return rack.map(l=>l.id===a.id?{...l,mpe:/serum|omnisphere/i.test(l.name)?'yes':'no',wheel:/nexus/i.test(l.name)?2:0}:l);
 if(a.op==='remove')return rack.length>1?rack.filter(l=>l.id!==a.id):rack;
 if(a.op==='piano')return [...rack,{...PREVIEW_RACK[0],id:Math.max(0,...rack.map(l=>l.id))+1}];
 if(a.op==='add'){const name=a.which||a.path.replace(/\.vst3$/,'');const made={...PREVIEW_RACK[0],kind:'plugin',name,maker:'',bend:'wheel',running:1,load:.03,mpe:'',memory:180,id:a.id||Math.max(0,...rack.map(l=>l.id))+1};return a.id?rack.map(l=>l.id===a.id?made:l):[...rack.map(l=>l.kind==='piano'?{...l,mute:true}:l),made];}
 return rack;};
