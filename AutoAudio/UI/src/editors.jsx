// Audio visualisers and graph editors (product 0.7.0). Every curve is computed from the real
// filter parameters (RBJ biquad responses, the same formulas as Dsp.h) and every meter reads the
// engine's own measurements. Graphs are pixel-accurate (measured size), log-frequency, keyboard
// and pointer operable, with per-band colours, a hover readout and a selected-band highlight.
import React,{useRef,useState,useEffect,useMemo,useId} from 'react';
// SVG ids must be unique per graph instance: a reference resolves to the first id in the document.
const useUid=()=>useId().replace(/[^a-zA-Z0-9]/g,'');
import {fmt,fmtHz,fmtDb,clamp} from './bridge.js';
import {GRMeter,History,useHistory,BarMeter,LevelMeter,MeterScale} from './system/components.jsx';
const PAD=18;
export const logX=(hz,w)=>PAD+(w-2*PAD)*Math.log(clamp(hz,20,20000)/20)/Math.log(1000);
export const xToHz=(x,w)=>20*Math.pow(1000,clamp((x-PAD)/(w-2*PAD),0,1));
const xToHzRaw=(x,w)=>20*Math.pow(1000,(x-PAD)/(w-2*PAD)); // beyond the 20 Hz–20 kHz labels, for curves that reach the plot edges
const logXRaw=(hz,w)=>PAD+(w-2*PAD)*Math.log(hz/20)/Math.log(1000);
const hzShort=(hz)=>hz>=1000?(hz/1000).toFixed(hz%1000?1:0)+'k':String(Math.round(hz));
// Display responses are computed at 96 kHz so the curve never folds back above the audible band.
export function biquadDb(kind,hz,f0,db,q,sr=96000){hz=Math.min(hz,sr*.49);const w=2*Math.PI*Math.max(1,Math.min(f0,sr*.45))/sr,c=Math.cos(w),s=Math.sin(w),A=Math.pow(10,db/40),al=s/(2*q);let b0=1,b1=0,b2=0,a0=1,a1=0,a2=0;const t=2*Math.sqrt(A)*al;
 if(kind==='hp'){b0=(1+c)/2;b1=-(1+c);b2=b0;a0=1+al;a1=-2*c;a2=1-al;}else if(kind==='lp'){b0=(1-c)/2;b1=1-c;b2=b0;a0=1+al;a1=-2*c;a2=1-al;}
 else if(kind==='bell'){b0=1+al*A;b1=-2*c;b2=1-al*A;a0=1+al/A;a1=-2*c;a2=1-al/A;}
 else if(kind==='ls'){b0=A*((A+1)-(A-1)*c+t);b1=2*A*((A-1)-(A+1)*c);b2=A*((A+1)-(A-1)*c-t);a0=(A+1)+(A-1)*c+t;a1=-2*((A-1)+(A+1)*c);a2=(A+1)+(A-1)*c-t;}
 else if(kind==='hs'){b0=A*((A+1)+(A-1)*c+t);b1=-2*A*((A-1)+(A+1)*c);b2=A*((A+1)+(A-1)*c-t);a0=(A+1)-(A-1)*c+t;a1=2*((A-1)-(A+1)*c);a2=(A+1)-(A-1)*c-t;}
 const ww=2*Math.PI*hz/sr,c1=Math.cos(ww),s1=Math.sin(ww),c2=Math.cos(2*ww),s2=Math.sin(2*ww);const nr=b0+b1*c1+b2*c2,ni=-(b1*s1+b2*s2),dr=a0+a1*c1+a2*c2,di=-(a1*s1+a2*s2);return 20*Math.log10(Math.sqrt((nr*nr+ni*ni)/Math.max(1e-24,dr*dr+di*di)));}
// ------------------------------------------------------------------ equaliser bands
export const EQ_NODES=[
 {id:'hpf',label:'High-pass',xf:'hpf',kind:'hp',color:'#A8ACB3'},
 {id:'low',label:'Low shelf',xf:'lowHz',yf:'lowDb',kind:'shelf',color:'#63CFE0'},
 {id:'body',label:'Body bell',xf:'bodyHz',yf:'bodyDb',kind:'bell',color:'#F2B45E'},
 {id:'mid',label:'Mid bell',xf:'midHz',yf:'midDb',kind:'bell',color:'#EE8DB9'},
 {id:'presence',label:'Presence',xf:'presenceHz',yf:'presenceDb',kind:'bell',color:'#A99CF7'},
 {id:'high',label:'High shelf',xf:'highHz',yf:'highDb',kind:'shelf',color:'#62D0A0'},
 {id:'air',label:'Air',xf:'airHz',yf:'airDb',kind:'shelf',color:'#EBDD82'},
 {id:'lpf',label:'Low-pass',xf:'lpf',kind:'lp',color:'#A8ACB3'}];
