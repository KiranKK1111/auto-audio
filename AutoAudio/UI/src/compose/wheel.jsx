// Auto Compose: the chord wheel and the panel it lives in (3.2.0).
//
// The panel is a palette. A press on a chord plays it and puts it on the wheel; nothing is written
// into the roll until a chord is dragged there (into the roll: its notes where it is dropped; onto
// a chord of the chord line over the roll: in that chord's place).
//
// The wheel has two rings round the chord in its middle. Inner ring: the twelve roots in fifths,
// the key note at the top, so the chords of the key always stand in the same places. Outer ring:
// the twelve kinds of chord used most; the others are in the list under the wheel. (The roots are
// inside because their names are short and the ring there is narrow; the kinds have the room of
// the outer ring.) The middle plays the chord and is what is dragged.
// Under it, in boxes that scroll: the chords that hold the notes selected in the roll (all of
// them, each with what it still needs), and the chords that could come next after the chords the
// roll already holds, with a phrase of four that can be dragged in as one.
// Docked, the panel stands in the right column; floating, it lies over the roll and is moved by its head.
import React,{useState,useEffect,useRef,useMemo} from 'react';
import {X,Pin,PinOff,ChevronUp,ChevronDown,GripVertical,Volume2,RefreshCw,SlidersHorizontal} from 'lucide-react';
import {Dropdown,Segmented} from '../system/components.jsx';
import {KEYS,harmonyOf,keyChord,chordName,chordNumeral,CHORD_TYPES,typeOf,FIFTHS,pcOf,chordTones,chordInKey,RING_KINDS,VOICINGS,voice,candidates,explore,compose,laid,bassOf,barOf,unitOf,customChords} from './model.js';
import {local} from './settings.js';
import {ChordMaker} from './extras.jsx';
const C=160;
const polar=(r,deg)=>[C+r*Math.sin(deg*Math.PI/180),C-r*Math.cos(deg*Math.PI/180)];
const f2=(v)=>v.toFixed(2);
const sector=(r0,r1,a0,a1)=>{const [x0,y0]=polar(r1,a0),[x1,y1]=polar(r1,a1),[x2,y2]=polar(r0,a1),[x3,y3]=polar(r0,a0);return `M${f2(x0)},${f2(y0)}A${r1},${r1} 0 0 1 ${f2(x1)},${f2(y1)}L${f2(x2)},${f2(y2)}A${r0},${r0} 0 0 0 ${f2(x3)},${f2(y3)}Z`;};
const R={root:[62,104],kind:[108,156],hub:58};
// How long a dropped chord lasts, as the time signature counts.
export const lengthsOf=(doc)=>{const bar=barOf(doc),unit=unitOf(doc);return bar===4?[{id:1,label:'1 beat'},{id:2,label:'Half a bar'},{id:4,label:'1 bar'},{id:8,label:'2 bars'}]:[{id:unit,label:'1 beat'},{id:bar,label:'1 bar'},{id:2*bar,label:'2 bars'}];};
const MODES=[{id:'closest',label:'Close',title:'The chords that move the fewest notes'},{id:'balanced',label:'Usual',title:'The steps heard most often'},{id:'far',label:'Surprising',title:'Chords from outside the key that still lead somewhere'}];
const on=(fn)=>(e)=>{if(e.key==='Enter'||e.key===' '){fn();e.preventDefault();e.stopPropagation();}};
// ------------------------------------------------------------------ the wheel
export function ChordWheel({doc,chord,pick,fits,voiced,onHub}){
 const key=doc.key||0;const steps=harmonyOf(doc).steps;
 // The ring turns the shortest way to put the key note at the top.
 const spin=useRef(-FIFTHS.indexOf(key)*30);{const want=-FIFTHS.indexOf(key)*30;let d=(want-spin.current)%360;if(d>180)d-=360;if(d<-180)d+=360;spin.current+=d;}
 const rot=spin.current;const upright={transform:`rotate(${-rot}deg)`};
 const holds=(c)=>!fits||fits.some(x=>x.chord.r===c.r&&x.chord.q===c.q);const rootHolds=(r)=>!fits||fits.some(x=>x.chord.r===r);
 const name=chordName(chord);const size=name.length>8?16:name.length>6?19:name.length>4?23:28;const pcs=chordTones(chord);
 return <svg className={'wheel'+(fits?' finding':'')} viewBox="0 0 320 320" role="group" aria-label={`Chord wheel: ${name}`}>
  <g className="w-kinds">
   {RING_KINDS.map((id,i)=>{const t=typeOf(id);const a=i*30;const c={r:chord.r,q:id};const lit=id===chord.q;const off=!holds(c);const [lx,ly]=polar((R.kind[0]+R.kind[1])/2,a);
    return <g key={id} className={'w-kind'+(lit?' on':'')+(chordInKey(doc,c)?' key':'')+(off?' off':'')} role="button" tabIndex={0} aria-pressed={lit} aria-label={`${KEYS[chord.r]} ${t.name}`} data-kind={id} onClick={()=>pick(c)} onKeyDown={on(()=>pick(c))}>
     <title>{`${chordName(c)}: ${t.name}`}</title><path d={sector(R.kind[0],R.kind[1],a-14.2,a+14.2)}/><text x={f2(lx)} y={f2(ly+4.5)}>{t.suffix||'maj'}</text></g>;})}
  </g>
  <g className="w-spin" style={{transform:`rotate(${rot}deg)`}}>
   {FIFTHS.map((r,i)=>{const a=i*30;const inKey=steps.includes(pcOf(r-key));const lit=r===chord.r;const off=!rootHolds(r);const kc=inKey?keyChord(doc,steps.indexOf(pcOf(r-key)),false):null;const [lx,ly]=polar((R.root[0]+R.root[1])/2,a);
    const go=()=>{const best=fits&&fits.find(x=>x.chord.r===r);pick(best?best.chord:{r,q:kc&&!fits?kc.q:chord.q});};
    return <g key={r} className={'w-root'+(lit?' on':'')+(inKey?' key':'')+(off?' off':'')+(pcs.includes(r)&&!lit?' tone':'')} role="button" tabIndex={0} aria-pressed={lit} aria-label={`Root ${KEYS[r]}${kc?`, ${chordNumeral(doc,kc)} of the key`:''}`} data-root={r} onClick={go} onKeyDown={on(go)}>
     <path d={sector(R.root[0],R.root[1],a-14,a+14)}/>
     <g transform={`translate(${f2(lx)},${f2(ly)})`}><g className="w-up" style={upright}><text y={kc?1:5} className="w-note">{KEYS[r]}</text>{kc&&<text y="13" className="w-sub">{chordNumeral(doc,kc)}</text>}</g></g>
    </g>;})}
  </g>
  <g className="w-hub" role="button" tabIndex={0} aria-label={`${name}: press to hear it, drag it into the roll`} data-id="hub" onPointerDown={onHub} onKeyDown={on(()=>pick(chord))}>
   <title>Press to hear it. Drag it into the roll.</title>
   <circle cx={C} cy={C} r={R.hub}/>
   <text x={C} y={C+size*.22} className="w-name" style={{fontSize:size}}>{name}</text>
   <text x={C} y={C+size*.22+16} className="w-tones">{voiced.map(p=>KEYS[pcOf(p)]).join(' ')}</text>
   <text x={C} y={C-size*.7-4} className="w-numeral">{chordNumeral(doc,chord)}</text>
  </g>
 </svg>;
}
// A chord as a tile: a press plays it and shows it on the wheel, a drag carries it into the roll.
function Tile({doc,chord,note,best,lit,carry,show}){
 return <button type="button" role="listitem" className={'tile'+(best?' best':'')+(lit?' lit':'')+(chordInKey(doc,chord)?'':' outside')} data-chord={chordName(chord)} title={`${chordName(chord)}${note?` · ${note}`:''}. Press to hear it; drag it into the roll.`}
  onPointerDown={e=>{if(e.button===0)carry(e,[chord],chordName(chord),()=>show(chord));}} onKeyDown={on(()=>show(chord))}><b>{chordName(chord)}</b><small>{chordNumeral(doc,chord)}</small>{note&&<em>{note}</em>}</button>;
}
// ------------------------------------------------------------------ the panel
export function ChordDock({doc,chords,after,picked,hear,onDragChord,onAddNotes,onKinds,len,setLen,floating,setFloating,canDock,place,setPlace,onClose}){
 const [chord,setChord]=useState(()=>keyChord(doc,0,false));const [shape,setShape]=useState({inv:0,style:'close',oct:0,bass:false});const [voicing,setVoicing]=useState(false);
 const [mode,setMode]=useState('balanced');const [making,setMaking]=useState(false);const [small,setSmall]=useState(false);const [turn,setTurn]=useState(0);
 const lengths=lengthsOf(doc);const tones=typeOf(chord.q).semis.length;
 const lay=(c,s=shape)=>voice(c,s);
 const play=(c,s=shape)=>hear(lay(c,s));
 const show=(c)=>{const next={r:pcOf(c.r),q:c.q};setChord(next);play(next);};
 // The notes selected in the roll: the chords that hold them.
 const have=useMemo(()=>[...new Set(picked.map(pcOf))],[picked.join(',')]);// eslint-disable-line
 const fits=useMemo(()=>picked.length?candidates(doc,picked,{limit:999}):null,[doc.key,doc.scale,picked.join(',')]);// eslint-disable-line
 // The wheel follows the notes: with another set of them it shows the chord that fits best.
 useEffect(()=>{if(fits&&fits.length&&!fits.some(c=>c.chord.r===chord.r&&c.chord.q===chord.q))setChord(fits[0].chord);},[have.join(',')]);// eslint-disable-line
 // A change of key carries the chord on the wheel with it.
 const keyRef=useRef(doc.key||0);useEffect(()=>{const by=(doc.key||0)-keyRef.current;keyRef.current=doc.key||0;if(by)setChord(c=>({...c,r:pcOf(c.r+by)}));},[doc.key]);
 // What could come next: after the chord the selection is in, or after the last chord the roll holds.
 const seq=chords.map(c=>c.chord);const at=after===null||after===undefined?seq.length:Math.min(seq.length,after+1);const before=at>0?seq[at-1]:null;
 const next=useMemo(()=>explore(doc,seq,at,{mode,pool:'all',rich:false}),[doc.key,doc.scale,JSON.stringify(seq),at,mode]);// eslint-disable-line
 const phrase=useMemo(()=>compose(doc,seq.slice(0,at),{count:4,mode,pool:mode==='far'?'all':'key',turn}).slice(-4),[doc.key,doc.scale,JSON.stringify(seq),at,mode,turn]);// eslint-disable-line
 const need=fits?(fits.find(c=>c.chord.r===chord.r&&c.chord.q===chord.q)||{missing:[]}).missing:[];
 const keyName=`${KEYS[doc.key||0]} ${harmonyOf(doc).name.replace('Natural minor','minor').toLowerCase()}`;
 // What is carried: each chord with the notes it would be written as. One chord lies as the
 // voicing is set; several follow one another, each as near as it can lie to the one before.
 const carry=(e,list,name,click)=>{let prev=null;const items=list.map(c=>{const ps=list.length>1?[...(shape.bass?[bassOf(c)]:[]),...(prev=laid(c,prev))]:lay(c);return {chord:c,pitches:ps};});onDragChord(e,items,name,click);};
 const hub=(e)=>{if(e.button===0)carry(e,[chord],chordName(chord),()=>play(chord));};
 const reshape=(s)=>{setShape(s);play(chord,s);};
 // Moving the floating panel by its head.
 const grab=useRef(null);
 const onHead=(e)=>{if(!floating||e.button!==0||e.target.closest('button'))return;const el=e.currentTarget.closest('.chord-dock');const host=el.parentElement.getBoundingClientRect(),box=el.getBoundingClientRect();e.currentTarget.setPointerCapture(e.pointerId);grab.current={dx:e.clientX-box.left,dy:e.clientY-box.top,host,w:box.width};};
 const onHeadMove=(e)=>{const g=grab.current;if(!g||e.buttons!==1)return;setPlace({x:local(Math.max(4-g.w+80,Math.min(g.host.width-80,e.clientX-g.host.left-g.dx))),y:local(Math.max(0,Math.min(g.host.height-34,e.clientY-g.host.top-g.dy)))});};
 const kinds=CHORD_TYPES;const kindAt=Math.max(0,kinds.findIndex(t=>t.id===chord.q));
 const INVERSIONS=['Root position','1st inversion','2nd inversion','3rd inversion'].slice(0,Math.min(4,tones));
 return <aside className={'chord-dock chord-panel'+(floating?' floating':' docked')+(small?' small':'')} aria-label="Chords" style={floating&&place?{left:place.x,top:place.y,right:'auto'}:undefined}>
  <div className="panel-head dock-head" onPointerDown={onHead} onPointerMove={onHeadMove} onPointerUp={()=>{grab.current=null;}}>
   <h3>{floating&&<GripVertical size={12} className="dock-grip"/>}Chords <small>{small?chordName(chord):`in ${keyName}`}</small></h3>
   <span className="head-buttons">
    {canDock&&<button type="button" className="icon-button small" aria-label={floating?'Dock the chords in the side column':'Let the chords float over the roll'} title={floating?'Dock in the side column':'Float over the roll'} data-id="float" onClick={()=>setFloating(!floating)}>{floating?<Pin size={12}/>:<PinOff size={12}/>}</button>}
    {floating&&<button type="button" className="icon-button small" aria-label={small?'Open the chord panel':'Fold the chord panel'} aria-expanded={!small} data-id="fold" onClick={()=>setSmall(v=>!v)}>{small?<ChevronDown size={12}/>:<ChevronUp size={12}/>}</button>}
    <button type="button" className="icon-button small" aria-label="Close the chord panel" onClick={onClose}><X size={12}/></button></span>
  </div>
  {!small&&<div className="dock-body">
   <ChordWheel doc={doc} chord={chord} pick={show} fits={fits} voiced={lay(chord)} onHub={hub}/>
   <p className="wheel-hint">Press a chord to hear it. Drag it into the roll to use it.</p>
   <div className="wheel-act">
    <Dropdown id="chordKind" label="" compact value={kindAt} choices={kinds.map(t=>t.name)} onChange={i=>show({r:chord.r,q:kinds[i].id})}/>
    <Dropdown id="chordLen" label="" compact value={Math.max(0,lengths.findIndex(l=>l.id===len))} choices={lengths.map(l=>l.label)} onChange={i=>setLen(lengths[i].id)}/>
    <button type="button" className={'icon-button'+(voicing?' on':'')} aria-pressed={voicing} aria-label="Voicing" title="How the chord lies on the keys: inversion, open or spread, octave, a bass note" data-id="voicing" onClick={()=>setVoicing(v=>!v)}><SlidersHorizontal size={14}/></button>
   </div>
   {voicing&&<div className="voicing" role="group" aria-label="Voicing">
    <Dropdown id="inversion" label="" compact value={Math.min(shape.inv||0,INVERSIONS.length-1)} choices={INVERSIONS} onChange={i=>reshape({...shape,inv:i})}/>
    <Dropdown id="spread" label="" compact value={Math.max(0,VOICINGS.findIndex(v=>v.id===shape.style))} choices={VOICINGS.map(v=>v.name)} onChange={i=>reshape({...shape,style:VOICINGS[i].id})}/>
    <span className="stepper"><button type="button" aria-label="An octave lower" disabled={(shape.oct||0)<=-2} data-id="octDown" onClick={()=>reshape({...shape,oct:(shape.oct||0)-1})}>−</button><b className="num" title="Octave">{(shape.oct||0)>0?'+':''}{shape.oct||0}</b><button type="button" aria-label="An octave higher" disabled={(shape.oct||0)>=2} data-id="octUp" onClick={()=>reshape({...shape,oct:(shape.oct||0)+1})}>+</button></span>
    <button type="button" className={'text-button'+(shape.bass?' lit':'')} aria-pressed={!!shape.bass} data-id="bass" title="The root once more, an octave or two below" onClick={()=>reshape({...shape,bass:!shape.bass})}>Bass</button>
   </div>}
   {fits&&<section className="chord-box fits" aria-label="Chords with the selected notes">
    <div className="box-head"><h4>{fits.length?`${fits.length} chord${fits.length>1?'s':''} with ${have.map(x=>KEYS[x]).join(' ')}`:`No chord holds ${have.map(x=>KEYS[x]).join(' ')}`}</h4>
     {need.length>0&&<button type="button" className="text-link" data-id="complete" title={`Write the notes ${chordName(chord)} still needs next to the selected ones`} onClick={()=>onAddNotes(need)}>+ {need.map(x=>KEYS[x]).join(' ')}</button>}</div>
    <div className="tiles" role="list">{fits.map(o=><Tile key={o.name} doc={doc} chord={o.chord} note={o.missing.length?`+${o.missing.map(x=>KEYS[x]).join(' ')}`:''} lit={o.chord.r===chord.r&&o.chord.q===chord.q} carry={carry} show={show}/>)}</div>
   </section>}
   <section className="chord-box next" aria-label="What could come next">
    <div className="box-head"><h4>{before?`Next, after ${chordName(before)}`:'Start with'}</h4><Segmented ariaLabel="How far the next chord goes" size="sub" value={mode} onChange={setMode} items={MODES}/></div>
    <div className="tiles" role="list">{next.map((o,i)=><Tile key={o.name} doc={doc} chord={o.chord} note={o.why} best={i===0} lit={o.chord.r===chord.r&&o.chord.q===chord.q} carry={carry} show={show}/>)}</div>
    <div className="phrase" role="group" aria-label="A phrase of four chords">
     <button type="button" className="phrase-grip" data-id="phrase" aria-label={`Drag these four chords into the roll: ${phrase.map(chordName).join(', ')}`} title="Drag all four into the roll, one after another. Press to hear them." onPointerDown={e=>{if(e.button===0)carry(e,phrase,phrase.map(chordName).join(' – '),()=>play(phrase[0]));}}><GripVertical size={12}/><span>Four in a row</span></button>
     <span className="phrase-chords">{phrase.map((c,i)=><button key={i} type="button" className="phrase-chord" onClick={()=>show(c)} title={`Hear ${chordName(c)}`}>{chordName(c)}</button>)}</span>
     <button type="button" className="icon-button small" data-id="phraseAgain" aria-label="Another four" title="Another four" onClick={()=>setTurn(t=>t+1)}><RefreshCw size={12}/></button>
    </div>
   </section>
   {making&&<ChordMaker picked={picked} root={chord.r} onAdd={(t)=>{onKinds([...customChords().filter(x=>x.id!==t.id),{id:t.id,name:t.name,suffix:t.suffix,semis:t.semis.slice(1)}]);setTimeout(()=>setChord({r:chord.r,q:t.id}),0);}} onDelete={(id)=>onKinds(customChords().filter(t=>t.id!==id))}/>}
   <div className="foot-row links"><button type="button" className={'text-link'+(making?' on':'')} data-id="ownChords" aria-expanded={making} title="Chords of your own: they join the list of kinds and the chords found from notes, in every project" onClick={()=>setMaking(v=>!v)}>Your chords</button></div>
  </div>}
 </aside>;
}
