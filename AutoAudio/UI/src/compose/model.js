// Auto Compose: the clip document, the mathematics of its lines, the tools that work on notes, and
// its chords. The curve functions mirror Source/Core/Bend.h exactly (shaped, segmentAt, valueAt,
// vibratoAt), so what the page draws is what the plugin sends. Nothing here touches the page: the
// browser suite imports this file directly.
export const clamp=(v,lo,hi)=>Math.max(lo,Math.min(hi,v));
const r2=(v)=>Math.round(v*100)/100;
export const shaped=(u,bow=0,smooth=false)=>{u=clamp(u,0,1);if(bow>0)u=Math.pow(u,1+3*bow);else if(bow<0)u=1-Math.pow(1-u,1-3*bow);return smooth?u*u*(3-2*u):u;};
// One segment between two points. A point may carry Bezier handles, `i` (in) and `o` (out), each
// [beats, value] away from the point; a segment with a handle at either end is a cubic curve whose
// control points stay between its two points in time, so it has one value per time.
export const segmentAt=(a,b,t)=>{
 const span=b.t-a.t;if(span<=0)return b.v;const x=clamp((t-a.t)/span,0,1);
 if(!a.o&&!b.i)return a.v+(b.v-a.v)*shaped(x,b.b||0,!!b.sm);
 const x1=a.o?clamp(a.o[0]/span,0,1):1/3,x2=b.i?clamp(1+b.i[0]/span,0,1):2/3;
 const y1=a.o?a.v+a.o[1]:a.v+(b.v-a.v)/3,y2=b.i?b.v+b.i[1]:b.v-(b.v-a.v)/3;
 let lo=0,hi=1;for(let k=0;k<24;k++){const u=.5*(lo+hi),w=1-u;if(3*w*w*u*x1+3*w*u*u*x2+u*u*u<x)lo=u;else hi=u;}
 const u=.5*(lo+hi),w=1-u;return w*w*w*a.v+3*w*w*u*y1+3*w*u*u*y2+u*u*u*b.v;
};
const ZERO={t:0,v:0};
export const valueAt=(points,t,fromZero=true)=>{
 if(!points||!points.length)return 0;
 const first=points[0];
 if(t<=first.t){if(!fromZero||first.t<=0)return first.v;return segmentAt(ZERO,first,t);}
 for(let i=1;i<points.length;i++)if(t<=points[i].t)return segmentAt(points[i-1],points[i],t);
 return points[points.length-1].v;
};
// The LFO of a note (a vibrato): `d` cents either side of the line, `r` cycles a beat (`sync`) or a
// second, from `delay` beats into the note to `end` (0 = the end of the note). Its depth follows
// `env` (points over the run, 0..1) or, without one, grows over `fade` beats.
// Shape 4 is drawn by hand: `wave` holds one cycle as evenly spaced values (-1..1), joined by
// straight lines, the last one back to the first.
export const LFO_SHAPES=['Sine','Triangle','Saw','Square','Drawn'];
export const WAVE_STEPS=16;
export const defaultWave=()=>Array.from({length:WAVE_STEPS},(_,i)=>Math.round(Math.sin(2*Math.PI*i/WAVE_STEPS)*100)/100);
export const waveAt=(wave,phase)=>{if(!wave||!wave.length)return 0;const x=phase*wave.length;const i0=Math.floor(x)%wave.length,i1=(i0+1)%wave.length;return wave[i0]+(x-Math.floor(x))*(wave[i1]-wave[i0]);};
// The speed of an LFO can change over its run: `spd` is a line of plain points (t in beats from
// `delay`, v a factor on the rate, 1 = as set). How far the LFO has turned is the area under it.
// 3.2.2: no limits but the plugin's. Depth points take a vibrato to any size either way (below 0
// the wave turns over), up to 96 times its depth; its speed runs from a sixteenth to sixteen times.
export const ENV_MOST=96,SPEED_LO=1/16,SPEED_HI=16;
export const speedArea=(spd,x)=>{if(!spd||!spd.length||x<=0)return Math.max(0,x);let area=0,at=0,value=spd[0].v;
 for(const q of spd){if(q.t<=at){value=q.v;continue;}const to=Math.min(x,q.t);if(to>at){const reached=value+(q.v-value)*(to-at)/(q.t-at);area+=.5*(value+reached)*(to-at);}if(x<=q.t)return area;at=q.t;value=q.v;}
 return area+value*(x-at);};
export const speedAt=(spd,x)=>{if(!spd||!spd.length)return 1;if(x<=spd[0].t)return spd[0].v;for(let i=1;i<spd.length;i++)if(x<=spd[i].t){const a=spd[i-1],b=spd[i];return b.t>a.t?a.v+(b.v-a.v)*(x-a.t)/(b.t-a.t):b.v;}return spd[spd.length-1].v;};
export const vibratoAt=(vib,t,bpm)=>{
 if(!vib||!(vib.d>0))return 0;
 const x=t-(vib.delay||0);if(x<=0||(vib.end>(vib.delay||0)&&t>=vib.end))return 0;
 const grown=vib.env&&vib.env.length?clamp(valueAt(vib.env,x,false),-ENV_MOST,ENV_MOST):vib.fade>0?Math.min(1,x/vib.fade):1;
 const turned=speedArea(vib.spd,x);const cycles=vib.sync?turned*vib.r:turned*60/Math.max(1,bpm)*vib.r;
 const phase=cycles-Math.floor(cycles);
 const wave=vib.shape===4?waveAt(vib.wave,phase):vib.shape===1?(phase<.25?4*phase:phase<.75?2-4*phase:4*phase-4):vib.shape===2?(phase<.5?2*phase:2*phase-2):vib.shape===3?(phase<.5?1:-1):Math.sin(2*Math.PI*phase);
 return vib.d/100*grown*wave;
};
export const offsetAt=(n,t,bpm)=>valueAt(n.bend,t)+vibratoAt(n.vib,t,bpm);
export const hasLine=(n)=>(n.bend&&n.bend.length>0)||(n.vib&&n.vib.d>0);
export const hasLfo=(n)=>!!(n.vib&&n.vib.d>0);
// Where the LFO of a note runs, in beats into the note, and how deep it is there (0..1 of `d`).
export const lfoRun=(n)=>{const a=clamp(n.vib&&n.vib.delay||0,0,n.l);const b=n.vib&&n.vib.end>a?Math.min(n.vib.end,n.l):n.l;return [a,b];};
export const lfoGrown=(vib,x)=>vib.env&&vib.env.length?clamp(valueAt(vib.env,x,false),-ENV_MOST,ENV_MOST):vib.fade>0?Math.min(1,Math.max(0,x)/vib.fade):1;
export const lfoCycles=(n,bpm)=>{const [a,b]=lfoRun(n);const turned=speedArea(n.vib.spd,b-a);return n.vib.sync?turned*n.vib.r:turned*60/Math.max(1,bpm)*n.vib.r;};
export const newLfo=(cents,last={})=>({d:Math.round(clamp(cents,0,4800)),r:last.r||4,sync:true,delay:0,fade:0,shape:last.shape||0,end:0,env:[],...(last.shape===4?{wave:last.wave||defaultWave()}:{})});
// ------------------------------------------------------------------ pitches and scales
export const TOP=108,BOTTOM=21;// C8 .. A0, the 88 keys
const NAMES=['C','C♯','D','E♭','E','F','F♯','G','A♭','A','B♭','B'];
export const KEYS=NAMES;
const pc=(p)=>((p%12)+12)%12;
export const pitchName=(p)=>NAMES[pc(p)]+(Math.floor(p/12)-1);
export const isBlack=(p)=>[1,3,6,8,10].includes(pc(p));
export const SCALES=[
 {id:'chromatic',name:'No scale lock',steps:[0,1,2,3,4,5,6,7,8,9,10,11]},
 {id:'major',name:'Major',steps:[0,2,4,5,7,9,11]},
 {id:'minor',name:'Natural minor',steps:[0,2,3,5,7,8,10]},
 {id:'harmonic',name:'Harmonic minor',steps:[0,2,3,5,7,8,11]},
 {id:'melodic',name:'Melodic minor',steps:[0,2,3,5,7,9,11]},
 {id:'dorian',name:'Dorian',steps:[0,2,3,5,7,9,10]},
 {id:'phrygian',name:'Phrygian',steps:[0,1,3,5,7,8,10]},
 {id:'lydian',name:'Lydian',steps:[0,2,4,6,7,9,11]},
 {id:'mixolydian',name:'Mixolydian',steps:[0,2,4,5,7,9,10]},
 {id:'majorPent',name:'Major pentatonic',steps:[0,2,4,7,9]},
 {id:'minorPent',name:'Minor pentatonic',steps:[0,3,5,7,10]},
 {id:'blues',name:'Blues',steps:[0,3,5,6,7,10]},
 {id:'mayamalavagowla',name:'Raga · Mayamalavagowla',steps:[0,1,4,5,7,8,11]},
 {id:'kalyani',name:'Raga · Kalyani',steps:[0,2,4,6,7,9,11]},
 {id:'kharaharapriya',name:'Raga · Kharaharapriya',steps:[0,2,3,5,7,9,10]},
 {id:'hanumatodi',name:'Raga · Hanumatodi',steps:[0,1,3,5,7,8,10]},
 {id:'mohanam',name:'Raga · Mohanam',steps:[0,2,4,7,9]},
 {id:'hindolam',name:'Raga · Hindolam',steps:[0,3,5,8,10]},
 {id:'hamsadhwani',name:'Raga · Hamsadhwani',steps:[0,2,4,7,11]},
 {id:'shivaranjani',name:'Raga · Shivaranjani',steps:[0,2,3,7,9]}];
// A scale of the user's own is kept in the clip itself: `scale` is 'custom', `steps` its notes above
// the key note (0 always among them) and `scaleName` what the user called it.
export const cleanSteps=(list)=>{const s=[...new Set((Array.isArray(list)?list:[]).map(x=>Math.round(+x)).filter(x=>x>=0&&x<=11))];if(!s.includes(0))s.push(0);return s.sort((a,b)=>a-b);};
export const scaleOf=(doc)=>doc.scale==='custom'&&Array.isArray(doc.steps)?{id:'custom',name:doc.scaleName||'Your scale',steps:doc.steps}:SCALES.find(s=>s.id===doc.scale)||SCALES[0];
export const inScale=(doc,p)=>scaleOf(doc).steps.includes(pc(p-(doc.key||0)));
// The nearest pitch of the scale (ties go down), and the next one above or below.
export const toScale=(doc,p)=>{p=Math.round(p);for(let d=0;d<12;d++){if(inScale(doc,p-d))return p-d;if(inScale(doc,p+d))return p+d;}return p;};
export const stepInScale=(doc,p,dir)=>{let q=p+dir;for(let i=0;i<12&&!inScale(doc,q);i++)q+=dir;return q;};
// ------------------------------------------------------------------ grid
// `auto` follows the zoom: the finest division whose lines stay at least 14 px apart.
export const SNAPS=[{id:'auto',name:'Auto grid',beats:-1},{id:'off',name:'No grid',beats:0},{id:'bar',name:'Bar',beats:4},{id:'1/4',name:'1/4',beats:1},{id:'1/8',name:'1/8',beats:.5},{id:'1/16',name:'1/16',beats:.25},{id:'1/32',name:'1/32',beats:.125},{id:'1/64',name:'1/64',beats:.0625},{id:'1/8T',name:'1/8 triplet',beats:1/3},{id:'1/16T',name:'1/16 triplet',beats:1/6},{id:'1/32T',name:'1/32 triplet',beats:1/12},{id:'1/4D',name:'1/4 dotted',beats:1.5},{id:'1/8D',name:'1/8 dotted',beats:.75},{id:'1/16D',name:'1/16 dotted',beats:.375}];
// The time signature of the clip (one for all of it): [beats to a bar, the note value of a beat].
// Time is counted in quarter notes throughout, so a bar of 6/8 is three of them long.
export const SIGNATURES=[[2,4],[3,4],[4,4],[5,4],[6,4],[7,4],[5,8],[6,8],[7,8],[9,8],[12,8]];
export const sigOf=(doc)=>doc&&Array.isArray(doc.sig)&&doc.sig.length===2?doc.sig:[4,4];
// A clip can change its signature at a bar line (3.2.0): `sigs` holds {bar, sig}, the signature
// from that bar on (bars counted from 0; the first signature is `sig`). The stretches it makes:
// {bar, beat, sig, len}, the bar and beat each begins at and how long its bars are.
const segCache=new WeakMap();
export const sigSegments=(doc)=>{if(!doc)return [{bar:0,beat:0,sig:[4,4],len:4}];const hit=segCache.get(doc);if(hit)return hit;const first=sigOf(doc);const out=[{bar:0,beat:0,sig:first,len:first[0]*4/first[1]}];
 for(const c of Array.isArray(doc.sigs)?doc.sigs:[]){const last=out[out.length-1];if(!c||!Array.isArray(c.sig)||!(c.bar>last.bar)||(c.sig[0]===last.sig[0]&&c.sig[1]===last.sig[1]))continue;out.push({bar:c.bar,beat:last.beat+(c.bar-last.bar)*last.len,sig:c.sig,len:c.sig[0]*4/c.sig[1]});}
 segCache.set(doc,out);return out;};
