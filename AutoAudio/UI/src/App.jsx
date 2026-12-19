// Auto Mixer / Auto Master interface, UI bridge version 7 (product 3.2.2).
// Bridge 7: `mixScope` ('track' | 'group' | 'song') in the state; the page sends {type:'scope', value}.
// Auto Mixer is two tools behind two tabs: vocal mixing and instrument mixing. A new instance opens
// on a landing page that asks which of the two the track is; after that the tabs at the top switch
// between them, and each has its own deck, its own controls and its own modules.
// The audio decides by default; the page adds a steering layer on top of the automatic plan.
// Main page: header; on the left the tonal-balance graph (real input / output spectra with the
// actual EQ response) over the metering strip; on the right the automatic card (state, action,
// then on a track the modules at work on this track, on the master the loudness against its goal,
// and three facts, the third of which on a track is the whole song); below, the macro deck. Nothing on it changes size while audio
// plays: every part that comes and goes has a place that is kept for it. The reasons behind each
// decision are on the result page (header button) and in each module of the workspace, not on
// the main page. Advanced / Expert add one button that opens the workspace: Controls | Modules,
// a card strip and one controller box with the graph, the controls and the module's reasons.
import React,{useState,useEffect,useRef,useCallback,useMemo} from 'react';
import {createRoot} from 'react-dom/client';
import {Sparkles,Undo2,Power,Square,MicVocal,Guitar,ArrowRight,ShieldCheck,Lock,Unlock,FileAudio,X,RotateCcw,SlidersHorizontal,LayoutGrid,Microscope,Waves,ChevronLeft,ChevronRight,FileText,AudioLines,Layers2,Disc3} from 'lucide-react';
import './style.css';
import {BRIDGE,PRODUCT,native,fmt,fmtHz,fmtDb,clamp} from './bridge.js';
import {RotaryKnob,Dropdown,Toggle,Segmented,StatusDot,LevelMeter,MeterScale,GRMeter,usePeakHold,Readout,ProductMark,SystemDefs,LoudnessScale} from './system/components.jsx';
import {EqGraph,DynEqGraph,MultibandGraph,CompressorGraph,LimiterPanel,StereoPanel,LevelPanel,EQ_NODES,DYN_BANDS,DYN_COLORS} from './editors.jsx';
import FIELD_TABLE from './fields.json';
if(native){const report=(message)=>{try{window.__JUCE__.backend.emitEvent('command',{type:'error',message:String(message).slice(0,500)});}catch(e){}};window.addEventListener('error',e=>report(e.message+' @'+(e.filename||'')+':'+(e.lineno||0)));window.addEventListener('unhandledrejection',e=>report('unhandled rejection: '+(e.reason&&e.reason.message||e.reason)));}
// ------------------------------------------------------------------ tables
const ROLES=['Auto','Vocal','Drums','Bass','Guitar','Keys','Strings','Percussion','Texture','Effects','Full mix'];
const STYLES=['Auto','Transparent','Balanced','Warm','Punchy','Wide','Dynamic','Loud'];
const PROFILES=['Auto','Streaming','Video','Apple Music','Club','Radio','Dynamic acoustic','Classical','Film / broadcast','Short-form','Custom'];
const GROUPS=FIELD_TABLE.groups;
const GROUP_NAMES={repair:'Repair',hum:'Hum removal',gain:'Gain',eq:'Equaliser',dynamicEq:'Dynamic EQ',expander:'Expander',rider:'Level rider',transient:'Transient shaper',compressor:'Compressor',multiband:'Multiband',glue:'Glue',saturation:'Saturation',deesser:'De-esser',space:'Room',delay:'Tempo delay',stereo:'Stereo',output:'Output',limiter:'Limiter'};
const GROUP_HINTS={repair:'De-click and de-clip with 2 ms lookahead',hum:'Four notches on the mains fundamental and harmonics',gain:'Level decision and DC filter',eq:'Static corrective and tonal filters',dynamicEq:'Self-triggered cuts for resonances, plosives, masking and harshness',expander:'Downward expansion between phrases',rider:'Phrase-level level riding',transient:'Attack emphasis from the onset envelope',compressor:'Broadband peak control',multiband:'Three-band control with adaptive crossovers',glue:'Slow broadband bus glue',saturation:'Harmonic saturation with unity small-signal gain',deesser:'Sibilance control 5–9.5 kHz',space:'Ducked algorithmic room',delay:'Tempo-synchronised, ducked delay',stereo:'Width, low mono, high-band width and pan',output:'Output trim and soft clip',limiter:'4x oversampled true-peak limiting'};
const REASON_KEYS={repair:['click','clipped','reconstructed','full scale'],hum:['hum'],gain:['level','gain','headroom','lowered','lifted'],eq:['pass','shelf','bell','treble','dark','bright','low-mid','slope','low end','tonal'],dynamicEq:['persistent','resonan','masking','plosive','harsh','calm'],expander:['noise floor','expansion'],rider:['riding','phrase'],transient:['attack','onset','sharpened'],compressor:['peaks','ratio','crest','release','compression'],multiband:['three-band','crossover','stabilised','low band'],glue:['glue'],saturation:['harmonic','saturation'],deesser:['sibilance'],space:['room','ambience'],delay:['delay'],stereo:['image','correlation','mono','width','placed','narrow'],output:['soft clip','reserve'],limiter:['ceiling','limiter','loudness goal','loud','drive']};
const NEUTRAL={scAmount:1,scDepth:6,hpf:20,lpf:20000,midHz:350,bodyHz:120,lowHz:180,presenceHz:3000,highHz:6000,airHz:12000,attack:20,release:160,width:1,highWidth:1,expandThreshold:-70,ceiling:-1,target:-14,spaceDecay:.5,ratio:1,lowBandRatio:1,glueRatio:1,lowComp:1,midComp:1,highComp:1,dyn1Hz:500,dyn2Hz:2000,dyn3Hz:6000,calmHz:3500,dyn1Q:2,dyn2Q:2,dyn3Q:2,calmQ:1.2,dyn1Threshold:-12,dyn2Threshold:-12,dyn3Threshold:-12,calmThreshold:-9,eqOn:1,compOn:1,spaceOn:1,widthOn:1,limiterOn:1,truePeak:1};
// Stages that exist in only one product (Dsp.h / PluginProcessor.cpp): hidden in the other.
const HIDDEN_GROUPS={master:['space','delay'],mixer:['limiter','glue']};
const HIDDEN_FIELDS={master:['pan','multibandOn','sidechain','scAmount','scDepth'],mixer:['softClip']};
// Vocal and instrument mixing (bridge 6): what each tab shows. A voice has no transient shaper; an
// instrument has no de-esser and is never given the role of a voice.
const KIND_HIDDEN_GROUPS={vocal:['transient'],instrument:['deesser'],'':[]};
const KIND_DECK={vocal:[['intensity'],['focus','Presence'],['warmth','Body'],['air'],['deEss'],['reverb','Room']],instrument:[['intensity'],['focus'],['punch'],['warmth'],['width'],['air']]};
const KIND_LABELS={vocal:{focus:'Presence',warmth:'Body',reverb:'Room'},instrument:{},'':{}};
// The two knobs of the Custom delivery profile: short names, their units say the rest.
const MASTER_LABELS={targetLufs:'Goal',ceiling:'Ceiling'};
// The two tools: the tab each has in the header, and how the landing page names it.
const KINDS=[{id:'vocal',label:'Vocal mixing',icon:MicVocal,name:'A voice',line:'Lead and backing vocals, spoken word',key:'V'},{id:'instrument',label:'Instrument mixing',icon:Guitar,name:'An instrument',line:'Drums, bass, guitars, keys, synths, strings, loops',key:'I'}];
// What the instance stands on (bridge 7): one track, a bus that carries a group of tracks, or the bus that carries the whole song.
const SCOPES=[{id:'track',label:'One track',icon:AudioLines,title:'One track: this instance mixes the track it is on, and balances it with the other tracks that carry an Auto Mixer'},{id:'group',label:'A group',icon:Layers2,title:'A group of tracks: put this instance on the bus the group plays through. It hears the tracks together and mixes their sum: what builds up between them, how they hold together'},{id:'song',label:'The whole song',icon:Disc3,title:'The whole song: put this instance on the mix bus, before Auto Master. It balances the tone of the sum, holds it together and leaves headroom; the loudness is left to Auto Master'}];
// Modules whose values form a table (rows = bands, columns = parameters): one knob per cell.
const EQ_COLOR=Object.fromEntries(EQ_NODES.map(n=>[n.id,n.color]));
const MATRIX={
 eq:{select:'eq',blocks:[{cols:['Frequency','Gain'],rows:[['hpf','High-pass',['hpf',null]],['low','Low shelf',['lowHz','lowDb']],['body','Body',['bodyHz','bodyDb']],['mid','Mid',['midHz','midDb']]]},{cols:['Frequency','Gain'],rows:[['presence','Presence',['presenceHz','presenceDb']],['high','High shelf',['highHz','highDb']],['air','Air',['airHz','airDb']],['lpf','Low-pass',['lpf',null]]]}],color:id=>EQ_COLOR[id]},
 dynamicEq:{select:'dyn',blocks:[{cols:['Frequency','Q','Depth','Trigger'],rows:[['band1','Band 1',['dyn1Hz','dyn1Q','dyn1Depth','dyn1Threshold']],['band2','Band 2',['dyn2Hz','dyn2Q','dyn2Depth','dyn2Threshold']],['band3','Band 3',['dyn3Hz','dyn3Q','dyn3Depth','dyn3Threshold']],['calm','Calm',['calmHz','calmQ','calmDepth','calmThreshold']]]}],color:id=>DYN_COLORS[['band1','band2','band3','calm'].indexOf(id)]}};
