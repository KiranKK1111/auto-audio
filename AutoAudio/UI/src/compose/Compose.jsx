// Auto Compose (product 3.2.0; called Note Bend until 2.4.0): an instrument whose page is a piano
// roll in which a note is its own pitch line. A note is drawn as a ribbon that follows where its pitch goes; its two ends and
// every point on it are handles, points can carry Bezier handles, and an LFO (a vibrato) is pulled
// out of a rail above the note. Everything about a note is done on the note: there is no
// inspector. Around the roll: one toolbar, the strip of parts (./parts.jsx), a column of note tools,
// the expression lanes (velocity, pressure, slide, pan), the instrument rack that makes the clip
// sound (./rack.jsx) and the chord wheel (./wheel.jsx), docked beside the roll or floating over it.
// The page owns the clip and its undo history and sends the whole clip to the plugin after every
// change ({type:'clip', json}); the plugin sends back where playback is, and the clip itself only
// when it replaced it (a project was opened, a MIDI file was read).
import React,{useState,useEffect,useRef,useMemo,useCallback} from 'react';
import {createRoot} from 'react-dom/client';
import {Download,GripVertical,MousePointer2,Pencil,Spline,Scissors,Brush,Stamp,Play,Pause,Square,Undo2,Redo2,Keyboard,Music,Magnet,ZoomIn,ZoomOut,Upload,AudioWaveform,TrendingUp,ArrowUpNarrowWide,Merge,Columns3,Layers,ChartNoAxesColumnIncreasing,Grid3x3,Repeat,KeyboardMusic,Dices,Volume2,FileMusic} from 'lucide-react';
import {Dropdown,Segmented,ProductMark,SystemDefs} from '../system/components.jsx';
import {ENV_MOST,sigSegments,segAt,barAt,barLines,setSigAt,mapCcx,turnLane,controllersUsed,clamp,valueAt,offsetAt,hasLine,hasLfo,lfoRun,lfoGrown,lfoCycles,newLfo,LFO_SHAPES,TOP,BOTTOM,KEYS,pitchName,isBlack,SCALES,inScale,toScale,stepInScale,SNAPS,gridOf,snapTo,floorTo,emptyDoc,normalise,nextId,fitRange,blankNote,shiftLine,fitLine,startValue,endValue,withStart,withEnd,tidy,addPoint,simplify,bakeLfo,strokeNote,ramp,split,join,quantize,strum,chop,detune,arpeggiate,sampleLine,fmtBeat,demoDoc,stampOf,stampChord,stamp,CHORD_FAMILIES,complete,setProgression,adoptProg,transposeProg,readChords,readProg,partOf,partById,addPart,removePart,duplicatePart,repeatsOf,soundingParts,compose,progressionChords,chordName,pcOf,startOf,lenOf,barOf,unitOf,sigOf,SIGNATURES,ccOf,CONTROLLERS,vary,defaultWave,chordFamilies,setCustomChords,addCustomChords,customChords,scaleOf,chordsInRoll,legatoChains,extendNote,speedArea,speedAt,identify} from './model.js';
import {ui,local,defaultSettings,readSettings,writeSettings,keysOf,actionOf,assignKey} from './settings.js';
import {WaveEditor,ScalePanel} from './extras.jsx';
import {StampCard,SideTools,Lane,MidiPanel,HelpPanel} from './panels.jsx';
import {ChordDock} from './wheel.jsx';
import {Rack,PREVIEW_RACK,PREVIEW_PLUGINS,previewRack} from './rack.jsx';
import {PartsStrip,ChordTrack,Arrange,ARR_H,HUES} from './parts.jsx';
const native=!!window.__JUCE__?.backend;
// A second press at the same place within a third of a second. (Pointer events carry no click count.)
const lastPress={t:0,x:0,y:0};
const isDouble=(e)=>{const now=performance.now();const twice=now-lastPress.t<350&&Math.abs(e.clientX-lastPress.x)<5&&Math.abs(e.clientY-lastPress.y)<5;lastPress.t=twice?0:now;lastPress.x=e.clientX;lastPress.y=e.clientY;return twice;};
// What the page asks of the plugin. Without the plugin (the design preview, the browser suite) a list can be put in its place to see what was asked.
const post=(action)=>{if(native)window.__JUCE__.backend.emitEvent('command',action);else if(Array.isArray(window.__autoComposeAsked))window.__autoComposeAsked.push(action);};
if(native){const report=(m)=>{try{post({type:'error',message:String(m).slice(0,400)});}catch(e){}};window.addEventListener('error',e=>report(e.message+' @'+(e.lineno||0)));window.addEventListener('unhandledrejection',e=>report('rejection: '+(e.reason&&e.reason.message||e.reason)));}
const KEYS_W=58,RULER_H=24,TRACK_H=22,ROWS=TOP-BOTTOM+1,LIFT=16;
const r2=(v)=>Math.round(v*100)/100;
const fmt=(v)=>Number.isInteger(r2(v))?String(r2(v)):r2(v).toFixed(2);
const TOOLS=[
 {id:'draw',name:'Pencil',icon:Pencil,hint:'Click to place a note and drag for its length; right-click a note to delete it. Select a note for its bend buttons, or drag its ends up and down.'},
 {id:'listen',name:'Listen',icon:Volume2,hint:'Press in the roll to hear what sounds there: every note under the line, and the chord they make. Press a note to hear that note alone. Drag to move along.'},
 {id:'point',name:'Bend',icon:Spline,hint:'Press a note where it should bend and drag up or down. Drag a point again to change it; double-click a point removes it.'},
 {id:'select',name:'Select',icon:MousePointer2,hint:'Drag a box round notes, then drag them to move. Shift + click adds a note. Drag notes out of the window onto a track of your DAW.'},
 {id:'cut',name:'Cut',icon:Scissors,hint:'Click a note to split it, or drag across notes. Ctrl drops what follows, Shift what came before. A click on a block in the Parts lane splits the part there.'},
 {id:'brush',name:'Brush',icon:Brush,hint:'Drag to paint a note whose pitch follows your hand. Ctrl paints between the notes of the scale.'},
 {id:'stamp',name:'Stamp',icon:Stamp,hint:'Click to stamp the chord, drag right for its length. Wheel: chord. Shift + wheel: inversion. Ctrl + wheel: family.'}];
const SIDE=[
 {id:'ramp',name:'Ramp',icon:TrendingUp,pop:true,tip:'a ready-made slide or bend on the selected notes'},
 {id:'lfo',name:'LFO',icon:AudioWaveform,tip:'vibrato on the selected notes, or off again'},
 {id:'strum',name:'Strum',icon:ArrowUpNarrowWide,pop:true,tip:'spread the notes of a chord like a strum'},
 {id:'join',name:'Join',icon:Merge,tip:'the selected notes become one that glides between their pitches'},
 {id:'chop',name:'Chop',icon:Columns3,pop:true,tip:'cut the selected notes into repeated pieces'},
 {id:'detune',name:'Detune',icon:Layers,pop:true,tip:'several voices a few cents apart'},
 {id:'arp',name:'Arp',icon:ChartNoAxesColumnIncreasing,pop:true,tip:'play the selected chords one note at a time'},
 {id:'quantize',name:'Quantize',icon:Grid3x3,pop:true,tip:'move note starts onto the grid, straight or with swing (every note when none is selected)'},
 {id:'vary',name:'Vary',icon:Dices,pop:true,tip:'small differences in loudness and timing from note to note, as hands make them'}];
// The bends one click gives a selected note. Each is a ready-made line the note can then be dragged from.
// What stands under the selected note after its five bends: its notes as MIDI, and the rest of what can be done with it.
const QUICK_MORE=[{id:'more',name:'More: LFO, copy and paste the pitch line, simplify, duplicate',d:'M7,10v0M13,10v0M19,10v0',dots:true}];
const QUICK=[{id:'in',name:'Slide in: glide into the note from the one before',d:'M3,15 C10,15 10,6 16,6 L23,6'},{id:'bend',name:'Bend: up, hold, and back',d:'M3,15 C7,15 7,6 11,6 L15,6 C19,6 19,15 23,15'},{id:'out',name:'Slide out: glide to the next note',d:'M3,14 L10,14 C16,14 16,5 23,5'},{id:'vib',name:'Vibrato, on or off (drag the rail above the note for its depth)',d:'M3,10 Q5.5,3 8,10 T13,10 T18,10 T23,10'},{id:'flat',name:'Straight: no bend, no vibrato',d:'M4,10 H22'}];
const LANES=[{id:'velocity',label:'Velocity'},{id:'pressure',label:'Pressure'},{id:'slide',label:'Slide'},{id:'pan',label:'Pan'}];
// What the hands do, as the help panel lists it. `k` holds the key of every action that has one (they can be changed).
const gesturesFor=(k)=>[
 {id:'notes',label:'Notes',rows:[['Click','place a note; keep dragging for its length'],['Right-click a note','delete it'],[`Right-drag, or hold ${k.erase} and drag`,'erase every note the pointer crosses'],['Drag a note','move it (Shift: take a copy along)'],['Drag the end of a note','its length; with several notes selected, all of them'],[`Listen tool (${k.listen})`,'press in the roll: hear what sounds there, and which chord it is'],['Shift + ↑ ↓','a semitone up or down (Ctrl: an octave)'],['← →','one grid step (Shift: a beat, Ctrl: a quarter step)'],['Ctrl + Z, Ctrl + Y','undo, redo'],['Space, Shift + Space','play or pause, stop'],['Esc','stop every note']]},
 {id:'bends',label:'Bends',rows:[['Select a note','five buttons under it: slide in, bend, slide out, vibrato, straight'],[`Bend tool (${k.point}): drag a note`,'bend it where it was pressed; it is heard while it is pulled'],['Drag an end or a point up or down','bend the note there'],['The arrow after a selected note','drag it: the note goes on to another pitch (one note, no new attack)'],['A note that glides into the next','plays on as that note (legato)'],['Double-click a note','add a pitch point (Ctrl: where the pointer is)'],['Alt + drag a stretch, or middle-click it','curve it'],['Alt + click a point','curve handles on or off; drag a handle to shape the curve'],['Shift, Ctrl, Alt while dragging','whole semitones, between the notes, off the grid'],['Double-click or right-click a point','remove it'],['Ctrl + right-drag','select points; drag one to move them all, Delete removes them'],[`${k.ramp}, Ctrl + ${k.ramp}`,'a ready-made slide; its choices'],[`${k.join}`,'join the selected notes into one that glides']]},
 {id:'vibrato',label:'Vibrato',rows:[[`${k.lfo}, or drag the rail above a selected note`,'an LFO (vibrato) on the note'],['Drag the LFO line up or down','its depth'],['The two dots at its ends','how deep it is at the start and at the end: pull one down for a vibrato that grows or dies away'],['Double-click the LFO line','one more depth point'],['The strip above it','its speed over time: double-click for a point, drag it up for faster'],['Drag the number above the strip','how many swings'],['Click the name of the wave','the next shape; "Drawn" is one you draw yourself'],['The bars at its sides','where it begins and ends']]},
 {id:'select',label:'Select',rows:[['Ctrl + drag','box select'],['Shift + click','add a note to the selection'],['Ctrl + A, Ctrl + D','select all, none'],['Ctrl + C X V','copy, cut, paste'],['Ctrl + B, Ctrl + Shift + B','duplicate after, before'],['Drag selected notes out of the window','onto a track of your DAW, as MIDI'],['Drag in the ruler','a stretch that repeats while you work (right-click the ruler: none)'],['Click the ruler','where Play starts'],['Press a dimmed note','edit the part it belongs to']]},
 {id:'view',label:'View',rows:[['Wheel','up and down (Shift: sideways)'],['Ctrl + wheel, Alt + wheel','zoom time, zoom pitch'],['Middle-drag','pan'],[`${k.fit}, ${k.follow}`,'fit the notes, follow the playhead'],['Shift + P','show or hide pitch points'],[`${k.draw} ${k.listen} ${k.point} ${k.select} ${k.cut} ${k.brush} ${k.stamp}`,'pencil, listen, bend, select, cut, brush, stamp'],[`${k.ramp} ${k.lfo} ${k.strum} ${k.join} ${k.chop} ${k.detune} ${k.arp} ${k.quantize} ${k.vary}`,'ramp, LFO, strum, join, chop, detune, arp, quantize, vary']]},
 {id:'more',label:'Chords and parts',rows:[['Press a chord in the chord panel','hear it'],['Drag a chord into the roll','its notes, where you drop it'],['Drag a chord onto the chord line','in the place of the chord that stands there'],['Select a note or two','the chord panel shows every chord that holds them'],['Drag a block in the Parts lane','move the part in time (Shift: a copy; Ctrl: the same part once more)'],['Drag the right edge of a block','repeat the part up to there'],[`Cut tool (${k.cut}) on a block`,'split the part at that bar'],['Drag a part out of the window','that part onto a track of your DAW (Shift: every part)'],['Signature list','the signature from the bar of the start marker on; in bar 1, of the whole clip']]}];