export const segAt=(doc,beat)=>{const segs=sigSegments(doc);let s=segs[0];for(const x of segs)if(x.beat<=beat+1e-9)s=x;return s;};
// The bar a beat lies in: its number (from 0), where it starts, how long it is, its signature.
export const barAt=(doc,beat)=>{const s=segAt(doc,Math.max(0,beat));const k=Math.floor((Math.max(0,beat)-s.beat)/s.len+1e-9);return {index:s.bar+k,start:s.beat+k*s.len,len:s.len,sig:s.sig};};
export const nearBar=(doc,beat)=>{const b=barAt(doc,beat);return beat-b.start<b.len/2?b.start:b.start+b.len;};
export const ceilBar=(doc,beat)=>{const b=barAt(doc,beat);return beat-b.start<1e-9?b.start:b.start+b.len;};
// Every bar line up to `until`: {beat, index, sig} with `change` where a new signature begins.
export const barLines=(doc,until)=>{const segs=sigSegments(doc);const out=[];for(let i=0;i<segs.length;i++){const s=segs[i],end=i<segs.length-1?segs[i+1].beat:until;for(let k=0;s.beat+k*s.len<end-1e-9&&out.length<4096;k++)out.push({beat:s.beat+k*s.len,index:s.bar+k,sig:s.sig,change:i>0&&k===0});}return out;};
// The signature from the bar `beat` lies in: in the first bar it is the signature of the clip.
export const setSigAt=(doc,sig,beat)=>{const b=barAt(doc,beat);const plain=sig[0]===4&&sig[1]===4;const next={...doc};
 if(b.index===0){if(plain)delete next.sig;else next.sig=[sig[0],sig[1]];}
 else next.sigs=[...(doc.sigs||[]).filter(c=>c.bar!==b.index),{bar:b.index,sig:[sig[0],sig[1]]}].sort((x,y)=>x.bar-y.bar);
 // a change to what already holds is none
 let now=sigOf(next);next.sigs=(next.sigs||[]).filter(c=>{if(c.sig[0]===now[0]&&c.sig[1]===now[1])return false;now=c.sig;return true;});if(!next.sigs.length)delete next.sigs;return next;};
export const barOf=(doc,beat)=>beat===undefined?sigSegments(doc)[0].len:segAt(doc,beat).len;
export const unitOf=(doc,beat)=>4/(beat===undefined?sigOf(doc):segAt(doc,beat).sig)[1];
export const gridOf=(doc,pxPerBeat=72)=>{const s=SNAPS.find(x=>x.id===doc.snap)||SNAPS[5];const bar=barOf(doc);if(s.id==='bar')return bar;if(s.beats>=0)return s.beats;for(const b of [.0625,.125,.25,.5,1,bar])if(b*pxPerBeat>=14)return b;return bar;};
export const snapTo=(g,b,free)=>free||!g?b:Math.round(b/g)*g;
export const floorTo=(g,b,free)=>free||!g?b:Math.floor(b/g+1e-9)*g;
// ------------------------------------------------------------------ the document
// A clip holds its notes in parts (a lead, a bass line, chords): each has a name and a colour, can
// be muted or played alone, can repeat (the `rep` beats from `at`, again and again up to `end`, or
// to the end of the clip) and can be sent to some instruments of the rack only (`to`: their ids;
// none = all). On the timeline a part is one block (see partSpan).
// A note names its part in `pt`; a note without one belongs to the first part.
export const PART_HUES=6;
export const emptyDoc=()=>({v:2,length:16,loop:true,mode:'single',range:2,autoRange:true,sendRange:true,channel:1,thru:true,metro:false,tempo:120,key:0,scale:'chromatic',snap:'1/16',bendSnap:true,parts:[{id:1,name:'Part 1',hue:0}],notes:[]});
const readParts=(list)=>{const out=[];for(const q of Array.isArray(list)?list:[]){const id=Math.round(+(q&&q.id)||0);if(id<1||id>9999||out.some(x=>x.id===id)||out.length>=16)continue;
  const part={id,name:String(q.name||'').trim().slice(0,24)||`Part ${out.length+1}`,hue:q.hue===undefined?out.length%PART_HUES:clamp(Math.round(+q.hue||0),0,PART_HUES-1)};if(q.mute)part.mute=true;if(q.solo)part.solo=true;if(+q.rep>0){part.rep=clamp(+q.rep,.25,4096);if(+q.at>0)part.at=clamp(+q.at,0,4096);if(+q.end>0)part.end=clamp(+q.end,0,4096);}
  const also=[...new Set((Array.isArray(q.also)?q.also:[]).map(x=>Math.round((+x||0)*64)/64).filter(x=>x&&Math.abs(x)<=4096))].slice(0,16);if(also.length)part.also=also;
  const to=[...new Set((Array.isArray(q.to)?q.to:[]).map(x=>Math.round(+x)).filter(x=>x>=1&&x<=31))];if(to.length)part.to=to;out.push(part);}
 return out.length?out:[{id:1,name:'Part 1',hue:0}];};
export const firstPart=(doc)=>doc.parts[0].id;
export const partOf=(doc,n)=>n.pt===undefined?doc.parts[0].id:n.pt;
export const partById=(doc,id)=>doc.parts.find(q=>q.id===id)||doc.parts[0];
// The parts that sound: those on solo when any is, otherwise those that are not muted.
export const soundingParts=(doc)=>{const solo=doc.parts.filter(q=>q.solo);return new Set((solo.length?solo:doc.parts.filter(q=>!q.mute)).map(q=>q.id));};
export const addPart=(doc,name)=>{const id=doc.parts.reduce((m,q)=>Math.max(m,q.id),0)+1;const used=doc.parts.map(q=>q.hue);let hue=0;while(used.includes(hue)&&hue<PART_HUES-1)hue++;if(used.includes(hue))hue=doc.parts.length%PART_HUES;
 return {doc:{...doc,parts:[...doc.parts,{id,name:(name||`Part ${doc.parts.length+1}`).slice(0,24),hue}]},id};};
export const patchPart=(doc,id,change)=>({...doc,parts:doc.parts.map(q=>{if(q.id!==id)return q;const next={...q,...change};for(const k of ['mute','solo','rep','to','at','end','also'])if(!next[k]||(Array.isArray(next[k])&&!next[k].length))delete next[k];return next;})});
// A part goes with its notes. The last part cannot be removed. Notes of the part that becomes the first keep their name of it.
export const removePart=(doc,id)=>{if(doc.parts.length<2)return doc;const was=firstPart(doc);const parts=doc.parts.filter(q=>q.id!==id);
 const notes=doc.notes.filter(n=>partOf(doc,n)!==id).map(n=>n.pt===undefined&&parts[0].id!==was?{...n,pt:was}:n).map(n=>n.pt===parts[0].id?(({pt,...rest})=>rest)(n):n);
 const next={...doc,parts,notes};if(doc.prog&&(doc.prog.part||was)===id)delete next.prog;return next;};
export const duplicatePart=(doc,id)=>{const src=partById(doc,id);const r=addPart(doc,`${src.name} copy`.slice(0,24));let nid=nextId(doc);
 const copies=doc.notes.filter(n=>partOf(doc,n)===src.id).map(n=>{const {ch,...rest}=JSON.parse(JSON.stringify(n));return {...rest,id:nid++,pt:r.id};});
 return {doc:{...patchPart(r.doc,r.id,{rep:src.rep,at:src.at,end:src.end,to:src.to}),notes:[...doc.notes,...copies]},id:r.id};};
// What a part plays beyond its own notes: with `rep`, the `rep` beats from `at` again and again, up
// to `end` or to the end of the clip. Returned as the notes moved to where they sound (the plugin
// writes them out the same way; a repeat that would run past `end` ends there).
export const repeatsOf=(doc,part)=>{const out=[];const also=part.also||[];if(!(part.rep>0)&&!also.length)return out;const mine=doc.notes.filter(n=>partOf(doc,n)===part.id);
 if(part.rep>0){const at=part.at||0,bounded=part.end>at+part.rep-1e-9,until=bounded?Math.min(part.end,doc.length):doc.length;
  for(const n of mine){if(n.s<at-1e-9||n.s>=at+part.rep-1e-9)continue;for(let k=1;n.s+k*part.rep<until-1e-9&&out.length<4096;k++){const s=n.s+k*part.rep;out.push({...n,s,l:bounded?Math.max(1/64,Math.min(n.l,until-s)):n.l,from:n.id,turn:k});}}}
 // The part standing in further places (`also`: so many beats from where it stands): everything it plays, there as well.
 const once=[...mine,...out];also.forEach((by,i)=>{for(const n of once){if(n.s+by<-1e-9||out.length>=4096)continue;out.push({...n,s:Math.max(0,n.s+by),from:n.from??n.id,turn:(i+1)*10000+(n.turn||0)});}});return out;};
// ---- parts as blocks on the timeline
// The block of a part: from the bar its first note is in to the bar its last note ends in; a part
// that repeats runs from `at` to `end` (or to the end of the clip). null: the part holds nothing.
export const partSpan=(doc,part)=>{const bar=barOf(doc);const notes=doc.notes.filter(n=>partOf(doc,n)===part.id);
 if(part.rep>0){const at=part.at||0;return {from:at,to:part.end>at+part.rep-1e-9?part.end:Math.max(doc.length,at+part.rep),rep:part.rep,count:notes.length};}
 if(!notes.length)return null;const a=barAt(doc,Math.min(...notes.map(n=>n.s))).start,b=Math.max(...notes.map(n=>n.s+n.l));return {from:a,to:Math.max(a+barOf(doc,a),ceilBar(doc,b)),rep:0,count:notes.length};};
// A block moved in time takes its notes, its repeats and (when it holds them) the chords of the progression with it.
export const movePart=(doc,id,by)=>{const part=partById(doc,id);if(part.id!==id)return doc;const notes=doc.notes.filter(n=>partOf(doc,n)===id);if(!notes.length&&!(part.rep>0))return doc;
 const least=Math.min(part.rep>0?(part.at||0):Infinity,...notes.map(n=>n.s))+Math.min(0,...(part.also||[]));by=Math.max(by,-least);if(!by)return doc;
 let next={...doc,notes:doc.notes.map(n=>partOf(doc,n)===id?{...n,s:Math.max(0,n.s+by)}:n)};
 if(part.rep>0)next=patchPart(next,id,{at:(part.at||0)+by,end:part.end?part.end+by:0});
 if(doc.prog&&notes.some(n=>n.ch))next.prog={...doc.prog,at:Math.max(0,(doc.prog.at||0)+by)};
 const bar=barOf(doc),end=Math.max(0,...next.notes.map(n=>n.s+n.l),...repeatsOf(next,partById(next,id)).map(n=>n.s+n.l));if(end>next.length+1e-9)next.length=Math.ceil(end/bar-1e-9)*bar;return next;};
// A part stands in one more place: the same notes, not a copy (what is changed in it is changed there too).
// `at`: where that block begins. The place it stands in already, and one it has, are not taken twice.
export const placePart=(doc,id,at)=>{const part=partById(doc,id);const span=part.id===id?partSpan(doc,part):null;if(!span)return doc;const by=Math.round((Math.max(0,at)-span.from)*64)/64;const also=part.also||[];
 if(!by||also.some(x=>Math.abs(x-by)<1e-6)||also.length>=16)return doc;const next=patchPart(doc,id,{also:[...also,by].sort((a,b)=>a-b)});const bar=barOf(doc),end=span.to+by;return end>next.length+1e-9?{...next,length:Math.ceil(end/bar-1e-9)*bar}:next;};