// How a module's values are grouped in its controller box (everything else: one row of all values).
const FIELD_ROWS={eq:[['Filters',['hpf','lpf']],['Shelves',['lowHz','lowDb','highHz','highDb','airHz','airDb']],['Bells',['bodyHz','bodyDb','midHz','midDb','presenceHz','presenceDb']]],multiband:[[null,['crossLow','crossHigh','lowBandRatio']],[null,['lowComp','midComp','highComp']]],compressor:[[null,['threshold','ratio','attack']],[null,['release','scAmount','scDepth']]],limiter:[['Limiter',['ceiling','target','peakReserve']]],stereo:[['Image',['width','highWidth','pan']]]};
const MIXER_GROUPS={
 instrument:[{id:'character',name:'Character',hint:'Presence, attack, weight and air',knobs:['focus','punch','warmth','air']},{id:'space',name:'Space',hint:'Room and tempo delay',knobs:['reverb','delay']},{id:'level',name:'Level & Image',hint:'Amount, width, trims, pan and filters',knobs:['intensity','width','input','output'],fields:['pan','hpf','lpf'],toggles:['dcFilter']},{id:'source',name:'Source',hint:'Kind of instrument and reference',selects:['role'],reference:true}],
 vocal:[{id:'character',name:'Voice',hint:'Presence, body, air and sibilance',knobs:['focus','warmth','air','deEss']},{id:'space',name:'Space',hint:'Room and tempo delay',knobs:['reverb','delay']},{id:'level',name:'Level & Image',hint:'Amount, width, trims, pan and filters',knobs:['intensity','width','input','output'],fields:['pan','hpf','lpf'],toggles:['dcFilter']},{id:'source',name:'Reference',hint:'A recording to steer toward',reference:true}]};
const HIDDEN_CHOICES={role:[1]};// "Vocal" is not a kind of instrument: the Vocal mixing tab is
const MASTER_GROUPS=[{id:'tone',name:'Tone',hint:'Shelves, bells, air and filters',knobs:['low','mid','midHz','high','presence','body','air'],fields:['hpf','lpf']},{id:'dynamics',name:'Dynamics & Loudness',hint:'Drive, control, calm, thickness',knobs:['intensity','loud','dynamics','calm','thick','lowComp','midComp','highComp']},{id:'image',name:'Stereo & Output',hint:'Width, trims, limiter switches',knobs:['width','input','output'],selects:['monoBass','dither'],toggles:['truePeak','softClip','limiter','dcFilter','unity']},{id:'direction',name:'Direction',hint:'Style, delivery, reference',selects:['style','profile'],custom:['targetLufs','ceiling'],reference:true}];
// ------------------------------------------------------------------ preview data (design preview only)
const control=(id,name,lo,hi,def,unit='',extra={})=>({id,name,lo,hi,value:def,default:def,unit,toggle:false,...extra});
const previewControls=(master)=>[
 control('intensity','Intensity',0,2,1,'x'),control('input','Input trim',-12,12,0,'dB'),control('output','Output trim',-12,master?0:12,0,'dB'),
 control('width','Width',-1,1,0),control('air','Air',-1,1,0),control('dcFilter','DC filter',0,1,0,'',{toggle:true}),
 ...(master?[
  control('style','Style',0,7,0,'',{choices:STYLES}),control('profile','Delivery profile',0,10,0,'',{choices:PROFILES}),
  control('targetLufs','Custom loudness',-30,-5,-14,'LUFS'),control('ceiling','Custom ceiling',-3,0,-1,'dBTP'),
  control('loud','Loud',-6,6,0,'dB'),control('low','Low',-6,6,0,'dB'),control('mid','Mid',-6,6,0,'dB'),control('midHz','Mid frequency',100,8000,800,'Hz'),
  control('high','High',-8,8,0,'dB'),control('presence','Presence',-1,1,0),control('body','Body',-1,1,0),control('calm','Calm',0,1,0),
  control('dynamics','Dynamics',-1,1,0),control('lowComp','Low band',0,2,1,'x'),control('midComp','Mid band',0,2,1,'x'),control('highComp','High band',0,2,1,'x'),
  control('thick','Thick',0,1,0),control('monoBass','Mono bass',0,2,0,'',{choices:['Auto','On','Off']}),control('dither','Dither',0,2,0,'',{choices:['Off','16 bit','24 bit']}),control('truePeak','True-peak limiting',0,1,1,'',{toggle:true}),
  control('unity','Loudness-matched compare',0,1,0,'',{toggle:true}),control('softClip','Soft clip',0,1,0,'',{toggle:true}),control('limiter','Limiter',0,1,1,'',{toggle:true})]
 :[control('focus','Focus',-1,1,0),control('punch','Punch',-1,1,0),control('warmth','Warmth',-1,1,0),control('reverb','Room',-1,1,0),control('delay','Delay',-1,1,0),control('role','Track role',0,10,0,'',{choices:ROLES}),control('deEss','De-ess',-1,1,0)])];