// Response of one band (the same eight stages as Engine::coefficients).
// The filters are off at their extremes (20 Hz / 20 kHz): no contribution, a straight line, until a click activates them.
export const filterOff={hp:v=>(v.hpf||20)<=20.5,lp:v=>(v.lpf||20000)>=19900};
export const nodeDb=(id,v,hz)=>{switch(id){case 'hpf':return filterOff.hp(v)?0:biquadDb('hp',hz,v.hpf||20,0,.707);case 'lpf':return filterOff.lp(v)?0:biquadDb('lp',hz,v.lpf||20000,0,.707);case 'low':return biquadDb('ls',hz,v.lowHz||180,v.lowDb||0,.707);case 'body':return biquadDb('bell',hz,v.bodyHz||120,v.bodyDb||0,1);case 'mid':return biquadDb('bell',hz,v.midHz||350,v.midDb||0,1);case 'presence':return biquadDb('bell',hz,v.presenceHz||3000,v.presenceDb||0,1);case 'high':return biquadDb('hs',hz,v.highHz||6000,v.highDb||0,.707);case 'air':return biquadDb('hs',hz,v.airHz||12000,v.airDb||0,.707);default:return 0;}};
export const eqResponseDb=(v,hz)=>EQ_NODES.reduce((sum,n)=>sum+nodeDb(n.id,v,hz),0);
const nodeActive=(n,v)=>n.yf?Math.abs(v[n.yf]||0)>.05:(n.kind==='hp'?(v.hpf||20)>21:(v.lpf||20000)<19900);
const clampTo=(f,v)=>f?clamp(v,f.lo,f.hi):v;
// ------------------------------------------------------------------ sizing and dragging
export function useSize(ref,fallbackW=600,fallbackH=220){const [size,setSize]=useState([fallbackW,fallbackH]);useEffect(()=>{const el=ref.current;if(!el||typeof ResizeObserver==='undefined')return;const ro=new ResizeObserver(entries=>{for(const e of entries){const cw=Math.round(e.contentRect.width),ch=Math.round(e.contentRect.height);if(cw>50)setSize(([pw,ph])=>pw===cw&&ph===ch?[pw,ph]:[cw,ch]);}});ro.observe(el);return()=>ro.disconnect();},[ref]);return size;}
export function useWidth(ref,fallback=600){return useSize(ref,fallback)[0];}
const useGraphSize=(ref,fill,height)=>{const [w,bh]=useSize(ref,600,height);return [w,fill&&bh>80?bh:height];};
function useSvgDrag(svgRef){
 const state=useRef(null);
 const start=(e,move,end)=>{if(e.button!==undefined&&e.button!==0)return;e.preventDefault();e.stopPropagation();const el=e.currentTarget;try{el.setPointerCapture(e.pointerId);}catch(err){}state.current={move,end,el};};
 const onMove=(e)=>{if(!state.current||!svgRef.current)return false;const r=svgRef.current.getBoundingClientRect();state.current.moved=true;state.current.move((e.clientX-r.left)/r.width,(e.clientY-r.top)/r.height,e);return true;};
 // A click without movement selects only; it never commits (a commit at the automatic value would release a held field).
 const onUp=(e)=>{if(!state.current)return;const s=state.current;state.current=null;try{s.el.releasePointerCapture(e.pointerId);}catch(err){}if(s.moved)s.end();};
 return {start,onMove,onUp,active:()=>!!state.current};
}
const path=(pts)=>pts.map((p,i)=>`${i?'L':'M'}${p[0].toFixed(1)},${p[1].toFixed(1)}`).join(' ');
// Catmull-Rom through the samples as cubic Béziers: a smooth line between dense samples.
const smooth=(pts)=>{if(pts.length<3)return path(pts);let d=`M${pts[0][0].toFixed(1)},${pts[0][1].toFixed(1)}`;for(let i=0;i<pts.length-1;i++){const p0=pts[Math.max(0,i-1)],p1=pts[i],p2=pts[i+1],p3=pts[Math.min(pts.length-1,i+2)];const c1=[p1[0]+(p2[0]-p0[0])/6,p1[1]+(p2[1]-p0[1])/6],c2=[p2[0]-(p3[0]-p1[0])/6,p2[1]-(p3[1]-p1[1])/6];d+=` C${c1[0].toFixed(1)},${c1[1].toFixed(1)} ${c2[0].toFixed(1)},${c2[1].toFixed(1)} ${p2[0].toFixed(1)},${p2[1].toFixed(1)}`;}return d;};
const N=200;
// Frequency grid: decade lines strong, intermediate faint, labels along the bottom.
const FreqAxis=({w,h,labels=true})=><g>{[30,40,50,60,70,80,90,100,200,300,400,500,600,700,800,900,1000,2000,3000,4000,5000,6000,7000,8000,9000,10000].map(f=><line key={f} x1={logX(f,w)} y1="0" x2={logX(f,w)} y2={h} className={'ed-grid '+([100,1000,10000].includes(f)?'strong':'')}/>)}{labels&&[50,100,200,500,1000,2000,5000,10000].map(f=><text key={f} x={logX(f,w)} y={h-5} className="ed-axis-text mid">{hzShort(f)}</text>)}</g>;
// 24-band spectrum as an area / line on a log axis (−85 … −20 dB).
const spectrumPath=(spec,w,h,top=4,bottom=4)=>{if(!spec||!spec.some(x=>x>-95))return null;const y=db=>h-bottom-clamp((db+85)/65,0,1)*(h-top-bottom);const pts=spec.map((db,i)=>[logX(30*Math.pow(600,i/23),w),y(db)]);return {line:smooth(pts),area:smooth(pts)+` L${pts[pts.length-1][0].toFixed(1)},${h} L${pts[0][0].toFixed(1)},${h} Z`};};
const specAt=(spec,hz)=>{if(!spec)return null;const i=clamp(Math.log(hz/30)/Math.log(600)*23,0,23);const a=Math.floor(i),b=Math.min(23,a+1),t=i-a;const v=spec[a]*(1-t)+spec[b]*t;return v>-95?v:null;};
function useHover(svgRef,w,values,spectrumIn){
 const [hover,setHover]=useState(null);
 const onMove=(e)=>{if(!svgRef.current)return;const r=svgRef.current.getBoundingClientRect();const x=e.clientX-r.left;if(x<PAD||x>w-PAD){setHover(null);return;}const hz=xToHz(x,w);setHover({x,hz,gain:values?eqResponseDb(values,hz):null,level:specAt(spectrumIn,hz)});};
 return [hover,onMove,()=>setHover(null)];
}
const Readout=({x,w,lines})=><g className="hover-readout"><line x1={x} y1="0" x2={x} y2="100%" className="hover-line"/><rect x={Math.min(w-150,x+8)} y="8" width="142" height={12+lines.length*15} rx="5" className="hover-box"/>{lines.map((l,i)=><text key={i} x={Math.min(w-150,x+8)+8} y={24+i*15} className={'hover-text '+(i?'':'strong')}>{l}</text>)}</g>;
// A band node: coloured disc, ring when selected, amber ring when manually held, label above.
const Node=({x,y,color,label,selected,held,active,interactive,aria,valuenow,valuetext,onDown,onKey,onFocus,onDouble,square,kind})=><g className={'ed-node '+(kind?kind+' ':'')+(selected?'selected ':'')+(held?'held ':'')+(active?'active':'')} transform={`translate(${x.toFixed(1)},${y.toFixed(1)})`} role={interactive?'slider':undefined} tabIndex={interactive?0:-1} aria-label={aria} aria-valuenow={valuenow} aria-valuetext={valuetext} onPointerDown={onDown} onKeyDown={onKey} onFocus={onFocus} onDoubleClick={onDouble}>
 <circle r="14" className="ed-hit"/>
 {selected&&<circle r="12" className="ed-ring" style={{stroke:color}}/>}
 {square?<rect x="-6.5" y="-6.5" width="13" height="13" rx="2.5" className="ed-dot" style={{fill:color}}/>:<circle r={selected?8:6.5} className="ed-dot" style={{fill:color}}/>}
 <text y="-15" className="ed-node-label">{label}</text>