// One of its further places moved (`index` in `also`), or taken away (`at` null).
export const movePlace=(doc,id,index,at)=>{const part=partById(doc,id);const span=part.id===id?partSpan(doc,part):null;const also=part.also||[];if(!span||!(index>=0&&index<also.length))return doc;
 if(at===null)return patchPart(doc,id,{also:also.filter((_,i)=>i!==index)});const by=Math.round((Math.max(0,at)-span.from)*64)/64;if(!by||also.some((x,i)=>i!==index&&Math.abs(x-by)<1e-6))return doc;
 const next=patchPart(doc,id,{also:also.map((x,i)=>i===index?by:x).sort((a,b)=>a-b)});const bar=barOf(doc),end=span.to+by;return end>next.length+1e-9?{...next,length:Math.ceil(end/bar-1e-9)*bar}:next;};
// The repeats of a part written out as notes of its own; the part no longer repeats.
export const flattenPart=(doc,id)=>{const part=partById(doc,id);if(part.id!==id||!(part.rep>0||(part.also||[]).length))return doc;let nid=nextId(doc);
 const made=repeatsOf(doc,part).map(({from,turn,ch,...n})=>({...JSON.parse(JSON.stringify(n)),id:nid++}));return patchPart({...doc,notes:[...doc.notes,...made]},id,{rep:0,at:0,end:0,also:[]});};
// A block cut in two at `beat`: what starts from there on becomes a part of its own, with the same
// colour and the same instruments (repeats are written out first). null when nothing lies on one side.
export const splitPart=(doc,id,beat)=>{const flat=flattenPart(doc,id);const src=partById(flat,id);if(src.id!==id||flat.parts.length>=16)return null;const own=flat.notes.filter(n=>partOf(flat,n)===id);
 const right=new Set(own.filter(n=>n.s>=beat-1e-9).map(n=>n.id));if(!right.size||right.size===own.length)return null;
 const r=addPart(flat,`${src.name} 2`.slice(0,24));const next=patchPart({...r.doc,notes:r.doc.notes.map(n=>right.has(n.id)?{...n,pt:r.id}:n)},r.id,{hue:src.hue,to:src.to});return {doc:next,id:r.id};};
// Two blocks become one: the notes of `from` join the part `into`, and `from` goes.
export const joinParts=(doc,into,from)=>{if(into===from||!doc.parts.some(q=>q.id===into)||!doc.parts.some(q=>q.id===from))return doc;let d=flattenPart(flattenPart(doc,into),from);const first=d.parts[0].id;
 d={...d,notes:d.notes.map(n=>{if(partOf(d,n)!==from)return n;const {pt,...rest}=n;return into===first?rest:{...rest,pt:into};})};const out=removePart(d,from);if(doc.prog&&!out.prog&&out.notes.some(n=>n.ch))out.prog=doc.prog;return out;};
// The right edge of a block: pulled past what the part holds, the part repeats up to there; pulled back onto it, the part plays once.
export const loopPart=(doc,id,to)=>{const part=partById(doc,id);const span=part.id===id?partSpan(doc,part):null;if(!span)return doc;const len=part.rep>0?part.rep:span.to-span.from;
 if(to<=span.from+len+1e-9)return part.rep>0?patchPart(doc,id,{rep:0,at:0,end:0}):doc;
 const next=patchPart(doc,id,{rep:len,at:span.from,end:to});return to>doc.length?{...next,length:to}:next;};
const pair=(h,lo,hi)=>Array.isArray(h)&&h.length===2?[clamp(+h[0]||0,lo,hi),+h[1]||0]:null;
const point=(q)=>{const p={t:+q.t||0,v:+q.v||0,b:+q.b||0,sm:!!q.sm};const i=pair(q.i,-4096,0),o=pair(q.o,0,4096);if(i)p.i=i;if(o)p.o=o;return p;};
const line01=(a)=>Array.isArray(a)?a.map(q=>({t:+q.t||0,v:clamp(+q.v||0,0,1)})):[];
// One more controller can be drawn per note (the `cc` line of a note); `doc.cc` says which.
export const CONTROLLERS=[{n:1,name:'Mod wheel'},{n:2,name:'Breath'},{n:4,name:'Foot pedal'},{n:7,name:'Volume'},{n:11,name:'Expression'},{n:71,name:'Resonance'},{n:72,name:'Release'},{n:73,name:'Attack'},{n:91,name:'Reverb'},{n:93,name:'Chorus'}];
export const ccOf=(doc)=>CONTROLLERS.find(c=>c.n===+doc.cc)||CONTROLLERS[0];
// Several controllers at once (3.2.0): the lane shows one (`doc.cc`, the notes' `cc` lines). What was
// drawn for another before the lane was turned stays with the notes in `ccx` (a line per controller
// number) and goes on sounding. Four at most.
const readCcx=(x,now)=>{if(!x||typeof x!=='object')return {};const out={};for(const c of CONTROLLERS){if(c.n===(+now||1))continue;const line=line01(x[c.n]);if(line.length)out[c.n]=line;}return Object.keys(out).length?{ccx:out}:{};};
export const mapCcx=(n,fn)=>{if(!n.ccx)return {};const out={};for(const k of Object.keys(n.ccx)){const line=fn(n.ccx[k]);if(line.length)out[k]=line;}return {ccx:Object.keys(out).length?out:undefined};};
export const controllersUsed=(doc)=>{const now=ccOf(doc).n;const used=new Set();for(const n of doc.notes){if((n.cc||[]).length)used.add(now);for(const k of Object.keys(n.ccx||{}))used.add(+k);}return used;};
// The lane turned to another controller; null when that would be a fifth.
export const turnLane=(doc,number)=>{const now=ccOf(doc).n;if(number===now||!CONTROLLERS.some(c=>c.n===number))return doc;const used=controllersUsed(doc);if(!used.has(number)&&used.size>=4)return null;
 const notes=doc.notes.map(n=>{const ccx={...(n.ccx||{})};if((n.cc||[]).length)ccx[now]=n.cc;const cc=ccx[number]||[];delete ccx[number];const {ccx:old,...rest}=n;return {...rest,cc,...(Object.keys(ccx).length?{ccx}:{})};});
 const next={...doc,notes};if(number===1)delete next.cc;else next.cc=number;return next;};
export const normalise=(d)=>{const base=emptyDoc();const doc={...base,...(d&&typeof d==='object'?d:{})};
 doc.parts=readParts(doc.parts);delete doc.audition;// the rack's piano took the place of the built-in tone
 if(!(Array.isArray(doc.sig)&&doc.sig.length===2&&SIGNATURES.some(s=>s[0]===+doc.sig[0]&&s[1]===+doc.sig[1])))delete doc.sig;else doc.sig=[+doc.sig[0],+doc.sig[1]];
 if(Array.isArray(doc.sigs)){const seen=new Set();doc.sigs=doc.sigs.map(c=>({bar:Math.round(+(c&&c.bar)||0),sig:c&&Array.isArray(c.sig)?[+c.sig[0],+c.sig[1]]:[0,0]})).filter(c=>c.bar>=1&&c.bar<=4096&&!seen.has(c.bar)&&seen.add(c.bar)&&SIGNATURES.some(s=>s[0]===c.sig[0]&&s[1]===c.sig[1])).sort((a,b)=>a.bar-b.bar).slice(0,16);if(!doc.sigs.length)delete doc.sigs;}else delete doc.sigs;
 if(doc.scale==='custom'){doc.steps=cleanSteps(doc.steps);if(doc.steps.length<2){doc.scale='chromatic';delete doc.steps;delete doc.scaleName;}else doc.scaleName=String(doc.scaleName||'').trim().slice(0,24)||'Your scale';}else{delete doc.steps;delete doc.scaleName;}
 if(doc.cc!==undefined){if(CONTROLLERS.some(c=>c.n===+doc.cc)&&+doc.cc!==1)doc.cc=+doc.cc;else delete doc.cc;}
 if(Array.isArray(doc.kinds)){addCustomChords(doc.kinds);doc.kinds=doc.kinds.map(cleanChord).filter(Boolean);if(!doc.kinds.length)delete doc.kinds;}else delete doc.kinds;// chords of the user's that the clip uses travel with it
 doc.notes=(Array.isArray(doc.notes)?doc.notes:[]).map((n,i)=>({id:n.id??i+1,s:Math.max(0,+n.s||0),l:Math.max(1/64,+n.l||1),p:clamp(Math.round(+n.p||60),0,127),v:clamp(+n.v||.8,.01,1),
  bend:Array.isArray(n.bend)?n.bend.map(point):[],press:line01(n.press),slide:line01(n.slide),pan:line01(n.pan),cc:line01(n.cc),...readCcx(n.ccx,doc.cc),
  vib:n.vib&&typeof n.vib==='object'?{d:+n.vib.d||0,r:+n.vib.r||5.5,sync:!!n.vib.sync,delay:+n.vib.delay||0,fade:n.vib.fade===undefined?.25:+n.vib.fade,shape:clamp(Math.round(+n.vib.shape||0),0,4),end:+n.vib.end||0,env:Array.isArray(n.vib.env)?n.vib.env.map(q=>({t:+q.t||0,v:clamp(+q.v||0,-ENV_MOST,ENV_MOST)})):[],...(Array.isArray(n.vib.spd)&&n.vib.spd.length?{spd:n.vib.spd.slice(0,64).map(q=>({t:Math.max(0,+q.t||0),v:clamp(+q.v||1,SPEED_LO,SPEED_HI)})).sort((a,b)=>a.t-b.t)}:{}),...(Array.isArray(n.vib.wave)&&n.vib.wave.length?{wave:n.vib.wave.slice(0,64).map(x=>clamp(+x||0,-1,1))}:{})}:null,...(n.ch?{ch:true}:{}),...(n.pt!==undefined&&+n.pt!==doc.parts[0].id&&doc.parts.some(q=>q.id===+n.pt)?{pt:+n.pt}:{})}));
 doc.prog=readProg(doc,doc.prog);if(!doc.prog)delete doc.prog;
 return doc;};
// The bend range the clip needs: the smallest of the usual ranges that holds its widest bend
// (LFO and curves included). With one channel per note it is 48, the range MPE instruments use.
export const RANGES=[2,12,24,48];
export const neededRange=(doc)=>{if(doc.mode==='mpe')return 48;let most=0;
 // A note that is played on from the note before it (legato) bends from where that glide began.
 const lift={};for(const chain of legatoChains(doc))for(const n of chain)lift[n.id]=n.p-chain[0].p;
 for(const n of doc.notes){const up=lift[n.id]||0;if(!hasLine(n)&&!up)continue;let line=Math.abs(up);for(let i=0;i<=16;i++)line=Math.max(line,Math.abs(up+valueAt(n.bend,n.l*i/16)));for(const q of n.bend)line=Math.max(line,Math.abs(up+q.v));most=Math.max(most,line+(hasLfo(n)?n.vib.d/100*Math.max(1,...(n.vib.env||[]).map(q=>Math.abs(q.v))):0));}
 return RANGES.find(r=>r>=most-1e-6)||48;};
// ---- legato
// A note that glides to the pitch of the note that follows it at once, in the same part, is played
// on as that note: no new attack (the plugin joins them when it plays, Core/Bend.h joinGlides; in
// the clip they stay two notes). It counts when the second starts where the first ends, on the
// pitch the first ends on, and the pitch is moving there: the first is still gliding as it ends,
// or the second starts bent. `doc.legato` false switches it off.
export const glidesInto=(doc,a,b)=>partOf(doc,a)===partOf(doc,b)&&Math.abs(b.s-(a.s+a.l))<=1/128&&Math.abs((b.p+valueAt(b.bend,0))-(a.p+valueAt(a.bend,a.l)))<=.05
 &&(Math.abs(valueAt(a.bend,a.l)-valueAt(a.bend,a.l-Math.min(.125,a.l/2)))>.02||Math.abs(valueAt(b.bend,0))>.05);
export const legatoChains=(doc)=>{if(doc.legato===false)return [];const notes=[...doc.notes].sort((x,y)=>x.s-y.s);const used=new Set();const chains=[];
 for(const a of notes){if(used.has(a.id))continue;const chain=[a];let cur=a;
  for(;;){const lfo=chain.some(hasLfo);const next=notes.find(b=>b.id!==cur.id&&!used.has(b.id)&&!chain.includes(b)&&glidesInto(doc,cur,b)&&Math.abs(b.p-a.p)<=24&&!(lfo&&hasLfo(b)));if(!next)break;chain.push(next);used.add(next.id);cur=next;}
  if(chain.length>1){used.add(a.id);chains.push(chain);}}
 return chains;};