const previewFields=FIELD_TABLE.fields.map(f=>({...f,auto:NEUTRAL[f.id]??(f.flag?0:clamp(0,f.lo,f.hi)),value:NEUTRAL[f.id]??(f.flag?0:clamp(0,f.lo,f.hi)),held:false}));
const sampleSpectrum=Array.from({length:24},(_,i)=>-34-i*.58+Math.sin(i*.8)*4+Math.cos(i*.31)*3);
const empty={lufs:-100,shortTerm:-100,peak:-100,livePeak:-100,truePeak:-100,correlation:1,lowCorrelation:1,sideRatio:0,crest:0,levelSpread:0,lra:0,activeSeconds:0,spectrum:Array(24).fill(-100),valid:false};
const emptyContext={role:'Auto',style:'Auto',profile:'Auto',reference:{valid:false,name:'',lufs:-100,spectrum:Array(24).fill(-100)}};
const blank={mode:'mixer',bridge:BRIDGE,product:PRODUCT,name:'',status:'waiting',holding:false,signal:false,bypass:false,message:'',verification:'',character:'',before:empty,after:empty,analysis:empty,progress:0,reasons:[],version:0,rules:6,committed:false,verified:false,fromSession:false,confidence:0,coverage:0,canUndo:false,target:-14,ceiling:-1,limiterPeakDb:0,limiterNowDb:0,compressorDb:0,expanderDb:0,riderDb:0,glueDb:0,deesserDb:0,dynamicGr:[0,0,0,0],bandGr:[0,0,0],peaks:[-100,-100,-100,-100],sidechainDb:-100,sidechainBus:false,codecRisk:false,session:{tracks:1,coordinator:false},standby:false,followed:false,delegating:false,mixKind:'',suggestedKind:'',suggestedBy:'',controls:[],fields:[],groups:[],context:emptyContext,uiMode:'simple',listenMode:'quick',heardSeconds:0,slot:0,log:[],history:[],targetSpectrum:[],order:GROUPS,cpu:0,latency:0,dropped:0,sampleRate:48000,blockSize:512,matchDb:0,referenceBusy:false};
const demoFor=(mode)=>({...blank,mode,suggestedKind:mode==='master'?'':'vocal',suggestedBy:mode==='master'?'':'name',name:mode==='master'?'Stereo mix':'Lead vocal',before:{...empty,spectrum:sampleSpectrum},controls:previewControls(mode==='master'),fields:previewFields.map(f=>({...f})),groups:GROUPS.map(id=>({id,active:false,locked:false,off:false}))});
const demoSession={tracks:4,coordinator:true};
const demoReasons={mixer:['Set level by -1.8 dB: measured -20.2 LUFS, treated as a voice-like lead (reference -20 LUFS).','High-passed at 72 Hz, below the lowest measured content near 103 Hz, to remove rumble before dynamics.','Removed 50 Hz mains hum (14 dB above its surroundings, persistent with harmonics) with four narrow notches.','Reduced a 4 dB low-mid buildup by -1.4 dB near 285 Hz.','Controlled peaks gently at 1.6:1 from a 14 dB crest factor.','Softened sibilance: 17% of the energy sits between 5 and 9.5 kHz.','Managed plosives: 0.6 low-frequency-only bursts per second; up to 2.6 dB is removed near 90 Hz only while a burst occurs.','Added a small medium room (8%): the source is dry (onsets fall 15 dB within 100 ms), centred and plays 48% of the time; the tail ducks under the dry signal.','Timed the dynamics release to the host tempo of 120 BPM (125 ms).','Character: Voice-like lead · centred · harmonic.'],master:['Loudness goal -12.6 LUFS from a 10 dB crest factor, 7 dB level spread, 6 LU loudness range and 0.83 spectral density.','Set gain 4.3 dB from measured -16.9 LUFS.','Three-band control at 1.1:1 from a 10 dB crest factor; crossovers at the measured valleys near 150 Hz and 3800 Hz.','Stabilised the low end at 1.5:1 (bass carries -8 dB of the energy and levels vary by 7 dB).','Calmed harshness near 3500 Hz (7 dB above its neighbours) by up to 1.8 dB, only when it builds.','Low frequencies are kept mono (low-band correlation 0.62).','Enabled soft clipping ahead of the limiter: dense material (crest 10 dB) tolerates it and it spares the limiter.','Ceiling -1.0 dBTP with 4x oversampled lookahead limiting.']};
const VOICE_ONLY=/sibilance|plosives|Voice-like/;const demoInstrumentValues={gainDb:-1.8,hpf:72,humHz:50,bodyDb:-1.4,bodyHz:285,ratio:1.6,threshold:-16,attack:20,release:125,space:.08,spaceDecay:.6,duckDb:8};
const demoFieldValues={mixer:{gainDb:-1.8,hpf:72,humHz:50,bodyDb:-1.4,bodyHz:285,ratio:1.6,threshold:-16,attack:20,release:125,deess:.15,dyn1Hz:90,dyn1Q:1,dyn1Depth:2.6,dyn1Threshold:-8,space:.08,spaceDecay:.6,duckDb:8},master:{gainDb:4.3,ratio:1.1,threshold:-9,crossLow:150,crossHigh:3800,lowBandRatio:1.5,lowMono:1,softClip:1,calmHz:3500,calmDepth:1.8,target:-12.6,ceiling:-1,multibandOn:0}};
// ------------------------------------------------------------------ app
function App(){
 const [s,setS]=useState(native?blank:demoFor('mixer'));
 const [mode,setMode]=useState('simple');
 const [panel,setPanel]=useState(false);
 const [tab,setTab]=useState('controls');
 const [picked,setPicked]=useState({controls:null,modules:null});
 const [eqNode,setEqNode]=useState('mid');const [dynBand,setDynBand]=useState('band1');const [band,setBand]=useState(0);
 const [edits,setEdits]=useState({});
 const [fieldEdits,setFieldEdits]=useState({});const fieldEditsRef=useRef({});fieldEditsRef.current=fieldEdits;
 const timer=useRef();const history=useRef(null);const gotFull=useRef(false);const lastIn=useRef(null),lastOut=useRef(null);
 const master=s.mode==='master',listening=s.status==='listening',verifying=s.status==='verifying',ready=s.status==='ready',paused=s.status==='paused';
 // Edits stay on screen until the plugin echoes them back (or 600 ms pass), so a released knob never
 // snaps to the old value for a frame. Drags send live, throttled to about 30 per second.
 const pendingRef=useRef({fields:{},controls:{}});const lastSendRef=useRef({});
 const reconcile=(v)=>{const now=Date.now();const pf=pendingRef.current.fields,pc=pendingRef.current.controls;let dropF=[],dropC=[];
  for(const id in pf){const f=(v.fields||[]).find(x=>x.id===id);if(!f||now-pf[id].t>600||Math.abs(f.value-pf[id].value)<=Math.max(1e-3,(f.hi-f.lo)*1e-3))dropF.push(id);}
  for(const id in pc){const c=(v.controls||[]).find(x=>x.id===id);if(!c||now-pc[id].t>600||Math.abs(c.value-pc[id].value)<=Math.max(1e-3,(c.hi-c.lo)*1e-3))dropC.push(id);}
  if(dropF.length){dropF.forEach(id=>delete pf[id]);setFieldEdits(e=>{const n={...e};dropF.forEach(id=>delete n[id]);return n;});}
  if(dropC.length){dropC.forEach(id=>delete pc[id]);setEdits(e=>{const n={...e};dropC.forEach(id=>delete n[id]);return n;});}};
 const throttled=(key)=>{const now=performance.now();if(now-(lastSendRef.current[key]||0)<33)return false;lastSendRef.current[key]=now;return true;};
 useEffect(()=>{if(!native)return;const token=window.__JUCE__.backend.addEventListener('state',v=>{if(!v)return;
   // Bridge 5: between full states the plugin sends only the values that move with the audio.
   if(v.partial){if(gotFull.current)setS(p=>({...p,...v}));return;}
   gotFull.current=true;setS(v);reconcile(v);if(v.uiMode)setMode(v.uiMode);});window.__JUCE__.backend.emitEvent('command',{type:'ready',bridge:BRIDGE});return()=>window.__JUCE__.backend.removeEventListener(token);},[]);
 useEffect(()=>()=>clearInterval(timer.current),[]);
 useEffect(()=>{if(native||(s.mode!=='master'&&!s.mixKind))return;const t=setTimeout(()=>simulate(),1200);return()=>clearTimeout(t);},[s.mode,s.mixKind]);// eslint-disable-line
 useEffect(()=>{if(!panel)return;const onKey=e=>{if(e.key==='Escape')setPanel(false);};window.addEventListener('keydown',onKey);return()=>window.removeEventListener('keydown',onKey);},[panel]);
 useEffect(()=>{if(mode==='simple')setPanel(false);},[mode]);
 // On the landing page V and I choose, as the two buttons say.
 const wantsKind=s.mode!=='master'&&s.controls.length>0&&!s.mixKind;
 useEffect(()=>{if(!wantsKind)return;const onKey=e=>{if(e.ctrlKey||e.metaKey||e.altKey)return;const k=e.key.toLowerCase();if(k==='v'||k==='i'){send({type:'kind',value:k==='v'?'vocal':'instrument'});e.preventDefault();}};window.addEventListener('keydown',onKey);return()=>window.removeEventListener('keydown',onKey);},[wantsKind]);// eslint-disable-line
 function simulate(){
  clearInterval(timer.current);let progress=0;const isMaster=s.mode==='master';
  setS(v=>{history.current={...v,status:v.committed?'ready':'paused'};const keep=g=>(v.groups.find(x=>x.id===g)||{});return {...v,status:'listening',signal:true,progress:0,message:isMaster?'Listening to the mix. Keep the song playing.':'Listening to this track. Keep the song playing.',fields:v.fields.map(f=>f.held&&!keep(f.group).locked&&!keep(f.group).off?{...f,held:false,value:f.auto}:f),groups:v.groups.map(g=>({...g,manual:false}))};});
  timer.current=setInterval(()=>{progress+=.05;const wob=Math.sin(progress*9);
   if(progress<1){setS(v=>({...v,progress,peaks:[-12+wob*3,-13+wob*2,-100,-100],before:{...v.before,lufs:-20.2,shortTerm:-19+wob,peak:-6.8,livePeak:-12+wob*3,truePeak:-6.6,crest:14.2,correlation:.91,lowCorrelation:.8,sideRatio:.02,valid:true}}));return;}
   if(progress<1.6){setS(v=>{const voice=v.mixKind==='vocal';const values=isMaster||voice?demoFieldValues[v.mode]:demoInstrumentValues;return {...v,status:'verifying',progress:(progress-1)/.6,message:'Settings applied. Verifying the processed audio.',committed:true,version:1,reasons:isMaster?demoReasons.master:voice?['Vocal mixing: the track is treated as a voice; the measurements still set every amount.',...demoReasons.mixer.slice(0,-1),'Character: Voice · centred · harmonic.']:demoReasons.mixer.filter(r=>!VOICE_ONLY.test(r)),character:isMaster?'Dense full mix · wide · harmonic':voice?'Voice · centred · harmonic':'Sustained · centred · harmonic',coverage:20,confidence:1,target:-12.6,fields:v.fields.map(f=>values[f.id]!==undefined?{...f,auto:values[f.id],value:f.held?f.value:values[f.id]}:{...f,auto:NEUTRAL[f.id]??(f.flag?0:clamp(0,f.lo,f.hi)),value:f.held?f.value:NEUTRAL[f.id]??(f.flag?0:clamp(0,f.lo,f.hi))}),groups:v.groups.map(g=>({...g,active:v.fields.some(f=>f.group===g.id&&values[f.id]!==undefined)})),peaks:[-12+wob*3,-13+wob*2,isMaster?-2+wob:-10+wob*2,isMaster?-2.5+wob:-11+wob*2],after:{...empty,valid:true,lufs:isMaster?-12.7:-21.9,shortTerm:isMaster?-12+wob:-21+wob,peak:isMaster?-1.2:-9.1,livePeak:isMaster?-2:-10,truePeak:isMaster?-1.1:-9.3,correlation:.9,lowCorrelation:.8,sideRatio:.03,crest:isMaster?9.1:12.8,spectrum:sampleSpectrum.map((x,i)=>x+(i>8&&i<14?-1.8:0)+(isMaster?3.5:-1.5))},analysis:{...empty,valid:true,activeSeconds:20,lufs:-20.2,peak:-6.8,truePeak:-6.6,crest:14.2,correlation:.91,lowCorrelation:.8,sideRatio:.02,centroid:900,flatness:.02,levelSpread:9,activity:.5,transientDensity:1.2,noiseFloor:-70,tempo:120,lra:6,decayDb:15,plosiveRate:.6,clickRate:0,humHz:50,dcDb:-100},compressorDb:1.2+wob*.8,limiterNowDb:isMaster?1.8+wob:0,deesserDb:isMaster||!voice?0:.6+wob*.4,dynamicGr:[isMaster||!voice?0:1.2+wob*.6,0,0,isMaster?.9+wob*.5:0],bandGr:isMaster?[1.1+wob*.5,.4,.2]:[0,0,0],fromSession:!isMaster,session:isMaster?{tracks:1,coordinator:false}:demoSession};});return;}
   clearInterval(timer.current);setS(v=>({...v,status:'ready',progress:1,verified:true,canUndo:true,message:'',after:{...v.after,lra:isMaster?5.8:0},verification:isMaster?'Verified over 8 s: crest 10.3 → 9.1 dB, correlation 0.91 → 0.90, loudness -16.9 → -12.7 LUFS, true peak -1.1 dBTP, range 6 LU.':'Verified over 8 s: crest 14.2 → 12.8 dB, correlation 0.91 → 0.90, loudness -20.2 → -21.9 LUFS.'}));
  },160);
 }
 const send=useCallback((action)=>{
  if(native){window.__JUCE__.backend.emitEvent('command',action);return;}
  if(action.type==='auto'){if(listening){clearInterval(timer.current);setS(v=>({...v,status:v.committed?'ready':'paused',progress:0,message:'Analysis cancelled. Press Auto to listen again.'}));}else simulate();return;}
  if(action.type==='undo'){if(history.current){setS({...history.current,status:'paused',holding:true,canUndo:false,message:'Previous settings restored. Automatic analysis stays paused until you press Auto.'});history.current=null;}return;}
  if(action.type==='bypass'){setS(v=>({...v,bypass:action.value}));return;}
  if(action.type==='param'){setS(v=>({...v,controls:v.controls.map(c=>c.id===action.id?{...c,value:action.value}:c)}));return;}
  if(action.type==='set'){setS(v=>({...v,fields:v.fields.map(f=>f.id===action.field?{...f,value:action.value,held:true}:f),groups:v.groups.map(g=>g.id===(v.fields.find(f=>f.id===action.field)||{}).group?{...g,manual:!g.locked,off:false}:g)}));return;}
  if(action.type==='release'){setS(v=>{const fields=v.fields.map(f=>f.id===action.field?{...f,value:f.auto,held:false}:f);const g=(v.fields.find(f=>f.id===action.field)||{}).group;return {...v,fields,groups:v.groups.map(x=>x.id===g?{...x,locked:false,off:false,manual:fields.some(f=>f.group===g&&f.held)}:x)};});return;}
  if(action.type==='lock'){setS(v=>({...v,groups:v.groups.map(g=>g.id===action.group?{...g,locked:action.value,off:false,manual:false}:g),fields:v.fields.map(f=>f.group===action.group?{...f,held:action.value}:f)}));return;}
  if(action.type==='module'){setS(v=>({...v,groups:v.groups.map(g=>g.id===action.group?{...g,off:!action.value,locked:false,manual:false}:g),fields:v.fields.map(f=>f.group===action.group?{...f,held:!action.value,value:action.value?f.auto:(f.flag?0:clamp(0,f.lo,f.hi))}:f)}));return;}
  if(action.type==='slot'){setS(v=>({...v,slot:action.value}));return;}
  if(action.type==='mode'){return;}
  if(action.type==='listen'){setS(v=>({...v,listenMode:action.value}));return;}
  if(action.type==='scope'){setS(v=>action.value===(v.mixScope||'track')?v:({...v,mixScope:action.value,mixKind:v.mixKind||(action.value==='song'?'instrument':''),reasons:v.committed&&action.value!=='track'?[action.value==='song'?'Mixing the whole song: decided from the sum that arrives on this bus, where the tracks meet. What each track needs by itself is left to the Auto Mixer on that track, and the loudness to Auto Master.':'Mixing a group of tracks: decided from the sum that arrives on this bus, where the tracks meet.',...v.reasons.filter(r=>!/^Mixing (the whole song|a group)/.test(r))]:v.reasons.filter(r=>!/^Mixing (the whole song|a group)/.test(r))}));return;}
  if(action.type==='kind'){if(action.value===s.mixKind)return;clearInterval(timer.current);history.current=null;lastIn.current=lastOut.current=null;setS(v=>({...demoFor('mixer'),mixKind:action.value,name:action.value==='vocal'?'Lead vocal':'Keys',controls:v.controls,slot:v.slot,listenMode:v.listenMode}));return;}
  if(action.type==='reset'){setS(v=>({...v,controls:v.controls.map(c=>({...c,value:c.default})),fields:v.fields.map(f=>({...f,value:f.auto,held:false})),groups:v.groups.map(g=>({...g,locked:false,off:false,manual:false}))}));return;}
  if(action.type==='reference'){setS(v=>({...v,context:{...v.context,reference:{valid:true,name:'Reference mix',lufs:-11.8,spectrum:sampleSpectrum.map(x=>x+2)}}}));return;}
  if(action.type==='clearReference'){setS(v=>({...v,context:{...v.context,reference:emptyContext.reference}}));}
 },[listening,s.mixKind]);// eslint-disable-line
 function switchMode(m){setMode(m);send({type:'mode',value:m});}
 function previewMode(value){clearInterval(timer.current);history.current=null;lastIn.current=lastOut.current=null;setEdits({});setFieldEdits({});setPanel(false);setPicked({controls:null,modules:null});setS(demoFor(value));}
 // ---- controls (host parameters)
 const controlValue=(id)=>{const c=s.controls.find(x=>x.id===id);if(!c)return undefined;return edits[id]!==undefined?edits[id]:c.value;};
 const setControl=(id,value,commit)=>{setEdits(e=>({...e,[id]:value}));if(!native){send({type:'param',id,value});return;}if(commit){pendingRef.current.controls[id]={value,t:Date.now()};send({type:'param',id,value});}else if(throttled('c:'+id))send({type:'param',id,value});};
 const controlOf=(id)=>s.controls.find(c=>c.id===id);
 const scope=master?'track':(s.mixScope||'track');
 // The whole song is neither a voice nor one instrument: it is shown with the deck and the modules of an instrument, whatever was chosen for a track before.
 const kind=master?'':scope==='song'?'instrument':(s.mixKind||'');const pickScope=(value)=>send({type:'scope',value});
 const knob=(id,size='m')=>{const c=controlOf(id);if(!c)return null;const v=controlValue(id);const moved=Math.abs(v-c.default)>1e-6;return <RotaryKnob key={id} id={id} label={(master?MASTER_LABELS:KIND_LABELS[kind]||{})[id]||c.name} value={v} lo={c.lo} hi={c.hi} def={c.default} unit={c.unit} log={c.unit==='Hz'} size={size} held={moved} onChange={v=>setControl(id,v,false)} onCommit={v=>setControl(id,v,true)} onReset={()=>setControl(id,c.default,true)}/>;};
 const select=(id,compact)=>{const c=controlOf(id);if(!c||!c.choices)return null;return <Dropdown key={id} id={id} label={id==='role'?'Kind of instrument':c.name} value={Math.round(controlValue(id))} choices={c.choices} hidden={!master?HIDDEN_CHOICES[id]:undefined} compact={compact} onChange={v=>setControl(id,v,true)}/>;};
 const toggle=(id)=>{const c=controlOf(id);if(!c)return null;return <Toggle key={id} id={id} label={c.name} value={controlValue(id)>=.5} onChange={v=>setControl(id,v,true)}/>;};
 // ---- fields (processing values)
 const fieldValue=(f)=>fieldEdits[f.id]!==undefined?fieldEdits[f.id]:f.value;
 // A value brought back to its automatic value (within 1/150 of the knob's travel, log for Hz) is released, not held.
 const nearAuto=(f,v)=>f.unit==='Hz'&&f.lo>0&&f.auto>0&&v>0?Math.abs(Math.log(v/f.auto))<=Math.log(f.hi/f.lo)/150:Math.abs(v-f.auto)<=(f.hi-f.lo)/150;
 const setField=(f,value,commit)=>{if(commit&&nearAuto(f,value)){releaseField(f);return;}setFieldEdits(e=>({...e,[f.id]:value}));if(!native){send({type:'set',field:f.id,value});return;}if(commit){pendingRef.current.fields[f.id]={value,t:Date.now()};send({type:'set',field:f.id,value});}else if(throttled('f:'+f.id))send({type:'set',field:f.id,value});};
 const releaseField=(f)=>{delete pendingRef.current.fields[f.id];setFieldEdits(e=>{const n={...e};delete n[f.id];return n;});send({type:'release',field:f.id});};
 const fieldsById=useMemo(()=>Object.fromEntries(s.fields.map(f=>[f.id,f])),[s.fields]);
 const values=useMemo(()=>Object.fromEntries(s.fields.map(f=>[f.id,fieldValue(f)])),[s.fields,fieldEdits]);// eslint-disable-line
 const product=master?'master':'mixer';
 const visibleOrder=(s.order||GROUPS).filter(g=>!HIDDEN_GROUPS[product].includes(g)&&!(KIND_HIDDEN_GROUPS[kind]||[]).includes(g)&&s.fields.some(f=>f.group===g));
 const moduleFields=(g)=>s.fields.filter(f=>f.group===g&&!HIDDEN_FIELDS[product].includes(f.id)).filter(f=>mode==='expert'||!f.flag||f.id.endsWith('On')||f.id==='declick'||f.id==='lowMono'||f.id==='softClip'||f.id==='truePeak');
 const groupsById=Object.fromEntries((s.groups||[]).map(g=>[g.id,g]));
 const locked=(g)=>!!(groupsById[g]||{}).locked;
 const fieldKnob=(f,size='m')=>f?<RotaryKnob key={f.id} id={'field-'+f.id} label={f.label} value={fieldValue(f)} lo={f.lo} hi={f.hi} def={f.auto} unit={f.unit} log={f.unit==='Hz'&&f.lo>0} held={f.held} locked={locked(f.group)&&!f.held} size={size} onChange={v=>setField(f,v,false)} onCommit={v=>setField(f,v,true)} onReset={()=>releaseField(f)}/>:null;
 const editorProps={fields:fieldsById,values,onSet:(id,v,commit)=>{const f=fieldsById[id];if(f)setField(f,v,commit);},onCommit:(id)=>{const f=fieldsById[id];if(f)setField(f,fieldEditsRef.current[f.id]!==undefined?fieldEditsRef.current[f.id]:f.value,true);},onRelease:(id)=>{const f=fieldsById[id];if(f)releaseField(f);}};
 // ---- derived
 const ctx=s.context||emptyContext;const ref=ctx.reference||emptyContext.reference;
 const hasControls=s.controls.length>0;
 const peaks=s.peaks||[-100,-100,-100,-100];
 const holdL=usePeakHold(peaks[2]),holdR=usePeakHold(peaks[3]),holdInL=usePeakHold(peaks[0]),holdInR=usePeakHold(peaks[1]);
 const standby=s.status==='standby';
 // A committed pass is checked in the background (`verifying`); the page treats it as settled and
 // says so in one line, so the title, the pill and the layout do not change with every pass.
 const settled=s.committed&&(ready||verifying);
 const stateLabel=standby?'Standing by':listening?'Listening':settled?(master?'Mastered':'Balanced'):verifying?'Checking':paused?'Paused':'Waiting';
 const stateKind=standby?'hold':listening?'busy':settled?'ok':verifying?'busy':paused?'hold':'idle';
 const title=standby?'Already on this track':listening?'Listening':settled?(master?'Master ready':'Track balanced'):verifying?'Checking the result':paused?'Paused':'Play the song';
 const whole=(s.listenMode||'whole')==='whole';
 const pct=Math.round((s.progress||0)*100);
 const body=standby?(s.committed?'Another Auto Mixer comes before this one on the same track. This one has stopped listening and keeps its last settings. Remove one of the two.':'Another Auto Mixer comes before this one on the same track. This one lets the sound through untouched. Remove one of the two.')
  :listening?(whole?`${Math.round(s.heardSeconds||0)} s heard · applies when the song ends`:`${pct}% of 20 active seconds`)
  :verifying?`Checking the result · ${pct}% of the 8 s check`
  :ready?(s.followed?'A second Auto Mixer follows on this track and stands by. One is enough: remove one of the two.':s.message||(s.verified?'Verified against the source':'Applied'))
  :paused?(s.message||'Press Auto to listen again'):(s.message||'Analysis starts by itself');
 const busy=!standby&&(listening||verifying);
 const action=listening?'Cancel':s.committed?(master?'Auto master again':'Auto mix again'):(master?'Auto master':'Auto mix');
 const profileIsCustom=master&&Math.round(controlValue('profile')||0)===PROFILES.indexOf('Custom');
 const movedIds=s.controls.filter(c=>Math.abs((controlValue(c.id)??c.default)-c.default)>1e-6).map(c=>c.id);
 const heldCount=s.fields.filter(f=>f.held).length,lockedCount=(s.groups||[]).filter(g=>g.locked).length,offCount=(s.groups||[]).filter(g=>g.off).length;
 const summary=[movedIds.length?`${movedIds.length} control${movedIds.length>1?'s':''} moved`:null,heldCount?`${heldCount} manual`:null,lockedCount?`${lockedCount} locked`:null,offCount?`${offCount} bypassed`:null,ref.valid?'reference':null].filter(Boolean).join(' · ')||'everything automatic';
 const groups=master?MASTER_GROUPS:MIXER_GROUPS[kind==='vocal'?'vocal':'instrument'];
 const choosing=!master&&hasControls&&!kind;// a new instance: the landing page asks what is on the track
 // Every press is sent: a tab that is only shown (a plan made before any choice) becomes the choice.
 const pickKind=(value)=>send({type:'kind',value});
 const levelTools=hasControls&&<div className="deck-tools"><Segmented ariaLabel="Control level" value={mode} onChange={switchMode} items={[{id:'simple',label:'Simple'},{id:'advanced',label:'Advanced'},{id:'expert',label:'Expert'}]}/><div className="segmented snapshots" role="group" aria-label="Snapshots">{[0,1,2].map(i=><button key={i} type="button" className={s.slot===i?'active':''} aria-pressed={s.slot===i} aria-label={`Snapshot ${'ABC'[i]}`} onClick={()=>send({type:'slot',value:i})}>{'ABC'[i]}</button>)}</div></div>;
 const panelTitle=mode==='expert'?'Expert view':'Advanced controls';
 const openPanel=(t,moduleId,node)=>{setTab(t||'controls');if(moduleId)setPicked(p=>({...p,modules:moduleId}));if(node)setEqNode(node);setPanel(true);};
 const pickedGroup=groups.find(g=>g.id===picked.controls)||groups[0];
 const pickedModule=picked.modules&&visibleOrder.includes(picked.modules)?picked.modules:visibleOrder[0];
 const reasonsFor=(g)=>s.reasons.filter(r=>(REASON_KEYS[g]||[]).some(k=>r.toLowerCase().includes(k)));
 const liveOf=(g)=>{switch(g){case 'compressor':return {label:'Reduction',value:s.compressorDb};case 'expander':return {label:'Expansion',value:s.expanderDb};case 'glue':return {label:'Glue',value:s.glueDb};case 'deesser':return {label:'De-ess',value:s.deesserDb};case 'rider':return {label:'Riding',value:s.riderDb,signed:true};case 'limiter':return {label:'Limiting',value:s.limiterNowDb};case 'dynamicEq':return {label:'Deepest cut',value:Math.max(...(s.dynamicGr||[0]))};case 'multiband':return {label:'Deepest band',value:Math.max(...(s.bandGr||[0]))};default:return null;}};
 const groupState=(g)=>{const st=groupsById[g]||{};return st.off?'off':st.locked?'locked':st.manual?'manual':st.active?'active':'idle';};
 const moduleLabel=(g)=>{const st=groupsById[g]||{};return st.off?'bypassed':st.locked?'locked':st.manual?'manual':st.active?'active':'not needed';};
 const subtitle=[s.name,s.character&&s.character!=='Waiting for audio'?s.character:null].filter(Boolean).join(' · ');
 // Every pass starts the two meters afresh, and for a few seconds they have nothing to show. The
 // last measurement stays on screen until the new one is there: no blank readouts, no vanishing
 // spectrum. A plan that was taken back (undo) drops the output it had measured.
 if(s.before&&s.before.valid)lastIn.current=s.before;
 if(s.after&&s.after.valid)lastOut.current=s.after;
 if(!s.committed)lastOut.current=null;
 const outBefore=s.before.valid?s.before:((s.committed||listening)&&lastIn.current?lastIn.current:null);
 const outAfter=s.committed?(s.after.valid?s.after:lastOut.current):null;
 const live=outAfter||outBefore;
 const session=s.session||{tracks:1,coordinator:false};
 const together=!master&&!standby&&session.tracks>1;
 const chain=!master&&s.committed?visibleOrder.filter(g=>(groupsById[g]||{}).active&&!(groupsById[g]||{}).off):[];
 // The module chain takes the room its card has left (measured when the window changes size, never per
 // frame): with enough of it, one row per module from top to bottom; with less, as many whole rows of
 // chips as fit; with none, the count in the heading stands alone.
 const [scopeRef,scopeH]=useBoxHeight();
 const chainRoom=scopeH-21;const chainList=chainRoom>=Math.max(64,chain.length*21+1);const chainRows=Math.max(0,Math.floor((chainRoom+5)/27));
 const facts=[
  {id:'heard',label:'Analysed',value:s.committed?`${Number(s.coverage||0).toFixed(0)} s`:'—',title:'Active seconds of audio behind the settings that play'},
  {id:'confidence',label:'Confidence',value:s.committed?`${Math.round((s.confidence||0)*100)}%`:'—',title:'How much the measurements can be relied on: it grows with what was heard'},
  master?{id:'link',label:'Tracks',value:s.delegating?'Linked':'—',title:s.delegating?'Auto Mixer tracks are playing: half of the tonal cuts is left to the tracks that cause them':'No Auto Mixer track is playing along'}
        :scope!=='track'?{id:'session',label:'Mixing',value:scope==='song'?'Whole song':kind==='vocal'?'Vocal group':'Instrument group',title:scope==='song'?'This instance stands on the mix bus: it mixes the sum of the song and takes no part in the balance of the tracks':'This instance stands on a group bus: it mixes the sum of the group and takes no part in the balance of the tracks'}
        :{id:'session',label:'Song',value:standby?'Standing by':together?`${session.tracks} tracks`:'This track',title:together?`Balanced together with ${session.tracks-1} other track${session.tracks>2?'s':''} that play${session.tracks>2?'':'s'} the same song. Every track carries its own Auto Mixer; they agree on levels by themselves.`:'No other Auto Mixer is playing this song right now'}];
 // ---- render
 return <div className={'app '+product+' mode-'+mode}>
  <SystemDefs/>
  {!native&&<div className="preview-banner"><span><span className="demo-dot"/>Interactive design preview · illustrative audio data</span><div className="product-switch"><button className={!master?'active':''} onClick={()=>previewMode('mixer')}>Auto Mixer</button><button className={master?'active':''} onClick={()=>previewMode('master')}>Auto Master</button></div></div>}
  <main aria-hidden={panel?'true':undefined}>
   <header className="hdr">
    <div className="hdr-left"><span className="brand-icon"><ProductMark product={product}/></span><div className="hdr-text"><div className="hdr-title"><h1>Auto {master?'Master':'Mixer'}</h1>{hasControls&&!choosing&&<span className={'state-pill '+stateKind}><StatusDot state={stateKind} label={stateLabel}/>{stateLabel}</span>}</div>{s.name&&<p className="subtitle" title={subtitle}>{subtitle}</p>}</div></div>
    <div className="hdr-center">{!master&&hasControls&&!choosing&&<>{scope==='song'?<span className="scope-name"><Disc3 size={14}/>Whole-song mixing</span>:<Segmented ariaLabel="Mixing" size="kinds" value={kind} onChange={pickKind} items={KINDS.map(k=>({id:k.id,label:scope==='group'?k.label.replace(' mixing',' group'):k.label,icon:k.icon}))}/>}<Segmented ariaLabel="This instance stands on" size="stands" value={scope} onChange={pickScope} items={SCOPES}/></>}</div>
    <div className="hdr-right" style={choosing?{visibility:'hidden'}:undefined} aria-hidden={choosing?'true':undefined}><button className="icon-button" title="Open the result page: what was heard, what was done and why" aria-label="Result page" onClick={()=>send({type:'report'})}><FileText size={16}/></button><button className="icon-button" disabled={!s.canUndo} title="Undo the last pass" aria-label="Undo" onClick={()=>send({type:'undo'})}><Undo2 size={16}/></button><button className={'bypass-toggle '+(s.bypass?'off':'on')} aria-pressed={!!s.bypass} aria-label="Bypass" title={s.bypass?'Bypassed: listening to the original':'Processing: press to compare with the original'} onClick={()=>send({type:'bypass',value:!s.bypass})}><Power size={14}/><span>{s.bypass?'Original':'Processing'}</span><em>A/B</em></button></div>
   </header>
   {choosing?<section className="chooser" aria-label="Choose what to mix">
    <h2>{scope==='group'?'What plays through this group?':'What is on this track?'}</h2>
    <div className="choice">{KINDS.map(k=><button key={k.id} type="button" className="kind" data-kind={k.id} onClick={()=>pickKind(k.id)}>
      <span className="kind-name">{k.name}</span>
      <span className="kind-for">{k.line}</span>
      <span className="kind-go"><span>Start {k.label.toLowerCase()}</span><kbd>{k.key}</kbd><ArrowRight size={14}/></span>
     </button>)}</div>
    <div className="chooser-scope"><span>This instance stands on</span><Segmented ariaLabel="This instance stands on" size="sub" value={scope} onChange={pickScope} items={SCOPES.map(x=>({id:x.id,label:x.label,title:x.title}))}/></div>
    <p className="chooser-note">{scope==='group'?'On the bus of a group of tracks: several voices, or several instruments. The whole song needs no choice between the two.':'You can switch between the two at any time. On a bus, choose a group or the whole song first.'}</p>
   </section>:<>
   <section className="stage">
    <div className="card graph-card">
     <div className="card-head"><b>{master?'Tonal balance':'Spectrum and EQ'}</b><div className="legend"><span className={'lg '+(outBefore?'':'off')}><i className="sw in"/>Input</span><span className={'lg '+(outAfter?'':'off')}><i className="sw out"/>Output</span><span className={'lg '+(s.committed?'':'off')}><i className="sw eq"/>EQ</span>{ref.valid&&<span className="lg"><i className="sw ref"/>Reference</span>}<span className={'lg signal '+(s.signal?'on':'')}><StatusDot state={s.signal?'ok':'idle'} label={s.signal?'Audio present':'No audio'}/>{s.signal?'Audio':'No audio'}</span></div></div>
     <EqGraph fields={fieldsById} values={values} spectrumIn={outBefore?outBefore.spectrum:null} spectrumOut={outAfter?outAfter.spectrum:null} reference={ref.valid?ref.spectrum:null} {...(mode!=='simple'&&hasControls?editorProps:{})} selected={mode!=='simple'?eqNode:null} onSelect={mode!=='simple'?setEqNode:undefined} height={228} compact fill/>
    </div>
    <div className="meters card">
     <Readout label={master?'Integrated':'Input'} value={master?(live?live.lufs:null):(outBefore?outBefore.lufs:null)} unit="LUFS" sub={master&&s.committed?`Goal ${Number(s.target).toFixed(1)} LUFS${ctx.profileLufs!==undefined?' · '+ctx.profile:''}`:(outAfter?`Out ${fmtDb(outAfter.lufs)} LUFS`:undefined)} big/>
     <Readout label="Short-term" value={live?live.shortTerm:null} unit="LUFS" sub="3 s window"/>
     <Readout label={master?'True peak':'Output peak'} value={master?(live?live.truePeak:null):(live?live.peak:null)} unit={master?'dBTP':'dBFS'} digits={master?2:1} sub={master&&s.committed?`Ceiling ${Number(s.ceiling).toFixed(1)} dBTP${s.codecRisk?' · encoded-peak risk':''}`:undefined} warn={!!s.codecRisk}/>
     <Readout label={master?'Range':'Crest'} value={master?(outAfter?outAfter.lra:(outBefore?outBefore.lra:null)):(live?live.crest:null)} unit={master?'LU':'dB'} sub={master?(live?`Crest ${fmtDb(live.crest)} dB`:undefined):(s.committed?`Reduction ${Number(s.compressorDb||0).toFixed(1)} dB`:undefined)}/>
     <Readout label="Correlation" value={live?live.correlation:null} unit="/ +1" digits={2} sub={live?`Low band ${Number(live.lowCorrelation??1).toFixed(2)}`:undefined} warn={live&&live.correlation<0}/>
     <div className="readout output-meters"><label>Output</label><LevelMeter label="L" value={peaks[2]} peak={holdL}/><LevelMeter label="R" value={peaks[3]} peak={holdR}/><MeterScale marks={[-60,-36,-12,0]}/></div>
    </div>
    <div className={'card auto-card '+stateKind}>
     <div className="auto-top">
     <div className="auto-head"><b>{title}</b><small title={[body,s.verification].filter(Boolean).join(' ')}>{body}</small></div>
     <div className={'progress-bar '+(busy?'':'idle ')+(listening&&whole?'indeterminate':'')} role={busy?'progressbar':undefined} aria-hidden={busy?undefined:'true'} aria-valuemin={busy?0:undefined} aria-valuemax={busy?100:undefined} aria-valuenow={busy&&!(listening&&whole)?pct:undefined}><i style={busy&&!(listening&&whole)?{width:`${pct}%`}:undefined}/></div>
     {hasControls&&<div className="listen-mode"><Segmented size="sub" ariaLabel="Listening" value={whole?'whole':'quick'} onChange={v=>send({type:'listen',value:v})} items={[{id:'whole',label:'Whole song',title:'Hear the whole song once, then decide from all of it (the audio passes untouched until then)'},{id:'quick',label:'Quick 20 s',title:'Decide after 20 active seconds and keep refining as the song plays'}]}/></div>}
     <button className="primary" disabled={standby} onClick={()=>send({type:'auto'})}>{listening?<Square size={14}/>:<Sparkles size={16}/>}<span>{action}</span>{!listening&&<ArrowRight size={15}/>}</button>
     {mode!=='simple'&&hasControls&&<button className="open-panel" onClick={()=>openPanel('controls')} aria-haspopup="dialog" aria-expanded={panel}><span className="open-icon">{mode==='expert'?<Microscope size={15}/>:<SlidersHorizontal size={15}/>}</span><span className="open-text"><b>{panelTitle}</b><small>{summary}</small></span><ArrowRight size={14}/></button>}
     {master&&hasControls&&mode!=='simple'&&<div className="auto-selects">{select('style',true)}{select('profile',true)}</div>}
     {master?<div className="scope loud" aria-label="Loudness against its goal"><div className="loud-box">
       <div className="scope-head"><span className="section-label">Loudness</span><span>{s.committed?`Goal ${Number(s.target).toFixed(1)} LUFS`:'Goal after the first pass'}</span></div>
       <LoudnessScale integrated={live?live.lufs:null} shortTerm={live?live.shortTerm:null} goal={s.committed?s.target:null}/>
       <div className="loud-values" aria-hidden="true"><span title="Integrated loudness, LUFS"><i/><span className="num">{fmtDb(live?live.lufs:-100)}</span></span><span className="short" title="Short-term loudness, LUFS"><i/><span className="num">{fmtDb(live?live.shortTerm:-100)}</span></span></div>
       <div className="loud-key"><span><i/>Integrated</span><span className="short"><i/>Short-term</span><span className="goal"><i/>Goal</span></div>
      </div></div>
     :<div className="scope track" ref={scopeRef}>
       <div className="scope-head"><span className="section-label">{scope==='song'?'This song':scope==='group'?'This group':'This track'}</span><span>{chain.length?`${chain.length} module${chain.length>1?'s':''} at work`:s.committed?'Nothing needed':'Nothing applied yet'}</span></div>
       <div className={'chain '+(chainList?'list':chainRows?'':'none')} style={chainList?undefined:{maxHeight:Math.max(0,chainRows*27-5)}} aria-label="At work on this track">{chainList&&!chain.length&&<span className="chain-empty">{s.committed?'No module is at work':'The modules at work are listed here'}</span>}{chain.map(g=>{const l=liveOf(g);const acting=!!l&&Math.abs(l.value||0)>.1;const why=reasonsFor(g);return <button key={g} type="button" className={'chain-chip '+(acting?'acting':'')} onClick={()=>mode!=='simple'&&openPanel('modules',g)} title={[GROUP_HINTS[g],...why].join('\n')}><i/>{GROUP_NAMES[g]}</button>;})}</div>
      </div>}
     </div>
     <div className="auto-facts">{facts.map(f=><div key={f.id} className={'fact fact-'+f.id} title={f.title}><label>{f.label}</label><b>{f.value}</b></div>)}</div>
    </div>
   </section>
   {hasControls&&<section className="deck card" aria-label="Controls">
    <div className="deck-head"><b>{master?'Master deck':scope==='song'?'Song deck':kind==='vocal'?'Vocal deck':'Instrument deck'}</b><small>{movedIds.length?`${movedIds.length} moved · the rest automatic`:'all automatic · turn a knob to steer'}</small><button className={'text-button deck-reset '+(movedIds.length?'':'ghost')} aria-hidden={movedIds.length?undefined:'true'} tabIndex={movedIds.length?0:-1} onClick={()=>movedIds.forEach(id=>{const c=controlOf(id);if(c)setControl(id,c.default,true);})}><RotateCcw size={12}/> All to auto</button>{levelTools}</div>
    <div className="knob-row">{master?<>{knob('intensity','l')}{knob('loud','l')}{knob('low','l')}{knob('mid','l')}{knob('high','l')}{knob('dynamics','l')}{knob('width','l')}</>:(KIND_DECK[kind]||KIND_DECK.instrument).map(([id])=>knob(id,'l'))}{profileIsCustom&&<>{knob('targetLufs','m')}{knob('ceiling','m')}</>}</div>
   </section>}
   </>}
  </main>
  {panel&&hasControls&&<div className="overlay" onMouseDown={e=>{if(e.target===e.currentTarget)setPanel(false);}}>
   <div className="dialog" role="dialog" aria-modal="true" aria-label={panelTitle}>
    <div className="dialog-head">
     <div className="dialog-title"><span className="brand-icon small">{mode==='expert'?<Microscope size={15}/>:<SlidersHorizontal size={15}/>}</span><div><b>{panelTitle}</b><small>Auto {master?'Master':'Mixer'} · {subtitle||'waiting for audio'} · {summary}</small></div></div>
     <Segmented ariaLabel="Panel sections" value={tab} onChange={setTab} items={[{id:'controls',label:'Controls',icon:SlidersHorizontal},{id:'modules',label:'Modules',icon:LayoutGrid}]}/>
     <div className="dialog-actions"><button className="text-button" onClick={()=>send({type:'reset'})} title="Return every control and manual value to automatic"><RotateCcw size={12}/> All to automatic</button><button className="icon-button" aria-label="Close" title="Close (Esc)" onClick={()=>setPanel(false)}><X size={15}/></button></div>
    </div>
    {tab==='controls'&&<div className="workspace">
     <CardStrip ariaLabel="Control groups" picked={pickedGroup.id} onPick={id=>setPicked(p=>({...p,controls:id}))} items={groups.map(g=>{const ids=[...(g.knobs||[]),...(g.selects||[]),...(g.toggles||[]),...(g.custom||[])];const moved=ids.filter(id=>movedIds.includes(id)).length;return {id:g.id,name:g.name,hint:g.hint,state:moved?'moved':'auto',stateLabel:moved?`${moved} moved`:'automatic',icon:g.id==='source'||g.id==='direction'?Waves:SlidersHorizontal};})}/>
     <div className="controller">
      <div className="ctl-head"><div className="ctl-title"><b>{pickedGroup.name}</b><small>{pickedGroup.hint} · automatic until moved</small></div><div className="ctl-actions"><button className="text-button" onClick={()=>[...(pickedGroup.knobs||[]),...(pickedGroup.custom||[]),...(pickedGroup.selects||[]),...(pickedGroup.toggles||[])].forEach(id=>{const c=controlOf(id);if(c)setControl(id,c.default,true);})}><RotateCcw size={12}/> Group to automatic</button></div></div>
      <div className="ctl-body">
       <div className="ctl-controls">
        {(()=>{const ids=[...(pickedGroup.knobs||[]),...(profileIsCustom?(pickedGroup.custom||[]):[])];const direct=(pickedGroup.fields||[]).filter(id=>fieldsById[id]&&!HIDDEN_FIELDS[product].includes(id));const big=ids.length+direct.length<=3?'xl':'l';return ids.length?<div className="ctl-row">{ids.map(id=>knob(id,big))}</div>:null;})()}
        {!!(pickedGroup.fields||[]).filter(id=>fieldsById[id]&&!HIDDEN_FIELDS[product].includes(id)).length&&<div className="ctl-row"><span className="ctl-row-title">Direct processing values</span>{pickedGroup.fields.filter(id=>fieldsById[id]&&!HIDDEN_FIELDS[product].includes(id)).map(id=>fieldKnob(fieldsById[id],(pickedGroup.knobs||[]).length+(pickedGroup.fields||[]).length<=3?'xl':'m'))}</div>}
        {!!(pickedGroup.selects||[]).length&&<div className="ctl-row selects">{pickedGroup.selects.map(id=>select(id))}</div>}
        {!!(pickedGroup.toggles||[]).length&&<div className="ctl-row toggles">{pickedGroup.toggles.map(id=>toggle(id))}</div>}
        {pickedGroup.reference&&<div className="ctl-row reference-row"><ReferenceBox r={ref} busy={s.referenceBusy} send={send}/><small className="ctl-note">{master?'Steers tone, loudness and width conservatively; the waveform is never copied.':'The role replaces the inferred hypothesis only; the measurements still set every amount.'}</small></div>}
        {master&&pickedGroup.id==='direction'&&!profileIsCustom&&<small className="ctl-note">Choose the Custom profile to set your own loudness goal and ceiling.</small>}
       </div>
      </div>
     </div>
    </div>}
    {tab==='modules'&&<div className="workspace">
     <CardStrip ariaLabel="Processing modules" picked={pickedModule} onPick={id=>setPicked(p=>({...p,modules:id}))} items={visibleOrder.map(g=>{const st=groupsById[g]||{};return {id:g,name:GROUP_NAMES[g]||g,hint:GROUP_HINTS[g],state:groupState(g),stateLabel:moduleLabel(g),switch:true,on:!st.off,onSwitch:v=>send({type:'module',group:g,value:!!v})};})}/>
     {pickedModule&&(()=>{const g=pickedModule;const st=groupsById[g]||{};const off=!!st.off;const fs=moduleFields(g);const numeric=fs.filter(f=>!f.flag),flags=fs.filter(f=>f.flag);const anyHeld=s.fields.some(f=>f.group===g&&f.held);const lv=liveOf(g);const why=reasonsFor(g);
      const graph=g==='eq'?<EqGraph {...editorProps} spectrumIn={outBefore?outBefore.spectrum:null} spectrumOut={outAfter?outAfter.spectrum:null} selected={eqNode} onSelect={setEqNode} fill/>
       :g==='dynamicEq'?<DynEqGraph {...editorProps} gr={s.dynamicGr} spectrumIn={outBefore?outBefore.spectrum:null} selected={dynBand} onSelect={setDynBand} fill/>
       :g==='multiband'?<MultibandGraph {...editorProps} bandGr={s.bandGr} spectrumIn={outBefore?outBefore.spectrum:null} selected={band} onSelect={setBand} fill/>
       :g==='compressor'?<CompressorGraph {...editorProps} gr={s.compressorDb} inputDb={peaks[0]} outputDb={peaks[2]} fill/>
       :g==='glue'?<CompressorGraph {...editorProps} gr={s.glueDb} inputDb={peaks[0]} outputDb={peaks[2]} ratioField="glueRatio" thresholdField="threshold" label="Glue transfer curve" fill/>
       :g==='limiter'?<LimiterPanel values={values} peaks={peaks} holds={[holdInL,holdInR,holdL,holdR]} truePeakOut={outAfter?outAfter.truePeak:(outBefore?outBefore.truePeak:-100)} ceilingHit={!!outAfter&&outAfter.truePeak>(values.ceiling??-1)+.1} limiterNow={s.limiterNowDb} limiterPeak={s.limiterPeakDb} active={values.limiterOn!==0}/>
       :g==='stereo'?<StereoPanel values={values} correlation={live?live.correlation:1} lowCorrelation={live?live.lowCorrelation:1} sideRatio={live?live.sideRatio:0}/>
       :(g==='gain'||g==='output')?<LevelPanel peaks={peaks} holds={[holdInL,holdInR,holdL,holdR]}/>:null;
      // Rows of at most three knobs beside a graph.
      const chunk=(ids,n)=>ids.length<=n?[ids]:Array.from({length:Math.ceil(ids.length/n)},(_,i)=>ids.slice(i*n,i*n+n));
      const rows=(FIELD_ROWS[g]||[[null,numeric.map(f=>f.id)]]).flatMap(([title,ids])=>(graph?chunk(ids,3):[ids]).map((part,i)=>[i?null:title,part])).map(([title,ids])=>[title,ids.map(id=>fieldsById[id]).filter(f=>f&&numeric.includes(f))]).filter(([,fsr])=>fsr.length);
      const ksize=graph?(MATRIX[g]?'s':numeric.length<=1?'xl':'l'):(numeric.length<=3?'xl':'m');// gain / output keep one extra-large knob beside their level panel
      const kfinal=(g==='gain'||g==='output')?'xl':ksize;
      return <div className={'controller '+(graph?'split ':'')+(off?'off':'')}>
       <div className="ctl-head">
        <Toggle id={'module-'+g} label={GROUP_NAMES[g]} aria={GROUP_NAMES[g]+' enabled'} value={!off} onChange={v=>send({type:'module',group:g,value:!!v})}/>
        <span className={'module-chip '+groupState(g)}>{moduleLabel(g)}</span>
        <small className="ctl-hint">{GROUP_HINTS[g]}</small>
        {g==='compressor'&&!master&&<span className={'chip '+(s.sidechainBus?'ok':'')} title="Route another track to this plugin's sidechain input in the host to key the compressor from it">{s.sidechainBus?`Key ${fmtDb(s.sidechainDb)} dBFS`:'No sidechain signal'}</span>}
        {lv&&<div className="ctl-live"><GRMeter label={lv.label} value={Math.abs(lv.value||0)} max={12}/></div>}
        <div className="ctl-actions"><button className={'text-button '+(st.locked?'on':'')} aria-pressed={!!st.locked} aria-label={`${st.locked?'Unlock':'Lock'} ${GROUP_NAMES[g]}`} onClick={()=>send({type:'lock',group:g,value:!st.locked})}>{st.locked?<Lock size={12}/>:<Unlock size={12}/>} {st.locked?'Locked':'Lock'}</button>{anyHeld&&<button className="text-button" onClick={()=>s.fields.filter(f=>f.group===g&&f.held).forEach(releaseField)}><RotateCcw size={12}/> Module to automatic</button>}</div>
       </div>
       <div className={'ctl-body '+(off?'dimmed':'')}>
        {graph&&<div className="ctl-graph">{graph}</div>}
        <div className="ctl-controls">
         {MATRIX[g]?<div className="matrix-blocks">{MATRIX[g].blocks.map((blk,bi)=>{const sel=MATRIX[g].select==='eq'?eqNode:dynBand;const pick=MATRIX[g].select==='eq'?setEqNode:setDynBand;return <div key={bi} className="knob-matrix" style={{gridTemplateColumns:`auto repeat(${blk.cols.length},max-content)`}}><span/>{blk.cols.map(c=><span key={c} className="km-col">{c}</span>)}{blk.rows.filter(([,,ids])=>ids.some(id=>id&&fieldsById[id])).map(([rid,name,ids])=><React.Fragment key={rid}><button type="button" className={'km-row '+(sel===rid?'selected':'')} onClick={()=>pick(rid)}><i style={{background:MATRIX[g].color(rid)}}/>{name}</button>{ids.map((id,ci)=>id&&fieldsById[id]?<span key={id} className="km-cell">{fieldKnob(fieldsById[id],'s')}</span>:<span key={'e'+ci} className="km-cell empty"/>)}</React.Fragment>)}</div>;})}</div>
          :rows.map(([title,fsr],i)=><div key={i} className={'ctl-row '+(fsr.length<=2?'pair':'')}>{title&&<span className="ctl-row-title">{title}</span>}{fsr.map(f=>fieldKnob(f,kfinal))}</div>)}
         {!!flags.length&&<div className="ctl-row toggles">{flags.map(f=><span key={f.id} className={'flag-wrap '+(f.held?'held':'')}><Toggle id={'field-'+f.id} label={f.label} value={fieldValue(f)>=.5?1:0} disabled={locked(g)&&!f.held} onChange={v=>setField(f,v,true)}/>{f.held&&<button className="knob-release" aria-label={`Release ${f.label}`} onClick={()=>releaseField(f)}><RotateCcw size={9}/> auto</button>}</span>)}</div>}
         {!rows.length&&!flags.length&&<small className="ctl-note">This module has no adjustable values.</small>}
        </div>
       </div>
       <div className="ctl-why">{why.length?<><ShieldCheck size={11}/><span>{why.join(' ')}</span></>:<span className="muted">{s.committed?'No decision mentions this module for this material.':'No pass committed yet.'}</span>}</div>
      </div>;})()}
    </div>}
   </div>
  </div>}
 </div>;
}
// The height of a box: read when the box appears and again whenever a ResizeObserver reports that the
// layout changed it (a window resize, a level switch), never per frame. Returns [ref, height].
function useBoxHeight(){
 const [h,setH]=useState(0);const observer=useRef(null);
 const ref=useCallback(el=>{if(observer.current){observer.current.disconnect();observer.current=null;}if(!el)return;const read=()=>setH(Math.round(el.getBoundingClientRect().height));read();if(typeof ResizeObserver!=='undefined'){observer.current=new ResizeObserver(read);observer.current.observe(el);}},[]);
 return [ref,h];
}
// Horizontal card strip: five cards centred; arrows page through the rest one card at a time.
function CardStrip({items,picked,onPick,ariaLabel}){
 const per=5;const max=Math.max(0,items.length-per);const [start,setStart]=useState(0);
 const s=clamp(start,0,max);
 useEffect(()=>{const i=items.findIndex(x=>x.id===picked);if(i<0)return;if(i<s)setStart(i);else if(i>=s+per)setStart(Math.min(max,i-per+1));},[picked,items.length]);// eslint-disable-line
 const paged=items.length>per;
 return <div className={'cards '+(paged?'paged':'')} data-count={items.length} data-ids={items.map(i=>i.id).join(' ')}>
  {paged&&<button type="button" className="cards-arrow" aria-label="Previous cards" disabled={s<=0} onClick={()=>setStart(Math.max(0,s-1))}><ChevronLeft size={18}/></button>}
  <div className="cards-strip" role="listbox" aria-label={ariaLabel}>
   {items.slice(s,s+per).map(it=>{const Icon=it.icon;return <div key={it.id} role="option" tabIndex={0} aria-selected={picked===it.id} data-id={it.id} className={'fx-card '+(it.switch?'module ':'')+it.state+(picked===it.id?' selected':'')} onClick={()=>onPick(it.id)} onKeyDown={e=>{if(e.key==='Enter'||e.key===' '){onPick(it.id);e.preventDefault();}}}>
    <div className="fx-top">{it.switch?<button type="button" className={'fx-switch '+(it.on?'on':'')} role="switch" aria-checked={it.on} aria-label={`${it.name} module`} title={it.on?'Switch this module off':'Switch this module on'} onClick={e=>{e.stopPropagation();it.onSwitch(!it.on);}}><i/></button>:<span className="fx-icon">{Icon&&<Icon size={13}/>}</span>}<b>{it.name}</b></div>
    <small className="fx-hint">{it.hint}</small>
    <span className={'fx-state '+it.state}>{it.stateLabel}</span>
   </div>;})}
  </div>
  {paged&&<button type="button" className="cards-arrow" aria-label="Next cards" disabled={s>=max} onClick={()=>setStart(Math.min(max,s+1))}><ChevronRight size={18}/></button>}
 </div>;
}
function ReferenceBox({r,busy,send}){
 if(r&&r.valid)return <div className="reference"><FileAudio size={13}/><span title={r.name}>{r.name} · {Number(r.lufs).toFixed(1)} LUFS</span><button className="icon-button small" aria-label="Clear reference" title="Remove the reference recording" onClick={()=>send({type:'clearReference'})}><X size={12}/></button></div>;
 return <button className="text-button" onClick={()=>send({type:'reference'})} disabled={!!busy}><FileAudio size={13}/> {busy?'Measuring reference…':'Reference recording…'}</button>;
}
createRoot(document.getElementById('root')).render(<App/>);