</g>;
/**
 * Equaliser graph. Interactive when `onSet` is given (drag nodes); otherwise a display of the real
 * response over the input (and output) spectrum with a hover readout. Each active band also draws
 * its own response in its colour, as current equalisers do.
 */
export function EqGraph({fields,values,spectrumIn,spectrumOut,reference,onSet,onCommit,onRelease,selected,onSelect,onNodeOpen,height=220,range=12,compact,fill}){
 const boxRef=useRef(null),svgRef=useRef(null);const [w,h]=useGraphSize(boxRef,fill,height);const drag=useSvgDrag(svgRef);const uid=useUid();
 const top=14,bottom=18;const yRaw=db=>top+(h-top-bottom)/2-clamp(db,-4*range,4*range)/range*((h-top-bottom)/2-6);const yOf=db=>yRaw(clamp(db,-range,range));const dbOf=ny=>(top+(h-top-bottom)/2-ny*h)/((h-top-bottom)/2-6)*range;
 const interactive=!!onSet;
 const nodes=EQ_NODES.filter(n=>(n.xf?fields[n.xf]:true)&&(n.yf?fields[n.yf]:true)&&(n.xf||n.yf));
 const deps=[w,h,values.hpf,values.lpf,values.lowHz,values.lowDb,values.bodyHz,values.bodyDb,values.midHz,values.midDb,values.presenceHz,values.presenceDb,values.highHz,values.highDb,values.airHz,values.airDb];
 const curves=useMemo(()=>{const sum=[];const per={};const hzs=[];for(let i=0;i<=N;i++)hzs.push(xToHzRaw(i/N*w,w));for(const n of nodes)if(nodeActive(n,values))per[n.id]=hzs.map(hz=>[logXRaw(hz,w),yRaw(nodeDb(n.id,values,hz))]);for(const hz of hzs)sum.push([logXRaw(hz,w),yRaw(eqResponseDb(values,hz))]);return {sum,per};},deps);// eslint-disable-line
 const d=smooth(curves.sum);const zero=yOf(0);
 const specIn=spectrumPath(spectrumIn,w,h,top,bottom),specOut=spectrumPath(spectrumOut,w,h,top,bottom),specRef=spectrumPath(reference,w,h,top,bottom);
 const [hover,hoverMove,hoverLeave]=useHover(svgRef,w,values,spectrumIn);
 const pos=n=>({x:logX(n.xFixed||values[n.xf]||20,w),y:n.yf?yOf(values[n.yf]||0):zero});
 const applyDrag=(n,nx,ny)=>{if(n.xf)onSet(n.xf,clampTo(fields[n.xf],xToHz(nx*w,w)),false);if(n.yf)onSet(n.yf,clampTo(fields[n.yf],Math.round(dbOf(ny)*10)/10),false);};
 const key=(n,e)=>{if(!interactive)return;const fine=e.shiftKey?.2:1;if(n.yf&&(e.key==='ArrowUp'||e.key==='ArrowDown')){onSet(n.yf,clampTo(fields[n.yf],(values[n.yf]||0)+(e.key==='ArrowUp'?.5:-.5)*fine),true);e.preventDefault();}
  else if(n.xf&&(e.key==='ArrowLeft'||e.key==='ArrowRight')){onSet(n.xf,clampTo(fields[n.xf],(values[n.xf]||fields[n.xf].lo)*(e.key==='ArrowRight'?1+.05*fine:1/(1+.05*fine))),true);e.preventDefault();}
  else if(e.key==='Backspace'||e.key==='Delete'){[n.xf,n.yf].filter(Boolean).forEach(onRelease);e.preventDefault();}};
 const held=n=>[n.xf,n.yf].filter(Boolean).some(id=>fields[id]&&fields[id].held);
 const sel=nodes.find(n=>n.id===selected)||null;
 return <div className={'graph eq-graph '+(compact?'compact ':'')+(interactive?'interactive ':'')+(fill?'fill':'')} ref={boxRef}>
  <svg ref={svgRef} viewBox={`0 0 ${w} ${h}`} width={w} height={h} role="group" aria-label="Equaliser graph" onPointerMove={e=>{if(!drag.onMove(e))hoverMove(e);}} onPointerUp={drag.onUp} onPointerCancel={drag.onUp} onPointerLeave={hoverLeave}>
   <defs><linearGradient id={'spec-in-'+uid} x1="0" y1="0" x2="0" y2="1"><stop offset="0%" stopColor="var(--accent)" stopOpacity=".28"/><stop offset="100%" stopColor="var(--accent)" stopOpacity=".02"/></linearGradient><clipPath id={'eq-clip-'+uid}><rect x="0" y="0" width={w} height={h}/></clipPath></defs>
   <FreqAxis w={w} h={h}/>
   {[-12,-9,-6,-3,3,6,9,12].filter(v=>Math.abs(v)<=range).map(v=><g key={v}><line x1="0" y1={yOf(v)} x2={w} y2={yOf(v)} className={'ed-grid '+(v%6?'':'strong')}/>{v%6===0&&<text x={w-6} y={yOf(v)-3} className="ed-axis-text right">{v>0?'+':''}{v}</text>}</g>)}
   <line x1="0" y1={zero} x2={w} y2={zero} className="ed-axis"/>
   {specIn&&<path d={specIn.area} fill={`url(#spec-in-${uid})`} clipPath={`url(#eq-clip-${uid})`}/>}{specIn&&<path d={specIn.line} className="spec-in"/>}
   {specOut&&<path d={specOut.line} className="spec-out"/>}
   {specRef&&<path d={specRef.line} className="spec-ref"/>}
   <g clipPath={`url(#eq-clip-${uid})`}>{nodes.map(n=>curves.per[n.id]?<g key={'b'+n.id} className={'ed-band '+(sel&&sel.id===n.id?'selected':'')}>{n.kind!=='hp'&&n.kind!=='lp'&&<path d={smooth(curves.per[n.id])+` L${w},${zero} L0,${zero} Z`} className="ed-band-fill" style={{fill:n.color}}/>}<path d={smooth(curves.per[n.id])} className="ed-band-line" style={{stroke:n.color}}/></g>:null)}
   <path d={d} className="ed-line-glow"/><path d={d} className="ed-line"/></g>
   {hover&&!drag.active()&&<Readout x={hover.x} w={w} lines={[fmtHz(hover.hz)+(hover.level!==null?`   in ${hover.level.toFixed(1)} dB`:''),`EQ ${hover.gain>=0?'+':''}${hover.gain.toFixed(2)} dB`]}/>}
   {nodes.map(n=>{const p=pos(n);const v=n.yf?(values[n.yf]||0):(values[n.xf]||0);return <Node key={n.id} kind={n.kind} x={p.x} y={p.y} color={n.color} selected={sel&&sel.id===n.id} held={held(n)} active={nodeActive(n,values)} interactive={interactive} aria={n.label} valuenow={Number(v.toFixed(2))} valuetext={n.yf?`${v.toFixed(1)} dB at ${fmtHz(n.xFixed||values[n.xf])}`:fmtHz(v)} label={n.yf?`${n.label}  ${(v>=0?'+':'')+v.toFixed(1)} dB · ${fmtHz(n.xFixed||values[n.xf]||0)}`:`${n.label}  ${fmtHz(v)}`} onDown={e=>{if(interactive){onSelect&&onSelect(n.id);if((n.kind==='hp'&&filterOff.hp(values))||(n.kind==='lp'&&filterOff.lp(values)))onSet(n.xf,n.kind==='hp'?40:16000,true);drag.start(e,(nx,ny)=>applyDrag(n,nx,ny),()=>[n.xf,n.yf].filter(Boolean).forEach(id=>onCommit(id)));}else if(onNodeOpen){onNodeOpen(n.id);}}} onKey={e=>key(n,e)} onFocus={()=>onSelect&&onSelect(n.id)} onDouble={()=>interactive&&[n.xf,n.yf].filter(Boolean).forEach(onRelease)}/>;})}
  </svg>
 </div>;
}
// ------------------------------------------------------------------ dynamic EQ
export const DYN_COLORS=['#63CFE0','#A99CF7','#F2B45E','#EE8DB9'];
export const DYN_BANDS=[1,2,3].map(n=>({id:'band'+n,label:'Band '+n,hz:`dyn${n}Hz`,q:`dyn${n}Q`,depth:`dyn${n}Depth`,thr:`dyn${n}Threshold`,index:n-1,color:DYN_COLORS[n-1]})).concat([{id:'calm',label:'Calm band',hz:'calmHz',q:'calmQ',depth:'calmDepth',thr:'calmThreshold',calm:true,index:3,color:DYN_COLORS[3]}]);
export function DynEqGraph({fields,values,gr=[],spectrumIn,onSet,onCommit,onRelease,selected,onSelect,height=220,fill}){
 const boxRef=useRef(null),svgRef=useRef(null);const [w,h]=useGraphSize(boxRef,fill,height);const drag=useSvgDrag(svgRef);const range=8;const uid=useUid();
 const top=30,bottom=22;const yOf=depth=>top+clamp(depth,0,range)/range*(h-top-bottom);const depthOf=ny=>clamp((ny*h-top)/(h-top-bottom)*range,0,6);
 const bands=DYN_BANDS.filter(b=>fields[b.hz]&&fields[b.depth]);
 const sel=bands.find(b=>b.id===selected)||bands[0];
 const shape=(b,depth)=>{const hz=values[b.hz]||1000,q=values[b.q]||1;if(depth<=.02)return null;const pts=[];for(let i=0;i<=N;i++){const f=xToHzRaw(i/N*w,w);pts.push([logXRaw(f,w),yOf(-biquadDb('bell',f,hz,-depth,q))]);}return {area:smooth(pts)+` L${w},${yOf(0)} L0,${yOf(0)} Z`,line:smooth(pts)};};
 const specIn=spectrumPath(spectrumIn,w,h,top,bottom);
 const key=(b,e)=>{const fine=e.shiftKey?.2:1;if(e.key==='ArrowDown'||e.key==='ArrowUp'){onSet(b.depth,clampTo(fields[b.depth],(values[b.depth]||0)+(e.key==='ArrowDown'?.25:-.25)*fine),true);e.preventDefault();}
  else if(e.key==='ArrowLeft'||e.key==='ArrowRight'){onSet(b.hz,clampTo(fields[b.hz],(values[b.hz]||fields[b.hz].lo)*(e.key==='ArrowRight'?1+.05*fine:1/(1+.05*fine))),true);e.preventDefault();}
  else if(e.key==='Backspace'||e.key==='Delete'){[b.hz,b.q,b.depth,b.thr].forEach(id=>fields[id]&&onRelease(id));e.preventDefault();}};
 const held=b=>[b.hz,b.q,b.depth,b.thr].some(id=>fields[id]&&fields[id].held);
 return <div className={'graph dyn-graph '+(fill?'fill':'')} ref={boxRef}>
  <svg ref={svgRef} viewBox={`0 0 ${w} ${h}`} width={w} height={h} role="group" aria-label="Dynamic EQ graph" onPointerMove={drag.onMove} onPointerUp={drag.onUp} onPointerCancel={drag.onUp}>
   <defs><clipPath id={'dyn-clip-'+uid}><rect x="0" y="0" width={w} height={h}/></clipPath></defs>
   <FreqAxis w={w} h={h}/>
   {specIn&&<path d={specIn.line} className="spec-in faint" clipPath={`url(#dyn-clip-${uid})`}/>}
   {[2,4,6,8].map(v=><g key={v}><line x1="0" y1={yOf(v)} x2={w} y2={yOf(v)} className={'ed-grid '+(v%4?'':'strong')}/><text x={w-6} y={yOf(v)-3} className="ed-axis-text right">−{v}</text></g>)}
   <line x1="0" y1={yOf(0)} x2={w} y2={yOf(0)} className="ed-axis"/><text x={w-6} y={yOf(0)-4} className="ed-axis-text right">0 dB</text>
   {bands.map(b=>{const s=shape(b,values[b.depth]||0);const isSel=sel&&sel.id===b.id;return s?<g key={b.id+'s'} className={'ed-band '+(isSel?'selected':'')}><path d={s.area} className="ed-band-fill" style={{fill:b.color}}/><path d={s.line} className="ed-band-line" style={{stroke:b.color}}/></g>:null;})}
   {bands.map(b=>{const s=shape(b,Math.min(values[b.depth]||0,gr[b.index]||0));return s?<path key={b.id+'d'} d={s.area} className="ed-band-live" style={{fill:b.color}}/>:null;})}
   {bands.map(b=>{const x=logX(values[b.hz]||1000,w),y=yOf(values[b.depth]||0);const depth=values[b.depth]||0;return <Node key={b.id} x={x} y={y} color={b.color} selected={sel&&sel.id===b.id} held={held(b)} active={depth>.02} interactive aria={b.label} valuenow={Number(depth.toFixed(2))} valuetext={`${depth.toFixed(1)} dB at ${fmtHz(values[b.hz]||0)}`} label={`${b.label}  −${depth.toFixed(1)} dB · ${fmtHz(values[b.hz]||0)}${(gr[b.index]||0)>.05?` · now −${gr[b.index].toFixed(1)}`:''}`} onDown={e=>{onSelect(b.id);drag.start(e,(nx,ny)=>{onSet(b.hz,clampTo(fields[b.hz],xToHz(nx*w,w)),false);onSet(b.depth,clampTo(fields[b.depth],Math.round(depthOf(ny)*10)/10),false);},()=>{onCommit(b.hz);onCommit(b.depth);});}} onKey={e=>key(b,e)} onFocus={()=>onSelect(b.id)} onDouble={()=>[b.hz,b.q,b.depth,b.thr].forEach(id=>fields[id]&&onRelease(id))}/>;})}
  </svg>
 </div>;
}
// ------------------------------------------------------------------ multiband
export const BAND_COLORS=['#63CFE0','#A99CF7','#F2B45E'];
export function MultibandGraph({fields,values,bandGr=[],spectrumIn,onSet,onCommit,onRelease,selected,onSelect,height=200,fill}){
 const boxRef=useRef(null),svgRef=useRef(null);const [w,h]=useGraphSize(boxRef,fill,height);const drag=useSvgDrag(svgRef);
 const lo=values.crossLow||120,hi=values.crossHigh||4000;const amounts=[values.lowComp??1,values.midComp??1,values.highComp??1];const edges=[20,lo,hi,20000];
 const specIn=spectrumPath(spectrumIn,w,h,22,22);
 const setLow=(hz,commit)=>onSet('crossLow',clampTo(fields.crossLow,Math.min(hz,hi/2)),commit);
 const setHigh=(hz,commit)=>onSet('crossHigh',clampTo(fields.crossHigh,Math.max(hz,lo*2)),commit);
 const handle=(id,hz,label,setter)=>{const f=fields[id];if(!f)return null;const x=logX(hz,w);return <g key={id} className={'ed-handle '+(f.held?'held':'')} transform={`translate(${x.toFixed(1)},0)`} role="slider" tabIndex={0} aria-label={label} aria-valuenow={Math.round(hz)} aria-valuetext={fmtHz(hz)} onPointerDown={e=>drag.start(e,(nx)=>setter(Math.round(xToHz(nx*w,w)),false),()=>onCommit(id))} onKeyDown={e=>{const fine=e.shiftKey?.2:1;if(e.key==='ArrowLeft'||e.key==='ArrowRight'){setter(hz*(e.key==='ArrowRight'?1+.04*fine:1/(1+.04*fine)),true);e.preventDefault();}else if(e.key==='Backspace'||e.key==='Delete'){onRelease(id);e.preventDefault();}}} onDoubleClick={()=>onRelease(id)}><rect x="-10" y="0" width="20" height={h} className="ed-hit"/><line x1="0" y1="0" x2="0" y2={h} className="ed-handle-line"/><rect x="-24" y={h/2-11} width="48" height="22" rx="6" className="ed-grip"/><text x="0" y={h/2+4} className="ed-grip-text">{fmtHz(hz)}</text></g>;};
 return <div className={'graph bands-graph '+(fill?'fill':'')} ref={boxRef}>
  <svg ref={svgRef} viewBox={`0 0 ${w} ${h}`} width={w} height={h} role="group" aria-label="Multiband graph" onPointerMove={drag.onMove} onPointerUp={drag.onUp} onPointerCancel={drag.onUp}>
   {[0,1,2].map(b=><rect key={b} x={logX(edges[b],w)} y="0" width={Math.max(0,logX(edges[b+1],w)-logX(edges[b],w))} height={h} className={'band-area '+(selected===b?'selected':'')} style={{fill:BAND_COLORS[b]}} onClick={()=>onSelect&&onSelect(b)}/>)}
   <FreqAxis w={w} h={h}/>
   {specIn&&<path d={specIn.line} className="spec-in"/>}
   {[0,1,2].map(b=>{const cx=(logX(edges[b],w)+logX(edges[b+1],w))/2;const g=Math.max(0,bandGr[b]||0);const bh=clamp(g/12,0,1)*(h-50);return <g key={'m'+b}><text x={cx} y="16" className="band-label" style={{fill:BAND_COLORS[b]}}>{['Low','Mid','High'][b]} × {amounts[b].toFixed(2)}{g>.05?` · −${g.toFixed(1)} dB`:''}</text><rect x={cx-16} y={h-22-bh} width="32" height={bh} rx="2" className="band-gr" style={{fill:BAND_COLORS[b]}}/></g>;})}
   {handle('crossLow',lo,'Low crossover',setLow)}{handle('crossHigh',hi,'High crossover',setHigh)}
  </svg>
 </div>;
}
// ------------------------------------------------------------------ compressor / glue
export function CompressorGraph({fields,values,gr=0,inputDb,outputDb,onSet,onCommit,onRelease,height=220,ratioField='ratio',thresholdField='threshold',label,fill}){
 const boxRef=useRef(null),svgRef=useRef(null);const [w,h]=useGraphSize(boxRef,fill,height);const drag=useSvgDrag(svgRef);
 const uid=useUid();const t=clamp(values[thresholdField]??0,-60,0),r=Math.max(1,values[ratioField]||1);const knee=6;
 const size=Math.max(80,Math.min(w-44,h-30));const ox=(w-size)/2,oy=14;const x=db=>ox+(db+60)/60*size,y=db=>oy+size-(db+60)/60*size;
 const out=inDb=>{const over=inDb-t;if(over<=-knee/2)return inDb;if(over>=knee/2)return t+over/r;const g=(over+knee/2)**2/(2*knee);return inDb-g*(1-1/r);};
 const pts=[];for(let i=0;i<=240;i++){const inDb=-60+i/4;pts.push([x(inDb),y(out(inDb))]);}
 const d=smooth(pts);
 const hist=useHistory(gr,120);const peakGr=Math.max(...hist.slice(-45));
 const rLo=fields[ratioField]?.lo??1,rHi=fields[ratioField]?.hi??6,tLo=fields[thresholdField]?.lo??-48;
 // The threshold handle moves freely: left / right sets the threshold, down / up raises / lowers the ratio.
 const startRef=useRef(null);
 const dragMain=(nx,ny)=>{const px=nx*w,py=ny*h;if(!startRef.current)startRef.current={py,r};const db=clamp((px-ox)/size*60-60,tLo,0);onSet(thresholdField,Math.round(db*10)/10,false);const dr=(py-startRef.current.py)/size*(rHi-rLo)*1.5;onSet(ratioField,Math.round(clamp(startRef.current.r+dr,rLo,rHi)*100)/100,false);};
 const endMain=()=>{startRef.current=null;onCommit(thresholdField);onCommit(ratioField);};
 const dragRatio=(nx,ny)=>{const py=ny*h;const outAt0=clamp(-(py-oy-size)/size*60-60,-60,0);const ratio=clamp((0-t)/Math.max(.5,(outAt0-t)),rLo,rHi);onSet(ratioField,Math.round(ratio*100)/100,false);};
 const keyT=(e)=>{const fine=e.shiftKey?.2:1;if(e.key==='ArrowLeft'){onSet(thresholdField,clampTo(fields[thresholdField],t-1*fine),true);e.preventDefault();}else if(e.key==='ArrowRight'){onSet(thresholdField,clampTo(fields[thresholdField],t+1*fine),true);e.preventDefault();}else if(e.key==='ArrowDown'){onSet(ratioField,clampTo(fields[ratioField],r+.1*fine),true);e.preventDefault();}else if(e.key==='ArrowUp'){onSet(ratioField,clampTo(fields[ratioField],r-.1*fine),true);e.preventDefault();}else if(e.key==='Backspace'){onRelease(thresholdField);onRelease(ratioField);e.preventDefault();}};
 const keyR=(e)=>{const fine=e.shiftKey?.2:1;if(e.key==='ArrowUp'||e.key==='ArrowRight'){onSet(ratioField,clampTo(fields[ratioField],r+.1*fine),true);e.preventDefault();}else if(e.key==='ArrowDown'||e.key==='ArrowLeft'){onSet(ratioField,clampTo(fields[ratioField],r-.1*fine),true);e.preventDefault();}else if(e.key==='Backspace'){onRelease(ratioField);e.preventDefault();}};
 const inLive=inputDb>-95;const inC=clamp(inputDb,-60,0);
 return <div className={'graph comp-graph '+(fill?'fill':'')}>
  <div className="comp-plot" ref={boxRef}><svg ref={svgRef} viewBox={`0 0 ${w} ${h}`} width={w} height={h} role="group" aria-label={label||'Compressor transfer curve'} onPointerMove={drag.onMove} onPointerUp={drag.onUp} onPointerCancel={drag.onUp}>
   <defs><linearGradient id={'comp-fill-'+uid} x1="0" y1="0" x2="0" y2="1"><stop offset="0%" stopColor="var(--accent-2)" stopOpacity=".26"/><stop offset="100%" stopColor="var(--accent-2)" stopOpacity=".02"/></linearGradient><radialGradient id={'comp-bg-'+uid} cx="50%" cy="0%" r="100%"><stop offset="0%" stopColor="#17191D"/><stop offset="100%" stopColor="#090A0C"/></radialGradient></defs>
   <rect x={ox} y={oy} width={size} height={size} rx="6" fill={`url(#comp-bg-${uid})`} className="comp-bg"/>
   {[-48,-36,-24,-12].map(v=><g key={v}><line x1={x(v)} y1={oy} x2={x(v)} y2={oy+size} className="ed-grid strong"/><line x1={ox} y1={y(v)} x2={ox+size} y2={y(v)} className="ed-grid strong"/><text x={x(v)} y={oy+size+12} className="ed-axis-text mid">{v}</text><text x={ox-4} y={y(v)+3} className="ed-axis-text right">{v}</text></g>)}
   {[-54,-42,-30,-18,-6].map(v=><g key={v}><line x1={x(v)} y1={oy} x2={x(v)} y2={oy+size} className="ed-grid"/><line x1={ox} y1={y(v)} x2={ox+size} y2={y(v)} className="ed-grid"/></g>)}
   <line x1={x(-60)} y1={y(-60)} x2={x(0)} y2={y(0)} className="ed-axis dashed"/>
   <rect x={x(t-knee/2)} y={oy} width={Math.max(0,x(t+knee/2)-x(t-knee/2))} height={size} className="knee-area"/>
   <path d={d+` L${x(0)},${y(-60)} L${x(-60)},${y(-60)} Z`} fill={`url(#comp-fill-${uid})`}/>
   <path d={d} className="ed-line-glow"/><path d={d} className="ed-line"/>
   {inLive&&<g className="comp-marker"><line x1={x(inC)} y1={y(out(inC))} x2={x(inC)} y2={oy+size} className="level-line in"/><line x1={ox} y1={y(out(inC))} x2={x(inC)} y2={y(out(inC))} className="level-line out"/><circle cx={x(inC)} cy={y(out(inC))} r="4.5" className="comp-dot"/></g>}
   <text x={ox+size-4} y={oy+size-5} className="ed-axis-text right">in dB</text><text x={ox+5} y={oy+11} className="ed-axis-text">out dB</text>
   <Node x={x(t)} y={y(out(t))} color="var(--accent-2)" selected={false} held={!!fields[thresholdField]?.held||!!fields[ratioField]?.held} active interactive aria="Threshold" valuenow={t} valuetext={`${t.toFixed(1)} dB, ratio ${r.toFixed(2)}:1`} label={`Threshold ${t.toFixed(1)} dB · ${r.toFixed(2)}:1`} onDown={e=>drag.start(e,dragMain,endMain)} onKey={keyT} onDouble={()=>{onRelease(thresholdField);onRelease(ratioField);}}/>
   <Node x={x(0)} y={y(out(0))} color="var(--accent)" selected={false} held={!!fields[ratioField]?.held} active interactive square aria="Ratio" valuenow={Number(r.toFixed(2))} valuetext={`${r.toFixed(2)}:1`} label={`Ratio ${r.toFixed(2)}:1`} onDown={e=>drag.start(e,dragRatio,()=>onCommit(ratioField))} onKey={keyR} onDouble={()=>onRelease(ratioField)}/>
  </svg></div>
  <div className="graph-foot"><BarMeter gr label="Gain reduction" value={gr} max={12} vertical={false}/><span className="graph-foot-note num">{(gr||0).toFixed(1)} dB now · {Math.max(0,peakGr||0).toFixed(1)} dB peak</span></div>
 </div>;
}
// ------------------------------------------------------------------ limiter and stereo displays
/** Level panel: input and output as L / R level meters over a numbered scale, and an optional upright
 *  reduction meter at the right. These are the meters of the main page's output cell, a step thicker. */
