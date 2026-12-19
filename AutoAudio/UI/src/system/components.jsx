// Auto Audio design system: the components every page of the suite shares (rotary knob, dropdown,
// switch, segmented tabs, meters, status, the product marks). Their look is in tokens.css and
// controls.css beside this file. Every component is a working control bound by its caller to a
// real parameter or measurement; none holds decorative state.
import React,{useRef,useState,useEffect,useLayoutEffect,useMemo} from 'react';
import {createPortal} from 'react-dom';
import {RotateCcw,Lock,ChevronDown,Check} from 'lucide-react';
import {fmt,clamp} from '../bridge.js';
// ------------------------------------------------------------------ rotary knob
const SIZES={s:52,m:64,l:80,xl:132};
export function RotaryKnob({id,label,value,lo,hi,def,unit,onChange,onCommit,onReset,size='m',bipolar,log,held,locked,disabled,hint}){
 const ref=useRef(null);const drag=useRef(null);const [entry,setEntry]=useState(null);const [dragging,setDragging]=useState(false);
 const px=SIZES[size]||SIZES.m;
 const useLog=!!log&&lo>0&&hi>lo;
 const toN=v=>useLog?Math.log(clamp(v,lo,hi)/lo)/Math.log(hi/lo):(v-lo)/(hi-lo);
 const fromN=n=>useLog?lo*Math.pow(hi/lo,clamp(n,0,1)):lo+clamp(n,0,1)*(hi-lo);
 const norm=clamp(toN(value),0,1);
 const centre=bipolar===undefined?(lo<0&&hi>0):bipolar;const zero=centre?toN(0):0;
 const a0=-135,a1=135;const angle=a0+norm*(a1-a0);const zeroAngle=a0+zero*(a1-a0);
 const arc=(from,to,r)=>{const s=Math.min(from,to),e=Math.max(from,to);const p=(d)=>[32+r*Math.sin(d*Math.PI/180),32-r*Math.cos(d*Math.PI/180)];const [sx,sy]=p(s),[ex,ey]=p(e);return `M${sx.toFixed(2)},${sy.toFixed(2)} A${r},${r} 0 ${e-s>180?1:0} 1 ${ex.toFixed(2)},${ey.toFixed(2)}`;};
 const inert=locked||disabled;
 const set=(v,commit)=>{if(inert)return;const c=clamp(v,lo,hi);onChange(c);if(commit&&onCommit)onCommit(c);};
 const reset=()=>{if(inert)return;if(onReset)onReset();else set(def,true);};
 const onPointerDown=(e)=>{if(inert||e.button!==0)return;e.preventDefault();ref.current.setPointerCapture(e.pointerId);drag.current={y:e.clientY,n:toN(value),moved:false};setDragging(true);};
 const onPointerMove=(e)=>{if(!drag.current)return;const fine=e.shiftKey?.2:1;const dy=drag.current.y-e.clientY;if(Math.abs(dy)>1)drag.current.moved=true;set(fromN(drag.current.n+dy/200*fine),false);};
 const onPointerUp=(e)=>{if(!drag.current)return;drag.current=null;setDragging(false);try{ref.current.releasePointerCapture(e.pointerId);}catch(err){}if(onCommit)onCommit(value);};
 const onKey=(e)=>{if(inert)return;const step=1/40*(e.shiftKey?.2:1);if(e.key==='ArrowUp'||e.key==='ArrowRight'){set(fromN(toN(value)+step),true);e.preventDefault();}else if(e.key==='ArrowDown'||e.key==='ArrowLeft'){set(fromN(toN(value)-step),true);e.preventDefault();}else if(e.key==='Home'){set(lo,true);e.preventDefault();}else if(e.key==='End'){set(hi,true);e.preventDefault();}else if(e.key==='Backspace'||e.key==='Delete'){reset();e.preventDefault();}else if(e.key==='Enter'){setEntry(String(Number(value.toFixed(3))));e.preventDefault();}};
 // The wheel only acts on a focused knob, so scrolling the page never changes a value.
 const onWheel=(e)=>{if(inert||document.activeElement!==ref.current)return;e.preventDefault();set(fromN(toN(value)-Math.sign(e.deltaY)/60),true);};
 const onDoubleClick=(e)=>{if(inert)return;if(e.altKey){reset();return;}setEntry(String(Number(value.toFixed(3))));};
 const commitEntry=()=>{const v=parseFloat(entry);if(isFinite(v))set(v,true);setEntry(null);};
 const changed=held||Math.abs(value-def)>1e-6;
 const cls=['knob','size-'+size,changed?'changed':'',held?'held':'',locked?'locked':'',disabled?'disabled':'',dragging?'dragging':''].filter(Boolean).join(' ');
 return <div className={cls} data-id={id}>
  <svg ref={ref} viewBox="0 0 64 64" width={px} height={px} role="slider" tabIndex={inert?-1:0} aria-label={label} aria-valuemin={lo} aria-valuemax={hi} aria-valuenow={Number(value.toFixed(3))} aria-valuetext={fmt(value,unit)+(unit?' '+unit:'')} aria-disabled={inert||undefined} onPointerDown={onPointerDown} onPointerMove={onPointerMove} onPointerUp={onPointerUp} onPointerCancel={onPointerUp} onKeyDown={onKey} onWheel={onWheel} onDoubleClick={onDoubleClick}>
   <g className="knob-ticks">{Array.from({length:11},(_,i)=>{const a=(a0+i*(a1-a0)/10)*Math.PI/180;const r1=28.6,r2=i%5===0?31.6:30.4;return <line key={i} x1={32+r1*Math.sin(a)} y1={32-r1*Math.cos(a)} x2={32+r2*Math.sin(a)} y2={32-r2*Math.cos(a)}/>;})}</g>
   <path d={arc(a0,a1,25)} className="knob-track"/>
   {changed&&<path d={arc(centre?zeroAngle:a0,angle,25)} className="knob-arc"/>}
   {!changed&&<circle cx={32+25*Math.sin(zeroAngle*Math.PI/180)} cy={32-25*Math.cos(zeroAngle*Math.PI/180)} r="1.7" className="knob-zero"/>}
   <circle cx="32" cy="32" r="19" className="knob-cap"/>
   <circle cx="32" cy="32" r="18.4" className="knob-rim"/>
   <line x1={32+8*Math.sin(angle*Math.PI/180)} y1={32-8*Math.cos(angle*Math.PI/180)} x2={32+15.5*Math.sin(angle*Math.PI/180)} y2={32-15.5*Math.cos(angle*Math.PI/180)} className="knob-pointer"/>
   {locked&&<g className="knob-lock" transform="translate(23,23) scale(.75)"><rect x="3" y="11" width="18" height="11" rx="2"/><path d="M7 11V7a5 5 0 0 1 10 0v4"/></g>}
  </svg>
  <b>{label}</b>
  {entry!==null?<input className="knob-entry" autoFocus value={entry} aria-label={`${label} value`} onChange={e=>setEntry(e.target.value)} onBlur={commitEntry} onKeyDown={e=>{if(e.key==='Enter')commitEntry();else if(e.key==='Escape')setEntry(null);}}/>
   :<small className="knob-value"><span className="num">{fmt(value,unit)}</span>{unit&&<span className="unit">{unit}</span>}</small>}
  {held?<button type="button" className="knob-release" aria-label={`Release ${label}`} title={`Return to the automatic value (${fmt(def,unit)}${unit?' '+unit:''})`} onClick={reset}><RotateCcw size={9}/><span>{size==='s'?'auto':`auto ${fmt(def,unit)}`}</span></button>:locked?<em className="knob-hint"><Lock size={8}/> locked</em>:!changed&&!disabled?<em className="knob-hint auto">auto</em>:hint?<em className="knob-hint">{hint}</em>:<em className="knob-hint blank"/>}
 </div>;
}
// ------------------------------------------------------------------ dropdown (custom listbox)
export function Dropdown({id,label,value,choices,onChange,compact,disabled,hidden}){
 // `hidden`: indices of choices that are not offered (the value keeps its index in the full list).
 const shown=(i)=>!(hidden&&hidden.includes(i));const step=(a,d)=>{let i=a+d;while(i>=0&&i<choices.length&&!shown(i))i+=d;return i>=0&&i<choices.length?i:a;};const edge=(d)=>{let i=d>0?0:choices.length-1;while(!shown(i)&&i>=0&&i<choices.length)i+=d;return i;};
 const [open,setOpen]=useState(false);const [active,setActive]=useState(value);const btnRef=useRef(null);const listRef=useRef(null);const [pos,setPos]=useState(null);const typed=useRef({text:'',t:0});const mouse=useRef({x:-1,y:-1});
 // Hover follows real pointer movement only: a re-render under a resting cursor must not override keyboard navigation.
 const hover=(i)=>(e)=>{const m=mouse.current;if(m.x===e.clientX&&m.y===e.clientY)return;mouse.current={x:e.clientX,y:e.clientY};setActive(i);};
 const current=choices[value]??choices[0];
 const place=()=>{const b=btnRef.current;if(!b)return;const r=b.getBoundingClientRect();const host=(b.closest('.app')||document.body).getBoundingClientRect();const scale=(b.closest('.app')||{}).currentCSSZoom||1;const estimate=Math.min((choices.length-(hidden?hidden.length:0))*30+12,280);const below=host.bottom-r.bottom-8;const up=below<estimate*scale&&r.top-host.top>estimate*scale;// A page that is drawn larger or smaller as a whole (CSS zoom on .app): the list is drawn at the same size, and its place is counted in its own lengths.
  const app=b.closest('.app');const z=app&&app.currentCSSZoom>0?app.currentCSSZoom:1;const wide=Math.max(r.width,180*z);
  setPos({zoom:z===1?undefined:z,left:Math.max(host.left+6,Math.min(r.left,host.right-6-wide))/z,top:(up?r.top-4-estimate*z:r.bottom+4)/z,width:wide/z,maxHeight:Math.min(280,(up?r.top-host.top-8:below)/z),up});};
 const show=()=>{if(disabled)return;setActive(value);place();setOpen(true);};
 const choose=(i)=>{onChange(i);setOpen(false);btnRef.current&&btnRef.current.focus();};
 useEffect(()=>{if(!open)return;const close=(e)=>{if(btnRef.current&&btnRef.current.contains(e.target))return;if(listRef.current&&listRef.current.contains(e.target))return;setOpen(false);};const onResize=()=>place();window.addEventListener('pointerdown',close);window.addEventListener('resize',onResize);return()=>{window.removeEventListener('pointerdown',close);window.removeEventListener('resize',onResize);};},[open]);// eslint-disable-line
 useLayoutEffect(()=>{if(open&&listRef.current){const el=listRef.current.querySelector(`[data-index="${active}"]`);if(el)el.scrollIntoView({block:'nearest'});}},[open,active]);
 const onKey=(e)=>{if(disabled)return;if(!open){if(e.key==='ArrowDown'||e.key==='ArrowUp'||e.key==='Enter'||e.key===' '){show();e.preventDefault();}return;}
  if(e.key==='ArrowDown'){setActive(a=>step(a,1));e.preventDefault();}else if(e.key==='ArrowUp'){setActive(a=>step(a,-1));e.preventDefault();}else if(e.key==='Home'){setActive(edge(1));e.preventDefault();}else if(e.key==='End'){setActive(edge(-1));e.preventDefault();}else if(e.key==='Enter'||e.key===' '){choose(active);e.preventDefault();}else if(e.key==='Escape'){setOpen(false);e.stopPropagation();e.preventDefault();btnRef.current&&btnRef.current.focus();}else if(e.key==='Tab'){setOpen(false);}
  else if(e.key.length===1){const now=Date.now();typed.current={text:(now-typed.current.t<800?typed.current.text:'')+e.key.toLowerCase(),t:now};const i=choices.findIndex((c,k)=>shown(k)&&c.toLowerCase().startsWith(typed.current.text));if(i>=0)setActive(i);}};
 const listId=`dd-${id}-list`;
 return <div className={'dropdown '+(compact?'compact ':'')+(disabled?'disabled':'')} data-id={id}>
  {label&&<span className="dd-label">{label}</span>}
  <button ref={btnRef} type="button" className={'dd-button '+(open?'open':'')} aria-haspopup="listbox" aria-expanded={open} aria-controls={open?listId:undefined} aria-label={label||id} disabled={disabled} onClick={()=>open?setOpen(false):show()} onKeyDown={onKey}><span className="dd-value">{current}</span><ChevronDown size={13} className="dd-chevron"/></button>
  {open&&pos&&createPortal(<ul ref={listRef} id={listId} className={'dd-list '+(pos.up?'up':'')} role="listbox" aria-label={label||id} aria-activedescendant={`${listId}-${active}`} style={{zoom:pos.zoom,left:pos.left,top:pos.top,width:pos.width,maxHeight:pos.maxHeight}} onKeyDown={onKey} tabIndex={-1}>
   {choices.map((c,i)=>shown(i)&&<li key={c} id={`${listId}-${i}`} data-index={i} role="option" aria-selected={i===value} className={(i===value?'selected ':'')+(i===active?'active':'')} onPointerMove={hover(i)} onClick={()=>choose(i)}>{i===value&&<Check size={12}/>}<span>{c}</span></li>)}
  </ul>,document.body)}
 </div>;
}
// ------------------------------------------------------------------ toggle, segmented, status
export function Toggle({id,label,value,onChange,aria,hint,disabled}){
 return <button type="button" className={'toggle '+(value?'on ':'')+(disabled?'disabled':'')} data-id={id} role="switch" aria-checked={!!value} aria-label={aria||label} disabled={disabled} onClick={()=>onChange(value?0:1)}><i/><span>{label}{hint&&<em>{hint}</em>}</span></button>;
}
export function Segmented({items,value,onChange,ariaLabel,size,icons}){
 const ref=useRef(null);
 const onKey=(e)=>{const idx=items.findIndex(i=>i.id===value);if(e.key==='ArrowRight'||e.key==='ArrowDown'){onChange(items[(idx+1)%items.length].id);e.preventDefault();}else if(e.key==='ArrowLeft'||e.key==='ArrowUp'){onChange(items[(idx-1+items.length)%items.length].id);e.preventDefault();}else if(e.key==='Home'){onChange(items[0].id);e.preventDefault();}else if(e.key==='End'){onChange(items[items.length-1].id);e.preventDefault();}};
 return <div ref={ref} className={'segmented '+(size||'')} role="tablist" aria-label={ariaLabel} onKeyDown={onKey}>{items.map(it=>{const Icon=it.icon;return <button key={it.id} type="button" role="tab" aria-selected={value===it.id} tabIndex={value===it.id||(it===items[0]&&!items.some(i=>i.id===value))?0:-1} className={(value===it.id?'active ':'')+(it.state||'')} title={it.title} onClick={()=>onChange(it.id)}>{Icon&&<Icon size={13}/>}{it.dot&&<i className={'tab-dot '+it.dot}/>}<span>{it.label}</span></button>;})}</div>;
}
export function StatusDot({state,label}){return <span className={'status-dot '+state} title={label} aria-label={label}/>;}
// ------------------------------------------------------------------ meters
// Peak hold: remembers the maximum for `hold` ms, then falls at `fall` dB per second, down to the
// level of the moment and never below it (the tick rests on the end of the bar, it does not sink into it).
export function usePeakHold(value,hold=1500,fall=12){
 const st=useRef({peak:-100,t:0,last:performance.now()});const [,tick]=useState(0);
 const now=performance.now();const s=st.current;const dt=(now-s.last)/1000;s.last=now;const floor=isFinite(value)?Math.max(-100,value):-100;
 if(value>s.peak){s.peak=value;s.t=now;}else if(now-s.t>hold){s.peak=Math.max(floor,s.peak-fall*dt);}
 useEffect(()=>{if(s.peak>-100&&s.peak>value){const id=setTimeout(()=>tick(x=>x+1),120);return()=>clearTimeout(id);}});
 return s.peak;
}
// One family of meters: a well-coloured track with a hairline, a smooth fill and a 2 px peak-hold
// tick. A level fill is drawn in the accent and turns toward amber between --warn-at and --hot-at
// (positions on the track, set here from the thresholds in dB); a reduction fill is amber.
const trackVars=(warnFrac,hotFrac)=>({'--warn-at':`${(warnFrac*100).toFixed(2)}%`,'--hot-at':`${(hotFrac*100).toFixed(2)}%`});
export function LevelMeter({label,value,peak,lo=-60,hi=0,warn=-12,hot=-3,vertical,size}){
 const frac=v=>clamp((v-lo)/(hi-lo),0,1);const pos=v=>frac(v)*100;const live=value>-95;
 return <div className={'level-meter '+(vertical?'vertical ':'')+(size||'')}>{label&&<small>{label}</small>}<div className={'track meter-track '+(vertical?'v':'h')} style={trackVars(frac(warn),frac(hot))}><i className={'fill meter-fill '+(value>hot?'hot':'')} style={vertical?{height:`${live?pos(value):0}%`}:{width:`${live?pos(value):0}%`}}/>{peak>-95&&<b className={'hold meter-hold '+(peak>hot?'hot':'')} style={vertical?{bottom:`${pos(peak)}%`}:{left:`${pos(peak)}%`}}/>}</div></div>;
}
// The dB scale of a meter: every mark stands at its true position along the track.
export function MeterScale({marks,lo=-60,hi=0,vertical,gr,max=12,minor,className}){
 const pos=v=>(gr?clamp(v/max,0,1):clamp((v-lo)/(hi-lo),0,1))*100;
 return <div className={'meter-scale '+(vertical?'v ':'h ')+(className||'')} aria-hidden="true">{marks.map(m=>{const p=pos(m);return <span key={m} className={(p<=0?'first ':p>=100?'last ':'')+(minor&&minor.includes(m)?'minor':'')} style={vertical?(gr?{top:`${p}%`}:{bottom:`${p}%`}):{left:`${p}%`}}>{gr&&m>0?'-'+m:m}</span>;})}</div>;
}
// Bar meter with its label and scale, in the same family. `gr` mode is a gain-reduction meter
// (value = dB of reduction): it grows from the top when vertical, from the left when horizontal.
export function BarMeter({label,value,peak,lo=-60,hi=0,warn=-12,hot=-3,vertical=true,gr=false,max=12,scale}){
 const frac=gr?clamp((value||0)/max,0,1):(value>-95?clamp((value-lo)/(hi-lo),0,1):0);
 const pk=!gr&&peak>-95?clamp((peak-lo)/(hi-lo),0,1):null;
 const marks=scale||(gr?[0,3,6,9,12].filter(m=>m<=max):[-60,-40,-24,-12,-6,-3,0]);
 const pos=v=>gr?clamp(v/max,0,1):clamp((v-lo)/(hi-lo),0,1);
 return <div className={'bar-meter '+(vertical?'v ':'h ')+(gr?'gr':'')} role="meter" aria-label={label} aria-valuemin={gr?0:lo} aria-valuemax={gr?max:hi} aria-valuenow={Number((value||0).toFixed(1))}>
  {label&&<small className="bm-label">{label}</small>}
  <div className="bm-body">
   <div className={'bm-track meter-track '+(vertical?'v':'h')} style={trackVars(gr?1:pos(warn),gr?1:pos(hot))}>
    <i className={'bm-fill meter-fill '+(gr?'gr':'')} style={vertical?{height:`${frac*100}%`}:{width:`${frac*100}%`}}/>
    {pk!==null&&<b className={'bm-peak meter-hold '+(peak>hot?'hot':'')} style={vertical?{bottom:`${pk*100}%`}:{left:`${pk*100}%`}}/>}
   </div>
   <MeterScale className="bm-scale" marks={marks} lo={lo} hi={hi} gr={gr} max={max} vertical={vertical}/>
  </div>
 </div>;
}
export function GRMeter({label,value,max=12,vertical,unit='dB'}){
 const v=Math.max(0,value||0);return <div className={'gr-meter '+(vertical?'vertical':'')}>{label&&<small>{label}</small>}<div className={'track meter-track '+(vertical?'v':'h')}><i className="meter-fill gr" style={vertical?{height:`${clamp(v/max,0,1)*100}%`}:{width:`${clamp(v/max,0,1)*100}%`}}/></div><span className="num">{v.toFixed(1)}<em>{unit}</em></span></div>;
}
// Keeps the last N samples of a measurement for a history sparkline (UI refresh rate, real data).
export function useHistory(value,n=120){
 const buf=useRef(new Array(n).fill(0));useEffect(()=>{buf.current.push(isFinite(value)?value:0);if(buf.current.length>n)buf.current.shift();});return buf.current;
}
export function History({values,max=12,label,invert}){
 const w=240,h=36;const pts=values.map((v,i)=>[i*w/Math.max(1,values.length-1),invert?h-clamp(v/max,0,1)*h:clamp(v/max,0,1)*h]);
 return <div className="history-box">{label&&<small>{label}</small>}<svg viewBox={`0 0 ${w} ${h}`} preserveAspectRatio="none" aria-hidden="true"><path d={pts.map((p,i)=>`${i?'L':'M'}${p[0].toFixed(1)},${p[1].toFixed(1)}`).join(' ')+` L${w},${invert?h:0} L0,${invert?h:0} Z`} className="hist-fill"/><path d={pts.map((p,i)=>`${i?'L':'M'}${p[0].toFixed(1)},${p[1].toFixed(1)}`).join(' ')} className="hist-line"/></svg></div>;
}
// Keeps the last `seconds` of a measurement with the time of each sample, for a trace against time.
// It samples on the renders the meters already cause, at most every `step` ms, and has no timer of
// its own. A moment with nothing measured leaves a gap: nothing is filled in. `rev` changes whenever
// the trail does, so a drawing made from it can be kept until then.
export function useTrail(value,seconds=30,step=250){
 const st=useRef({points:[],head:0,rev:0});const s=st.current;const now=performance.now();
 if(now-s.head>=step){s.head=now;if(value!==undefined&&value!==null&&isFinite(value)&&value>-95)s.points.push({t:now,v:value});const from=now-seconds*1000;while(s.points.length&&s.points[0].t<from)s.points.shift();s.rev++;}
 return s;
}
export function Readout({label,value,unit,digits=1,sub,warn,big}){
 const ok=value!==undefined&&value!==null&&isFinite(value)&&value>-95;
 return <div className={'readout '+(big?'big ':'')+(warn?'warn':'')}><label>{label}</label><div className="readout-value"><span className="num">{ok?Number(value).toFixed(digits):'—'}</span><span className="unit">{unit}</span></div><span className="readout-sub" title={sub||undefined}>{sub||' '}</span></div>;
}
// ------------------------------------------------------------------ the suite's identity
// One gradient for every knob cap on the page (a page renders this once, at its root).
export function SystemDefs(){
 return <svg width="0" height="0" style={{position:'absolute'}} aria-hidden="true" focusable="false"><defs>
  <linearGradient id="aa-knob-cap" x1="0" y1="0" x2="0" y2="1"><stop offset="0%" stopColor="#343a41"/><stop offset="100%" stopColor="#1d2025"/></linearGradient>
  <linearGradient id="aa-knob-rim" x1="0" y1="0" x2="0" y2="1"><stop offset="0%" stopColor="#fff" stopOpacity=".26"/><stop offset="60%" stopColor="#fff" stopOpacity=".04"/><stop offset="100%" stopColor="#fff" stopOpacity="0"/></linearGradient>
 </defs></svg>;
}
// The three product marks, drawn in one 2 px round stroke on a 20 px grid: levels (Auto Mixer),
// levels held under a ceiling (Auto Master), a pitch line between two notes (Auto Compose).
// The installer draws the same three shapes (installer/Installer.cs, Theme.Mark).
export function ProductMark({product,size=20}){
 return <svg className="product-mark" viewBox="0 0 20 20" width={size} height={size} aria-hidden="true">
  {product==='master'?<><path d="M3 4h14"/><path d="M4.5 11v5M8.2 8v8M11.8 8v8M15.5 11v5"/></>
  :product==='compose'?<><path d="M5.2 14.4C9.6 14.4 9.2 5.6 14.8 5.6"/><circle className="dot" cx="3.6" cy="14.4" r="1.9"/><circle className="dot" cx="16.4" cy="5.6" r="1.9"/></>
  :<path d="M3 8.5v3M6.5 5.5v9M10 2.5v15M13.5 6.5v7M17 9v2"/>}
 </svg>;
}
// Loudness against its goal (Auto Master), in one well on one LUFS axis. Below: the short-term
// loudness as a bar of the meter family, the integrated loudness as a line. Above it: the short-term
// loudness of the last `seconds`, newest at the bar and older upward, drawn as one path. The goal is a
// line through both. Every value is a measurement or the plan's target; with nothing measured the
// well stands empty.
export function LoudnessScale({integrated,shortTerm,goal,lo=-30,hi=-4,seconds=30}){
 const pos=v=>clamp((v-lo)/(hi-lo),0,1)*100;const has=v=>v!==undefined&&v!==null&&isFinite(v)&&v>-95;
 const marks=[-24,-18,-14,-10,-6];
 const trail=useTrail(shortTerm,seconds);
 const d=useMemo(()=>{let out='',last=null;for(const p of trail.points){out+=(last===null||p.t-last>1000?'M':'L')+pos(p.v).toFixed(1)+','+(100-(trail.head-p.t)/(seconds*10)).toFixed(1);last=p.t;}if(last!==null&&trail.head-last<=1000&&has(shortTerm))out+='L'+pos(shortTerm).toFixed(1)+',100';return out;},[trail.rev,shortTerm,lo,hi,seconds]);// eslint-disable-line
 return <div className="loudness" role="img" aria-label={`Loudness: integrated ${has(integrated)?integrated.toFixed(1)+' LUFS':'not measured'}${has(goal)?', goal '+goal.toFixed(1)+' LUFS':''}`}>
  <div className="loud-well">
   {marks.map(m=><i key={m} className="loud-tick" style={{left:`${pos(m)}%`}}/>)}
   <div className="loud-hist"><svg viewBox="0 0 100 100" preserveAspectRatio="none" aria-hidden="true"><path className="loud-trail" d={d}/></svg><span className="loud-ago">{seconds} s ago</span></div>
   <div className="loud-track">
    {has(shortTerm)&&<i className="loud-short" style={{width:`${pos(shortTerm)}%`}}/>}
    {has(integrated)&&<i className="loud-now" style={{left:`${pos(integrated)}%`}}/>}
   </div>
   {has(goal)&&<i className="loud-goal" style={{left:`${pos(goal)}%`}}/>}
  </div>
  <div className="loud-scale">{marks.map(m=><span key={m} style={{left:`${pos(m)}%`}}>{m}</span>)}</div>
 </div>;
}