function App(){
 const [doc,setDocRaw]=useState(()=>native?emptyDoc():demoDoc());
 const [sel,setSel]=useState([]);            // ids of the selected notes
 const [point,setPoint]=useState(null);      // {id,index} of the selected point of a pitch line
 const [tool,setTool]=useState('draw');
 const [zoom,setZoom]=useState({x:72,y:16}); // pixels per beat, per semitone
 const [lane,setLane]=useState('velocity');const [laneH,setLaneH]=useState(72);
 const [live,setLive]=useState({beat:-1,playing:false,host:false,internal:false,paused:false,bpm:120,message:'',sounding:0});
 const [start,setStart]=useState(0);         // where Play starts: the start marker in the ruler
 const [settings,setSettingsRaw]=useState(()=>native?defaultSettings():readSettings((()=>{try{return localStorage.getItem('auto-compose-settings');}catch(e){return null;}})()));
 const [waveFor,setWaveFor]=useState(null);  // the note whose drawn LFO wave is being edited
 const [arrangeWanted,setArrangeWanted]=useState(null);const [outs,setOuts]=useState([]);const [,setKinds]=useState(0);
 const settingsRef=useRef(settings);settingsRef.current=settings;ui.k=settings.scale;const keyNow=keysOf(settings);const K=Object.fromEntries(Object.entries(keyNow).map(([a,key])=>[a,key.toUpperCase()]));
 const [panel,setPanel]=useState(null);      // 'output' | 'keys' | null
 const [chords,setChords]=useState(false);
 const [heard,setHeard]=useState(null);      // what the Listen tool is on: {beat, y, name}
 const [pts,setPts]=useState([]);            // pitch points selected together (Ctrl + right-drag): [{id, index}]
 const [loopR,setLoopR]=useState([0,0]);     // the stretch the clip's own transport repeats (none: [0, 0])
 const quietMotion=useRef(true);// the next change of the notes arrives without motion (a clip handed over by the plugin)
 const [chordLen,setChordLen]=useState(0);   // how long a dropped chord lasts (0: a bar)
 const [scanning,setScanning]=useState(0);   // VST3 files the plugin is still reading for its list of instruments
 const [follow,setFollow]=useState(true);
 const [menu,setMenu]=useState(null);const [marquee,setMarquee]=useState(null);
 const [st,setSt]=useState({family:'key',type:'triad',inv:0});const [hover,setHover]=useState(null);
 const [opts,setOpts]=useState({ramp:'fromPrev',strum:{dir:'up',step:.125},chop:.5,detune:{voices:3,cents:15},arp:{pattern:'up',rate:.5},quantize:{swing:.5},vary:{vel:.06,time:.015}});
 const [pop,setPop]=useState(null);          // the side tool whose choices are open
 const [tip,setTip]=useState(null);          // {x,y,text} beside the pointer while a handle is dragged
 const [notice,setNotice]=useState('');      // one line of feedback where the tool's hint stands
 const [showPoints,setShowPoints]=useState(true);
 const [winH,setWinH]=useState(()=>window.innerHeight/ui.k);
 const [partWanted,setPart]=useState(1);       // the part that is edited
 const [rack,setRack]=useState(()=>native?[]:PREVIEW_RACK);const [plugins,setPlugins]=useState(()=>native?null:PREVIEW_PLUGINS);const [volume,setVolumeRaw]=useState(0);
 const [rackOpen,setRackOpen]=useState(()=>window.innerWidth>=1000);const [floating,setFloating]=useState(true);const [place,setPlace]=useState(null);const [view,setView]=useState(()=>window.innerHeight>=700?'wheel':'list');const [dockTab,setDockTab]=useState('rack');
 const [carry,setCarry]=useState(null);      // a chord being dragged out of the chord panel: {name, x, y, over, beat, pitches}
 const [winW,setWinW]=useState(()=>window.innerWidth/ui.k);
 const meters=useRef({fns:new Set()});const rackKey=useRef('');
 const docRef=useRef(doc);docRef.current=doc;
 const history=useRef({past:[],future:[]});const dragStart=useRef(null);
 const scroller=useRef(null),laneInner=useRef(null),playhead=useRef(null),lanePlayhead=useRef(null),drag=useRef(null),lastSent=useRef(''),sendTimer=useRef(0),clipboard=useRef([]),pitchClip=useRef(null),lastLen=useRef(1),stampLen=useRef(4),previewClock=useRef(null),zoomAnchor=useRef(null),eraseKey=useRef(false),skipMenu=useRef(false),lastLfo=useRef({r:4,shape:0,d:30}),lastRun=useRef(null),altPoint=useRef(null),turn=useRef(0),noticeTimer=useRef(0),listenKey=useRef(''),rulerDrag=useRef(null),varySeed=useRef(1),aud=useRef({on:false,p:-1,v:0}),clock=useRef({beat:0}),chordsSeen=useRef('');
 const bpm=live.bpm||doc.tempo||120;
 const say=useCallback((text)=>{setNotice(text);clearTimeout(noticeTimer.current);noticeTimer.current=setTimeout(()=>setNotice(''),2600);},[]);
 // The window as the page sees it: at a larger size of the page there is room for less.
 useEffect(()=>{const on=()=>{setWinH(window.innerHeight/ui.k);setWinW(window.innerWidth/ui.k);};on();window.addEventListener('resize',on);return()=>window.removeEventListener('resize',on);},[settings.scale]);
 // ---- settings of the page: kept by the plugin in a file of the user's (by the preview in the browser)
 const keepSettings=useCallback((change)=>{const next={...settingsRef.current,...change};settingsRef.current=next;setSettingsRaw(next);const json=writeSettings(next);if(native)post({type:'settings',json});else try{localStorage.setItem('auto-compose-settings',json);}catch(e){}},[]);
 // The user's own chords join the kinds of chord the page knows; the clip's own are added to them.
 {const sig=JSON.stringify(settings.chords)+'|'+JSON.stringify(doc.kinds||[]);if(sig!==chordsSeen.current){chordsSeen.current=sig;setCustomChords(settings.chords);addCustomChords(doc.kinds);}}
 const setChordKinds=(list)=>{keepSettings({chords:list});setKinds(v=>v+1);};
 const partId=doc.parts.some(q=>q.id===partWanted)?partWanted:doc.parts[0].id;const partNow=partById(doc,partId);
 // ---- the document: live changes while dragging, one history step per gesture
 const send=useCallback((d)=>{const json=JSON.stringify(d);if(json===lastSent.current)return;lastSent.current=json;post({type:'clip',json});},[]);
 const setDoc=useCallback((next,{commit=true}={})=>{const prev=docRef.current;const made=typeof next==='function'?next(prev):next;if(made===prev)return;const value=fitRange(made);// the bend range follows the bends
  if(commit){history.current.past.push(JSON.stringify(dragStart.current||prev));if(history.current.past.length>200)history.current.past.shift();history.current.future=[];dragStart.current=null;}
  else if(!dragStart.current)dragStart.current=prev;
  docRef.current=value;setDocRaw(value);
  clearTimeout(sendTimer.current);if(commit)send(value);else sendTimer.current=setTimeout(()=>send(docRef.current),70);},[send]);
 // A gesture that is given up: the clip is as it was before it began.
 const cancelGesture=()=>{const was=dragStart.current;if(!was)return;dragStart.current=null;clearTimeout(sendTimer.current);docRef.current=was;setDocRaw(was);send(was);};
 // The end of a gesture: points that say nothing are dropped, and the gesture becomes one undo step.
 const endGesture=useCallback(()=>{if(!dragStart.current)return;const d=docRef.current;const notes=d.notes.map(tidy);const value=fitRange(notes.every((n,i)=>n===d.notes[i])?d:{...d,notes});docRef.current=value;setDocRaw(value);
  history.current.past.push(JSON.stringify(dragStart.current));history.current.future=[];dragStart.current=null;clearTimeout(sendTimer.current);send(value);},[send]);
 const undo=useCallback(()=>{const h=history.current;if(!h.past.length)return;h.future.push(JSON.stringify(docRef.current));const d=JSON.parse(h.past.pop());docRef.current=d;setDocRaw(d);send(d);setPoint(null);},[send]);
 const redo=useCallback(()=>{const h=history.current;if(!h.future.length)return;h.past.push(JSON.stringify(docRef.current));const d=JSON.parse(h.future.pop());docRef.current=d;setDocRaw(d);send(d);setPoint(null);},[send]);
 // ---- the plugin
 useEffect(()=>{if(!native)return;const token=window.__JUCE__.backend.addEventListener('state',v=>{if(!v)return;
   if(typeof v.settings==='string'){const s=readSettings(v.settings);settingsRef.current=s;setSettingsRaw(s);}
   if(Array.isArray(v.outs))setOuts(o=>o.length===v.outs.length&&o.every((x,i)=>x===v.outs[i])?o:v.outs);
   if(typeof v.start==='number')setStart(x=>Math.abs(x-v.start)<1e-6?x:v.start);
   if(Array.isArray(v.loop))setLoopR(r=>r[0]===v.loop[0]&&r[1]===v.loop[1]?r:[+v.loop[0]||0,+v.loop[1]||0]);
   if(typeof v.scanning==='number')setScanning(v.scanning);
   // The rack: its layers and settings are state of the page; its levels change with the audio and go straight to the rack's own meters.
   if(Array.isArray(v.rack)){const key=JSON.stringify(v.rack.map(({peakL,peakR,load,...rest})=>rest));if(key!==rackKey.current){rackKey.current=key;setRack(v.rack);}meters.current.fns.forEach(f=>f(v));}
   if(Array.isArray(v.plugins))setPlugins(v.plugins);
   if(typeof v.volume==='number')setVolumeRaw(x=>Math.abs(x-v.volume)<.05?x:v.volume);
   if(typeof v.clip==='string'){try{const d=normalise(JSON.parse(v.clip));docRef.current=d;quietMotion.current=true;setDocRaw(d);lastSent.current=JSON.stringify(d);history.current={past:[],future:[]};setSel([]);setPoint(null);}catch(e){}}
   setLive(l=>l.beat===v.beat&&l.playing===v.playing&&l.host===v.host&&l.internal===v.internal&&l.paused===!!v.paused&&l.bpm===v.bpm&&l.message===v.message?l:{beat:v.beat,playing:!!v.playing,host:!!v.host,internal:!!v.internal,paused:!!v.paused,bpm:v.bpm||120,message:v.message||'',sounding:v.sounding||0});});
  post({type:'ready'});return()=>window.__JUCE__.backend.removeEventListener(token);},[]);
 // Without the plugin (design preview) the page keeps its own clock so Play moves the playhead.
 const [jump,setJump]=useState(0);const loopRef=useRef(loopR);loopRef.current=loopR;
 useEffect(()=>{if(native)return;if(!live.internal){setLive(l=>({...l,beat:-1,playing:false,paused:false}));return;}
  const shown=(b)=>{const d=docRef.current;return d.loop?b%d.length:b;};if(live.paused){setLive(l=>({...l,playing:false,beat:shown(clock.current.beat)}));return;}
  const t0=performance.now(),b0=clock.current.beat;const id=setInterval(()=>{const d=docRef.current;let b=b0+(performance.now()-t0)/1000*(d.tempo||120)/60;const lp=loopRef.current;if(lp[1]>lp[0]&&b0<lp[1]&&b>=lp[1])b=lp[0]+(b-lp[1])%(lp[1]-lp[0]);clock.current.beat=b;setLive(l=>({...l,playing:true,beat:shown(b)}));},33);return()=>clearInterval(id);},[live.internal,live.paused,jump]);
 // The clip's own transport. Play starts at the start marker (or at `from`), goes on from where it was paused; Pause holds it; Stop ends it.
 const play=(on,from)=>{if(on){const resuming=live.internal&&live.paused;if(!resuming||from!==undefined){clock.current.beat=from!==undefined?from:start;setJump(j=>j+1);}post({type:'play',value:true,...(from!==undefined?{from}:{})});setLive(l=>({...l,internal:true,paused:false}));}
  else{post({type:'play',value:false});setLive(l=>({...l,internal:false,paused:false}));}};
 const pause=()=>{post({type:'pause'});setLive(l=>l.internal?{...l,paused:true}:l);};
 const playPause=()=>{if(live.internal&&!live.paused)pause();else play(true);};
 const seek=(beat)=>{const b=Math.max(0,beat);setStart(b);clock.current.beat=b;setJump(j=>j+1);post({type:'seek',beat:b});};
 // A bend that is pulled is heard while it is pulled: the note, at the pitch the handle is at.
 const audition=(p,v)=>{if(!settingsRef.current.hearBends||live.playing)return;const a=aud.current;if(a.on&&a.p===p&&Math.abs(a.v-v)<.02)return;a.on=true;a.p=p;a.v=v;post({type:'audition',pitch:p,offset:Math.round(v*100)/100});};
 const auditionOff=()=>{if(aud.current.on){aud.current.on=false;post({type:'audition',off:true});}};
 // The Listen tool: what sounds at a place in the roll, held for as long as the button is. On a note: that note alone.
 const listenNow=(beat,y,only)=>{const d=docRef.current;const on=soundingParts(d);const list=(only?[only]:d.notes.filter(n=>on.has(partOf(d,n))&&beat>=n.s-1e-9&&beat<n.s+n.l)).slice(0,8);
  const notes=list.map(n=>[n.p,r2(offsetAt(n,clamp(beat-n.s,0,n.l),bpm))]);const key=JSON.stringify(notes);
  if(key!==listenKey.current){listenKey.current=key;post(notes.length?{type:'listen',notes}:{type:'listen',off:true});}
  const pitches=[...new Set(notes.map(([p,o])=>Math.round(p+o)))].sort((a,b)=>a-b);const found=pitches.length>1?identify(pitches):null;
  setHeard({beat,y,name:found?chordName(found):pitches.map(pitchName).join(' ')});};
 const listenOff=()=>{if(listenKey.current&&listenKey.current!=='[]')post({type:'listen',off:true});listenKey.current='';setHeard(null);};
 const setLoop=(from,to)=>{setLoopR([from,to]);post({type:'loop',from,to});};
 // MIDI into the host: notes, a part or everything are dragged out of the window. Past its edge the plugin takes over
 // and hands the host a MIDI file that is being dragged: one track, one channel, the notes as they stand here.
 const outside=(e)=>e.clientX<-8||e.clientY<-8||e.clientX>window.innerWidth+8||e.clientY>window.innerHeight+8;
 const dragOut=(pick,what)=>{post({type:'dragMidi',...pick});say(`Drop ${what} on a track of your DAW.`);};
 const sendRack=(a)=>{if(native)post({type:'rack',...a});else setRack(r=>previewRack(r,a));};
 const askPlugins=(rescan)=>{if(!native)return;if(rescan)setPlugins(null);post({type:'plugins',rescan:!!rescan});};
 const setVolume=(v)=>{setVolumeRaw(v);post({type:'volume',value:v});};
 // ---- geometry
 // The chords the roll holds: its notes that start together. Nothing else is kept of them.
 const rollChords=useMemo(()=>chordsInRoll(doc,partId),[doc.notes,doc.parts,partId]);
 const bar=barOf(doc),unit=unitOf(doc);const sigNow=segAt(doc,start).sig;// the signature where the start marker stands
 const g=gridOf(doc,zoom.x);const totalBeats=doc.length+bar;const W=totalBeats*zoom.x,H=ROWS*zoom.y;const laneHeight=winH<560?Math.min(laneH,44):laneH;
 // Over the roll: the parts as blocks in time (shown when there is more than one, or when asked for), then the chords of the progression.
 const arrange=arrangeWanted===null?(settings.arrange!==undefined?settings.arrange:doc.parts.length>1||doc.parts.some(q=>q.rep>0)):arrangeWanted;
 const arrH=arrange?doc.parts.length*ARR_H+3:0;const trackH=rollChords.length?TRACK_H:0;const headH=arrH+trackH;
 useEffect(()=>{stampLen.current=bar;},[bar]);
 const xOf=(b)=>b*zoom.x,yOf=(p)=>(TOP-p)*zoom.y,yMid=(p)=>(TOP-p)*zoom.y+zoom.y/2;
 const at=(e)=>{const r=e.currentTarget.getBoundingClientRect();const x=local(e.clientX-r.left),y=local(e.clientY-r.top);return {x,y,beat:x/zoom.x,pitch:TOP-Math.floor(y/zoom.y),exact:TOP-y/zoom.y+.5};};
 useEffect(()=>{const p=playhead.current,q=lanePlayhead.current;const on=live.beat>=0;for(const el of [p,q])if(el){el.style.opacity=on?1:0;if(on)el.style.transform=`translateX(${xOf(live.beat)}px)`;}
  const s=scroller.current;if(on&&follow&&s&&!drag.current){const x=xOf(live.beat),view=s.clientWidth-KEYS_W;if(x<s.scrollLeft||x>s.scrollLeft+view*.92)s.scrollLeft=Math.max(0,x-view*.1);}});
 useEffect(()=>{const s=scroller.current;if(s)s.scrollTop=Math.max(0,yOf(76)-s.clientHeight/2);},[]);// eslint-disable-line
 // After a zoom the place under the pointer stays under the pointer.
 useEffect(()=>{const a=zoomAnchor.current,s=scroller.current;if(!a||!s)return;zoomAnchor.current=null;s.scrollLeft=Math.max(0,a.beat*zoom.x-a.px);s.scrollTop=Math.max(0,(TOP-a.pitch)*zoom.y-a.py);},[zoom]);
 const onScroll=()=>{if(laneInner.current)laneInner.current.style.transform=`translateX(${-scroller.current.scrollLeft}px)`;};
 // ---- helpers on notes
 const byId=useMemo(()=>Object.fromEntries(doc.notes.map(n=>[n.id,n])),[doc.notes]);
 // The notes of the part that is edited; a new note belongs to it.
 const mine=useMemo(()=>doc.notes.filter(n=>partOf(doc,n)===partId),[doc.notes,doc.parts,partId]);
 const own=(n)=>partId===doc.parts[0].id?n:{...n,pt:partId};
 const tag=(d,ids,pid=partId)=>pid===d.parts[0].id?d:{...d,notes:d.notes.map(n=>ids.includes(n.id)?{...n,pt:pid}:n)};
 // Chord notes stay in the part the progression was first written into.
 const selected=sel.map(id=>byId[id]).filter(Boolean);
 const patch=(ids,fn,opts)=>setDoc(d=>({...d,notes:d.notes.map(n=>ids.includes(n.id)?fn(n):n)}),opts);
 const scaleLocked=doc.scale!=='chromatic';
 const lockPitch=(p)=>clamp(scaleLocked?toScale(doc,p):Math.round(p),BOTTOM,TOP);
 // Where a pulled handle lands: on a note of the scale, unless Ctrl is held or snapping is off.
 const snapOffset=(n,v,free)=>{if(free||!doc.bendSnap)return r2(v);const target=scaleLocked?toScale(doc,n.p+v):Math.round(n.p+v);return target-n.p;};
 // A bend never leaves the range the instrument is told: what is drawn is what will sound.
 // With the range on Auto a bend can go as far as 48 semitones and the range follows; a range chosen by hand is a limit.
 const limit=doc.autoRange===false?doc.range:48;
 const reach=(v)=>{if(Math.abs(v)<=limit+1e-9)return v;say(`Bend range reached: ±${limit} semitones.${doc.autoRange===false?' Choose Auto under Output.':''}`);return clamp(v,-limit,limit);};
 const preview=(p)=>{if(previewClock.current===p)return;previewClock.current=p;post({type:'preview',pitch:p});setTimeout(()=>{if(previewClock.current===p)previewClock.current=null;},120);};
 const hear=(pitches)=>{if(pitches&&pitches.length)post({type:'preview',pitches:pitches.slice(0,6)});};
 const remove=(ids,o)=>{setDoc(d=>({...d,notes:d.notes.filter(n=>!ids.includes(n.id))}),o);setSel(s=>s.filter(id=>!ids.includes(id)));setPoint(null);};
 const removePoint=(id,index)=>{patch([id],x=>tidy({...x,bend:x.bend.filter((_,i)=>i!==index)}));setPoint(null);};
 const dropHandle=(id,index,side)=>patch([id],x=>tidy({...x,bend:x.bend.map((q,i)=>{if(i!==index)return q;const {[side]:gone,...rest}=q;return rest;})}));
 const dropEnv=(id,index)=>patch([id],x=>{const env=x.vib.env||[];return {...x,vib:{...x.vib,env:env.length<=2?[]:index===0||index===env.length-1?env:env.filter((_,i)=>i!==index)}};});
 // A new point on the ribbon, where the ribbon is (or at `v`): it changes nothing until it is pulled.
 const breakAt=(n,t,v,o)=>{const r=addPoint(n,t,v);patch([n.id],()=>r.note,o);setSel([n.id]);setPoint({id:n.id,index:r.index});return r.index;};
 // The stretch between two points becomes a straight line again.
 // Alt + double-click. Its first click, being an Alt + click, put a point there: that is taken back first.
 const straighten=(hit,t)=>{const ap=altPoint.current;let n=hit;if(ap&&ap.id===hit.id&&ap.after===docRef.current){history.current.past.pop();docRef.current=ap.before;n=ap.before.notes.find(x=>x.id===hit.id)||hit;}altPoint.current=null;setPoint(null);
  const i=n.bend.findIndex(q=>q.t>=t-1e-9);const bend=i<0?n.bend:n.bend.map((q,k)=>{if(k===i){const {i:gone,...rest}=q;return {...rest,b:0,sm:false};}if(k===i-1){const {o:gone,...rest}=q;return rest;}return q;});
  const base=docRef.current;const next={...base,notes:base.notes.map(x=>x.id===n.id?tidy({...n,bend}):x)};if(JSON.stringify(next)===JSON.stringify(base)){setDocRaw(base);send(base);return;}setDoc(next);};
 const copyOf=(ids)=>docRef.current.notes.filter(n=>ids.includes(n.id)).map(n=>JSON.parse(JSON.stringify(n)));
 const duplicate=(dir)=>{const d=docRef.current;const src=copyOf(sel);if(!src.length)return;const start=Math.min(...src.map(n=>n.s)),end=Math.max(...src.map(n=>n.s+n.l));let id=nextId(d);const made=src.map(n=>({...n,id:id++,s:Math.max(0,n.s+dir*(end-start))}));setDoc(x=>({...x,notes:[...x.notes,...made]}));setSel(made.map(n=>n.id));};
 const simplifySel=()=>{if(sel.length)patch(sel,n=>tidy({...n,bend:simplify(n.bend).map(q=>({t:q.t,v:q.v,b:0,sm:q.sm}))}));setPoint(null);};
 const transpose=(semis)=>{const d=docRef.current;const ids=sel.length?sel:mine.map(n=>n.id);if(!ids.length)return;const dir=Math.sign(semis);
  patch(ids,n=>({...n,p:clamp(Math.abs(semis)===1&&scaleLocked?stepInScale(d,n.p,dir):n.p+semis,BOTTOM,TOP)}));const first=d.notes.find(n=>ids.includes(n.id));if(first&&sel.length)preview(clamp(first.p+semis,BOTTOM,TOP));};
 // ---- the note tools: a click applies one with what it did last; a choice applies it with that choice
 const run=(id,opt,over)=>{let d=docRef.current,ids=(over||sel).filter(i=>byId[i]);const next={...opts};
  // A second choice straight after the first replaces it (one undo step, not a tool applied twice).
  if(opt!==undefined&&lastRun.current&&lastRun.current.id===id&&lastRun.current.after===d){d=lastRun.current.before;ids=lastRun.current.ids;history.current.past.pop();docRef.current=d;}
  const before=d;let out=null,picked=null;
  if(id==='quantize'){next.quantize=opt||opts.quantize;out=quantize(d,ids.length?ids:mine.map(n=>n.id),g,next.quantize.swing);}
  else if(!ids.length){say('Select notes first.');return;}
  else if(id==='ramp'){next.ramp=opt||opts.ramp;out=ramp(d,ids,next.ramp);}
  else if(id==='lfo'){const on=ids.every(i=>hasLfo(d.notes.find(n=>n.id===i)));out={...d,notes:d.notes.map(n=>ids.includes(n.id)?{...n,vib:on?null:newLfo(lastLfo.current.d||30,lastLfo.current)}:n)};}
  else if(id==='strum'){next.strum=opt||opts.strum;out=strum(d,ids,next.strum);}
  else if(id==='join'){const r=join(d,ids);if(!r){say('Select two or more notes to join.');return;}out=r.doc;picked=r.ids;}
  else if(id==='chop'){next.chop=opt||opts.chop;const r=chop(d,ids,next.chop);out=r.doc;picked=r.ids;}
  else if(id==='detune'){next.detune=opt||opts.detune;const r=detune(d,ids,next.detune);out=r.doc;picked=r.ids;}
  else if(id==='vary'){next.vary=opt||opts.vary;if(!next.vary.vel&&!next.vary.time){say('Choose how much the velocity or the timing may differ.');setOpts(next);return;}out=vary(d,ids,{...next.vary,seed:varySeed.current++});}
  else if(id==='arp'){next.arp=opt||opts.arp;const r=arpeggiate(d,ids,next.arp);if(!r)return;out=r.doc;picked=r.ids;}
  if(!out)return;setDoc(out);if(picked)setSel(picked);setPoint(null);if(opt!==undefined)setOpts(next);lastRun.current={id,before,ids,after:docRef.current};};
 const quick=(id)=>{if(id==='flat'){patch(sel,n=>n.bend.length||n.vib?{...n,bend:[],vib:null}:n);setPoint(null);}else if(id==='vib')run('lfo');else run('ramp',{in:'fromPrev',bend:'bend',out:'toNext'}[id]);};
 const canRun=(id)=>id==='quantize'?mine.length>0:id==='join'?selected.length>1:selected.length>0;
 // ---- pointer work on the roll
 const noteAt=(beat,pitch)=>{for(let i=mine.length-1;i>=0;i--){const n=mine[i];if(beat>=n.s&&beat<=n.s+n.l&&Math.abs(n.p+valueAt(n.bend,beat-n.s)-pitch)<=.6)return n;}return null;};
 const cutNote=(n,m,e,done)=>{const t=clamp(snapTo(g,m.beat-n.s,e.altKey),0,n.l);const r=split(docRef.current,n.id,t);if(!r)return;const right=r.ids[0];let next=r.doc;
  if(e.ctrlKey||e.metaKey)next={...next,notes:next.notes.filter(x=>x.id!==right)};else if(e.shiftKey)next={...next,notes:next.notes.filter(x=>x.id!==n.id)};
  setDoc(next,{commit:false});done.add(n.id);done.add(right);setSel(e.ctrlKey||e.metaKey?[n.id]:[right]);setPoint(null);};
 // Where the speed strip of a note's LFO lies (its top), and the speed a height in it stands for (a quarter to four times).
 const stripTop=(n)=>{const [a,b]=lfoRun(n);const depth=n.vib.d/100;let top=1e9;for(let i=0;i<=16;i++){const t=a+(b-a)*i/16;top=Math.min(top,yMid(n.p+valueAt(n.bend,t)+Math.abs(depth*lfoGrown(n.vib,t-a))));}return top-44;};
 // The speed strip is 28 px high: its middle is the speed as set, its top sixteen times faster, its bottom sixteen times slower.
 const speedOfY=(n,y)=>{const e=Math.round(clamp((stripTop(n)+14-y)/12,-1,1)*48)/12;return Math.round(Math.pow(2,e)*10000)/10000;};// in twelfths of a doubling, so the ends are a sixteenth and sixteen
 const dropSpeed=(id,index)=>patch([id],x=>{const spd=(x.vib.spd||[]).filter((_,i)=>i!==index);const {spd:gone,...rest}=x.vib;return {...x,vib:spd.length?{...rest,spd}:rest};});
 // A stretch of a pitch line, curved or straight again (a middle-click on it).
 const curveAt=(n,t)=>{const i=n.bend.findIndex(q=>q.t>=t-1e-9);if(i<0)return;patch([n.id],x=>({...x,bend:x.bend.map((q,k)=>k===i?{...q,sm:!q.sm,b:0}:q)}));};
 const lfoDown=(e,m,n,role,index,twice)=>{setSel([n.id]);setPoint(null);
  if(role==='lfo-shape'){const shape=((n.vib.shape||0)+1)%LFO_SHAPES.length;const wave=shape===4?(n.vib.wave&&n.vib.wave.length?n.vib.wave:lastLfo.current.wave||defaultWave()):undefined;
   patch([n.id],x=>({...x,vib:{...x.vib,shape,...(wave?{wave}:{})}}));lastLfo.current={...lastLfo.current,shape,...(wave?{wave}:{})};setWaveFor(shape===4?n.id:null);drag.current={kind:'none'};return;}
  if(role==='lfo-wave'){setWaveFor(w=>w===n.id?null:n.id);drag.current={kind:'none'};return;}
  if(role==='lfo-depth'){// one of the two ends of its depth: pulled, the depth becomes a line between them
   const [a,b]=lfoRun(n);const env=[{t:0,v:r2(lfoGrown(n.vib,0))},{t:b-a,v:r2(lfoGrown(n.vib,b-a))}];patch([n.id],y=>({...y,vib:{...y.vib,fade:0,env}}),{commit:false});drag.current={kind:'env',id:n.id,index:index?1:0};return;}
  if(role==='lfo-spd'){if(twice){dropSpeed(n.id,index);drag.current={kind:'none'};return;}drag.current={kind:'spd',id:n.id,index};return;}
  if(role==='lfo-strip'){if(!twice){drag.current={kind:'none'};return;}lastPress.t=0;// a point on its speed, already in the hand
   const [a,b]=lfoRun(n);const x=clamp(snapTo(g,m.beat-n.s,e.altKey),a,b)-a;const ends=(n.vib.spd||[]).length?[]:[{t:0,v:1},{t:b-a,v:1}].filter(q=>Math.abs(q.t-x)>1e-6);const spd=[...(n.vib.spd||[]).filter(q=>Math.abs(q.t-x)>1e-6),...ends,{t:x,v:speedOfY(n,m.y)}].sort((p,q)=>p.t-q.t);
   patch([n.id],y=>({...y,vib:{...y.vib,spd}}),{commit:false});drag.current={kind:'spd',id:n.id,index:spd.findIndex(q=>q.t===x)};return;}
  if(role==='env'){if(twice){dropEnv(n.id,index);drag.current={kind:'none'};return;}drag.current={kind:'env',id:n.id,index};return;}
  if(role==='lfo-speed'){drag.current={kind:'speed',id:n.id,x:e.clientX,cycles:lfoCycles(n,bpm)};return;}
  if(role==='lfo-start'||role==='lfo-end'){drag.current={kind:'run',id:n.id,end:role==='lfo-end'};return;}
  if(twice&&hasLfo(n)){// a depth point where the line was pressed; the two ends of the run get theirs with it
   lastPress.t=0;const [a,b]=lfoRun(n);const x=clamp(m.beat-n.s,a,b)-a;const base=n.vib.env&&n.vib.env.length?n.vib.env:[{t:0,v:lfoGrown(n.vib,0)},{t:b-a,v:lfoGrown(n.vib,b-a)}];
   if(x<=1e-6||x>=b-a-1e-6){drag.current={kind:'none'};return;}
   const env=[...base.filter(q=>Math.abs(q.t-x)>1e-6),{t:x,v:r2(lfoGrown(n.vib,x))}].sort((p,q)=>p.t-q.t);patch([n.id],y=>({...y,vib:{...y.vib,fade:0,env}}),{commit:false});drag.current={kind:'env',id:n.id,index:env.findIndex(q=>q.t===x)};return;}
  drag.current={kind:'lfo',id:n.id,y:m.y,from:hasLfo(n)?n.vib.d/100:0};};
 const onDown=(e)=>{
  setMenu(null);if(pop)setPop(null);const m=at(e);const ds=e.target.dataset||{};const role=ds.role||null;const nid=ds.note!==undefined?+ds.note:null;const hit=nid!==null?byId[nid]:null;
  if(pts.length&&role!=='point')setPts([]);
  if(e.button===1){e.preventDefault();e.currentTarget.setPointerCapture(e.pointerId);const s=scroller.current;drag.current={kind:'pan',x:e.clientX,y:e.clientY,left:s.scrollLeft,top:s.scrollTop,hit:hit&&role==='body'?nid:null,t:hit?m.beat-hit.s:0};return;}
  if(e.button===2){// a right-click takes away what is under it at once (a point, a handle, a depth point, a note); a drag goes on erasing
   if(e.ctrlKey||e.metaKey){e.currentTarget.setPointerCapture(e.pointerId);drag.current={kind:'pmarquee',x:m.x,y:m.y};setMarquee({x:m.x,y:m.y,w:0,h:0});return;}// Ctrl + right-drag: a box round pitch points
   if(hit&&role==='point'){removePoint(nid,+ds.index);return;}
   if(hit&&role==='lfo-spd'){dropSpeed(nid,+ds.index);return;}
   if(hit&&role==='handle'){dropHandle(nid,+ds.index,ds.side);return;}
   if(hit&&role==='env'){dropEnv(nid,+ds.index);return;}
   if(role==='quick'||role==='ghost'||(role&&role.startsWith('lfo')))return;
   if(hit)remove([hit.id],{commit:false});else{setSel([]);setPoint(null);}
   e.currentTarget.setPointerCapture(e.pointerId);drag.current={kind:'erase'};return;}
  if(tool==='listen'&&e.button===0){e.currentTarget.setPointerCapture(e.pointerId);const one=role==='body'||role==='ghost'?byId[nid]:null;listenNow(m.beat,m.y,one||null);drag.current={kind:'listen',only:one?one.id:null};return;}
  // A dimmed note belongs to another part: a press makes that the part that is edited.
  if(role==='ghost'){if(e.button===0){setPart(+ds.part);setSel(byId[nid]&&!ds.again?[nid]:[]);setPoint(null);}drag.current={kind:'none'};return;}
  if(e.button!==0)return;const freeTime=e.altKey,ctrl=e.ctrlKey||e.metaKey;const twice=isDouble(e);
  e.currentTarget.setPointerCapture(e.pointerId);setHover(null);
  if(role==='quick'){if(ds.quick==='more'){openMenu(byId[sel[0]],e);drag.current={kind:'none'};return;}quick(ds.quick);drag.current={kind:'none'};return;}
  if(eraseKey.current){if(hit)remove([hit.id],{commit:false});drag.current={kind:'erase'};return;}
  if(hit&&role==='handle'){setSel([nid]);drag.current={kind:'handle',id:nid,index:+ds.index,side:ds.side,x:e.clientX,y:e.clientY};return;}
  if(hit&&role&&(role==='env'||role.startsWith('lfo'))){lfoDown(e,m,hit,role,+ds.index,twice);return;}
  if(hit&&role==='extend'){setSel([nid]);setPoint(null);preview(hit.p);drag.current={kind:'extend',id:nid,orig:hit,x:e.clientX,y:e.clientY};return;}// the arrow after a note: it goes on to another pitch
  if(hit&&role==='point'){const index=+ds.index;
   if(!twice&&!e.altKey&&pts.length>1&&pts.some(q=>q.id===nid&&q.index===index)){drag.current={kind:'nodes',exact:m.exact,orig:pts.filter(q=>byId[q.id]&&byId[q.id].bend[q.index]).map(q=>({...q,v:byId[q.id].bend[q.index].v}))};return;}if(twice){if(e.altKey)straighten(hit,m.beat-hit.s);else removePoint(nid,index);drag.current={kind:'none'};return;}
   setSel([nid]);setPoint({id:nid,index});
   if(e.altKey){// curve handles on or off; a drag straight on shapes the new pair
    const q=hit.bend[index];if(q.i||q.o){patch([nid],x=>tidy({...x,bend:x.bend.map((p,i)=>{if(i!==index)return p;const {i:a,o:b,...rest}=p;return rest;})}));drag.current={kind:'none'};return;}
    const before=q.t-(index>0?hit.bend[index-1].t:0),after=(index<hit.bend.length-1?hit.bend[index+1].t:hit.l)-q.t;
    patch([nid],x=>({...x,bend:x.bend.map((p,i)=>i===index?{...p,...(before>1e-9?{i:[-before/3,0]}:{}),...(after>1e-9?{o:[after/3,0]}:{})}:p)}),{commit:false});
    drag.current={kind:'handle',id:nid,index,side:after>1e-9?'o':'i',x:e.clientX,y:e.clientY,fresh:true};return;}
   drag.current={kind:'node',id:nid,index,role};return;}
  if(hit&&(role==='start'||role==='end')){// an end that is pulled gets a point of its own
   const bend=role==='start'?withStart(hit):withEnd(hit);const index=role==='start'?0:bend.length-1;
   if(bend!==hit.bend)patch([nid],x=>({...x,bend}),{commit:false});
   setSel(sel.includes(nid)&&!e.shiftKey?sel:[nid]);setPoint({id:nid,index});preview(hit.p);drag.current={kind:'node',id:nid,index,role,l:hit.l,beat:m.beat,orig:{...hit,bend},group:role==='end'&&sel.includes(nid)&&sel.length>1&&!e.shiftKey?Object.fromEntries(sel.filter(i=>i!==nid&&byId[i]).map(i=>[i,byId[i].l])):null};return;}
  if(tool==='cut'){const done=new Set();if(hit)cutNote(hit,m,e,done);drag.current={kind:'slice',done};return;}
  if(tool==='stamp'){const s=Math.max(0,floorTo(g,m.beat,freeTime));const r=stamp(docRef.current,m.pitch,s,stampLen.current,st);setDoc(tag(r.doc,r.ids),{commit:false});setSel(r.ids);setPoint(null);hear(stampChord(docRef.current,m.pitch,st).pitches);drag.current={kind:'stamp',ids:r.ids,s,x:m.x};return;}
  if(tool==='brush'){const s=Math.max(0,floorTo(g,m.beat,freeTime));const free=ctrl||!doc.bendSnap;const id=nextId(docRef.current);const p=lockPitch(m.pitch);
   setDoc(d=>({...d,notes:[...d.notes,own(blankNote({id,s,l:lastLen.current,p,v:.8}))]}),{commit:false});setSel([id]);setPoint(null);preview(p);
   drag.current={kind:'brush',id,samples:[[s,free?r2(m.exact):p]],x:m.x};return;}
  if(hit){
   if(twice){lastPress.t=0;// break the ribbon: a new point, already in the hand
    if(e.altKey){straighten(hit,m.beat-hit.s);drag.current={kind:'none'};return;}
    const t=clamp(snapTo(g,m.beat-hit.s,freeTime),0,hit.l);if(t<=1e-9||t>=hit.l-1e-9){drag.current={kind:'none'};return;}
    const index=breakAt(hit,t,ctrl?reach(r2(m.exact-hit.p)):undefined,{commit:false});drag.current={kind:'node',id:hit.id,index,role:'point'};return;}
   if(e.altKey){setSel([hit.id]);setPoint(null);drag.current={kind:'alt',id:hit.id,t:m.beat-hit.s,x:e.clientX,y:e.clientY,my:m.y};return;}
   if(tool==='point'){const t=clamp(snapTo(g,m.beat-hit.s,freeTime),0,hit.l);if(t<=1e-9||t>=hit.l-1e-9){setSel([hit.id]);drag.current={kind:'none'};return;}
    const index=breakAt(hit,t,undefined,{commit:false});drag.current={kind:'node',id:hit.id,index,role:'point'};return;}
   // select, then move; Shift on an unselected note adds it, Shift + drag takes a copy along
   const ids=e.shiftKey&&!sel.includes(hit.id)?[...sel,hit.id]:(sel.includes(hit.id)?sel:[hit.id]);setSel(ids);setPoint(null);preview(hit.p);
   const move={kind:'move',beat:m.beat,pitch:m.pitch,ids,copy:e.shiftKey&&sel.includes(hit.id),orig:Object.fromEntries(doc.notes.map(n=>[n.id,{s:n.s,l:n.l,p:n.p}]))};
   // A bent note pressed close to one of its pitch points: that point, and only that point, is in the hand (3.2.2).
   if(hit.bend.length&&!e.shiftKey&&ids.length===1&&tool!=='select'){let best=-1,far=14;hit.bend.forEach((q,i)=>{const dx=xOf(hit.s+q.t)-m.x,dy=yMid(hit.p+q.v)-m.y;const dist=Math.hypot(dx,dy);if(dist<far){far=dist;best=i;}});
    if(best>=0){const q=hit.bend[best];const role=q.t<=1e-9?'start':q.t>=hit.l-1e-9?'end':'point';setPoint({id:hit.id,index:best});drag.current={kind:'node',id:hit.id,index:best,role:role==='point'?'point':role,l:hit.l,beat:m.beat,orig:hit};return;}}
   drag.current=move;return;}
  if(ctrl||tool==='select'||tool==='point'){setPoint(null);if(!e.shiftKey)setSel([]);drag.current={kind:'marquee',x:m.x,y:m.y,keep:e.shiftKey?sel:[]};setMarquee({x:m.x,y:m.y,w:0,h:0});return;}
  // Pencil: a note is placed; dragging on sets its length.
  const s=Math.max(0,floorTo(g,m.beat,freeTime));const p=lockPitch(m.pitch);const id=nextId(doc);const l=lastLen.current;
  setDoc(d=>({...d,notes:[...d.notes,own(blankNote({id,s,l,p,v:.8}))]}),{commit:false});setSel([id]);setPoint(null);preview(p);lastPress.t=0;
  drag.current={kind:'new',id,s,x:m.x};
 };
 const onMove=(e)=>{
  const d=drag.current;
  if(!d){if(tool==='stamp'){const m=at(e);const beat=Math.max(0,floorTo(g,m.beat,e.altKey));if(!hover||hover.beat!==beat||hover.pitch!==m.pitch)setHover({beat,pitch:m.pitch});}return;}
  if(d.kind==='pan'){if(Math.hypot(e.clientX-d.x,e.clientY-d.y)>4)d.moved=true;const s=scroller.current;s.scrollLeft=d.left-local(e.clientX-d.x);s.scrollTop=d.top-local(e.clientY-d.y);return;}
  const m=at(e);const freeTime=e.altKey,freePitch=e.ctrlKey||e.metaKey;const far=(px)=>Math.hypot(e.clientX-d.x,e.clientY-d.y)>=px;
  if(Math.abs(e.clientX-lastPress.x)>4||Math.abs(e.clientY-lastPress.y)>4)lastPress.t=0;// a drag is not a click
  if(d.kind==='listen'){listenNow(m.beat,m.y,d.only?byId[d.only]:null);return;}
  const label=(n,v)=>setTip({x:m.x+14,y:m.y-12,text:`${pitchName(Math.round(n.p+v))} ${v>0?'+':''}${fmt(v)} st`});
  if(d.kind==='node'){const n=byId[d.id];if(!n||!n.bend[d.index])return;const cur=n.bend[d.index];
   let v=snapOffset(n,m.exact-n.p,freePitch);if(e.shiftKey)v=Math.round(v);v=clamp(reach(v),-n.p,127-n.p);label(n,v);audition(n.p,v);
   if(d.role==='start'){// up and down: the pitch the note starts on; sideways: where it starts (its end stays)
    const o=d.orig;const shift=clamp(snapTo(g,m.beat-d.beat,freeTime),-o.s,o.l-(g||1/16));if(!shift&&v===cur.v&&n.s===o.s)return;
    patch([d.id],x=>({...x,s:o.s+shift,l:o.l-shift,bend:[{...o.bend[0],v},...shiftLine(o.bend.slice(1),shift).filter(q=>q.t>1e-9)],press:shiftLine(o.press,shift),slide:shiftLine(o.slide,shift),pan:shiftLine(o.pan,shift),cc:shiftLine(o.cc||[],shift),...mapCcx(o,line=>shiftLine(line,shift)),vib:o.vib?{...o.vib,delay:Math.max(0,(o.vib.delay||0)-shift),end:o.vib.end>0?Math.max(0,o.vib.end-shift):0}:null}),{commit:false});return;}
   if(d.role==='end'){// sideways sets the length, up and down the pitch the note ends on
    const l=Math.max(g||1/16,snapTo(g,m.beat-n.s,freeTime));if(l===n.l&&v===cur.v)return;lastLen.current=l;
    patch([d.id],x=>{const inner=x.bend.slice(0,-1).filter(q=>q.t<l-1e-9);return {...x,l,bend:[...inner,{...x.bend[x.bend.length-1],t:l,v}]};},{commit:false});
    if(d.group)patch(Object.keys(d.group).map(Number),x=>{const nl=Math.max(g||1/16,d.group[x.id]+l-d.l);return nl===x.l?x:tidy({...x,l:nl,bend:x.bend.filter(q=>q.t<=nl+1e-9)});},{commit:false});// every selected note grows or shrinks with it
    const kept=n.bend.slice(0,-1).filter(q=>q.t<l-1e-9).length;if(kept!==d.index){d.index=kept;setPoint({id:d.id,index:kept});}return;}
   const lo=d.index>0?n.bend[d.index-1].t:0,hi=d.index<n.bend.length-1?n.bend[d.index+1].t:n.l;
   const t=clamp(snapTo(g,m.beat-n.s,freeTime),lo,hi);if(t===cur.t&&v===cur.v)return;
   patch([d.id],x=>({...x,bend:x.bend.map((q,i)=>i===d.index?{...q,t,v}:q)}),{commit:false});return;}
  if(d.kind==='extend'){if(!d.moved&&!far(4))return;d.moved=true;const o=d.orig;// the note goes on: longer, and to the pitch under the pointer
   const l=Math.max(o.l+(g||1/16),snapTo(g,m.beat-o.s,freeTime));let v=snapOffset(o,m.exact-o.p,freePitch);if(e.shiftKey)v=Math.round(v);v=clamp(reach(v),-o.p,127-o.p);label(o,v);audition(o.p,v);
   patch([d.id],()=>extendNote(o,l,v,Math.max(g||.25,.125)),{commit:false});return;}
  if(d.kind==='nodes'){const dv=e.shiftKey?Math.round(m.exact-d.exact):r2(m.exact-d.exact);// the selected points, together
   patch([...new Set(d.orig.map(q=>q.id))],x=>({...x,bend:x.bend.map((q,i)=>{const o=d.orig.find(p=>p.id===x.id&&p.index===i);return o?{...q,v:clamp(r2(o.v+dv),-limit,limit)}:q;})}),{commit:false});setTip({x:m.x+14,y:m.y-12,text:`${dv>0?'+':''}${fmt(dv)} st`});return;}
  if(d.kind==='spd'){const n=byId[d.id];const spd=n&&n.vib&&n.vib.spd;if(!spd||!spd[d.index])return;const [a,b]=lfoRun(n);const lo=d.index>0?spd[d.index-1].t:0,hi=d.index<spd.length-1?spd[d.index+1].t:b-a;const pinned=spd.length>1&&((d.index===0&&spd[0].t<1e-6)||(d.index===spd.length-1&&spd[d.index].t>b-a-1e-6));
   const x=pinned?spd[d.index].t:clamp(snapTo(g,m.beat-n.s,freeTime)-a,lo,hi),v=speedOfY(n,m.y);patch([d.id],y=>({...y,vib:{...y.vib,spd:y.vib.spd.map((q,i)=>i===d.index?{t:x,v}:q)}}),{commit:false});setTip({x:m.x+14,y:m.y-12,text:`${fmt(v)}× speed`});return;}
  if(d.kind==='pmarquee'){const x=Math.min(d.x,m.x),y=Math.min(d.y,m.y),w=Math.abs(m.x-d.x),h=Math.abs(m.y-d.y);setMarquee({x,y,w,h});
   const found=[];for(const n of mine)n.bend.forEach((q,i)=>{const px=xOf(n.s+q.t),py=yMid(n.p+q.v);if(px>=x&&px<=x+w&&py>=y&&py<=y+h)found.push({id:n.id,index:i});});setPts(found);return;}
  if(d.kind==='handle'){const n=byId[d.id];const q=n&&n.bend[d.index];if(!q)return;if(!d.moved&&!far(4))return;d.moved=true;
   const before=q.t-(d.index>0?n.bend[d.index-1].t:0),after=(d.index<n.bend.length-1?n.bend[d.index+1].t:n.l)-q.t;const dt=m.beat-n.s-q.t,dv=r2(m.exact-n.p-q.v);
   const other=d.side==='o'?'i':'o';const h=d.side==='o'?[clamp(dt,0,after),dv]:[clamp(dt,-before,0),dv];const twin=d.side==='o'?[clamp(-h[0],-before,0),-dv]:[clamp(-h[0],0,after),-dv];
   const mirror=(d.fresh||(!e.altKey&&q[other]))&&(d.side==='o'?before:after)>1e-9;// a pair moves as one, unless Alt takes one side alone
   patch([d.id],x=>({...x,bend:x.bend.map((p,i)=>i===d.index?{...p,[d.side]:h,...(mirror?{[other]:twin}:{})}:p)}),{commit:false});return;}
  if(d.kind==='alt'){if(!far(4))return;const n=byId[d.id];if(!n)return;// Alt + drag: the stretch under the pointer is curved
   const bend=withEnd({...n,bend:withStart(n)});let i=bend.findIndex(q=>q.t>=d.t-1e-9);if(i<1)i=1;const a=bend[i-1],b=bend[i];
   drag.current={kind:'arc',id:d.id,i,bend,my:d.my,x:d.x,y:d.y,from:((a.o?a.o[1]:0)+(b.i?b.i[1]:0))/2};return;}
  if(d.kind==='arc'){const a=d.bend[d.i-1],b=d.bend[d.i];const span=b.t-a.t;const lift=(d.my-m.y)/zoom.y;const off=r2(d.from+lift*4/3);
   patch([d.id],x=>({...x,bend:d.bend.map((q,k)=>k===d.i-1?{...q,o:[span/3,off]}:k===d.i?{...q,i:[-span/3,off],b:0,sm:false}:q)}),{commit:false});setTip({x:m.x+14,y:m.y-12,text:`Curve ${lift>0?'+':''}${fmt(lift)} st`});return;}
  if(d.kind==='segment'){if(!d.moved&&!far(4))return;d.moved=true;clearTimeout(d.timer);const n=byId[d.id];if(!n)return;
   const v0=reach(snapOffset(n,d.from[0]+(m.exact-d.exact),freePitch));const v1=reach(r2(d.from[1]+v0-d.from[0]));label(n,v0);audition(n.p,v0);
   patch([d.id],x=>({...x,bend:d.bend.map((q,k)=>k===d.i-1?{...q,v:v0}:k===d.i?{...q,v:v1}:q)}),{commit:false});return;}
  if(d.kind==='lfo'){const n=byId[d.id];if(!n)return;const cents=Math.round(clamp(d.from+(d.y-m.y)/zoom.y,0,limit)*20)*5;
   patch([d.id],x=>({...x,vib:hasLfo(x)||x.vib&&d.from>0?{...x.vib,d:cents}:cents>0?newLfo(cents,lastLfo.current):null}),{commit:false});setTip({x:m.x+14,y:m.y-12,text:`LFO ±${fmt(cents/100)} st`});return;}
  if(d.kind==='env'){const n=byId[d.id];if(!n||!n.vib)return;const [a,b]=lfoRun(n);const env=n.vib.env||[];if(!env[d.index])return;const last=env.length-1;
   const x=d.index===0?0:d.index===last?b-a:clamp(snapTo(g,m.beat-n.s,freeTime)-a,env[d.index-1].t,env[d.index+1].t);const base=n.p+valueAt(n.bend,a+x);const unit=Math.max(.01,n.vib.d/100);const cap=Math.min(ENV_MOST,limit/unit);const v=r2(clamp((m.exact-base)/unit,-cap,cap));setTip({x:m.x+14,y:m.y-12,text:`±${fmt(Math.abs(v)*unit)} st${v<0?' (turned over)':''}`});
   patch([d.id],y=>({...y,vib:{...y.vib,env:y.vib.env.map((q,i)=>i===d.index?{t:x,v}:q)}}),{commit:false});return;}
  if(d.kind==='speed'){const n=byId[d.id];if(!n||!n.vib)return;const c=d.cycles+local(e.clientX-d.x)/26;const cycles=e.altKey?Math.max(.25,Math.round(c*4)/4):Math.max(1,Math.round(c));const [a,b]=lfoRun(n);
   patch([d.id],x=>({...x,vib:{...x.vib,sync:true,r:cycles/Math.max(1/64,b-a)}}),{commit:false});lastLfo.current={...lastLfo.current,r:cycles/Math.max(1/64,b-a)};setTip({x:m.x+14,y:m.y-12,text:`${fmt(cycles)} cycles`});return;}
  if(d.kind==='run'){const n=byId[d.id];if(!n||!n.vib)return;const [a,b]=lfoRun(n);const least=g||1/16;const t=clamp(snapTo(g,m.beat-n.s,freeTime),0,n.l);
   patch([d.id],x=>({...x,vib:d.end?{...x.vib,end:t>=n.l-1e-9?0:Math.max(t,a+least)}:{...x.vib,delay:Math.min(t,b-least)}}),{commit:false});return;}
  if(d.kind==='new'){if(Math.abs(m.x-d.x)<5)return;const l=Math.max(g||1/16,snapTo(g,m.beat,freeTime)-d.s);lastLen.current=l;patch([d.id],x=>x.l===l?x:{...x,l},{commit:false});return;}
  if(d.kind==='stamp'){if(Math.abs(m.x-d.x)<5)return;const l=Math.max(g||.25,snapTo(g,m.beat,freeTime)-d.s);if(l!==stampLen.current){stampLen.current=l;patch(d.ids,x=>({...x,l}),{commit:false});}return;}
  if(d.kind==='brush'){if(Math.abs(m.x-d.x)<5)return;const lastBeat=d.samples[d.samples.length-1][0];if(m.beat<lastBeat+2/zoom.x)return;
   d.samples.push([m.beat,freePitch||!doc.bendSnap?r2(m.exact):lockPitch(m.pitch)]);const note=strokeNote(d.samples,g,lockPitch);if(!note)return;lastLen.current=note.l;
   setDoc(x=>({...x,notes:x.notes.map(n=>n.id===d.id?own({...note,id:d.id,bend:note.bend.map(q=>({...q,v:clamp(q.v,-limit,limit)}))}):n)}),{commit:false});return;}
  if(d.kind==='move'){if(outside(e)){// carried out of the window: the notes stay where they were and go to the host as MIDI
    cancelGesture();drag.current={kind:'none'};setTip(null);dragOut({ids:d.ids},d.ids.length>1?`the ${d.ids.length} notes`:'the note');return;}
   const db=snapTo(g,m.beat-d.beat,freeTime),dp=m.pitch-d.pitch;if(!db&&!dp&&!d.moved)return;
   if(d.copy&&!d.moved){// the copies stay where the notes were; the notes in the hand move on
    let id=nextId(docRef.current);const copies=docRef.current.notes.filter(n=>d.ids.includes(n.id)).map(n=>({...JSON.parse(JSON.stringify(n)),id:id++}));setDoc(x=>({...x,notes:[...x.notes,...copies]}),{commit:false});}
   d.moved=true;
   setDoc(doc0=>({...doc0,notes:doc0.notes.map(n=>{if(!d.ids.includes(n.id))return n;const o=d.orig[n.id];const p=clamp(doc0.scale==='chromatic'||!dp?o.p+dp:toScale(doc0,o.p+dp),BOTTOM,TOP);const s=Math.max(0,o.s+db);return n.s===s&&n.p===p?n:{...n,s,p};})}),{commit:false});
   const lead=byId[d.ids[0]];if(lead&&dp)preview(clamp(d.orig[lead.id].p+dp,BOTTOM,TOP));return;}
  if(d.kind==='slice'){const hit=noteAt(m.beat,m.exact);if(hit&&!d.done.has(hit.id))cutNote(hit,m,e,d.done);return;}
  if(d.kind==='erase'){const hit=noteAt(m.beat,m.exact);if(hit)remove([hit.id],{commit:false});return;}
  if(d.kind==='marquee'){const x=Math.min(d.x,m.x),y=Math.min(d.y,m.y),w=Math.abs(m.x-d.x),h=Math.abs(m.y-d.y);setMarquee({x,y,w,h});
   const b0=x/zoom.x,b1=(x+w)/zoom.x,p1=TOP-y/zoom.y,p0=TOP-(y+h)/zoom.y;setSel([...new Set([...d.keep,...mine.filter(n=>n.s<b1&&n.s+n.l>b0&&n.p<=p1&&n.p+1>=p0).map(n=>n.id)])]);}
 };
 const onUp=(e)=>{const d=drag.current;drag.current=null;setMarquee(null);setTip(null);auditionOff();if(d&&d.kind==='listen')listenOff();try{e.currentTarget.releasePointerCapture(e.pointerId);}catch(err){}
  if(!d)return;clearTimeout(d.timer);
  if(d.kind==='alt'){const n=byId[d.id];if(n){const t=clamp(d.t,0,n.l);if(t>1e-9&&t<n.l-1e-9){const before=docRef.current;breakAt(n,t);altPoint.current={id:n.id,before,after:docRef.current};}}return;}// Alt + click: a point where the click was
  if(d.kind==='pan'){if(!d.moved&&d.hit!==null&&byId[d.hit])curveAt(byId[d.hit],d.t);return;}// a middle-click on a stretch curves it, or straightens it again
  if(d.kind==='handle'&&!d.moved&&!d.fresh){dropHandle(d.id,d.index,d.side);return;}                                // a tap on a handle takes it away
  if(d.kind==='lfo'){const n=byId[d.id];if(n&&n.vib){if(n.vib.d<3)patch([d.id],x=>({...x,vib:null}),{commit:false});else lastLfo.current={r:n.vib.r,shape:n.vib.shape,d:n.vib.d,...(n.vib.wave?{wave:n.vib.wave}:{})};}}
  if(d.kind!=='marquee'&&d.kind!=='pmarquee'&&d.kind!=='listen')endGesture();};
 // ---- the "more" button under a selected note: what else can be done with it (a short list; the rest is on the roll)
 const onMenu=(e)=>e.preventDefault();// a right-click deletes: it opens no menu
 const openMenu=(n,e)=>{if(!n){setMenu(null);return;}
  const ids=sel.includes(n.id)?sel:[n.id];if(!sel.includes(n.id))setSel([n.id]);const lfo=ids.some(i=>byId[i]&&hasLfo(byId[i])),pts=ids.some(i=>byId[i]&&byId[i].bend.length);
  const items=[{label:lfo?'Remove the LFO':'Add an LFO (vibrato)',key:'L',run:()=>run('lfo',undefined,ids)},
   lfo&&{label:'Bake the LFO into points',run:()=>patch(ids,x=>bakeLfo(x,bpm))},
   hasLine(n)&&{label:'Copy the pitch line',run:()=>{pitchClip.current=JSON.parse(JSON.stringify({bend:n.bend,vib:n.vib,l:n.l}));say('Pitch line copied.');}},
   pitchClip.current&&{label:'Paste the pitch line',run:()=>patch(ids,x=>tidy({...x,...fitLine(pitchClip.current,x.l)}))},
   pts&&{label:'Simplify the pitch line',key:'Ctrl+Q',run:()=>{patch(ids,x=>tidy({...x,bend:simplify(x.bend).map(q=>({t:q.t,v:q.v,b:0,sm:q.sm}))}));setPoint(null);}},
   pts&&{label:'Remove the pitch points',run:()=>{patch(ids,x=>({...x,bend:[]}));setPoint(null);}},
   {label:'Duplicate after',key:'Ctrl+B',run:()=>duplicate(1)},
   {label:ids.length>1?`Delete ${ids.length} notes`:'Delete',key:'Del',run:()=>remove(ids)}].filter(Boolean);
  const host=e.currentTarget.closest('.roll-wrap').getBoundingClientRect();setMenu({x:Math.max(4,Math.min(local(e.clientX-host.left),local(host.width)-236)),y:Math.max(4,Math.min(local(e.clientY-host.top)+10,local(host.height)-items.length*30-16)),items});};
 useEffect(()=>{if(!menu&&!pop&&!panel)return;const close=(e)=>{const t=e.target;if(!t.closest)return;if(menu&&!t.closest('.menu')&&!(t.dataset&&t.dataset.quick==='more'))setMenu(null);if(pop&&!t.closest('.side-tool'))setPop(null);if(panel&&!t.closest('.popover')&&!t.closest('.bar')&&!t.closest('.dd-list'))setPanel(null);};window.addEventListener('pointerdown',close,true);return()=>window.removeEventListener('pointerdown',close,true);},[menu,pop,panel]);
 // ---- the ruler: a click sets where Play starts (a right-click: the beginning); its flag, dragged, sets where the clip ends
 const onRuler=(e)=>{const r=e.currentTarget.getBoundingClientRect();const x=local(e.clientX-r.left);const beatAt=()=>clamp(snapTo(g||unit,x/zoom.x,e.altKey),0,doc.length);
  if(e.type==='pointerdown'){if(e.button===2&&e.target.dataset&&e.target.dataset.sig){const k=+e.target.dataset.sig;setDoc(d=>{const sigs=(d.sigs||[]).filter(c=>c.bar!==k);const n={...d};if(sigs.length)n.sigs=sigs;else delete n.sigs;return n;});say('The signature goes on as before that bar.');return;}
   if(e.button===2){if(loopR[1]>loopR[0])setLoop(0,0);else seek(0);return;}if(e.button!==0)return;e.currentTarget.setPointerCapture(e.pointerId);
   rulerDrag.current=Math.abs(x-xOf(doc.length))<=9?{kind:'end'}:{kind:'start',x,beat:beatAt()};return;}
  const d=rulerDrag.current;if(e.buttons!==1||!d)return;
  if(d.kind==='end'){const beats=Math.max(unit,Math.round(x/zoom.x/unit)*unit);if(beats!==doc.length)setDoc(c=>({...c,length:beats}),{commit:false});return;}
  if(d.kind==='start'&&Math.abs(x-d.x)>6)d.kind='loop';// a drag marks the stretch that repeats
  if(d.kind==='loop'){const b=beatAt();const from=Math.min(d.beat,b),to=Math.max(d.beat,b);if(to>from&&(from!==loopR[0]||to!==loopR[1]))setLoop(from,to);}};
 const onRulerUp=()=>{const d=rulerDrag.current;rulerDrag.current=null;if(!d)return;if(d.kind==='end')endGesture();else if(d.kind==='start')seek(d.beat);};
 // ---- the expression panel: its top edge drags
 const onGrip=(e)=>{if(e.buttons!==1)return;if(e.type==='pointerdown'){e.currentTarget.setPointerCapture(e.pointerId);e.currentTarget.dataset.y=e.clientY;e.currentTarget.dataset.h=laneHeight;return;}const y0=+e.currentTarget.dataset.y,h0=+e.currentTarget.dataset.h;if(y0)setLaneH(clamp(Math.round(h0+local(y0-e.clientY)),44,220));};
 // ---- view
 const fit=()=>{const s=scroller.current;const list=selected.length?selected:mine.length?mine:doc.notes;if(!s||!list.length)return;const b0=Math.min(...list.map(n=>n.s)),b1=Math.max(...list.map(n=>n.s+n.l)),hi=Math.max(...list.map(n=>n.p+Math.max(0,...n.bend.map(q=>q.v)))),lo=Math.min(...list.map(n=>n.p+Math.min(0,...n.bend.map(q=>q.v))));
  const vw=s.clientWidth-KEYS_W-40,vh=s.clientHeight-RULER_H-headH-30;const x=clamp(vw/Math.max(1,b1-b0),18,260),y=clamp(vh/Math.max(8,hi-lo+3),9,30);zoomAnchor.current={beat:b0,px:20,pitch:hi+1.5,py:0};setZoom({x,y});};
 const zoomBy=(fx,fy,e)=>{const s=scroller.current;if(!s)return;const r=s.getBoundingClientRect();const px=e?local(e.clientX-r.left)-KEYS_W:(s.clientWidth-KEYS_W)/2,py=e?local(e.clientY-r.top)-RULER_H-headH:(s.clientHeight-RULER_H-headH)/2;
  zoomAnchor.current={beat:(s.scrollLeft+px)/zoom.x,px,pitch:TOP-(s.scrollTop+py)/zoom.y,py};setZoom(z=>({x:clamp(z.x*fx,18,260),y:clamp(z.y*fy,9,30)}));};
 const stepStamp=(e,dir)=>{const {fam,type}=stampOf(st);
  if(e.ctrlKey||e.metaKey){const all=chordFamilies();const f=all[(all.indexOf(fam)+dir+all.length)%all.length];setSt({family:f.id,type:f.types[0].id,inv:0});}
  else if(e.shiftKey){const count=stampChord(doc,60,st).inversions;setSt({...st,inv:((st.inv||0)+dir+count)%count});}
  else{const t=fam.types[(fam.types.indexOf(type)+dir+fam.types.length)%fam.types.length];setSt({...st,type:t.id,inv:0});}};
 // Wheel: up and down by default, Shift sideways; Ctrl zooms time, Alt zooms pitch. With the Stamp
 // tool the wheel chooses the chord instead.
 const wheel=useRef(null);wheel.current=(e)=>{const s=scroller.current;if(!s)return;e.preventDefault();const dz=e.deltaY<0?1.15:1/1.15;
  if(tool==='stamp'&&(e.deltaY||e.deltaX)){stepStamp(e,(e.deltaY||e.deltaX)>0?1:-1);return;}
  if(e.ctrlKey||e.metaKey)zoomBy(dz,1,e);else if(e.altKey)zoomBy(1,dz,e);else if(e.shiftKey)s.scrollLeft+=e.deltaY||e.deltaX;else{s.scrollTop+=e.deltaY;s.scrollLeft+=e.deltaX;}};
 useEffect(()=>{const s=scroller.current;if(!s)return;const h=(e)=>wheel.current(e);s.addEventListener('wheel',h,{passive:false});return()=>s.removeEventListener('wheel',h);},[]);
 // ---- keyboard
 useEffect(()=>{const onKey=(e)=>{if(e.defaultPrevented)return;
   // A text field keeps every key; a slider keeps the keys that move it.
   if(e.target.tagName==='INPUT'&&(e.target.type!=='range'||/^(Arrow|Home|End|Page)/.test(e.key)))return;
   const mod=e.ctrlKey||e.metaKey;const k=e.key.length===1?e.key.toLowerCase():e.key;const d=docRef.current;const grid=g||.25;const s=scroller.current;
   const pt=point&&byId[point.id]&&byId[point.id].bend[point.index]?point:null;const dir=k==='ArrowUp'||k==='ArrowRight'?1:-1;
   const nudge=(by)=>patch(sel,n=>({...n,s:Math.max(0,n.s+by)}));
   const movePoint=(dv,dt)=>patch([pt.id],n=>{const q=n.bend[pt.index];const lo=pt.index>0?n.bend[pt.index-1].t:0,hi=pt.index<n.bend.length-1?n.bend[pt.index+1].t:n.l;return {...n,bend:n.bend.map((p,i)=>i===pt.index?{...p,v:clamp(r2(q.v+dv),-limit,limit),t:q.t<=1e-9||q.t>=n.l-1e-9?q.t:clamp(q.t+dt,lo,hi)}:p)};});
   if(mod){
    if(k==='z'){e.shiftKey?redo():undo();}else if(k==='y')redo();
    else if(k==='a'){if(e.shiftKey){setSel([]);setPoint(null);}else setSel(mine.map(n=>n.id));}
    else if(k==='d'){setSel([]);setPoint(null);}
    else if(k==='c'||k==='x'){clipboard.current=copyOf(sel);if(k==='x'&&sel.length)remove(sel);}
    else if(k==='v'){const src=clipboard.current;if(!src.length)return;const start=Math.min(...src.map(n=>n.s)),end=Math.max(...src.map(n=>n.s+n.l));let id=nextId(d);const shift=live.beat>=0?snapTo(grid,live.beat)-start:end-start;const made=src.map(n=>{const {pt,...rest}=JSON.parse(JSON.stringify(n));return own({...rest,id:id++,s:Math.max(0,n.s+shift)});});setDoc(x=>({...x,notes:[...x.notes,...made]}));setSel(made.map(n=>n.id));}
    else if(k==='b')duplicate(e.shiftKey?-1:1);
    else if(k==='q')simplifySel();
    else if(k===keysOf(settings).ramp)setPop(p=>p==='ramp'?null:'ramp');
    else if(k==='l')run('lfo');
    else if(k==='ArrowUp'||k==='ArrowDown'){if(pt)movePoint(12*dir,0);else transpose(12*dir);}
    else if(k==='ArrowLeft'||k==='ArrowRight'){if(pt)movePoint(0,dir*grid/4);else if(sel.length)nudge(dir*grid/4);}
    else return;
    e.preventDefault();return;}
   if(k==='Delete'||k==='Backspace'){if(pts.length>1){const gone=pts;setPts([]);setPoint(null);patch([...new Set(gone.map(q=>q.id))],n=>tidy({...n,bend:n.bend.filter((_,i)=>!gone.some(q=>q.id===n.id&&q.index===i))}));}else if(pt)removePoint(pt.id,pt.index);else if(sel.length)remove(sel);e.preventDefault();return;}
   if(k===' '){if(e.shiftKey)play(false);else if(!live.host)playPause();e.preventDefault();return;}
   if(k==='Escape'){post({type:'panic'});auditionOff();if(live.internal)play(false);setSel([]);setPoint(null);setPanel(null);setMenu(null);setPop(null);setWaveFor(null);setPts([]);listenOff();return;}
   if(k==='?'||k==='/'){setPanel(p=>p==='keys'?null:'keys');return;}
   if(e.shiftKey&&k==='p'){setShowPoints(v=>!v);return;}
   if(k==='ArrowUp'||k==='ArrowDown'){e.preventDefault();
    if(e.altKey){if(pt)movePoint(.1*dir,0);}else if(e.shiftKey){if(pt)movePoint(dir,0);else transpose(dir);}else if(s)s.scrollTop-=dir*zoom.y*2;return;}
   if(k==='ArrowLeft'||k==='ArrowRight'){e.preventDefault();const by=e.shiftKey?1:grid;
    if(pt)movePoint(0,dir*by);else if(sel.length)nudge(dir*by);else if(s)s.scrollLeft+=dir*zoom.x*(e.shiftKey?4:1);return;}
   if(e.altKey)return;
   // The keys of the tools and of the note tools are the user's to set (the help panel).
   const act=e.shiftKey?null:actionOf(settings,k);if(!act)return;
   if(TOOLS.some(x=>x.id===act)){setTool(act);setHover(null);return;}
   if(act==='erase'){eraseKey.current=true;return;}
   if(SIDE.some(x=>x.id===act)){run(act);return;}
   if(act==='fit'){fit();return;}if(act==='follow'){setFollow(f=>!f);return;}};
  const onKeyUp=(e)=>{if(e.key.toLowerCase()===keysOf(settings).erase)eraseKey.current=false;};
  const onBlur=()=>{eraseKey.current=false;auditionOff();};
  window.addEventListener('keydown',onKey);window.addEventListener('keyup',onKeyUp);window.addEventListener('blur',onBlur);return()=>{window.removeEventListener('keydown',onKey);window.removeEventListener('keyup',onKeyUp);window.removeEventListener('blur',onBlur);};});
 // ---- the clip, and its chords
 const setClip=(change)=>setDoc(d=>({...d,...change}));
 // A chord (or several, one after another) carried out of the chord panel becomes notes where it is dropped: in the
 // roll at the pointer, in the octave nearest to it; on a chord of the chord line, in that chord's place.
 const lenNow=chordLen||bar;
 const afterChord=useMemo(()=>{if(!sel.length)return null;const i=rollChords.findIndex(c=>c.ids.some(id=>sel.includes(id)));return i>=0?i:null;},[sel,rollChords]);
 // A selection that is exactly one chord of the roll (one just dropped, or one pressed on the chord line) asks for what comes next, not for the chords that hold it.
 const wholeChord=afterChord!==null&&rollChords[afterChord].ids.length===sel.length&&rollChords[afterChord].ids.every(id=>sel.includes(id));
 const writeChords=(beat,items,{lift=0,len=lenNow,replace=[]}={})=>{const d=docRef.current;let id=nextId(d);const made=[];items.forEach((it,i)=>{for(const p of it.pitches)made.push(own(blankNote({id:id++,s:beat+i*len,l:len,p:clamp(p+lift,BOTTOM,TOP),v:.75})));});
  const gone=new Set(replace);const end=beat+items.length*len;setDoc({...d,length:Math.max(d.length,Math.ceil(end/bar-1e-9)*bar),notes:[...d.notes.filter(n=>!gone.has(n.id)),...made]});setSel(made.map(n=>n.id));setPoint(null);hear(items[0].pitches.map(p=>clamp(p+lift,BOTTOM,TOP)));};
 const dragChord=(e,items,name,onClick)=>{if(e.button!==0)return;const x0=e.clientX,y0=e.clientY;let moved=false;const first=items[0].pitches;
  const where=(ev)=>{const el=document.elementFromPoint(ev.clientX,ev.clientY);const grid=el&&el.closest&&el.closest('svg.grid'),line=el&&el.closest&&el.closest('.chord-track,.ruler');
   if(grid){const r=grid.getBoundingClientRect();const beat=Math.max(0,floorTo(g,local(ev.clientX-r.left)/zoom.x,ev.altKey));const y=TOP-local(ev.clientY-r.top)/zoom.y+.5;const mid=(Math.min(...first)+Math.max(...first))/2;return {over:'roll',beat,lift:12*Math.round((y-mid)/12)};}
   if(line){const r=line.getBoundingClientRect();const beat=local(ev.clientX-r.left)/zoom.x;return {over:'track',beat:barAt(doc,Math.max(0,beat)).start,block:rollChords.findIndex(c=>beat>=c.s&&beat<c.s+c.len)};}
   return {over:null};};
  const move=(ev)=>{if(!moved&&Math.hypot(ev.clientX-x0,ev.clientY-y0)<6)return;moved=true;setCarry({name,items,x:local(ev.clientX),y:local(ev.clientY),...where(ev)});};
  const up=(ev)=>{window.removeEventListener('pointermove',move);window.removeEventListener('pointerup',up);window.removeEventListener('pointercancel',up);setCarry(null);if(!moved){if(onClick)onClick();return;}
   const w=where(ev);if(w.over==='roll')writeChords(w.beat,items,{lift:w.lift});else if(w.over==='track'){const b=w.block>=0?rollChords[w.block]:null;if(b)writeChords(b.s,items,{len:b.len,replace:b.ids});else writeChords(w.beat,items);}};
  window.addEventListener('pointermove',move);window.addEventListener('pointerup',up);window.addEventListener('pointercancel',up);};
 // The notes a chord still needs, written beside the selected ones (same start, same length, above the lowest).
 const addChordNotes=(pcs)=>{const d=docRef.current;const base=selected;if(!base.length||!pcs.length)return;const s=Math.min(...base.map(n=>n.s)),l=Math.max(...base.map(n=>n.s+n.l))-s,low=Math.min(...base.map(n=>n.p));let id=nextId(d);
  const made=pcs.map(x=>own(blankNote({id:id++,s,l,p:clamp(low+pcOf(x-low),BOTTOM,TOP),v:base[0].v})));setDoc({...d,notes:[...d.notes,...made]});setSel([...sel,...made.map(n=>n.id)]);hear([...base.map(n=>n.p),...made.map(n=>n.p)]);};
 // ---- parts
 const newPart=()=>{const r=addPart(docRef.current);setDoc(r.doc);setPart(r.id);setSel([]);setPoint(null);};
 const copyPart=(id)=>{const r=duplicatePart(docRef.current,id);setDoc(r.doc);setPart(r.id);setSel([]);setPoint(null);};
 const dropPart=(id)=>{const next=removePart(docRef.current,id);setDoc(next);setSel([]);setPoint(null);if(id===partId)setPart(next.parts[0].id);};
 const choosePart=(id)=>{if(id===partId)return;setPart(id);setSel([]);setPoint(null);};
 // A new clip: nothing in it, the key, the scale, the tempo and the signature as they are.
 const newClip=()=>{const d=docRef.current;setDoc({...emptyDoc(),tempo:d.tempo,key:d.key,scale:d.scale,...(d.steps?{steps:d.steps,scaleName:d.scaleName}:{}),...(d.sig?{sig:d.sig}:{}),snap:d.snap,mode:d.mode,channel:d.channel,thru:d.thru});setSel([]);setPoint(null);setPart(1);say('A new clip. Ctrl + Z brings the old one back.');};
 const exportMidi=(pick)=>post({type:'export',...(pick||{})});const importMidi=()=>post({type:'import'});
 const overRange=doc.notes.some(n=>n.bend.some(q=>Math.abs(q.v)>doc.range+1e-6));
 const status=live.host?'Following the host':live.internal&&live.paused?'Paused':live.internal?'Playing':'Stopped';
 // The scales the list offers after the built-in ones: the user's, and the clip's own when it came from elsewhere.
 const myScales=useMemo(()=>{const list=[...settings.scales];if(doc.scale==='custom'&&!list.some(s=>s.name===doc.scaleName&&s.steps.join()===(doc.steps||[]).join()))list.push({name:doc.scaleName||'Your scale',steps:doc.steps||[0]});return list;},[settings.scales,doc.scale,doc.scaleName,doc.steps]);
 const scaleIndex=doc.scale==='custom'?SCALES.length+Math.max(0,myScales.findIndex(s=>s.name===doc.scaleName&&s.steps.join()===(doc.steps||[]).join())):Math.max(0,SCALES.findIndex(s=>s.id===doc.scale));
 const chooseScale=(i)=>{if(i<SCALES.length)setClip({scale:SCALES[i].id,steps:undefined,scaleName:undefined});else if(i<SCALES.length+myScales.length){const s=myScales[i-SCALES.length];setClip({scale:'custom',steps:s.steps,scaleName:s.name});}else setPanel('scale');};
 const useScale=(name,steps)=>setClip({scale:'custom',steps,scaleName:name});
 const saveScale=(name,steps)=>{keepSettings({scales:[{name,steps},...settingsRef.current.scales.filter(s=>s.name!==name)].slice(0,32)});useScale(name,steps);say(`"${name}" is in the list of scales now.`);};
 const lanes=[...LANES,{id:'cc',label:ccOf(doc).name}];const ccUsed=useMemo(()=>controllersUsed(doc),[doc.notes,doc.cc]);
 const setKey=(action,key)=>{const r=assignKey(settingsRef.current,action,key);keepSettings({keys:r.settings.keys});if(r.swapped)say(`${key.toUpperCase()} was taken: the two keys changed places.`);};
 const step=Math.max(1/64,3/zoom.x);
 // ---- render
 // Bar lines as the time signature counts them; inside a bar the grid, or the beats when the grid does not divide the bar.
 // A clip whose signature changes has a stretch of bars for each signature (see sigSegments).
 const segs=sigSegments(doc);const lines=barLines(doc,totalBeats);
 const gridIn=(s)=>{const u=4/s.sig[1];const fits=g&&g*zoom.x>=7&&Math.abs(s.len/g-Math.round(s.len/g))<1e-6;return {u,sub:fits?g:(zoom.x*u>=14?u:s.len)};};
 const rows=useMemo(()=>Array.from({length:ROWS},(_,i)=>TOP-i),[]);
 // What the roll shows of the other parts, and of a part that repeats: dimmed, in the part's colour.
 const sounding=soundingParts(doc);
 const ghosts=useMemo(()=>{const out=[];for(const n of doc.notes){const pid=partOf(doc,n);if(pid!==partId)out.push({key:'o'+n.id,n,part:pid});}for(const q of doc.parts)for(const n of repeatsOf(doc,q))out.push({key:'r'+n.from+':'+n.turn,n,part:q.id,again:true});return out;},[doc.notes,doc.parts,doc.length,partId]);
 const hueOf=(pid)=>HUES[partById(doc,pid).hue%HUES.length];
 const linePath=(n)=>sampleLine(n,bpm,step).map(([t,v],i)=>`${i?'L':'M'}${xOf(n.s+t).toFixed(1)},${yMid(n.p+v).toFixed(1)}`).join('');
 const thick=Math.max(5,zoom.y-5);
 // A note is drawn as a rounded tube (as MIDISketch draws it): its line is pulled in by half the
 // tube's width at both ends, so that the round ends sit exactly on its start and its end.
 const bodyPath=(n)=>{const ti=Math.min(thick/2/zoom.x,n.l/2);const pts=sampleLine(n,bpm,step).filter(([t])=>t>ti+1e-9&&t<n.l-ti-1e-9);pts.unshift([ti,offsetAt(n,ti,bpm)]);pts.push([n.l-ti,offsetAt(n,n.l-ti,bpm)]);
  return pts.map(([t,v],i)=>`${i?'L':'M'}${xOf(n.s+t).toFixed(1)},${yMid(n.p+v).toFixed(1)}`).join('');};
 // Motion: a note that is added grows out of where it starts; a note that is deleted folds away
 // with a few sparks. Only what the hand did moves: a clip the plugin hands over, a note that is
 // split, joined, chopped or copied onto itself (a note that covers where it was) does not.
 const motionRef=useRef({notes:null,born:new Map(),leaving:[]});const [settled,setSettled]=useState(0);// a tick that lets the mark of a note just added go
 const born=useMemo(()=>{const m=motionRef.current;const now=performance.now();const next=new Map(doc.notes.map(n=>[n.id,n]));const prev=m.notes;m.leaving=[];
  if(prev&&!quietMotion.current){const covers=(map,n)=>{for(const o of map.values())if(o.id!==n.id&&Math.abs(o.p-n.p)<.5&&o.s<=n.s+1e-6&&o.s+o.l>n.s+1e-6)return true;return false;};
   const fresh=doc.notes.filter(n=>!prev.has(n.id)&&!covers(prev,n));if(fresh.length<=16)for(const n of fresh)m.born.set(n.id,now);
   const went=[...prev.values()].filter(n=>!next.has(n.id)&&!covers(next,n));if(went.length<=24)m.leaving=went;}
  quietMotion.current=false;for(const [id,t] of m.born)if(now-t>700)m.born.delete(id);m.notes=next;return new Set(m.born.keys());},[doc.notes,settled]);
 useEffect(()=>{if(!born.size)return;const t=setTimeout(()=>setSettled(x=>x+1),720);return ()=>clearTimeout(t);},[born]);
 const [gone,setGone]=useState([]);
 useEffect(()=>{const m=motionRef.current;const list=m.leaving.filter(n=>partOf(doc,n)===partId);m.leaving=[];if(!list.length)return;const burst=list.length<=3;
  const items=list.map(n=>{const x0=xOf(n.s),x1=xOf(n.s+n.l);const count=burst?Math.min(10,4+Math.round((x1-x0)/36)):0;
   return {key:`${n.id}:${Math.round(performance.now())}`,d:bodyPath(n),w:thick,hue:hueOf(partOf(doc,n)),sparks:Array.from({length:count},(_,i)=>{const k=(i+.5)/count;return {x:x0+(x1-x0)*k,y:yMid(n.p+offsetAt(n,n.l*k,bpm)),dx:(Math.random()-.5)*14,dy:(i%2?-1:1)*(6+Math.random()*10),r:1.1+Math.random()*1.4,delay:Math.round(Math.random()*50)};})};});
  setGone(g=>[...g,...items].slice(-48));setTimeout(()=>setGone(g=>g.filter(x=>!items.includes(x))),380);},[doc.notes]);
 // The highest the ribbon gets under where its name stands (the first 34 px), so the name clears it.
 const labelTop=(n)=>{let top=-1e9;const span=Math.min(n.l,34/zoom.x);for(let i=0;i<=8;i++)top=Math.max(top,offsetAt(n,span*i/8,bpm));return top;};
 // The LFO of the selected note, drawn on the note: a rail to pull it out of, or its crest line
 // with a box for the number of cycles, the shape, the two ends of the run and its depth points.
 const lfoMarks=(n)=>{const x0=xOf(n.s),x1=xOf(n.s+n.l);
  if(!hasLfo(n)){if(x1-x0<24)return null;const y=yMid(n.p+Math.max(0,...n.bend.map(q=>q.v)))-thick/2-LIFT;const d=`M${x0+5},${y}H${x1-5}`;return <g className="lfo"><path d={d} className="lfo-rail"/><path d={d} className="lfo-hit" data-role="lfo" data-note={n.id}><title>Drag up for an LFO (vibrato)</title></path></g>;}
  const [a,b]=lfoRun(n);const vib=n.vib;const depth=vib.d/100;const crest=(t)=>yMid(n.p+valueAt(n.bend,t)+depth*lfoGrown(vib,t-a));
  const ts=[...new Set([...Array.from({length:17},(_,i)=>a+(b-a)*i/16),...(vib.env||[]).map(q=>a+q.t)])].filter(t=>t>=a-1e-9&&t<=b+1e-9).sort((p,q)=>p-q);
  const d=ts.map((t,i)=>`${i?'L':'M'}${xOf(n.s+t).toFixed(1)},${crest(t).toFixed(1)}`).join('');const shape=LFO_SHAPES[vib.shape||0];
  // The strip over it: its speed over time (a line with points; up is faster), with a tick where every swing begins.
  const sx0=xOf(n.s+a),sx1=xOf(n.s+b),sy=stripTop(n),ys=(f)=>sy+14-clamp(Math.log2(f)/4,-1,1)*12;const spd=vib.spd||[];const wide=sx1-sx0>=40;
  const sd=`M${sx0.toFixed(1)},${ys(speedAt(spd,0)).toFixed(1)}`+spd.map(q=>`L${xOf(n.s+a+q.t).toFixed(1)},${ys(q.v).toFixed(1)}`).join('')+`L${sx1.toFixed(1)},${ys(speedAt(spd,b-a)).toFixed(1)}`;
  const perBeat=vib.sync?vib.r:60/Math.max(1,bpm)*vib.r;const ticks=[];if(wide){let last=0;for(let i=1;i<=96&&ticks.length<64;i++){const x=(b-a)*i/96,c=speedArea(spd,x)*perBeat;if(Math.floor(c)>last){last=Math.floor(c);ticks.push(xOf(n.s+a+x));}}}
  const xm=(sx0+sx1)/2,by=sy-21;
  return <g className="lfo on">
   <path d={ts.map((t,i)=>`${i?'L':'M'}${xOf(n.s+t).toFixed(1)},${yMid(n.p+valueAt(n.bend,t)-depth*lfoGrown(vib,t-a)).toFixed(1)}`).join('')} className="lfo-mirror"/>
   <path d={d} className="lfo-line"/><path d={d} className="lfo-hit" data-role="lfo" data-note={n.id}><title>Drag up or down for the depth. Double-click for a depth point.</title></path>
   <text x={sx1+8} y={crest(b)+3} className="lfo-depth">±{fmt(Math.abs(depth*lfoGrown(vib,b-a)))} st</text>
   {wide&&<g className="lfo-strip"><rect x={sx0} y={sy} width={sx1-sx0} height="28" rx="3" className="strip" data-role="lfo-strip" data-note={n.id}><title>Its speed over time. Double-click for a point; drag a point up for faster, down for slower.</title></rect>
    <line x1={sx0} x2={sx1} y1={sy+14} y2={sy+14} className="strip-mid"/>{ticks.map((x,i)=><line key={i} x1={x} x2={x} y1={sy+23} y2={sy+27} className="strip-tick"/>)}<path d={sd} className="strip-line"/>
    {spd.map((q,i)=><circle key={i} cx={xOf(n.s+a+q.t)} cy={ys(q.v)} r="3.5" className="strip-point" data-role="lfo-spd" data-note={n.id} data-index={i}><title>{`${fmt(q.v)}× speed here: drag; right-click removes`}</title></circle>)}</g>}
   <rect x={xm-52} y={by} width="38" height="17" rx="3" className="lfo-speed" data-role="lfo-speed" data-note={n.id}><title>Drag sideways for the number of swings (Alt: between whole ones)</title></rect><text x={xm-33} y={by+12} className="lfo-word">{fmt(lfoCycles(n,bpm))}×</text>
   <rect x={xm-10} y={by} width={shape.length*6+12} height="17" rx="3" className="lfo-shape" data-role="lfo-shape" data-note={n.id}><title>The wave: click for the next shape</title></rect><text x={xm-10+(shape.length*6+12)/2} y={by+12} className="lfo-word">{shape}</text>
   {vib.shape===4&&<g className={'lfo-wave'+(waveFor===n.id?' on':'')}><rect x={xm-6+shape.length*6+12} y={by} width="30" height="17" rx="3" className="lfo-shape" data-role="lfo-wave" data-note={n.id}><title>Draw one cycle of the wave</title></rect><path pointerEvents="none" d={(vib.wave&&vib.wave.length?vib.wave:defaultWave()).map((v,i,w)=>`${i?'L':'M'}${(xm-2+shape.length*6+12+i*22/(w.length-1||1)).toFixed(1)},${(by+8.5-v*5.5).toFixed(1)}`).join('')}/></g>}
   <rect x={sx0-3} y={crest(a)+6} width="6" height="14" rx="2" className="lfo-end" data-role="lfo-start" data-note={n.id}><title>Where the LFO begins</title></rect>
   <rect x={sx1-3} y={crest(b)+6} width="6" height="14" rx="2" className="lfo-end" data-role="lfo-end" data-note={n.id}><title>Where the LFO ends</title></rect>
   {(vib.env||[]).length?(vib.env||[]).map((q,i)=><circle key={i} cx={xOf(n.s+a+q.t)} cy={crest(a+q.t)} r="4" className="lfo-env" data-role="env" data-note={n.id} data-index={i}><title>Depth here: drag; right-click removes</title></circle>)
    :[0,1].map(i=><circle key={i} cx={i?sx1:sx0} cy={crest(i?b:a)} r="4" className="lfo-env" data-role="lfo-depth" data-note={n.id} data-index={i}><title>{i?'How deep it is at its end: pull it down for a vibrato that dies away':'How deep it is at its start: pull it down for a vibrato that grows'}</title></circle>)}
  </g>;};
 const handleMarks=(n)=>n.bend.flatMap((q,i)=>['i','o'].filter(sd=>q[sd]).map(sd=>{const px=xOf(n.s+q.t),py=yMid(n.p+q.v),hx=xOf(n.s+q.t+q[sd][0]),hy=yMid(n.p+q.v+q[sd][1]);return <g key={i+sd} className="handle"><line x1={px} y1={py} x2={hx} y2={hy}/><rect x={hx-4} y={hy-4} width="8" height="8" transform={`rotate(45 ${hx} ${hy})`} data-role="handle" data-side={sd} data-note={n.id} data-index={i}><title>Drag to shape the curve (Alt: this side only). Click to remove.</title></rect></g>;}));
 // The bend buttons of the selection, under its first note.
 const quickBar=()=>{const n=byId[sel[0]];if(!n||tool==='stamp'||tool==='cut')return null;const x=xOf(n.s),y=yMid(n.p+Math.min(0,...n.bend.map(q=>q.v)))+thick/2+7;
  return <g className="quick" role="toolbar" aria-label="Bend the selected notes">{[...QUICK,...QUICK_MORE].map((q,i)=><g key={q.id} className={q.dots?'dots':''} transform={`translate(${x+i*29+(q.dots?6:0)},${y})`}><rect width="27" height="20" rx="4" data-role="quick" data-quick={q.id}><title>{q.name}</title></rect><path d={q.d} pointerEvents="none"/></g>)}</g>;};
 const ghost=tool==='stamp'&&hover&&!drag.current?stampChord(doc,hover.pitch,st).pitches:null;
 // The right column holds the rack and, when it is docked, the chord panel; a window too narrow for both lets the chords float.
 const canDock=winW>=1261;const afloat=floating||!canDock;const dockChords=chords&&!afloat;const dock=rackOpen||dockChords;const dockShows=rackOpen&&dockChords?dockTab:dockChords?'chords':'rack';
 const chordDock=chords&&<ChordDock doc={doc} chords={rollChords} after={afterChord} picked={wholeChord?[]:selected.map(n=>n.p)} hear={hear} onDragChord={dragChord} onAddNotes={addChordNotes} onKinds={setChordKinds} len={lenNow} setLen={setChordLen}
  floating={afloat} setFloating={(f)=>{setFloating(f);if(!f)setDockTab('chords');}} canDock={canDock} place={place} setPlace={setPlace} onClose={()=>setChords(false)}/>;
 // Where one note is played on as the next (legato): a small tie under the place they meet.
 const ties=useMemo(()=>legatoChains({...doc,notes:mine}).flatMap(chain=>chain.slice(1).map(n=>({id:n.id,x:n.s,p:n.p+valueAt(n.bend,0)}))),[mine,doc.legato,doc.parts]);
 const toolNow=TOOLS.find(t=>t.id===tool);
 const laneDoc=useMemo(()=>({...doc,notes:mine}),[doc,mine]);
 // The size of the page, and what a narrower or lower window hides (see the end of compose.css): both follow the window as the page sees it.
 const fitsIn=[1399,1260,1099,1060,940,840].filter(w=>winW<=w).map(w=>' mw'+w).join('')+[760,640,560,520].filter(h=>winH<=h).map(h=>' mh'+h).join('');
 const sized=settings.scale===1?undefined:{zoom:settings.scale};// its width and height are shares of the window, which the zoom leaves alone
 const toolTitle=(t)=>`${t.name} (${K[t.id]}): ${t.hint}`;
 return <div className={'app compose compose-app tool-'+tool+(dock?' with-dock':'')+(carry?' carrying':'')+fitsIn} style={sized} data-scale={settings.scale}>
  <SystemDefs/>
  <header className="bar">
   <div className="bar-brand"><span className="brand-icon small"><ProductMark product="compose" size={16}/></span><b>Auto Compose</b></div>
   <div className="segmented tools" role="toolbar" aria-label="Tools">{TOOLS.map(t=>{const Icon=t.icon;return <button key={t.id} type="button" className={tool===t.id?'active':''} aria-pressed={tool===t.id} aria-label={t.name} title={toolTitle(t)} data-tool={t.id} onClick={()=>{setTool(t.id);setHover(null);}}><Icon size={15}/></button>;})}</div>
   <div className="bar-group history"><button type="button" className="icon-button" aria-label="Undo" title="Undo (Ctrl+Z)" disabled={!history.current.past.length&&!dragStart.current} onClick={undo}><Undo2 size={15}/></button><button type="button" className="icon-button" aria-label="Redo" title="Redo (Ctrl+Y)" disabled={!history.current.future.length} onClick={redo}><Redo2 size={15}/></button></div>
   <div className="bar-space"/>
   <div className="transport"><button type="button" className={'play '+(live.internal&&!live.paused?'on':'')+(live.paused?' held':'')} aria-pressed={live.internal&&!live.paused} aria-label={live.internal&&!live.paused?'Pause the clip':live.paused?'Go on playing':'Play the clip'} title={live.internal&&!live.paused?'Pause: hold the clip where it is (Space)':live.paused?'Go on from here (Space)':'Play the clip without the host, from the start marker in the ruler (Space)'} data-id="play" disabled={live.host} onClick={playPause}>{live.internal&&!live.paused?<Pause size={13}/>:<Play size={14}/>}</button>
    <button type="button" className="icon-button stop" aria-label="Stop the clip" title="Stop, and go back to the start marker (Shift + Space). Esc stops every note." data-id="stop" disabled={live.host||!live.internal} onClick={()=>play(false)}><Square size={12}/></button>
    <div className="position" aria-live="off"><b>{live.beat>=0?fmtBeat(live.beat,doc):fmtBeat(start,doc)}</b><small>{status}</small></div>
    <TempoBox tempo={doc.tempo} host={live.host} bpm={bpm} onCommit={v=>setClip({tempo:v})}/>
    <button type="button" className={'icon-button '+(doc.loop?'on':'')} aria-pressed={!!doc.loop} aria-label="Repeat the clip" title="Repeat the clip when it reaches its end" data-id="loop" onClick={()=>setClip({loop:!doc.loop})}><Repeat size={14}/></button>
    <button type="button" className={'icon-button '+(doc.metro?'on':'')} aria-pressed={!!doc.metro} aria-label="Metronome" title="Metronome: a tick on every beat while the clip plays by itself (the host has its own)" data-id="metro" onClick={()=>setClip({metro:!doc.metro})}><svg viewBox="0 0 20 20" width="15" height="15" aria-hidden="true" className="product-mark"><path d="M7.2 3.5h5.6L15.5 16.5h-11z"/><path d="M10 13.5 14.6 5"/></svg></button></div>
   <div className="bar-group"><button type="button" className={'text-button chords-toggle'+(chords?' lit':'')} aria-pressed={chords} aria-label="Chords" title="Chords: the chord wheel, what could come next, and chords from the notes you select" onClick={()=>{setChords(c=>!c);setDockTab('chords');}}><Music size={14}/><span>Chords</span></button>
    <button type="button" className={'text-button rack-toggle'+(rackOpen?' lit':'')} aria-pressed={rackOpen} aria-label="Instruments" title="Instruments: what makes the clip sound (the piano, or VST3 instruments of yours)" onClick={()=>{setRackOpen(o=>!o);setDockTab('rack');}}><KeyboardMusic size={14}/><span>Instruments</span></button>
    <button type="button" className={'text-button midi-open'+(panel==='output'?' lit':'')+(overRange?' warn':'')} aria-expanded={panel==='output'} aria-label="MIDI" title="MIDI files, and what the host is sent. To put notes on a track of your DAW, select them and drag them out of this window." data-id="midi" onClick={()=>setPanel(p=>p==='output'?null:'output')}><FileMusic size={14}/><span>MIDI</span></button>
    <button type="button" className={'icon-button '+(panel==='keys'?'on':'')} aria-pressed={panel==='keys'} aria-label="Keys and gestures" title="Keys and gestures (?)" onClick={()=>setPanel(p=>p==='keys'?null:'keys')}><Keyboard size={15}/></button></div>
  </header>
  <PartsStrip doc={doc} part={partId} setPart={choosePart} change={setDoc} rack={rack} onAdd={newPart} onDuplicate={copyPart} onRemove={dropPart} onDragOut={dragOut} outside={outside} arrange={arrange} setArrange={(v)=>{setArrangeWanted(v);keepSettings({arrange:v});}} start={start} say={say}>
   <div className="bar-group"><Dropdown id="sig" label="" compact value={Math.max(0,SIGNATURES.findIndex(s=>s[0]===sigNow[0]&&s[1]===sigNow[1]))} choices={SIGNATURES.map(s=>`${s[0]}/${s[1]}`)} onChange={i=>{const s=SIGNATURES[i],b=barAt(doc,start);setDoc(d=>setSigAt(d,s,start));if(b.index>0)say(`${s[0]}/${s[1]} from bar ${b.index+1} on (the bar of the start marker). With the marker in bar 1 it is the signature of the whole clip.`);}}/></div>
   <div className="bar-group"><Dropdown id="snap" label="" compact value={Math.max(0,SNAPS.findIndex(s=>s.id===doc.snap))} choices={SNAPS.map(s=>s.name)} onChange={i=>setClip({snap:SNAPS[i].id})}/>
    <button type="button" className={'icon-button '+(doc.bendSnap?'on':'')} aria-pressed={!!doc.bendSnap} aria-label="Snap bends to notes" title="Pitch snap: bends land on notes of the scale (hold Ctrl to land between them)" onClick={()=>setClip({bendSnap:!doc.bendSnap})}><Magnet size={15}/></button></div>
   <div className="bar-group scale"><Dropdown id="key" label="" compact value={doc.key||0} choices={KEYS} onChange={i=>setClip({key:i})}/><Dropdown id="scale" label="" compact value={scaleIndex} choices={[...SCALES.map(s=>s.name),...myScales.map(s=>`Yours · ${s.name}`),'Your scales…']} onChange={chooseScale}/></div>
  </PartsStrip>
  <div className="work">
   <div className="roll-wrap">
    <div className="roll" ref={scroller} onScroll={onScroll}>
     <div className="roll-content" style={{width:KEYS_W+W,height:RULER_H+headH+H,gridTemplateRows:`${RULER_H}px ${arrH?arrH+'px ':''}${trackH?TRACK_H+'px ':''}auto`}}>
      <div className="corner"/>
      <svg className="ruler" width={W} height={RULER_H} role="slider" aria-label="Clip length" aria-valuenow={doc.length} data-start={start} onPointerDown={onRuler} onPointerMove={onRuler} onPointerUp={onRulerUp} onPointerCancel={onRulerUp} onContextMenu={e=>e.preventDefault()}><title>Click: where Play starts. Drag: a stretch that repeats. Right-click: neither. Drag the flag: where the clip ends.</title>{lines.map(b=><g key={b.index}><line x1={xOf(b.beat)+.5} x2={xOf(b.beat)+.5} y1="8" y2={RULER_H}/>{(b.sig[0]*4/b.sig[1]*zoom.x>=26||b.index%2===0||b.change)&&<text x={xOf(b.beat)+6} y="16">{b.index+1}</text>}{b.change&&<text x={xOf(b.beat)+10+String(b.index+1).length*7} y="16" className="sig-mark" data-sig={b.index}>{b.sig[0]}/{b.sig[1]}<title>{`${b.sig[0]}/${b.sig[1]} from this bar on. Right-click takes the change away.`}</title></text>}</g>)}<rect x={xOf(doc.length)} y="0" width={Math.max(0,W-xOf(doc.length))} height={RULER_H} className="beyond"/><path d={`M${xOf(doc.length)-7},4 h7 v9 z`} className="loop-end"/>{loopR[1]>loopR[0]&&<rect x={xOf(loopR[0])} y={RULER_H-6} width={Math.max(2,xOf(loopR[1])-xOf(loopR[0]))} height="5" rx="2" className="loop-band" data-id="loopBand"/>}<path d={`M${xOf(start)},${RULER_H-9} l5,4.5 l-5,4.5 z`} className="start-mark"/></svg>
      {arrange&&<><div className="corner track-corner arr-corner" style={{top:RULER_H}} title="The parts as blocks in time">Parts</div><Arrange doc={doc} part={partId} setPart={choosePart} change={setDoc} zoomX={zoom.x} W={W} tool={tool} say={say} onDragOut={dragOut} outside={outside}/></>}
      {rollChords.length>0&&<><div className="corner track-corner" style={{top:RULER_H+arrH}} title="The chords the roll holds">Chords</div><ChordTrack top={RULER_H+arrH} doc={doc} blocks={rollChords} sel={sel} onPick={(c)=>{setSel(c.ids);setPoint(null);hear(c.pitches);}} onRemove={(c)=>remove(c.ids)} zoomX={zoom.x} W={W} drop={carry&&carry.over==='track'?carry:null} bar={bar}/></>}
      <svg className="keys" width={KEYS_W} height={H} role="group" aria-label="Piano">{rows.map(p=><g key={p} onPointerDown={()=>post({type:'preview',pitch:p})}><rect x="0" y={yOf(p)} width={isBlack(p)?KEYS_W*.62:KEYS_W} height={zoom.y} className={(isBlack(p)?'black':'white')+(scaleLocked&&!inScale(doc,p)?' out':'')}/>{p%12===0&&<text x={KEYS_W-6} y={yOf(p)+zoom.y-4}>{pitchName(p)}</text>}</g>)}</svg>
      <svg className="grid" width={W} height={H} style={{'--note-rgb':hueOf(partId)}} role="application" aria-label="Piano roll" onPointerDown={onDown} onPointerMove={onMove} onPointerUp={onUp} onPointerCancel={onUp} onPointerLeave={()=>{if(!drag.current&&hover)setHover(null);}} onContextMenu={onMenu} onAuxClick={e=>e.preventDefault()}>
       <defs>{segs.map((s,k)=>{const {u,sub}=gridIn(s);return <pattern key={k} id={k?'bars'+k:'bars'} x={s.beat*zoom.x} width={zoom.x*s.len} height={H} patternUnits="userSpaceOnUse">{Array.from({length:Math.round(s.len/sub)},(_,i)=><line key={i} x1={i*sub*zoom.x+.5} x2={i*sub*zoom.x+.5} y1="0" y2={H} className={i===0?'bar-line':Math.abs(i*sub/u-Math.round(i*sub/u))<1e-6?'beat-line':'sub-line'}/>)}</pattern>;})}</defs>
       {rows.map(p=>{const out=scaleLocked&&!inScale(doc,p);return (isBlack(p)||out||p%12===0)?<rect key={p} x="0" y={yOf(p)} width={W} height={zoom.y} className={'row'+(isBlack(p)?' black':'')+(out?' out':'')+(p%12===0?' c':'')}/>:null;})}
       {segs.map((s,k)=>{const x0=s.beat*zoom.x,x1=k<segs.length-1?segs[k+1].beat*zoom.x:W;return <rect key={k} x={x0} y="0" width={Math.max(0,x1-x0)} height={H} fill={`url(#${k?'bars'+k:'bars'})`} pointerEvents="none"/>;})}
       <rect x={xOf(doc.length)} y="0" width={Math.max(0,W-xOf(doc.length))} height={H} className="beyond" pointerEvents="none"/>
       {loopR[1]>loopR[0]&&<rect x={xOf(loopR[0])} y="0" width={Math.max(2,xOf(loopR[1])-xOf(loopR[0]))} height={H} className="loop-shade" pointerEvents="none"/>}
       {start>0&&<line x1={xOf(start)+.5} x2={xOf(start)+.5} y1="0" y2={H} className="start-line" pointerEvents="none"/>}
       {ghosts.map(o=><path key={o.key} d={linePath(o.n)} className={'ghost'+(o.again?' again':'')+(sounding.has(o.part)?'':' silent')} style={{strokeWidth:thick,'--note-rgb':hueOf(o.part)}} data-role="ghost" data-part={o.part} data-note={o.n.from??o.n.id} data-again={o.again?1:undefined}><title>{`${partById(doc,o.part).name}${o.again?' (repeated)':''}: press to edit this part`}</title></path>)}
       {gone.map(o=><g key={o.key} className="note-gone" style={{'--note-rgb':o.hue}} pointerEvents="none" aria-hidden="true"><path d={o.d} className="gone-body" style={{strokeWidth:o.w}}/>{o.sparks.map((s,i)=><circle key={i} cx={s.x.toFixed(1)} cy={s.y.toFixed(1)} r={s.r.toFixed(2)} className="gone-spark" style={{'--dx':`${s.dx.toFixed(1)}px`,'--dy':`${s.dy.toFixed(1)}px`,animationDelay:`${s.delay}ms`}}/>)}</g>)}
       {mine.map(n=>{const on=sel.includes(n.id);const d=linePath(n),bd=bodyPath(n);const x0=xOf(n.s),x1=xOf(n.s+n.l);const alone=on&&sel.length===1;const bent=hasLine(n);const fresh=born.has(n.id);return <g key={n.id} className={'note'+(on?' selected':'')+(bent?' bent':'')+(n.ch?' chord-note':'')+(fresh?' born':'')} data-id={n.id}>
        <path d={bd} className="note-shade" style={{strokeWidth:thick}} pointerEvents="none"/>
        <path d={bd} className="note-edge" style={{strokeWidth:thick+2}} pointerEvents="none"/>
        {on&&<path d={bd} className="note-ring" style={{strokeWidth:thick+3.5}} pointerEvents="none"/>}
        <path d={bd} className="ribbon" style={{strokeWidth:thick,strokeOpacity:.62+.38*n.v}} data-note={n.id} data-role="body"/>
        {thick>=8&&<path d={bd} className="sheen" style={{strokeWidth:Math.max(1,thick*.16),transform:`translateY(${(-thick*.24).toFixed(1)}px)`}} pointerEvents="none"/>}
        {fresh&&<circle cx={x0} cy={yMid(n.p+startValue(n))} r={thick/2+1} className="note-spark" pointerEvents="none"/>}
        {zoom.y>=14&&x1-x0>40&&<text x={x0+7} y={yMid(n.p+labelTop(n))-thick/2-4} className="note-name">{pitchName(n.p)}</text>}
        {alone&&lfoMarks(n)}
        {showPoints&&<g className="nodes">
         {alone&&handleMarks(n)}
         {n.bend.map((q,i)=>{if(q.t<=1e-9||q.t>=n.l-1e-9)return null;const chosen=(point&&point.id===n.id&&point.index===i)||pts.some(q=>q.id===n.id&&q.index===i);return <circle key={i} cx={xOf(n.s+q.t)} cy={yMid(n.p+q.v)} r={chosen?6:4.5} className={'point'+(chosen?' selected':'')} data-role="point" data-note={n.id} data-index={i}><title>{`${q.v>0?'+':''}${q.v} st`}</title></circle>;})}
         <circle cx={x0} cy={yMid(n.p+startValue(n))} r="4.5" className={'end start'+(point&&point.id===n.id&&point.index===0&&n.bend.length&&n.bend[0].t<=1e-9?' selected':'')} data-role="start" data-note={n.id}><title>Up or down: the pitch the note starts on. Sideways: where it starts.</title></circle>
         <circle cx={x1} cy={yMid(n.p+endValue(n))} r="4.5" className={'end'+(point&&point.id===n.id&&n.bend.length&&point.index===n.bend.length-1&&n.bend[n.bend.length-1].t>=n.l-1e-9?' selected':'')} data-role="end" data-note={n.id}><title>Sideways for the length, up or down for the pitch it ends on</title></circle>
         {alone&&tool!=='cut'&&tool!=='stamp'&&tool!=='listen'&&<><rect x={x1+5} y={yMid(n.p+endValue(n))-9} width={14} height={18} className="extend-hit" data-role="extend" data-note={n.id}><title>Drag: the note goes on to another pitch, without a new attack</title></rect><path d={`M${x1+9},${yMid(n.p+endValue(n))-5} l5,5 l-5,5`} className="extend"/></>}
        </g>}
       </g>;})}
       {carry&&carry.over==='roll'&&carry.items.flatMap((it,i)=>it.pitches.map((p,k)=><rect key={'c'+i+':'+k} x={xOf(carry.beat+i*lenNow)+.5} y={yOf(clamp(p+carry.lift,BOTTOM,TOP))+2.5} width={Math.max(4,lenNow*zoom.x-1)} height={Math.max(3,zoom.y-5)} rx="2" className="stamp-ghost" pointerEvents="none"/>))}
       {ties.map(t=><path key={'t'+t.id} d={`M${xOf(t.x)-6},${yMid(t.p)+thick/2+2} q6,6 12,0`} className="tie" pointerEvents="none"><title>Played on from the note before it, without a new attack</title></path>)}
       {ghost&&ghost.map((p,i)=><rect key={i} x={xOf(hover.beat)+.5} y={yOf(p)+2.5} width={Math.max(4,stampLen.current*zoom.x-1)} height={Math.max(3,zoom.y-5)} rx="2" className="stamp-ghost" pointerEvents="none"/>)}
       {sel.length>0&&tool!=='listen'&&quickBar()}
       {heard&&<g className="heard" pointerEvents="none"><line x1={xOf(heard.beat)+.5} x2={xOf(heard.beat)+.5} y1="0" y2={H}/>{heard.name&&<text x={xOf(heard.beat)+9} y={Math.max(16,heard.y-14)}>{heard.name}</text>}</g>}
       {marquee&&<rect x={marquee.x} y={marquee.y} width={marquee.w} height={marquee.h} className="marquee" pointerEvents="none"/>}
       {tip&&<text x={tip.x} y={tip.y} className="tip" pointerEvents="none">{tip.text}</text>}
       <g ref={playhead} className="playhead" style={{opacity:0}} pointerEvents="none"><line x1=".5" x2=".5" y1="0" y2={H}/></g>
      </svg>
     </div>
    </div>
    {tool==='stamp'&&<StampCard doc={doc} st={st} setSt={setSt} root={hover?hover.pitch:60}/>}
    <SideTools tools={SIDE} open={pop} setOpen={setPop} opts={opts} run={run} can={canRun} mpe={doc.mode==='mpe'} keys={K} top={Math.min(RULER_H+headH+12,170)}/>
    <div className="zoom" role="group" aria-label="View" style={{bottom:laneHeight+40}}><button type="button" aria-label="Zoom out" title="Zoom out (Ctrl+wheel)" onClick={()=>zoomBy(1/1.3,1)}><ZoomOut size={14}/></button><button type="button" aria-label="Zoom in" title="Zoom in (Ctrl+wheel; Alt+wheel for the rows)" onClick={()=>zoomBy(1.3,1)}><ZoomIn size={14}/></button><button type="button" className="word" aria-label="Fit the notes" title="Fit the notes, or the selection (Z)" onClick={fit}>Fit</button></div>
    {menu&&<ul className="menu" role="menu" style={{left:menu.x,top:menu.y}}>{menu.items.map(it=><li key={it.label} role="none"><button type="button" role="menuitem" disabled={!!it.off} onClick={()=>{setMenu(null);it.run();}}><span>{it.label}</span>{it.key&&<kbd>{it.key}</kbd>}</button></li>)}</ul>}
    {!doc.notes.length&&!chords&&<div className="empty" aria-live="polite"><b>An empty clip</b><ul><li><Pencil size={14}/><span><em>Notes</em> Click in the roll to place a note and hear it; keep dragging for its length. Right-click a note to delete it, right-drag to erase.</span></li><li><Spline size={14}/><span><em>Bend</em> Select a note and press one of the buttons under it. Pull an end up or down for a glide; Alt + drag a stretch to curve it.</span></li><li><Music size={14}/><span><em>Chords</em> Open Chords for the chord wheel. Select a note or two in the roll and it shows the chords they can become.</span></li><li><KeyboardMusic size={14}/><span><em>Sound</em> The piano plays what you draw. Add an instrument of your own under Instruments.</span></li></ul><button type="button" className="text-button" onClick={importMidi}><Upload size={13}/> Read a MIDI file</button></div>}
    <div className="lane" style={{gridTemplateRows:`26px ${laneHeight}px`}}>
     <div className="lane-grip" role="separator" aria-orientation="horizontal" aria-label="Height of the expression panel" onPointerDown={onGrip} onPointerMove={onGrip}/>
     <div className="lane-head"><Segmented ariaLabel="Lane" size="sub" value={lane} onChange={setLane} items={lanes}/>{lane==='cc'&&<Dropdown id="ccNumber" label="" compact value={CONTROLLERS.indexOf(ccOf(doc))} choices={CONTROLLERS.map(c=>`${c.name} (CC ${c.n})${ccUsed.has(c.n)?' •':''}`)} onChange={i=>{if(turnLane(docRef.current,CONTROLLERS[i].n)===null){say('A clip plays four controllers at once. Clear the lines of one of them first.');return;}setDoc(d=>turnLane(d,CONTROLLERS[i].n)||d);if(ccUsed.size>(ccUsed.has(CONTROLLERS[i].n)?1:0))say('What is drawn for the other controllers goes on sounding (a dot marks them in the list).');}}/>}<span className={'hint-line'+(notice?' said':'')} role="status">{notice||toolNow.hint}</span></div>
     <div className="lane-gutter"/>
     <div className="lane-body"><div className="lane-inner" ref={laneInner} style={{width:W}}>
      <Lane kind={lane} name={lane==='cc'?ccOf(doc).name:undefined} doc={laneDoc} sel={sel} H={laneHeight} W={W} xOf={xOf} zoom={zoom} grid={g} patch={patch} endGesture={endGesture} setSel={setSel}/>
      <div ref={lanePlayhead} className="lane-playhead" style={{opacity:0}}/>
     </div></div>
    </div>
    {panel==='output'&&<MidiPanel doc={doc} setClip={setClip} message={live.message} overRange={overRange} importMidi={importMidi} exportMidi={()=>exportMidi()} newClip={newClip} onClose={()=>setPanel(null)}/>}
    {panel==='keys'&&<HelpPanel gestures={gesturesFor(K)} settings={settings} change={keepSettings} follow={follow} setFollow={setFollow} onKey={setKey} onResetKeys={()=>keepSettings({keys:{}})} onClose={()=>setPanel(null)}/>}
    {panel==='scale'&&<ScalePanel doc={doc} mine={settings.scales} onUse={useScale} onSave={saveScale} onDelete={(name)=>keepSettings({scales:settingsRef.current.scales.filter(s=>s.name!==name)})} onClose={()=>setPanel(null)}/>}
    {waveFor!==null&&byId[waveFor]&&hasLfo(byId[waveFor])&&byId[waveFor].vib.shape===4&&sel.length===1&&sel[0]===waveFor&&<WaveEditor note={byId[waveFor]} patch={patch} endGesture={endGesture} onClose={()=>setWaveFor(null)}/>}
    {afloat&&chordDock}
   </div>
   {dock&&<div className="dock">
    {rackOpen&&dockChords&&<Segmented ariaLabel="Side column" size="sub" value={dockTab} onChange={setDockTab} items={[{id:'rack',label:'Instruments'},{id:'chords',label:'Chords'}]}/>}
    {dockShows==='rack'?<Rack rack={rack} plugins={plugins} volume={volume} peak={0} meters={meters.current} send={sendRack} askPlugins={askPlugins} setVolume={setVolume} outs={native?outs:[2]} scanning={scanning} onClose={()=>setRackOpen(false)}/>:chordDock}
   </div>}
  </div>
  {carry&&<div className={'carry'+(carry.over?' over':'')} style={{left:carry.x+14,top:carry.y+12}} aria-hidden="true"><b>{carry.name}</b><small>{carry.over==='roll'?'Drop: its notes here':carry.over==='track'?(carry.block>=0?'Drop: in place of this chord':'Drop: its notes from this bar'):'Into the roll'}</small></div>}
 </div>;
}
// The tempo of the clip's own transport. While the host plays, the host's tempo is shown and cannot be set here.
function TempoBox({tempo,host,bpm,onCommit}){
 const [own,setOwn]=useState(null);const commit=()=>{if(own===null)return;const v=parseFloat(own);if(isFinite(v))onCommit(clamp(Math.round(v),20,400));setOwn(null);};
 return <label className="num-box tempo" data-id="tempo" title={host?'The tempo of the host':'The tempo when the clip plays by itself; with the host, the host sets it'}><input type="text" inputMode="decimal" aria-label="Tempo" disabled={host} value={host?String(Math.round(bpm)):own!==null?own:String(tempo)} onChange={e=>setOwn(e.target.value)} onFocus={e=>e.target.select()} onBlur={commit} onKeyDown={e=>{if(e.key==='Enter'){commit();e.currentTarget.blur();}else if(e.key==='Escape'){setOwn(null);e.currentTarget.blur();}e.stopPropagation();}}/><em>BPM</em></label>;
}
createRoot(document.getElementById('root')).render(<App/>);