const LEVEL_MARKS=[-60,-48,-36,-30,-24,-18,-15,-12,-9,-6,-3,0],LEVEL_MINOR=[-48,-30,-18,-15,-9,-3];
export function LevelPanel({peaks,holds=[],gr,grLabel='Reduction',grMax=12,hot=-3}){
 const row=(label,v,pk)=><div className="lp-row" key={label}><LevelMeter label={label} value={v} peak={pk} hot={hot} size="large"/><span className="num">{fmtDb(v)}</span></div>;
 const scale=<MeterScale className="lp-scale" marks={LEVEL_MARKS} minor={LEVEL_MINOR}/>;
 return <div className="level-panel">
  <div className="lp-main">
   <div className="lp-group"><div className="lp-title">Input</div>{row('L',peaks[0],holds[0]??-100)}{row('R',peaks[1],holds[1]??-100)}{scale}</div>
   <div className="lp-group"><div className="lp-title">Output</div>{row('L',peaks[2],holds[2]??-100)}{row('R',peaks[3],holds[3]??-100)}{scale}</div>
  </div>
  {gr!==undefined&&<div className="lp-gr"><BarMeter gr label={grLabel} value={gr} max={grMax} scale={[0,3,6,9,12,18,24].filter(m=>m<=grMax)}/><span className="num lp-gr-value">{(gr||0).toFixed(1)} dB</span></div>}
 </div>;
}
export function LimiterPanel({values,peaks,holds,truePeakOut,ceilingHit,limiterNow,limiterPeak,active}){
 return <div className="limiter-panel">
  <LevelPanel peaks={peaks} holds={holds} gr={limiterNow} grLabel="Limiting" grMax={12} hot={values.ceiling??-1}/>
  <div className="limiter-readouts">
   <div className="readout big"><label>True peak</label><div className="readout-value"><span className="num">{fmtDb(truePeakOut,2)}</span><span className="unit">dBTP</span></div></div>
   <div className="readout"><label>Ceiling</label><div className="readout-value"><span className="num">{(values.ceiling??-1).toFixed(2)}</span><span className="unit">dBTP</span></div></div>
   <div className="readout"><label>Goal</label><div className="readout-value"><span className="num">{(values.target??-14).toFixed(1)}</span><span className="unit">LUFS</span></div></div>
   <div className={'readout '+(ceilingHit?'warn':'')}><label>{ceilingHit?'Above ceiling':'Limiting'}</label><div className="readout-value"><span className="num">{(limiterNow||0).toFixed(1)}</span><span className="unit">dB</span></div><span className="readout-sub">peak {(limiterPeak||0).toFixed(1)} dB{active?'':' · limiter off'}</span></div>
  </div>
 </div>;
}
/** Stereo image field: a goniometer-style lens from width and pan (a vertical line is mono, a circle is fully wide),
 *  correlation bars above it and the phase notes centred below. Fills its box. */