// A note carried on to another pitch: it grows to `l` beats and glides to `v` semitones from its
// own pitch where it used to end (the arrow at the end of a note). One note, one breath.
export const extendNote=(n,l,v,glide=.25)=>{const base=withEnd(n);const from=base[base.length-1].v;const g=Math.min(glide,Math.max(1/64,(l-n.l)/2));
 const bend=Math.abs(v-from)<1e-6?[...base.slice(0,-1),{...base[base.length-1],t:l}]:[...base,plain(n.l+g,v,true),plain(l,v)];return tidy({...n,l,bend});};
// Unless the range was chosen by hand (`autoRange` false), the clip carries the range it needs.
export const fitRange=(doc)=>{if(doc.autoRange===false)return doc;const r=neededRange(doc);return r===doc.range?doc:{...doc,range:r};};
export const nextId=(doc)=>doc.notes.reduce((m,n)=>Math.max(m,+n.id||0),0)+1;
export const sortPoints=(pts)=>[...pts].sort((a,b)=>a.t-b.t);
export const neighbours=(doc,n)=>{let prev=null,next=null;for(const o of doc.notes){if(o.id===n.id)continue;if(o.s<n.s-1e-6&&(!prev||o.s>prev.s))prev=o;if(o.s>n.s+1e-6&&(!next||o.s<next.s))next=o;}return {prev,next};};
const plain=(t,v,sm=false)=>({t,v,b:0,sm});
const blank=(n)=>({bend:[],press:[],slide:[],pan:[],cc:[],vib:null,...n});
export const blankNote=blank;
// A line moved by `d` beats (a note whose start was trimmed): points that fall before the start go.
export const shiftLine=(arr,d)=>arr.map(q=>({...q,t:q.t-d})).filter(q=>q.t>=-1e-9).map(q=>q.t<0?{...q,t:0}:q);
// A pitch line (and LFO) taken from one note, stretched to the length of another.
export const fitLine=(src,l)=>{const k=l/Math.max(1e-9,src.l);return {bend:src.bend.map(q=>({...q,t:q.t*k,...(q.i?{i:[q.i[0]*k,q.i[1]]}:{}),...(q.o?{o:[q.o[0]*k,q.o[1]]}:{})})),vib:src.vib?{...src.vib,delay:(src.vib.delay||0)*k,end:(src.vib.end||0)*k,env:(src.vib.env||[]).map(q=>({...q,t:q.t*k}))}:null};};
// ------------------------------------------------------------------ the pitch line of a note as its handles see it
// The start and the end of a note are handles like any point. A handle that is pulled gets a point
// of its own (at 0 beats, or at the note's length); `tidy` drops such points again when they say
// nothing. A point inside the note was put there on purpose and stays.
export const startValue=(n)=>valueAt(n.bend,0),endValue=(n)=>valueAt(n.bend,n.l);
export const withStart=(n)=>n.bend.length&&n.bend[0].t<=1e-9?n.bend:n.bend.length?[plain(0,0),...n.bend]:[plain(0,0),plain(n.l,0,true)];
export const withEnd=(n)=>n.bend.length&&n.bend[n.bend.length-1].t>=n.l-1e-9?n.bend:[...n.bend,plain(n.l,endValue(n),true)];
export const tidy=(n)=>{let b=n.bend.filter(q=>q.t>=-1e-9&&q.t<=n.l+1e-9).map(q=>q.t>n.l||q.t<0?{...q,t:clamp(q.t,0,n.l)}:q);
 if(b.length&&b[b.length-1].t>=n.l-1e-9&&!b[b.length-1].i&&!(b.length>1&&b[b.length-2].o)&&Math.abs(b[b.length-1].v-(b.length>1?b[b.length-2].v:0))<1e-6)b=b.slice(0,-1);
 if(b.length&&b[0].t<=1e-9&&!b[0].o&&Math.abs(b[0].v)<1e-6)b=b.slice(1);
 return b.length===n.bend.length&&b.every((q,i)=>q===n.bend[i])?n:{...n,bend:b};};
// A new point where the line already is: it changes nothing until it is pulled.
export const addPoint=(n,t,v)=>{const value=v===undefined?r2(valueAt(n.bend,t)):v;const bend=sortPoints([...n.bend.filter(q=>Math.abs(q.t-t)>1e-6),plain(t,value,true)]);return {note:{...n,bend},index:bend.findIndex(q=>q.t===t)};};
// Fewer points that draw (nearly) the same line: a point stays when the straight line between its
// neighbours would miss it by more than `tol` semitones.
export const simplify=(pts,tol=.08)=>{if(pts.length<3)return pts;const keep=new Set([0,pts.length-1]);
 const walk=(a,b)=>{let worst=-1,far=tol;for(let i=a+1;i<b;i++){const u=(pts[i].t-pts[a].t)/Math.max(1e-9,pts[b].t-pts[a].t);const miss=Math.abs(pts[i].v-(pts[a].v+(pts[b].v-pts[a].v)*u));if(miss>far){far=miss;worst=i;}}if(worst>0){keep.add(worst);walk(a,worst);walk(worst,b);}};
 walk(0,pts.length-1);return pts.filter((_,i)=>keep.has(i));};
// The LFO written out as points of the pitch line (eight to a cycle); the note keeps no LFO.
export const bakeLfo=(n,bpm)=>{if(!hasLfo(n))return n;const [a,b]=lfoRun(n);const cycles=Math.max(.01,lfoCycles(n,bpm));const step=Math.max((b-a)/240,(b-a)/(cycles*8));
 const times=new Set(n.bend.map(q=>q.t));for(let t=a;t<b-1e-9;t+=step)times.add(Math.round(t*1000)/1000);times.add(b);times.add(0);
 const bend=[...times].sort((x,y)=>x-y).filter(t=>t>=0&&t<=n.l).map(t=>plain(t,Math.round(offsetAt(n,t>=b?b-1e-6:t,bpm)*1000)/1000));
 return tidy({...n,bend,vib:null});};
// A stroke of the brush: [beat, pitch] samples become one note whose line follows the hand.
export const strokeNote=(samples,g,lock)=>{if(!samples.length)return null;const s=samples[0][0];const p=clamp(lock(samples[0][1]),BOTTOM,TOP);let pts=[];let last=-1;
 for(const [b,v] of samples){const t=b-s;if(t<=last+1e-6)continue;last=t;pts.push(plain(t,r2(v-p),true));}
 const l=Math.max(g||1/16,last);pts=simplify([plain(0,r2(samples[0][1]-p)),...pts],.12).map((q,i)=>i?q:{...q,sm:false});
 return tidy(blank({s,l,p,v:.8,bend:pts.map(q=>({...q,t:Math.min(q.t,l)}))}));};
// ------------------------------------------------------------------ ready-made lines (the Ramp tool)
// Each returns the pitch line for one note. `interval` is in semitones, `time` in beats.
export const SHAPES=[
 {id:'fromPrev',name:'Slide in',hint:'Glides in from the note before (a scoop when there is none)'},
 {id:'toNext',name:'Slide out',hint:'Glides to the note after (a fall when there is none)'},
 {id:'scoop',name:'Scoop',hint:'Starts below and rises into the note'},
 {id:'fall',name:'Fall',hint:'Drops away at the end'},
 {id:'bend',name:'Bend',hint:'Bends up, holds, comes back'},
 {id:'shake',name:'Shake',hint:'Swings to the neighbouring note and back'}];
export const shapeLine=(doc,n,id,interval,time)=>{
 const T=Math.max(1/64,Math.min(time,n.l/2));const {prev,next}=neighbours(doc,n);
 switch(id){
  case 'scoop':return [plain(0,-interval),plain(T,0,true)];
  case 'fall':return [plain(Math.max(0,n.l-T),0),{t:n.l,v:-interval,b:.35,sm:false}];
  case 'fromPrev':return prev&&prev.p!==n.p?[plain(0,prev.p-n.p),plain(T,0,true)]:[plain(0,-interval),plain(T,0,true)];
  case 'toNext':return next&&next.p!==n.p?[plain(Math.max(0,n.l-T),0),plain(n.l,next.p-n.p,true)]:[plain(Math.max(0,n.l-T),0),{t:n.l,v:-interval,b:.35,sm:false}];
  case 'bend':{const up=Math.min(T,n.l/3);return [plain(up,interval,true),plain(Math.max(up,n.l-up),interval),plain(n.l,0,true)];}
  case 'shake':{const half=Math.max(1/32,T/2);const pts=[];let t=half,up=true;while(t<=n.l-half+1e-9&&pts.length<16){pts.push(plain(t,up?interval:0,true));up=!up;t+=half;}if(pts.length&&pts[pts.length-1].v!==0)pts.push(plain(Math.min(n.l,t),0,true));return pts;}
  default:return null;}
};
// The step a ready-made line bends by: the neighbouring note of a locked scale, else two semitones.
export const ramp=(doc,ids,id,time=.25)=>({...doc,notes:doc.notes.map(n=>{if(!ids.includes(n.id))return n;const locked=doc.scale!=='chromatic';
 const iv=!locked?2:id==='bend'||id==='shake'?stepInScale(doc,n.p,1)-n.p:n.p-stepInScale(doc,n.p,-1);const line=shapeLine(doc,n,id,iv,time);return line?{...n,bend:line}:n;})});
// ------------------------------------------------------------------ tools that work on the selected notes
const cut=(arr,t)=>arr.filter(q=>q.t>t).map(q=>({...q,t:q.t-t}));
const lineAt=(arr,t)=>arr.length?[{t:0,v:r2(valueAt(arr,t,false))},...cut(arr,t)]:[];
// Two notes where one was, cut `t` beats in; each keeps its part of every line. Returns [left, right].
export const splitNote=(n,t,id)=>{if(t<=1e-6||t>=n.l-1e-6)return null;const at=r2(valueAt(n.bend,t));
 const left=tidy({...n,l:t,bend:[...n.bend.filter(q=>q.t<t).map(q=>q.o&&q.t+q.o[0]>t?{...q,o:undefined}:q),plain(t,at,true)],press:n.press.filter(q=>q.t<=t),slide:n.slide.filter(q=>q.t<=t),pan:n.pan.filter(q=>q.t<=t),cc:(n.cc||[]).filter(q=>q.t<=t),...mapCcx(n,line=>line.filter(q=>q.t<=t)),vib:n.vib&&(n.vib.delay||0)<t?{...n.vib,end:n.vib.end>0?Math.min(n.vib.end,t):0}:null});
 const right=tidy({...n,id,s:n.s+t,l:n.l-t,bend:[plain(0,at),...cut(n.bend,t)],press:lineAt(n.press,t),slide:lineAt(n.slide,t),pan:lineAt(n.pan,t),cc:lineAt(n.cc||[],t),...mapCcx(n,line=>lineAt(line,t)),vib:n.vib&&!(n.vib.end>0&&n.vib.end<=t)?{...n.vib,delay:Math.max(0,(n.vib.delay||0)-t),end:n.vib.end>0?n.vib.end-t:0,env:[]}:null});
 return [left,right];};
export const split=(doc,id,t)=>{const n=doc.notes.find(x=>x.id===id);const parts=n&&splitNote(n,t,nextId(doc));if(!parts)return null;return {doc:{...doc,notes:doc.notes.flatMap(x=>x.id===id?parts:[x])},ids:[parts[1].id]};};
// Several notes become one that glides from each pitch to the next, where the next one began.
export const join=(doc,ids,glide=.25)=>{const list=doc.notes.filter(n=>ids.includes(n.id)).sort((a,b)=>a.s-b.s);if(list.length<2)return null;const base=list[0];let bend=[...base.bend];let end=base.s+base.l;
 for(const n of list.slice(1)){const at0=n.s-base.s,g=Math.min(glide,Math.max(1/64,at0-(bend.length?bend[bend.length-1].t:0)));const before=valueAt(bend,at0-g);
  bend=[...bend.filter(q=>q.t<at0-g+1e-9),plain(at0-g,before),plain(at0,n.p-base.p+valueAt(n.bend,0),true),...n.bend.filter(q=>q.t>0).map(q=>({...q,t:q.t+at0,v:q.v+n.p-base.p}))];end=Math.max(end,n.s+n.l);}
 const merged=tidy({...base,l:end-base.s,bend:sortPoints(bend)});const gone=list.slice(1).map(n=>n.id);
 return {doc:{...doc,notes:doc.notes.filter(n=>!gone.includes(n.id)).map(n=>n.id===base.id?merged:n)},ids:[base.id]};};
