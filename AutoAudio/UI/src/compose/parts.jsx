// Auto Compose: the parts of a clip and the chord line over the roll.
//
// Parts. A clip holds its notes in parts: a lead, a bass line, chords. The strip above the roll
// has a chip for each: a press makes it the part that is edited (the others stay visible in the
// roll, dimmed), M and S mute it or play it alone, and its menu holds what is set once (name,
// colour, a stretch that repeats, the instruments it plays on, a copy, its MIDI).
//
// The chord line. Over the roll, the chords the roll holds, by name: notes of the part that start
// together. Nothing is kept beside the notes. A press plays a chord and selects its notes; a
// right-click removes them; a chord dragged out of the chord panel onto a block takes its place.
//
// The parts lane. Over the roll, every part is one block in time, on a row of its own: from the bar
// its first note is in to the bar its last note ends in. A press makes it the part that is edited,
// a drag moves it (its notes go with it; Shift takes a copy along), its right edge pulled out
// repeats it up to there, and the Cut tool splits it at a bar into two parts. Ctrl + drag stands
// the same part in one more place (3.2.0): a block with a dashed edge that plays what the part
// plays; it is moved by a drag and taken away by a right-click.
import React,{useState,useEffect,useRef} from 'react';
import {Plus,ChevronDown,Copy,Trash2,GripVertical,Repeat,X,Rows3,Split,Link2} from 'lucide-react';
import {Segmented} from '../system/components.jsx';
import {soundingParts,patchPart,PART_HUES,chordName,chordFull,chordNumeral,heardChords,lenOf,startOf,barOf,partSpan,movePart,splitPart,joinParts,loopPart,flattenPart,duplicatePart,placePart,movePlace,nearBar,barAt} from './model.js';
import {local} from './settings.js';
// The colours of the parts: the six band colours of the suite (tokens.css, editors.jsx), amber first.
export const HUES=['242,180,94','99,207,224','169,156,247','238,141,185','98,208,160','235,221,130'];
export const ARR_H=15;
export function PartsStrip({doc,part,setPart,change,rack,onAdd,onDuplicate,onRemove,onDragOut,outside,arrange,setArrange,start,say,children}){
 const out=useRef(null);// a part's chip that is being dragged: out of the window it goes to the host as MIDI
 const bar=barOf(doc);const REPEATS=[{id:0,label:'Off'},{id:bar,label:'1 bar'},{id:2*bar,label:'2 bars'},{id:4*bar,label:'4 bars'}];
 // A part repeats from the bar its first note is in. Cutting it at the start marker makes two parts of it.
 const repeat=(q,v)=>change(d=>{const span=partSpan(d,q);return patchPart(d,q.id,v?{rep:v,at:q.rep>0?(q.at||0):span?span.from:0,end:0}:{rep:0,at:0,end:0});});
 const cut=(q)=>{const r=splitPart(doc,q.id,start||0);if(!r){say('Nothing to split: put the start marker (a click in the ruler) between the notes of this part, where it should be cut.');return;}change(r.doc);setPart(r.id);say(`${q.name} was cut at the start marker.`);};
 const [menu,setMenu]=useState(null);const [naming,setNaming]=useState(null);const [text,setText]=useState('');const sounding=soundingParts(doc);const host=useRef(null);
 useEffect(()=>{if(menu===null)return;const close=(e)=>{if(host.current&&!host.current.contains(e.target))setMenu(null);};window.addEventListener('pointerdown',close,true);return()=>window.removeEventListener('pointerdown',close,true);},[menu]);
 const rename=(id)=>{const name=text.trim();if(name)change(d=>patchPart(d,id,{name:name.slice(0,24)}));setNaming(null);};
 const layers=rack.filter(l=>l.status!=='failed');
 return <div className="parts" ref={host} role="toolbar" aria-label="Parts">
  <span className="parts-label">Parts</span>
  <button type="button" className={'icon-button small arr-toggle'+(arrange?' on':'')} aria-pressed={!!arrange} aria-label="Parts as blocks in time" title="The parts as blocks in time, over the roll: drag a block to move its part, pull its right edge to repeat it, cut it in two with the Cut tool" data-id="arrange" onClick={()=>setArrange(!arrange)}><Rows3 size={13}/></button>
  <div className="parts-row" role="tablist" aria-label="The part that is edited">
  {doc.parts.map(q=>{const on=q.id===part;const count=doc.notes.filter(n=>(n.pt===undefined?doc.parts[0].id:n.pt)===q.id).length;const to=q.to||[];
   return <div key={q.id} className={'part'+(on?' active':'')+(sounding.has(q.id)?'':' silent')} style={{'--part-rgb':HUES[q.hue%PART_HUES]}} data-part={q.id}>
    {naming===q.id?<input className="part-name" autoFocus value={text} maxLength={24} aria-label="Name of the part" onChange={e=>setText(e.target.value)} onBlur={()=>rename(q.id)} onKeyDown={e=>{if(e.key==='Enter')rename(q.id);else if(e.key==='Escape')setNaming(null);e.stopPropagation();}}/>
     :<button type="button" className="part-main" role="tab" aria-selected={on} title={`${q.name}: ${count} note${count===1?'':'s'}${q.rep?`, repeats every ${+(q.rep/bar).toFixed(2)} bar${q.rep===bar?'':'s'}`:''}. Double-click to rename. Drag it out of the window onto a track of your DAW (Shift: every part).`} onClick={()=>setPart(q.id)}
      onPointerDown={e=>{if(e.button===0){out.current={id:q.id,sent:false};try{e.currentTarget.setPointerCapture(e.pointerId);}catch(err){}}}} onPointerMove={e=>{const o=out.current;if(o&&o.id===q.id&&!o.sent&&e.buttons===1&&outside(e)){o.sent=true;onDragOut(e.shiftKey?{}:{part:q.id},e.shiftKey?'the whole clip':q.name);}}} onPointerUp={()=>{out.current=null;}} onDoubleClick={()=>{setText(q.name);setNaming(q.id);}}><i className="part-dot"/><span>{q.name}</span>{q.rep>0&&<Repeat size={10} className="part-rep"/>}</button>}
    <button type="button" className={'ms'+(q.mute?' on mute':'')} aria-pressed={!!q.mute} aria-label={`Mute ${q.name}`} title="Mute this part" onClick={()=>change(d=>patchPart(d,q.id,{mute:!q.mute}))}>M</button>
    <button type="button" className={'ms'+(q.solo?' on solo':'')} aria-pressed={!!q.solo} aria-label={`Solo ${q.name}`} title="Solo: only the parts on solo play" onClick={()=>change(d=>patchPart(d,q.id,{solo:!q.solo}))}>S</button>
    <button type="button" className="part-more" aria-haspopup="menu" aria-expanded={menu===q.id} aria-label={`${q.name}: more`} onClick={()=>setMenu(menu===q.id?null:q.id)}><ChevronDown size={11}/></button>
    {menu===q.id&&<div className="part-menu" role="menu" aria-label={`${q.name}`}>
     <div className="choice-row"><span>Colour</span><span className="swatches" role="radiogroup" aria-label="Colour">{HUES.map((h,i)=><button key={i} type="button" role="radio" aria-checked={q.hue===i} aria-label={`Colour ${i+1}`} className={'swatch'+(q.hue===i?' on':'')} style={{'--part-rgb':h}} onClick={()=>change(d=>patchPart(d,q.id,{hue:i}))}/>)}</span></div>
     <div className="choice-row"><span>Repeats every</span><Segmented ariaLabel="Repeats every" size="sub" value={REPEATS.some(r=>r.id===(q.rep||0))?(q.rep||0):-1} onChange={v=>repeat(q,v)} items={REPEATS.map(r=>({...r,title:r.id?`${r.label} of this part, from where it begins, ${r.id===bar?'plays':'play'} again and again to the end of the clip (in the Parts lane, pull the right edge of its block for where the repeats end)`:'The part plays once, as it is drawn'}))}/></div>
     <div className="plays-on"><span>Plays on</span><div className="plays-list"><button type="button" role="menuitemcheckbox" aria-checked={!to.length} className={'play-on'+(!to.length?' on':'')} onClick={()=>change(d=>patchPart(d,q.id,{to:[]}))}>Every instrument</button>
      {layers.map(l=>{const has=to.includes(l.id);return <button key={l.id} type="button" role="menuitemcheckbox" aria-checked={has} className={'play-on'+(has?' on':'')} data-to={l.id} onClick={()=>change(d=>patchPart(d,q.id,{to:has?to.filter(x=>x!==l.id):[...to,l.id]}))}>{l.name}</button>;})}</div></div>
     {doc.parts.length>1&&<div className="plays-on join-with"><span>Join with</span><div className="plays-list">{doc.parts.filter(o=>o.id!==q.id).map(o=><button key={o.id} type="button" role="menuitem" className="play-on" data-join={o.id} title={`The notes of ${o.name} become notes of ${q.name}; ${o.name} goes`} onClick={()=>{setMenu(null);change(d=>joinParts(d,q.id,o.id));setPart(q.id);}}>{o.name}</button>)}</div></div>}
     <div className="menu-actions">
      <button type="button" role="menuitem" className="text-button" onClick={()=>{setMenu(null);setText(q.name);setNaming(q.id);}}>Rename</button>
      <button type="button" role="menuitem" className="text-button" data-id="splitPart" disabled={doc.parts.length>=16} title="Cut this part in two at the start marker (a click in the ruler sets it). In the Parts lane, the Cut tool does it with a click." onClick={()=>{setMenu(null);cut(q);}}><Split size={12}/> Split at marker</button>
      {(q.rep>0||(q.also||[]).length>0)&&<button type="button" role="menuitem" className="text-button" data-id="flattenPart" title="What the part repeats, and where it stands once more, become notes of their own, to be changed one by one" onClick={()=>{setMenu(null);change(d=>flattenPart(d,q.id));}}><Repeat size={12}/> Write out</button>}
      <button type="button" role="menuitem" className="text-button" data-id="duplicatePart" onClick={()=>{setMenu(null);onDuplicate(q.id);}}><Copy size={12}/> Duplicate</button>
      <button type="button" role="menuitem" className="text-button" data-id="removePart" disabled={doc.parts.length<2} title={doc.parts.length<2?'A clip keeps one part':`Remove ${q.name} and its ${count} note${count===1?'':'s'}`} onClick={()=>{setMenu(null);onRemove(q.id);}}><Trash2 size={12}/> Remove</button>
     </div>
    </div>}
   </div>;})}
  <button type="button" className="part-add" aria-label="Add a part" title="A new part: a lead, a bass line, chords. Each can be muted, repeated and sent to its own instrument." data-id="addPart" disabled={doc.parts.length>=16} onClick={onAdd}><Plus size={13}/></button>
  </div>
  <div className="parts-clip">{children}</div>
 </div>;
}
// ------------------------------------------------------------------ the chord line over the roll
export function ChordTrack({doc,blocks,sel,onPick,onRemove,zoomX,W,drop,top}){
 return <div className="chord-track" style={{width:W,top}} role="list" aria-label="Chords in the roll" data-id="chordTrack" onContextMenu={e=>e.preventDefault()}>
  {blocks.map((c,i)=>{const on=c.ids.every(id=>sel.includes(id));const target=!!drop&&drop.block===i;
   return <div key={i} role="listitem" className={'cblock'+(on?' chosen':'')+(target?' target':'')} style={{left:c.s*zoomX,width:Math.max(14,c.len*zoomX-1)}}>
    <button type="button" className="cblock-main" data-slot={i} aria-pressed={on} title={`${chordName(c.chord)}: press to hear it and select its notes; right-click to remove them. A chord dragged onto it from the chord panel takes its place.`}
     onPointerDown={e=>{if(e.button===2){e.preventDefault();onRemove(c);}}} onClick={()=>onPick(c)} onKeyDown={e=>{if(e.key==='Delete'||e.key==='Backspace'){onRemove(c);e.preventDefault();e.stopPropagation();}}}><b>{chordName(c.chord)}</b><small>{chordNumeral(doc,c.chord)}</small></button>
   </div>;})}
  {drop&&drop.block<0&&<i className="cblock-mark" style={{left:drop.beat*zoomX}}/>}
 </div>;
}
// ------------------------------------------------------------------ the parts lane over the roll
export function Arrange({doc,part,setPart,change,zoomX,W,tool,say,onDragOut,outside}){
 const bar=barOf(doc);const drag=useRef(null);const [ghost,setGhost]=useState(null);const sounding=soundingParts(doc);// ghost: {id, by} while a block is moved, {id, to} while its edge is pulled
 const beatOf=(e)=>{const r=e.currentTarget.closest('.arrange').getBoundingClientRect();return local(e.clientX-r.left)/zoomX;};
 const snap=(b,free)=>free?Math.round(b*16)/16:nearBar(doc,Math.max(0,b));const snapBy=(from,by,free)=>free?Math.round(by*16)/16:nearBar(doc,Math.max(0,from+by))-from;// a block lands on a bar line
 const barNo=(beat)=>barAt(doc,beat).index+1;
 const cutAt=(q,beat)=>{const r=splitPart(doc,q.id,beat);if(r){change(r.doc);setPart(r.id);say(`${q.name} was cut in two.`);}else say('Nothing to split there: a part is cut between its notes.');};
 const down=(e,q,span,edge)=>{if(e.button!==0)return;e.stopPropagation();if(tool==='cut'&&!edge){cutAt(q,snap(beatOf(e),e.altKey));return;}
  e.currentTarget.setPointerCapture(e.pointerId);drag.current={id:q.id,edge,x:e.clientX,beat:beatOf(e),moved:false,copy:e.shiftKey,again:!edge&&(e.ctrlKey||e.metaKey),span};};
 // One of the further places of a part: a drag moves it, a right-click takes it away.
 const downAgain=(e,q,span,i)=>{e.stopPropagation();if(e.button===2){change(x=>movePlace(x,q.id,i,null));say(`${q.name} no longer stands there.`);return;}if(e.button!==0||i<0)return;
  e.currentTarget.setPointerCapture(e.pointerId);drag.current={id:q.id,place:i,x:e.clientX,beat:beatOf(e),moved:false,span};};
 const move=(e,q)=>{const d=drag.current;if(!d||d.id!==q.id)return;
  if(!d.edge&&d.place===undefined&&outside&&outside(e)){drag.current=null;setGhost(null);onDragOut(e.shiftKey?{}:{part:q.id},e.shiftKey?'the whole clip':q.name);return;}// carried out of the window: to the host, as MIDI
  if(!d.moved&&Math.abs(e.clientX-d.x)<4)return;d.moved=true;const b=beatOf(e);
  if(d.place!==undefined){setGhost({id:q.id,place:d.place,by:Math.max(-(d.span.from+q.also[d.place]),snapBy(d.span.from+q.also[d.place],b-d.beat,e.altKey))});return;}
  if(d.again){setGhost({id:q.id,again:true,by:Math.max(-d.span.from,snapBy(d.span.from,b-d.beat,e.altKey))});return;}
  if(d.edge)setGhost({id:q.id,to:Math.max(d.span.from+(e.altKey?.25:bar),snap(b,e.altKey))});else setGhost({id:q.id,by:Math.max(-d.span.from,snapBy(d.span.from,b-d.beat,e.altKey))});};
 const up=(e,q)=>{const d=drag.current;drag.current=null;const g=ghost;setGhost(null);if(!d||d.id!==q.id)return;if(!d.moved){setPart(q.id);return;}
  if(d.place!==undefined){if(g&&g.by)change(x=>movePlace(x,q.id,d.place,d.span.from+q.also[d.place]+g.by));return;}
  if(d.again){if(g&&g.by){change(x=>placePart(x,q.id,d.span.from+g.by));say(`${q.name} stands there as well: the same notes, not a copy.`);}return;}
  if(d.edge){if(g&&g.to!==undefined)change(x=>loopPart(x,q.id,g.to));return;}
  if(g&&g.by){if(d.copy)change(x=>{const r=duplicatePart(x,q.id);return movePart(r.doc,r.id,g.by);});else change(x=>movePart(x,q.id,g.by));}};
 const onKey=(e,q,span)=>{const dir=e.key==='ArrowRight'?1:e.key==='ArrowLeft'?-1:0;
  if(e.key==='Enter'||e.key===' '){setPart(q.id);e.preventDefault();e.stopPropagation();}
  else if(dir>0&&(e.ctrlKey||e.metaKey)){change(x=>placePart(x,q.id,span.to+Math.max(0,...(q.also||[]))));e.preventDefault();e.stopPropagation();}
  else if(dir){if(e.shiftKey)change(x=>loopPart(x,q.id,span.to+dir*bar));else change(x=>movePart(x,q.id,dir*bar));e.preventDefault();e.stopPropagation();}};
 const onKeyAgain=(e,q,span,i)=>{const dir=e.key==='ArrowRight'?1:e.key==='ArrowLeft'?-1:0;
  if(e.key==='Enter'||e.key===' '){setPart(q.id);e.preventDefault();e.stopPropagation();}
  else if(e.key==='Delete'||e.key==='Backspace'){change(x=>movePlace(x,q.id,i,null));e.preventDefault();e.stopPropagation();}
  else if(dir){change(x=>movePlace(x,q.id,i,span.from+q.also[i]+dir*bar));e.preventDefault();e.stopPropagation();}};
 return <div className={'arrange'+(tool==='cut'?' cutting':'')} style={{width:W,height:doc.parts.length*ARR_H+3}} role="list" aria-label="Parts in time" data-id="arrangeLane" onContextMenu={e=>e.preventDefault()}>
  {doc.parts.map((q,row)=>{const span=partSpan(doc,q);if(!span)return null;const held=ghost&&ghost.id===q.id?ghost:null;const mine=held&&held.place===undefined&&!held.again?held:null;
   const places=(q.also||[]).map((by,i)=>({i,by:by+(held&&held.place===i?held.by:0),moving:!!(held&&held.place===i)}));if(held&&held.again&&held.by)places.push({i:-1,by:held.by,moving:true});const from=span.from+(mine&&mine.by?mine.by:0),to=mine&&mine.to!==undefined?mine.to:span.to+(mine&&mine.by?mine.by:0);const on=q.id===part;
   const repeats=mine&&mine.to!==undefined?mine.to>span.to+1e-9||span.rep>0&&mine.to>span.from+span.rep+1e-9:span.rep>0;const rep=span.rep>0?span.rep:span.to-span.from;
   return <React.Fragment key={q.id}><div role="listitem" className={'ablock'+(on?' active':'')+(sounding.has(q.id)?'':' silent')+(repeats?' looping':'')+(mine?' moving':'')} style={{'--part-rgb':HUES[q.hue%PART_HUES],left:from*zoomX,width:Math.max(10,(to-from)*zoomX-1),top:row*ARR_H+2,height:ARR_H-2}}>
    <button type="button" className="ablock-main" data-block={q.id} aria-pressed={on} aria-label={`${q.name}: bars ${barNo(span.from)} to ${barNo(span.to-1e-6)}${span.rep?', repeating':''}`}
     title={tool==='cut'?`Click to cut ${q.name} in two at this bar`:`${q.name}: press to edit it, drag to move it in time (Shift: a copy; Ctrl: the same part once more), or out of the window onto a track of your DAW.`}
     onPointerDown={e=>down(e,q,span,false)} onPointerMove={e=>move(e,q)} onPointerUp={e=>up(e,q)} onPointerCancel={e=>up(e,q)} onKeyDown={e=>onKey(e,q,span)}><span>{q.name}</span>{span.rep>0&&<Repeat size={9}/>}</button>
    {repeats&&Array.from({length:Math.min(128,Math.max(0,Math.ceil((to-from)/rep-1e-9)-1))},(_,k)=><i key={k} className="ablock-tick" style={{left:(k+1)*rep*zoomX}}/>)}
    <i className="ablock-edge" role="separator" aria-label={`Where ${q.name} stops repeating`} title="Pull out: the part repeats up to here. Pull back onto the part: it plays once." onPointerDown={e=>down(e,q,span,true)} onPointerMove={e=>move(e,q)} onPointerUp={e=>up(e,q)} onPointerCancel={e=>up(e,q)}/>
   </div>
   {places.map(o=><div key={'a'+o.i} role="listitem" className={'ablock linked'+(sounding.has(q.id)?'':' silent')+(o.moving?' moving':'')} style={{'--part-rgb':HUES[q.hue%PART_HUES],left:(span.from+o.by)*zoomX,width:Math.max(10,(span.to-span.from)*zoomX-1),top:row*ARR_H+2,height:ARR_H-2}}>
    <button type="button" className="ablock-main" data-again={o.i} data-of={q.id} aria-label={`${q.name} once more, from bar ${barNo(span.from+o.by)}`} title={`${q.name} once more: the same notes, not a copy. Drag to move it; right-click takes it away.`}
     onPointerDown={e=>downAgain(e,q,span,o.i)} onPointerMove={e=>move(e,q)} onPointerUp={e=>up(e,q)} onPointerCancel={e=>up(e,q)} onKeyDown={e=>onKeyAgain(e,q,span,o.i)}><Link2 size={9}/><span>{q.name}</span></button></div>)}
   </React.Fragment>;})}
 </div>;
}