export function StereoPanel({values,correlation,lowCorrelation,sideRatio}){
 const boxRef=useRef(null);const [w,h]=useSize(boxRef,420,260);const uid=useUid();
 const corr=isFinite(correlation)?correlation:1;const low=isFinite(lowCorrelation)?lowCorrelation:1;const side=isFinite(sideRatio)?sideRatio:0;
 const width=clamp(values.width??1,0,2),pan=clamp(values.pan||0,-1,1);const cx=w/2+pan*w/5,cy=h/2;const base=Math.min(w,h)*.42;
 const rx=Math.max(2,base*width*.5),ry=base;
 const bar=(label,v,warn)=><div className={'corr-row '+(warn?'warn':'')} key={label}><small>{label}</small><div className="corr-track"><i className="corr-zero"/><b style={{left:`${(v+1)/2*100}%`}}/></div><span className="num">{v.toFixed(2)}</span></div>;
 return <div className="stereo-panel">
  <div className="stereo-bars">{bar('Correlation',corr,corr<0)}{bar('Below 150 Hz',low,low<.3)}<div className="corr-row"><small>Side / mid</small><div className="corr-track mono"><b style={{left:`${clamp(side,0,1)*100}%`}}/></div><span className="num">{side.toFixed(3)}</span></div></div>
  <div className="stereo-field" ref={boxRef}>
   <svg viewBox={`0 0 ${w} ${h}`} width={w} height={h} aria-hidden="true">
    <defs><radialGradient id={'st-'+uid} cx="50%" cy="45%" r="60%"><stop offset="0%" stopColor="var(--accent)" stopOpacity=".55"/><stop offset="70%" stopColor="var(--accent)" stopOpacity=".18"/><stop offset="100%" stopColor="var(--accent)" stopOpacity=".04"/></radialGradient><radialGradient id={'stbg-'+uid} cx="50%" cy="50%" r="70%"><stop offset="0%" stopColor="#14161A"/><stop offset="100%" stopColor="#090A0C"/></radialGradient></defs>
    <rect x="0" y="0" width={w} height={h} rx="8" fill={`url(#stbg-${uid})`}/>
    <circle cx={w/2} cy={cy} r={base*1.08} className="st-ring"/><circle cx={w/2} cy={cy} r={base*.54} className="st-ring faint"/>
    <line x1={w/2-base*1.08} y1={cy+base*1.08} x2={w/2+base*1.08} y2={cy-base*1.08} className="st-diag"/><line x1={w/2-base*1.08} y1={cy-base*1.08} x2={w/2+base*1.08} y2={cy+base*1.08} className="st-diag"/>
    <line x1={w/2} y1={cy-base*1.15} x2={w/2} y2={cy+base*1.15} className="st-axis"/>
    <text x={w/2-base*1.12} y={cy-base*1.14} className="st-label">L</text><text x={w/2+base*1.12} y={cy-base*1.14} className="st-label right">R</text><text x={w/2} y={cy-base*1.2} className="st-label mid">M</text>
    <ellipse cx={cx} cy={cy} rx={rx} ry={ry} fill={`url(#st-${uid})`} className="st-lens"/><ellipse cx={cx} cy={cy} rx={rx} ry={ry} className="st-lens-line"/>
   </svg>
  </div>
  <div className="stereo-notes"><span className="chip">Width {width.toFixed(2)}{pan?` · pan ${pan>0?'R':'L'}${Math.round(Math.abs(pan)*100)}`:''}</span>{values.lowMono?<span className="chip ok">Low end mono</span>:<span className="chip">Low end stereo</span>}{corr<0&&<span className="chip warn">Phase: negative correlation</span>}{low<.3&&!values.lowMono&&<span className="chip warn">Low-band phase risk</span>}</div>
 </div>;
}