// Starts move to the grid; lengths stay. With swing, every second step of the grid comes late:
// .5 is straight, .66 is close to a triplet (the second of two steps at two thirds of the pair).
export const SWINGS=[{id:.5,label:'Off'},{id:.54,label:'54%'},{id:.58,label:'58%'},{id:.62,label:'62%'},{id:.66,label:'66%'}];
export const quantize=(doc,ids,g,swing=.5)=>{const step=g||.25;const late=(clamp(swing,.5,.7)-.5)*2*step;return {...doc,notes:doc.notes.map(n=>{if(!ids.includes(n.id))return n;const k=Math.round(n.s/step);return {...n,s:Math.max(0,k*step+(late&&((k%2)+2)%2===1?late:0))};})};};
// Small differences from note to note, as hands make them: every velocity up to `vel` (of the whole
// range) louder or softer, every start up to `time` beats early or late. The same `seed` gives the
// same differences.
export const VARY_VEL=[{id:0,label:'Off'},{id:.06,label:'A little'},{id:.14,label:'More'}],VARY_TIME=[{id:0,label:'Off'},{id:.015,label:'A little'},{id:.04,label:'More'}];
export const vary=(doc,ids,{vel=.06,time=.015,seed=1}={})=>{let s=(Math.imul(seed|0,2654435761)>>>0)||1;const rnd=()=>{s=(Math.imul(s,1664525)+1013904223)>>>0;return s/4294967296*2-1;};
 return {...doc,notes:doc.notes.map(n=>{if(!ids.includes(n.id))return n;const dv=rnd()*vel,dt=rnd()*time;return {...n,v:clamp(Math.round((n.v+dv)*100)/100,.01,1),s:Math.max(0,Math.round((n.s+dt)*1000)/1000)};})};};
// Notes that start together are spread like a strummed chord, lowest first (`up`) or highest
// first; every note still ends where it ended.
export const STRUMS=[{id:'up',name:'Up'},{id:'down',name:'Down'}];
export const strum=(doc,ids,{dir='up',step=.125}={})=>{const list=doc.notes.filter(n=>ids.includes(n.id)).sort((a,b)=>a.s-b.s);const groups=[];
 for(const n of list){const g=groups[groups.length-1];if(g&&n.s-g[0].s<.5-1e-9)g.push(n);else groups.push([n]);}
 const moved={};for(const g of groups){if(g.length<2)continue;const s0=g[0].s;const order=[...g].sort((a,b)=>dir==='down'?b.p-a.p:a.p-b.p);
  order.forEach((n,i)=>{const end=n.s+n.l;const s=s0+i*step;moved[n.id]={s,l:Math.max(1/16,end-s)};});}
 return {...doc,notes:doc.notes.map(n=>moved[n.id]?tidy({...n,...moved[n.id]}):n)};};
// A note is cut into pieces of `step` beats, each a little shorter than its place so it strikes again.
export const CHOPS=[{name:'1/4',beats:1},{name:'1/8',beats:.5},{name:'1/16',beats:.25},{name:'1/32',beats:.125}];
export const chop=(doc,ids,step=.5,gate=.85)=>{let id=nextId(doc);const made=[];
 const notes=doc.notes.flatMap(n=>{if(!ids.includes(n.id)||n.l<=step+1e-9)return [n];const out=[];let rest=n;
  while(rest.l>step+1e-9&&out.length<256){const parts=splitNote(rest,step,id++);if(!parts)break;out.push(parts[0]);rest=parts[1];}
  out.push(rest);const pieces=out.map((x,i)=>i<out.length-1||x.l>=step-1e-9?tidy({...x,l:x.l*gate}):x);pieces.forEach(x=>made.push(x.id));return pieces;});
 return {doc:{...doc,notes},ids:made};};
// A note becomes several voices a few cents apart (each on its own channel, so this needs MPE).
export const detune=(doc,ids,{voices=3,cents=12}={})=>{let id=nextId(doc);const made=[];
 const notes=doc.notes.flatMap(n=>{if(!ids.includes(n.id))return [n];
  return Array.from({length:voices},(_,i)=>{const off=voices<2?0:(i/(voices-1)*2-1)*cents/100;const bend=off?(n.bend.length&&n.bend[0].t<=1e-9?n.bend:[plain(0,0),...n.bend]).map(q=>({...q,v:r2(q.v+off)})):n.bend;const x={...n,id:i?id++:n.id,v:clamp(n.v*.85,.01,1),bend};made.push(x.id);return x;});});
 return {doc:{...doc,notes},ids:made};};
// The selected notes are played one at a time, in steps of `rate` beats, over the time they filled.
export const ARPS=[{id:'up',name:'Up'},{id:'down',name:'Down'},{id:'updown',name:'Up & down'},{id:'random',name:'Random'}];
export const ARP_RATES=[{name:'1/4',beats:1},{name:'1/8',beats:.5},{name:'1/16',beats:.25},{name:'1/32',beats:.125}];
export const arpeggiate=(doc,ids,{pattern='up',rate=.5,gate=.8}={})=>{const list=doc.notes.filter(n=>ids.includes(n.id));if(!list.length)return null;let id=nextId(doc);const made=[];
 const times=[...new Set(list.map(n=>r2(n.s)))].sort((a,b)=>a-b);let seed=7;const rnd=()=>{seed=(seed*1103515245+12345)%2147483648;return seed/2147483648;};
 // Every group of notes that start together is one chord; it is arpeggiated over its own time.
 for(const t0 of times){const chord=list.filter(n=>r2(n.s)===t0);const ps=[...new Set(chord.map(n=>n.p))].sort((a,b)=>a-b);const end=Math.max(...chord.map(n=>n.s+n.l));const vel=chord.reduce((a,n)=>a+n.v,0)/chord.length;
  const order=pattern==='down'?[...ps].reverse():pattern==='updown'&&ps.length>2?[...ps,...ps.slice(1,-1).reverse()]:ps;const steps=Math.max(1,Math.round((end-t0)/rate));
  for(let i=0;i<steps&&made.length<2048;i++){const p=pattern==='random'?ps[Math.floor(rnd()*ps.length)]:order[i%order.length];made.push(blank({id:id++,s:t0+i*rate,l:Math.max(1/64,Math.min(rate,end-t0-i*rate)*gate),p,v:clamp(i%order.length===0?vel:vel*.86,.01,1),...(chord[0].ch?{ch:true}:{}),...(chord[0].pt!==undefined?{pt:chord[0].pt}:{})}));}}
 return {doc:{...doc,notes:[...doc.notes.filter(n=>!ids.includes(n.id)),...made]},ids:made.map(n=>n.id)};};
// The page's sample of a note's pitch line, as [beats into the note, semitones] pairs.
export const sampleLine=(n,bpm,stepBeats)=>{const out=[];const step=Math.max(1/128,stepBeats);for(let t=0;t<n.l;t+=step)out.push([t,offsetAt(n,t,bpm)]);out.push([n.l,offsetAt(n,n.l,bpm)]);return out;};
// A place in the clip as bar.beat (and hundredths of a beat), counted in the clip's time signature.
export const fmtBeat=(b,doc)=>{const at=barAt(doc,b),unit=4/at.sig[1];const bar=at.index;const within=(b-at.start)/unit;const beat=Math.floor(within+1e-9);const part=Math.round((within-beat)*100);return `${bar+1}.${beat+1}${part>0&&part<100?'.'+String(part).padStart(2,'0'):''}`;};
export const demoDoc=()=>fitRange(normalise({...emptyDoc(),key:9,scale:'minor',notes:[
 {id:1,s:0,l:1.5,p:69,v:.8,bend:[{t:0,v:-2},{t:.3,v:0,sm:true}],vib:{d:28,r:5.5,delay:.6,fade:.4}},
 {id:2,s:1.5,l:.5,p:72,v:.7},
 {id:3,s:2,l:2,p:76,v:.9,bend:[{t:.5,v:0},{t:.9,v:2,sm:true},{t:1.4,v:2},{t:1.8,v:0,sm:true}]},
 {id:4,s:4,l:1,p:74,v:.75,bend:[{t:0,v:2},{t:.25,v:0,sm:true}]},
 {id:5,s:5,l:1,p:72,v:.7,bend:[{t:.75,v:0},{t:1,v:-3,b:.35}]},
 {id:6,s:6,l:2,p:69,v:.85,bend:[{t:0,v:3},{t:.35,v:0,sm:true}],vib:{d:40,r:5,delay:.7,fade:.6}},
 {id:7,s:8,l:.5,p:64,v:.7},{id:8,s:8.5,l:.5,p:67,v:.7},
 {id:9,s:9,l:3,p:69,v:.9,bend:[{t:.25,v:2,sm:true},{t:.5,v:0,sm:true},{t:.75,v:2,sm:true},{t:1,v:0,sm:true}],vib:{d:22,r:6,delay:1.4,fade:.5}}]}));
// ------------------------------------------------------------------ chords
// Chords of the key are built from the clip's own key and scale by stacking every other note of the
// scale, so they never leave it. That needs seven notes to an octave: a scale with fewer
// (pentatonic, blues, the five-note ragas) is harmonised with the major or the natural minor scale
// it belongs to, and with no scale chosen the major scale of the key is used.
export const harmonyOf=(doc)=>{const sc=scaleOf(doc);if(sc.steps.length===7)return sc;return SCALES.find(s=>s.id===(sc.id!=='chromatic'&&!sc.steps.includes(4)?'minor':'major'));};
// Semitones above its root of each tone of the chord on degree `deg` (0 = the key note).
export const chordSemis=(doc,deg,tones=3)=>{const st=harmonyOf(doc).steps;return Array.from({length:tones},(_,i)=>{const k=deg+2*i;return st[k%7]+12*Math.floor(k/7)-st[deg];});};
const ROMAN=['I','II','III','IV','V','VI','VII'];
const TRIADS={'4,7':['maj',''],'3,7':['min','m'],'3,6':['dim','dim'],'4,8':['aug','aug'],'4,6':['maj','(♭5)'],'3,8':['min','m(♯5)'],'2,7':['maj','sus2'],'5,7':['maj','sus4'],'2,6':['dim','sus2(♭5)']};
// How a chord of the key is written: its Roman numeral (lower case for minor and diminished), its name, its root.
export const chordLabel=(doc,deg)=>{
 const semis=chordSemis(doc,deg,3);const [quality,suffix]=TRIADS[semis[1]+','+semis[2]]||[semis[1]>=4?'maj':'min','*'];
 const root=pc((doc.key||0)+harmonyOf(doc).steps[deg]);const small=quality==='min'||quality==='dim';
 return {numeral:(small?ROMAN[deg].toLowerCase():ROMAN[deg])+(quality==='dim'?'°':quality==='aug'?'+':''),name:NAMES[root]+suffix,root,quality,plain:['','m'].includes(suffix)};
};
// ---- the Stamp tool: a chord of any kind on the note that is clicked
export const CHORD_FAMILIES=[
 {id:'key',name:'In key',types:[{id:'triad',name:'Triad',tones:3},{id:'seventh',name:'Seventh',tones:4}]},
 {id:'triads',name:'Triads',types:[{id:'maj',name:'Major',suffix:'',semis:[0,4,7]},{id:'min',name:'Minor',suffix:'m',semis:[0,3,7]},{id:'dim',name:'Diminished',suffix:'dim',semis:[0,3,6]},{id:'aug',name:'Augmented',suffix:'aug',semis:[0,4,8]},{id:'sus2',name:'Sus 2',suffix:'sus2',semis:[0,2,7]},{id:'sus4',name:'Sus 4',suffix:'sus4',semis:[0,5,7]},{id:'five',name:'Power',suffix:'5',semis:[0,7,12]}]},
 {id:'sevenths',name:'Sevenths',types:[{id:'maj7',name:'Major 7',suffix:'maj7',semis:[0,4,7,11]},{id:'m7',name:'Minor 7',suffix:'m7',semis:[0,3,7,10]},{id:'7',name:'Dominant 7',suffix:'7',semis:[0,4,7,10]},{id:'m7b5',name:'Half-diminished',suffix:'m7♭5',semis:[0,3,6,10]},{id:'dim7',name:'Diminished 7',suffix:'dim7',semis:[0,3,6,9]},{id:'mmaj7',name:'Minor major 7',suffix:'m(maj7)',semis:[0,3,7,11]},{id:'7sus4',name:'7 sus 4',suffix:'7sus4',semis:[0,5,7,10]}]},
 {id:'added',name:'Added notes',types:[{id:'add9',name:'Add 9',suffix:'add9',semis:[0,4,7,14]},{id:'madd9',name:'Minor add 9',suffix:'m(add9)',semis:[0,3,7,14]},{id:'6',name:'Sixth',suffix:'6',semis:[0,4,7,9]},{id:'m6',name:'Minor sixth',suffix:'m6',semis:[0,3,7,9]},{id:'maj9',name:'Major 9',suffix:'maj9',semis:[0,4,7,11,14]},{id:'m9',name:'Minor 9',suffix:'m9',semis:[0,3,7,10,14]},{id:'9',name:'Ninth',suffix:'9',semis:[0,4,7,10,14]},{id:'69',name:'Six nine',suffix:'6/9',semis:[0,4,7,9,14]}]},
 {id:'extended',name:'Extended',types:[{id:'11',name:'Eleventh',suffix:'11',semis:[0,7,10,14,17]},{id:'m11',name:'Minor 11',suffix:'m11',semis:[0,3,7,10,14,17]},{id:'maj7s11',name:'Major 7 ♯11',suffix:'maj7♯11',semis:[0,4,7,11,18]},{id:'13',name:'Thirteenth',suffix:'13',semis:[0,4,10,14,21]},{id:'m13',name:'Minor 13',suffix:'m13',semis:[0,3,10,14,21]},{id:'maj13',name:'Major 13',suffix:'maj13',semis:[0,4,11,14,21]}]},
 {id:'altered',name:'Altered',types:[{id:'7b9',name:'7 ♭9',suffix:'7♭9',semis:[0,4,7,10,13]},{id:'7s9',name:'7 ♯9',suffix:'7♯9',semis:[0,4,7,10,15]},{id:'7b5',name:'7 ♭5',suffix:'7♭5',semis:[0,4,6,10]},{id:'7s5',name:'7 ♯5',suffix:'7♯5',semis:[0,4,8,10]},{id:'7alt',name:'Altered',suffix:'7alt',semis:[0,4,10,13,20]}]}];
export const stampOf=(st)=>{const fam=CHORD_FAMILIES.find(f=>f.id===st.family)||CHORD_FAMILIES[0];return {fam,type:fam.types.find(t=>t.id===st.type)||fam.types[0]};};
// The pitches a stamp places on `root`, lowest first, and what the chord is called. "In key" takes
// the chord of the scale that starts on the nearest note of the scale; `inv` lifts that many of its
// lowest notes an octave.
export const stampChord=(doc,root,st)=>{const {fam,type}=stampOf(st);let semis,name;
 if(fam.id==='key'){const h=harmonyOf(doc);const key=doc.key||0;let r=Math.round(root);for(let d=0;d<12;d++){if(h.steps.includes(pc(r-d-key))){r-=d;break;}if(h.steps.includes(pc(r+d-key))){r+=d;break;}}
  root=r;const deg=h.steps.indexOf(pc(r-key));semis=chordSemis(doc,deg,type.tones);const l=chordLabel(doc,deg);const seventh=type.tones>3?({maj:{11:'maj7',10:'7'},min:{10:'m7',11:'m(maj7)'},dim:{10:'m7♭5',9:'dim7'},aug:{10:'aug7',11:'aug(maj7)'}}[l.quality]||{})[semis[3]]:null;name=seventh&&['','m','dim','aug'].includes(l.name.slice(NAMES[l.root].length))?NAMES[l.root]+seventh:l.name+(type.tones>3?'7':'');}
 else{semis=type.semis;name=NAMES[pc(root)]+type.suffix;}
 let ps=semis.map(x=>root+x);const inv=clamp(st.inv||0,0,ps.length-1);for(let i=0;i<inv;i++)ps=[...ps.slice(1),ps[0]+12];
 return {pitches:ps.map(p=>clamp(p,BOTTOM,TOP)),name,inversions:semis.length};};
export const stamp=(doc,root,at,length,st)=>{let id=nextId(doc);const made=stampChord(doc,root,st).pitches.map(p=>blank({id:id++,s:at,l:length,p,v:.75}));return {doc:{...doc,notes:[...doc.notes,...made]},ids:made.map(n=>n.id)};};
// ------------------------------------------------------------------ progressions
// A chord is a root (0..11) and a kind (one of CHORD_TYPES), so a progression can hold any chord
// at all: the chords of the key, their sevenths, chords borrowed from another key. `len` on a
// chord is its own length in beats when it differs from the progression's.
export const CHORD_TYPES=CHORD_FAMILIES.filter(f=>f.types[0].semis).flatMap(f=>f.types);
// Chords of the user's own: a name, what is written after the root, and the notes above the root.
// They join the kinds above (so they are found from notes, stand on the wheel and in the stamp) and
// are kept in the user's settings; a clip that uses one carries it along in `kinds`.
const YOURS={id:'yours',name:'Yours',types:[]};CHORD_FAMILIES.push(YOURS);
export const chordFamilies=()=>CHORD_FAMILIES.filter(f=>f.types.length);
export const cleanChord=(c)=>{if(!c||typeof c!=='object')return null;const semis=[...new Set((Array.isArray(c.semis)?c.semis:[]).map(x=>Math.round(+x)).filter(x=>x>=1&&x<=24))].sort((a,b)=>a-b).slice(0,7);if(!semis.length)return null;
 const suffix=String(c.suffix||c.name||'').trim().slice(0,12);if(!suffix)return null;const name=String(c.name||suffix).trim().slice(0,24)||suffix;
 const id=/^u-[a-z0-9-]{1,32}$/.test(String(c.id||''))?c.id:'u-'+(suffix.toLowerCase().replace(/[^a-z0-9]+/g,'-').replace(/^-+|-+$/g,'')||'chord')+'-'+semis.join('-');
 return {id,name,suffix,semis:[0,...semis],own:true};};
export const customChords=()=>YOURS.types.map(({own,...t})=>({...t,semis:t.semis.slice(1)}));
const dropCustom=()=>{for(const list of [CHORD_TYPES,WHEEL_KINDS]){for(let i=list.length-1;i>=0;i--)if(list[i].own)list.splice(i,1);}YOURS.types.length=0;};
const putCustom=(t)=>{if(CHORD_TYPES.some(x=>x.id===t.id))return false;YOURS.types.push(t);CHORD_TYPES.push(t);WHEEL_KINDS.push(t);return true;};
// The user's chords as they are kept (replaces what was there), and chords a clip brought along (added to them).
export const setCustomChords=(list)=>{dropCustom();for(const c of Array.isArray(list)?list:[]){const t=cleanChord(c);if(t&&YOURS.types.length<24)putCustom(t);}return customChords();};
export const addCustomChords=(list)=>{let added=false;for(const c of Array.isArray(list)?list:[]){const t=cleanChord(c);if(t&&YOURS.types.length<24&&putCustom(t))added=true;}return added;};
// The chords of the user's that a progression uses, as the clip carries them.
export const kindsUsed=(prog)=>{const ids=new Set((prog&&prog.chords||[]).map(c=>c.q));return customChords().filter(t=>ids.has(t.id));};
export const typeOf=(q)=>CHORD_TYPES.find(t=>t.id===q)||CHORD_TYPES[0];
export const chordName=(c)=>NAMES[pc(c.r)]+typeOf(c.q).suffix;
const ROMAN12=['I','♭II','II','♭III','III','IV','♯IV','V','♭VI','VI','♭VII','VII'];
// Numerals are counted along the scale of the key (III in A minor is C); a root outside it is the flat of the step above.
export const chordNumeral=(doc,c)=>{const t=typeOf(c.q);const st=harmonyOf(doc).steps,rel=pc(c.r-(doc.key||0));const deg=st.indexOf(rel),up=st.indexOf(pc(rel+1)),down=st.indexOf(pc(rel-1));const n=deg>=0?ROMAN[deg]:up>=0?'♭'+ROMAN[up]:down>=0?'♯'+ROMAN[down]:ROMAN12[rel];return (t.semis[1]===3?n.toLowerCase():n)+(t.id==='dim'||t.id==='dim7'||t.id==='m7b5'?'°':'');};
const sameChord=(a,b)=>!!a&&!!b&&pc(a.r)===pc(b.r)&&a.q===b.q;
// A chord of a progression can say how it lies on the keys: `inv` (an inversion), `st` ('open' or
// 'spread') and `oct` (octaves up or down). A chord that says none of it is laid next to the chord
// before it (see voicing).
const shapeIn=(c)=>({...(+c.inv>0?{inv:clamp(Math.round(+c.inv),1,3)}:{}),...(c.st==='open'||c.st==='spread'?{st:c.st}:{}),...(Math.round(+c.oct)?{oct:clamp(Math.round(+c.oct),-2,2)}:{})});
export const isShaped=(c)=>!!(c&&(c.inv||c.st||c.oct));
export const shapeOf=(c)=>({inv:c&&c.inv||0,style:c&&c.st||'close',oct:c&&c.oct||0});
export const withShape=(c,shape)=>{const {inv,st,oct,...rest}=c;return {...rest,...(shape&&shape.inv?{inv:shape.inv}:{}),...(shape&&shape.style&&shape.style!=='close'?{st:shape.style}:{}),...(shape&&shape.oct?{oct:shape.oct}:{})};};
const sameVoiced=(a,b)=>sameChord(a,b)&&(a.inv||0)===(b.inv||0)&&(a.st||'')===(b.st||'')&&(a.oct||0)===(b.oct||0);
// A chord with the note that is lowest when it is turned: C/E.
export const chordFull=(c)=>{const name=chordName(c);if(!c.inv)return name;const semis=typeOf(c.q).semis;return `${name}/${NAMES[pc(c.r+semis[Math.min(c.inv,semis.length-1)])]}`;};
const kindOf=(semis)=>CHORD_TYPES.find(t=>t.semis.length===semis.length&&t.semis.every((x,i)=>x===semis[i]));
// The chord of the key on a degree: its triad, or (`rich`) its seventh.
export const keyChord=(doc,deg,rich=false)=>{const r=pc((doc.key||0)+harmonyOf(doc).steps[deg]);const four=chordSemis(doc,deg,4),three=four.slice(0,3);const t=(rich&&kindOf(four))||kindOf(three);return {r,q:t?t.id:three[1]<=3?'min':'maj'};};
export const degreeOf=(doc,c)=>harmonyOf(doc).steps.indexOf(pc(c.r-(doc.key||0)));
export const lenOf=(prog,i)=>prog.chords[i].len||prog.len;
export const startOf=(prog,i)=>{let t=prog.at||0;for(let k=0;k<i;k++)t+=lenOf(prog,k);return t;};
const chordIn=(c)=>c&&typeof c==='object'&&CHORD_TYPES.some(t=>t.id===c.q)?{r:pc(Math.round(+c.r||0)),q:c.q,...(+c.len>0?{len:clamp(+c.len,.25,64)}:{}),...shapeIn(c)}:null;
// A progression as it is kept in the clip. One written by 2.5.0 held degrees of the scale: they are read as the triads of the key.
export const readProg=(doc,p)=>{if(!p||typeof p!=='object')return null;const chords=Array.isArray(p.chords)?p.chords.map(chordIn).filter(Boolean):Array.isArray(p.degs)?p.degs.map(d=>keyChord(doc,clamp(Math.round(+d||0),0,6))):[];
 if(!chords.length)return null;return {len:+p.len>0?clamp(+p.len,.25,64):4,bass:p.bass!==false,rich:!!p.rich,at:Math.max(0,+p.at||0),chords:chords.slice(0,512)};};
// ---- which chord a handful of notes is
// Every root and kind is tried against the notes: notes that are not in the chord count heavily,
// a missing fifth lightly, and the lowest note being the root decides between equals. `exact`
// says the notes are that chord and nothing else.
export const identify=(pitches)=>{const set=[...new Set(pitches.map(pc))];if(set.length<2)return null;const bass=pc(Math.min(...pitches));let best=null;
 for(const r of set)CHORD_TYPES.forEach((t,order)=>{const tones=[...new Set(t.semis.map(x=>pc(r+x)))];const extra=set.filter(x=>!tones.includes(x)).length,missing=tones.filter(x=>!set.includes(x));
  const cost=extra*3+missing.reduce((a,x)=>a+(pc(x-r)===7?.6:1.6),0)+(r===bass?0:.35)+order*.01;if(!best||cost<best.cost)best={r,q:t.id,cost,exact:!extra&&!missing.length};});
 return best&&best.cost<1.5?{r:best.r,q:best.q,exact:best.exact}:null;};
// ---- what comes next
// How chords of a key usually follow one another: a table for keys whose home chord is major and
// one for those whose home chord is minor (rows: the chord before; columns: the chord after;
// 0..10), adjusted for where in the four-chord phrase the next chord falls and for what the
// progression has used already. A chord from outside the key is followed by where such chords
// usually go (AFTER_OUTSIDE, by its distance above the key note).
const NEXT_MAJOR=[[0,5,4,9,9,8,1],[3,0,2,4,10,3,3],[3,4,0,8,2,9,0],[9,5,2,0,9,5,2],[10,2,3,6,0,8,0],[4,7,4,9,6,0,0],[10,0,5,0,2,3,0]];
const NEXT_MINOR=[[0,2,6,8,7,9,8],[4,0,0,2,9,0,5],[5,0,0,6,3,8,8],[8,2,3,0,8,5,7],[10,0,4,5,0,7,3],[6,0,7,6,5,0,9],[9,0,8,4,3,6,0]];
const START_MAJOR=[10,3,2,6,4,7,1],START_MINOR=[10,1,5,6,4,7,5];
const WHY_MAJOR=['Home','Leads on','Gentle step','Lift','Pulls home','Softer, sadder','Wants home'];
const WHY_MINOR=['Home','Uneasy','Brighter','Darker','Pulls home','Bright lift','Drive'];
const AFTER_OUTSIDE={1:[9,0,0,2,6,0,0],3:[5,0,0,7,4,6,0],5:[10,0,0,3,7,0,0],6:[4,0,0,3,9,0,0],8:[9,0,0,4,7,3,0],10:[10,0,0,7,3,5,0]};
export const isMinorKey=(doc)=>{const st=harmonyOf(doc).steps;return st[2]-st[0]===3;};
// Every chord of the key as a candidate for place `at` of `chords`, best first:
// {chord, name, numeral, score, why}. `at` is past the end to add a chord, or inside to replace one.
export const suggest=(doc,chords,at=chords.length,rich=false)=>{
 const minor=isMinorKey(doc),T=minor?NEXT_MINOR:NEXT_MAJOR,S=minor?START_MINOR:START_MAJOR,W=minor?WHY_MINOR:WHY_MAJOR;
 const before=at>0?chords[at-1]:null,after=at<chords.length-1?chords[at+1]:null,first=chords.length&&at>0?chords[0]:null;const adding=at>=chords.length;
 const prev=before?degreeOf(doc,before):null,next=after?degreeOf(doc,after):null,home=first?degreeOf(doc,first):-1;
 const row=prev===null?S:prev>=0?T[prev]:AFTER_OUTSIDE[pc(before.r-(doc.key||0))]||S;
 const list=[0,1,2,3,4,5,6].map(deg=>{const label=chordLabel(doc,deg);const chord=keyChord(doc,deg,rich);
  let score=Math.max(.5,row[deg]);
  if(next!==null&&next>=0)score*=(1+T[deg][next])/6;
  if(!label.plain)score*=deg===6||deg===1?.6:.45;                                         // diminished and altered chords are colour, not the spine
  if(before&&chords.slice(Math.max(0,at-3),at-1).some(c=>pc(c.r)===chord.r))score*=.7;      // heard a moment ago
  let why=W[deg];
  if(adding&&home>=0&&at%4===3){score*=.5+T[deg][home]/10;if(T[deg][home]>=8&&deg!==home)why=`Leads back to ${chordName(first)}`;} // the last chord of a phrase turns it round
  if(adding&&at>0&&at%4===0&&deg===home)score*=1.25;                                       // a new phrase likes to start where the first did
  if(before&&pc(before.r)===chord.r){score=0;why='Stay';}
  return {chord,deg,score:Math.round(score*100)/100,why,numeral:chordNumeral(doc,chord),name:chordName(chord)};});
 return list.sort((a,b)=>b.score-a.score||a.deg-b.deg);};
// Chords from outside the key that sit well in it: borrowed from the key of the same name.
export const borrowed=(doc,rich=false)=>{const k=doc.key||0;const list=isMinorKey(doc)?[[5,'maj','7'],[7,'maj','7'],[1,'maj','maj7']]:[[8,'maj','maj7'],[10,'maj','7'],[5,'min','m7']];
 return list.map(([up,q,seventh])=>{const chord={r:pc(k+up),q:rich?seventh:q};return {chord,name:chordName(chord),numeral:chordNumeral(doc,chord)};});};
// Whole progressions to start from, when nothing has been chosen yet.
const LOOPS_MAJOR=[[0,4,5,3],[0,5,3,4],[5,3,0,4],[0,3,5,4],[0,2,3,4],[3,0,4,5]],LOOPS_MINOR=[[0,5,2,6],[0,6,5,6],[0,3,5,4],[0,5,3,4],[5,6,0,0],[0,2,6,3]];
// Fills a progression up to a whole number of four-chord phrases by following the best suggestion
// each time (`turn` picks another ready-made loop, or a second-best path, on a repeated request).
export const complete=(doc,chords,turn=0,rich=false)=>{if(!chords.length){const loops=isMinorKey(doc)?LOOPS_MINOR:LOOPS_MAJOR;return loops[turn%loops.length].map(d=>keyChord(doc,d,rich));}
 const out=[...chords];const total=Math.ceil((out.length+1)/4)*4;let pick=turn;
 while(out.length<total){const options=suggest(doc,out,out.length,rich);const choice=pick%2===1&&options[1].score>=options[0].score*.6?options[1]:options[0];pick=Math.floor(pick/2);out.push(choice.chord);}
 return out;};
// How a chord sits on the keys: the inversion and octave that move least from the chord before
// (the first chord sits around middle C in root position).
export const voicing=(chord,prev)=>{const pcs=typeOf(chord.q).semis.map(x=>pc(chord.r+x)).filter((x,i,a)=>a.indexOf(x)===i);let best=null,bestCost=1e9;
 for(let inv=0;inv<pcs.length;inv++){const order=[...pcs.slice(inv),...pcs.slice(0,inv)];
  for(const floor of [48,55,60,67]){let p=floor+pc(order[0]-floor);const ps=[p];for(const c of order.slice(1)){p=p+1+pc(c-p-1);ps.push(p);}
   if(ps[ps.length-1]>84)continue;const centre=ps.reduce((a,b)=>a+b,0)/ps.length;
   const cost=!prev||!prev.length?Math.abs(centre-63)+inv*3:prev.length===ps.length?ps.reduce((a,x,i)=>a+Math.abs(x-prev[i]),0)+inv*.01:Math.abs(centre-prev.reduce((a,b)=>a+b,0)/prev.length)*ps.length+inv*.01;
   if(cost<bestCost-1e-9){bestCost=cost;best=ps;}}}
 return best;};
export const bassOf=(chord)=>36+pc(chord.r-36);
// The notes of the whole progression, chord by chord: [{at, len, chord, pitches}].
export const laid=(chord,prev)=>isShaped(chord)?voice(chord,shapeOf(chord)):voicing(chord,prev);
export const progressionChords=(prog)=>{let prev=null,t=prog.at||0;return prog.chords.map((chord,i)=>{const ps=laid(chord,prev);prev=ps;const at=t,len=lenOf(prog,i);t+=len;return {at,len,chord,pitches:[...(prog.bass?[bassOf(chord)]:[]),...ps]};});};
// The chord notes (`ch`) the roll holds in each place of the progression, and which chord they make.
const heldIn=(doc,prog,i)=>{const a=startOf(prog,i),b=a+lenOf(prog,i);return doc.notes.filter(n=>n.ch&&n.s>=a-1e-9&&n.s<b-1e-9);};
export const heardChords=(doc,prog)=>prog.chords.map((c,i)=>{const notes=heldIn(doc,prog,i);const found=notes.length?identify(notes.map(n=>n.p)):null;return {notes:notes.length,found,same:!notes.length||(!!found&&sameChord(found,c))};});
// The progression as the roll now plays it: where its chord notes were changed by hand into
// another chord, that chord takes the place (the notes stay as they were put).
export const adoptProg=(doc)=>{const prog=doc.prog;if(!prog)return null;const heard=heardChords(doc,prog);if(heard.every(h=>h.same||!h.found||!h.found.exact))return prog;
 return {...prog,chords:prog.chords.map((c,i)=>heard[i].same||!heard[i].found||!heard[i].found.exact?c:{...(c.len?{len:c.len}:{}),r:heard[i].found.r,q:heard[i].found.q})};};
// Writes a progression into the clip. Only what changed is written: chords that are the same at
// the start and at the end of the old and the new progression keep their notes (those at the end
// move in time when chords before them were added, removed or changed in length), so notes
// changed by hand in a chord that was not touched are kept. A chord that is written sits as near
// as it can to the chord before it as the roll holds it. Notes drawn by hand are never touched.
// The clip grows by whole bars to hold the progression.
export const setProgression=(doc,prog,all=false)=>{
 const old=doc.prog;const n=prog.chords.length;const eq=(i,j)=>sameVoiced(old.chords[i],prog.chords[j])&&lenOf(old,i)===lenOf(prog,j);const bar=barOf(doc);
 let head=0,tail=0;
 if(old&&!all&&old.bass===prog.bass&&(old.at||0)===(prog.at||0)){while(head<old.chords.length&&head<n&&eq(head,head))head++;while(tail<old.chords.length-head&&tail<n-head&&eq(old.chords.length-1-tail,n-1-tail))tail++;}
 const oldEnd=old?startOf(old,old.chords.length):0,oldFrom=old?startOf(old,head):prog.at||0,oldTo=old?startOf(old,old.chords.length-tail):oldEnd,newTo=startOf(prog,n-tail),end=startOf(prog,n),shift=newTo-oldTo;
 let notes=doc.notes.filter(x=>!(x.ch&&x.s>=oldFrom-1e-9&&x.s<oldTo-1e-9));
 if(shift)notes=notes.map(x=>x.ch&&x.s>=oldTo-1e-9&&x.s<oldEnd-1e-9?{...x,s:x.s+shift}:x);
 let id=nextId(doc);const made=[];const computed=progressionChords(prog);
 for(let i=head;i<n-tail;i++){const c=computed[i];let prev=i>head?made.filter(x=>x.s===computed[i-1].at&&x.p>=48).map(x=>x.p):i>0?notes.filter(x=>x.ch&&x.s>=computed[i-1].at-1e-9&&x.s<c.at-1e-9&&x.p>=48).map(x=>x.p):null;
  prev=prev&&prev.length?[...new Set(prev)].sort((a,b)=>a-b):null;const ps=[...(prog.bass?[bassOf(c.chord)]:[]),...laid(c.chord,prev)];
  ps.forEach((p,k)=>made.push(blank({id:id++,s:c.at,l:c.len,p,v:prog.bass&&k===0?.8:.72,ch:true})));}
 const next={...doc,length:Math.max(doc.length,Math.ceil(end/bar-1e-9)*bar),notes:[...notes,...made]};if(n)next.prog=prog;else delete next.prog;
 const kinds=kindsUsed(n?prog:null);if(kinds.length)next.kinds=kinds;else delete next.kinds;
 return {doc:next,ids:made.map(x=>x.id),head,tail};};
// A change of key moves every chord of the progression with it.
export const transposeProg=(prog,by)=>({...prog,chords:prog.chords.map(c=>({...c,r:pc(c.r+by)}))});
// The notes in the roll (the selected ones, or all of them) read as a progression: notes that
// start together are a chord, each lasts until the next begins. Returns the progression and the
// ids of the notes it took (they become chord notes), or null when no chord is found.
export const readChords=(doc,ids)=>{const list=doc.notes.filter(x=>!ids||!ids.length||ids.includes(x.id)).sort((a,b)=>a.s-b.s);const groups=[];
 for(const x of list){const g=groups[groups.length-1];if(g&&x.s-g.s<.26)g.notes.push(x);else groups.push({s:Math.round(x.s*4)/4,notes:[x]});}
 const found=groups.map(g=>({...g,chord:g.notes.length>1?identify(g.notes.map(x=>x.p)):null})).filter(g=>g.chord);if(!found.length)return null;
 const lens=found.map((g,i)=>Math.max(.25,i<found.length-1?found[i+1].s-g.s:Math.round((Math.max(...g.notes.map(x=>x.s+x.l))-g.s)*4)/4));
 const count={};lens.forEach(l=>count[l]=(count[l]||0)+1);const len=+Object.keys(count).sort((a,b)=>count[b]-count[a]||b-a)[0];
 const took=found.flatMap(g=>g.notes.map(x=>x.id));
 return {prog:{len,bass:false,rich:found.some(g=>typeOf(g.chord.q).semis.length>3),at:found[0].s,chords:found.map((g,i)=>({r:g.chord.r,q:g.chord.q,...(lens[i]!==len?{len:lens[i]}:{})}))},ids:took};};
// ---- the chords the roll holds
// Notes of one part that start together (three or more, or two that make a fifth chord) are a
// chord; it lasts until its last note ends or the next chord begins. What the chord line over the
// roll shows, and what "what comes next" goes by. Nothing is stored: the notes are the chords.
export const chordsInRoll=(doc,pid)=>{const list=doc.notes.filter(n=>pid===undefined||partOf(doc,n)===pid).sort((a,b)=>a.s-b.s);const groups=[];
 for(const n of list){const g=groups[groups.length-1];if(g&&n.s-g.s<.26)g.notes.push(n);else groups.push({s:n.s,notes:[n]});}
 const found=groups.filter(g=>g.notes.length>1).map(g=>({s:g.s,end:Math.max(...g.notes.map(n=>n.s+n.l)),chord:identify(g.notes.map(n=>n.p)),ids:g.notes.map(n=>n.id),pitches:g.notes.map(n=>n.p).sort((a,b)=>a-b)})).filter(g=>g.chord);
 return found.map((g,i)=>({...g,len:Math.max(.25,(i<found.length-1?Math.min(g.end,found[i+1].s):g.end)-g.s)}));};
// ------------------------------------------------------------------ the chord wheel
// The twelve roots in fifths, the order of a chord wheel: neighbours share all their notes but one.
export const FIFTHS=[0,7,2,9,4,11,6,1,8,3,10,5];
export const pcOf=(p)=>((Math.round(p)%12)+12)%12;
export const chordTones=(c)=>[...new Set(typeOf(c.q).semis.map(x=>pcOf(c.r+x)))];
export const chordInKey=(doc,c)=>{const st=harmonyOf(doc).steps,k=doc.key||0;return chordTones(c).every(x=>st.includes(pcOf(x-k)));};
// The kinds of chord in the order the wheel offers them: the plain ones first, then sevenths, added
// notes, extended and altered chords. Twelve to a turn of the ring.
export const WHEEL_KINDS=['maj','min','7','maj7','m7','sus4','sus2','dim','aug','6','m6','add9','9','maj9','m9','madd9','69','m7b5','dim7','mmaj7','7sus4','five','11','m11','13','m13','maj13','maj7s11','7b9','7s9','7b5','7s5','7alt'].map(id=>CHORD_TYPES.find(t=>t.id===id)).filter(Boolean);
export const KINDS_PER_TURN=11;
// The twelve kinds that stand on the wheel itself; the others are chosen from the list beside it.
export const RING_KINDS=['maj','min','7','maj7','m7','6','sus2','sus4','dim','aug','m6','add9'];
// How a chord is laid on the keys. `inv` lifts that many of its lowest notes an octave; `style` is
// close (stacked as it is written), open (the second note from the top an octave down) or spread
// (root and fifth below, the rest an octave up); `oct` moves all of it by octaves; `bass` adds the
// root an octave or two under it.
export const VOICINGS=[{id:'close',name:'Close'},{id:'open',name:'Open'},{id:'spread',name:'Spread'}];
export const voice=(c,{inv=0,style='close',oct=0,bass=false}={})=>{const semis=typeOf(c.q).semis;let ps=semis.map(x=>60+pcOf(c.r)+x-(pcOf(c.r)>6?12:0));
 const turns=clamp(inv,0,ps.length-1);for(let i=0;i<turns;i++)ps=[...ps.slice(1),ps[0]+12];
 if(style==='open'&&ps.length>2){const i=ps.length-2;ps=[ps[i]-12,...ps.filter((_,k)=>k!==i)];}
 else if(style==='spread'&&ps.length>2)ps=ps.map((p,i)=>i===0?p-12:i===2?p-12:p).sort((a,b)=>a-b);
 ps=ps.map(p=>p+12*oct);if(bass){let b=36+pcOf(c.r-36)+12*Math.min(0,oct);while(b>=Math.min(...ps))b-=12;ps=[b,...ps];}
 return [...new Set(ps.map(p=>clamp(p,BOTTOM,TOP)))].sort((a,b)=>a-b);};
// ---- which chords a few notes could be
// Every root and kind whose notes include all of `pitches` (as notes of the octave: one, two,
// three or more). One or two notes never name a chord by themselves, so every candidate says what
// it has, what it still needs, and why it stands where it does: fewest notes to add first, then
// chords of the key, then the note in the bass as root, then the plainer kinds.
export const candidates=(doc,pitches,{limit=48}={})=>{const have=[...new Set(pitches.map(pcOf))];if(!have.length)return [];const bass=pcOf(Math.min(...pitches));const out=[];
 for(let r=0;r<12;r++)WHEEL_KINDS.forEach((t,order)=>{const tones=[...new Set(t.semis.map(x=>pcOf(r+x)))];if(!have.every(x=>tones.includes(x)))return;
  const chord={r,q:t.id};const missing=tones.filter(x=>!have.includes(x));const inKey=chordInKey(doc,chord);const rooted=r===bass;
  const score=missing.length*10+(inKey?0:6)+(rooted?0:2.5)+order*.12+(have.includes(r)?0:1.5);
  out.push({chord,name:chordName(chord),numeral:chordNumeral(doc,chord),tones,missing,inKey,rooted,exact:!missing.length,score,
   why:!missing.length?(rooted?'These notes, as they are':`These notes, with ${NAMES[bass]} in the bass`):`Add ${missing.map(x=>NAMES[x]).join(', ')}`});});
 return out.sort((a,b)=>a.score-b.score).slice(0,limit);};
// How many of those start on each root: what the outer ring of the wheel lights.
export const rootsOf=(list)=>{const n=Array(12).fill(0);for(const c of list)n[c.chord.r]++;return n;};
// ---- what could come next, by how far the ear is taken
// The chords a progression can go to from where it stands: those of the key, those borrowed from
// the key of the same name, and the fifths of the chords of the key (secondary dominants). Each is
// weighed three ways: how usual the step is (the tables above), how little the hands move (notes
// kept and semitones travelled, as `voicing` lays the chords), and how far from the key it is.
// `mode` chooses what counts: 'closest' the smallest move, 'balanced' the usual step, 'far' the
// surprise that still leads somewhere. `pool` narrows the candidates: 'key', 'borrowed' or 'all'.
export const EXPLORE=[{id:'closest',name:'Closest'},{id:'balanced',name:'Balanced'},{id:'far',name:'Unexpected'}];
export const POOLS=[{id:'key',name:'In key'},{id:'borrowed',name:'Borrowed'},{id:'all',name:'All'}];
const travel=(a,b)=>{if(!a||!b)return 0;const pa=chordTones(a),pb=chordTones(b);let sum=0;for(const x of pb){let best=6;for(const y of pa){const d=Math.abs(pcOf(x-y+6)-6);if(d<best)best=d;}sum+=best;}return sum;};
const kept=(a,b)=>{if(!a||!b)return 0;const pa=chordTones(a);return chordTones(b).filter(x=>pa.includes(x)).length;};
export const explore=(doc,chords,at=chords.length,{mode='balanced',pool='all',rich=false}={})=>{
 const minor=isMinorKey(doc),k=doc.key||0,st=harmonyOf(doc).steps;const before=at>0?chords[at-1]:null;
 const usual=suggest(doc,chords,at,rich);const list=[];const seen=new Set();const key=(c)=>c.r+':'+c.q;
 const put=(chord,from,base,why)=>{if(seen.has(key(chord))||(before&&sameChord(before,chord)))return;seen.add(key(chord));list.push({chord,from,base,why});};
 if(pool!=='borrowed')for(const o of usual)if(o.score>0)put(o.chord,'key',o.score,o.why);
 if(pool!=='key'){
  // The chords of the key of the same name (C minor for C major and the other way round).
  const other=minor?[0,2,4,5,7,9,11]:[0,2,3,5,7,8,10];const mine=st.map(x=>pcOf(x));
  other.forEach((step,deg)=>{const semis=[0,2,4,6].map(i=>{const n=deg+i;return other[n%7]+12*Math.floor(n/7)-step;});const t=(rich&&kindOf(semis))||kindOf(semis.slice(0,3));if(!t)return;
   const chord={r:pcOf(k+step),q:t.id};if(chordInKey(doc,chord)&&mine.includes(step))return;put(chord,'borrowed',({0:3,3:6,5:6,7:5,8:7,10:7}[step]||3)*(t.id.startsWith('dim')||t.id==='m7b5'?.5:1),`From ${NAMES[pcOf(k)]} ${minor?'major':'minor'}`);});
  // The fifth of a chord of the key: it wants that chord next.
  if(pool==='all')for(let deg=1;deg<7;deg++){const target=keyChord(doc,deg,false);if(typeOf(target.q).semis[2]!==7)continue;const chord={r:pcOf(target.r+7),q:rich?'7':'maj'};if(chordInKey(doc,chord))continue;put(chord,'dominant',5,`Leads to ${chordName(target)}`);}
  if(pool==='all'&&before){const chord={r:pcOf(k+1),q:rich?'maj7':'maj'};put(chord,'chromatic',2.5,`A half step above ${NAMES[pcOf(k)]}: falls home`);}
 }
 // A chord from outside the key that is the fifth of a chord of the key is expected to go there.
 const owed=before&&!chordInKey(doc,before)&&typeOf(before.q).semis[1]===4?pcOf(before.r-7):-1;const recent=chords.slice(Math.max(0,at-4),Math.max(0,at-1));
 const scored=list.map(o=>{const move=travel(before,o.chord),stay=kept(before,o.chord),outside=o.from==='key'?0:o.from==='borrowed'?1:1.4;
  const heard=recent.some(c=>sameChord(c,o.chord))?(mode==='balanced'?.7:6):0;const due=o.chord.r===owed&&o.from==='key'?9:0;
  const raw=!before?o.base-outside*2:mode==='closest'?(before?20-move*2.2+stay*1.5+o.base*.25:o.base)-outside*2:mode==='far'?o.base*.6+outside*5+(before?Math.min(move,5)*.6:0)+(o.from==='key'&&o.base<6?1.5:0)-(o.from==='key'&&o.base>=8?3:0):o.base*(1+stay*.08)-outside*2.5;
  const score=(mode==='balanced'&&heard?raw*heard:raw-heard)+due;
  const why=due?`Where ${chordName(before)} leads`:mode==='closest'&&before?(stay>=typeOf(o.chord.q).semis.length-1?`${stay} notes stay`:stay?`${stay} ${stay>1?'notes stay':'note stays'}, the rest move ${move<=2?'a step':'a little'}`:o.why):o.why;
  return {chord:o.chord,name:chordName(o.chord),numeral:chordNumeral(doc,o.chord),from:o.from,score:Math.round(score*100)/100,why,move,stay};});
 return scored.sort((a,b)=>b.score-a.score||a.move-b.move);};
// A whole progression made by rule: every chord is the best next step in the chosen mode (a
// repeated request takes the second best now and then), the last chord of every four turns the
// phrase round to its first, and the very last one leads home.
export const compose=(doc,chords,{count=4,mode='balanced',pool='key',rich=false,turn=0}={})=>{const out=[...chords];const total=out.length+count;let pick=turn;
 while(out.length<total){const options=explore(doc,out,out.length,{mode,pool,rich});if(!options.length)break;const last=out.length===total-1;
  let choice=options[pick%3===1&&options[1]&&options[1].score>=options[0].score*.6?1:0];pick=Math.floor(pick/3);
  if(last&&out.length){const home=out[0];const lead=options.slice(0,5).map(o=>({o,pull:(degreeOf(doc,o.chord)>=0&&degreeOf(doc,home)>=0?(isMinorKey(doc)?NEXT_MINOR:NEXT_MAJOR)[degreeOf(doc,o.chord)][degreeOf(doc,home)]:o.from==='dominant'?6:4)})).sort((a,b)=>b.pull-a.pull)[0];if(lead&&lead.pull>=7)choice=lead.o;}
  out.push(choice.chord);}
 return out;};
