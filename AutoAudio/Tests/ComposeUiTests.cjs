// Auto Compose (product 3.2.2; the plugin was called Note Bend until 2.4.0): the model, the piano
// roll, the parts, the instrument rack and the chord panel with its wheel.
// 1. The model alone (no page): Bezier segments and the old shaped segments, the LFO with its
//    shapes, run and depth points, the note tools (quantize, strum, chop, detune, arpeggiate, join,
//    split, simplify, bake, brush stroke), stamp chords, naming and recognising chords, chord
//    suggestions (of the key, as sevenths, borrowed), completing a progression, voice leading,
//    writing only what changed of a progression, chords changed by hand, reading chords from notes.
// 2. The preview page: what is on it, that it fits from 760x480 to 1600x1000, its popovers.
// 3. Against a mocked plugin, where every change can be read back as the clip the page sends:
//    pencil, ends, points, curve handles, moving a stretch of a bent note, the LFO on the note,
//    the side tools and their choices, brush, stamp, cut, erase, the keyboard, the expression
//    lanes, the output panel and the bend range, and the messages to the plugin.
// 4. The chord panel against the mocked plugin, a palette: a chord pressed is heard and nothing is
//    written; every chord that fits the selected notes, in a box that scrolls; what comes next after
//    the chords of the roll; a phrase of four; voicing; a chord carried into the roll and onto the
//    chord line (which shows the chords the roll holds); chords of the roll replaced and removed.
// 5. 3.0.0: the right button, parts, the rack, the chord wheel, chords from notes, the chord line.
// 6. 3.1.0: pause, stop and the start marker; a bend heard while it is pulled; time signatures; a
//    controller lane; a drawn LFO; swing and small differences; the parts as blocks in time (move,
//    repeat, cut, copy, join); a chord heard before it is added and lying as it is set; scales and
//    chords of the user's own; what the rack says about MPE, outputs and memory; the keys and the
//    size of the page (clicks, lists and the ruler at 125 %).
// 7. 3.2.0: notes that are played on as one (legato) and the range that needs; the speed of an LFO
//    over time and its depth at each end; a note carried on to another pitch with the arrow after
//    it; the Listen tool; pitch points selected together; the stretch of the ruler that repeats;
//    a new clip. (Notes dragged out of the window and the MIDI panel are in 3 and 5.)
//    And what 3.1.0 had left: a part that stands in further places, several controllers at once,
//    a signature that changes at a bar line.
const path=require('node:path');const assert=require('node:assert/strict');
const {chromium}=require(require.resolve('playwright',{paths:[path.resolve(__dirname,'../UI'),__dirname]}));
const launchArgs=['--no-sandbox','--disable-dev-shm-usage','--disable-gpu',...(process.platform==='linux'?['--single-process']:[])];
const file='file://'+path.resolve(__dirname,'../UI/dist/compose.html');
const BW=72,RH=16,TOP=108;// pixels per beat and per row at the starting zoom
const near=(a,b,eps=.011)=>Math.abs(a-b)<=eps;
const tools=(page)=>{const grid=page.locator('svg.grid');
 const pos=async(beat,pitch,dy=0)=>{const b=await grid.boundingBox();return [b.x+beat*BW,b.y+(TOP-pitch)*RH+RH/2+dy];};
 const click=async(beat,pitch,opts)=>{const [x,y]=await pos(beat,pitch);await page.mouse.click(x,y,opts);};
 const dbl=async(beat,pitch,dy=0)=>{const [x,y]=await pos(beat,pitch,dy);await page.mouse.dblclick(x,y);};
 const dragTo=async(b0,p0,b1,p1,opts={})=>{const [x0,y0]=await pos(b0,p0),[x1,y1]=await pos(b1,p1);await page.mouse.move(x0,y0);await page.mouse.down({button:opts.button||'left'});if(opts.hold)await page.waitForTimeout(opts.hold);await page.mouse.move((x0+x1)/2,(y0+y1)/2,{steps:3});await page.mouse.move(x1,y1,{steps:3});await page.mouse.up({button:opts.button||'left'});};
 const held=async(key,fn)=>{await page.keyboard.down(key);try{await fn();}finally{await page.keyboard.up(key);}};
 return {grid,pos,click,dbl,dragTo,held};};
(async()=>{
// ------------------------------------------------------------------ 1. the model
{const m=await import(require('node:url').pathToFileURL(path.resolve(__dirname,'../UI/src/compose/model.js')).href);
 // Segments: the old shaped line is unchanged; a handle at either end makes a Bezier curve that
 // starts and ends on its points, never runs backwards in time and answers one value per time.
 assert.equal(m.valueAt([{t:1,v:2}],.5),1,'a plain segment is a straight line');assert.equal(m.valueAt([{t:1,v:2,sm:true}],.5),1);assert.ok(m.valueAt([{t:1,v:2,b:.5}],.5)<1,'a bowed segment arrives late');
 {const a={t:0,v:0,o:[.5,0]},b={t:1,v:2,i:[-.5,0]};const v=[0,.25,.5,.75,1].map(t=>m.segmentAt(a,b,t));
  assert.ok(near(v[0],0,1e-6)&&near(v[4],2,1e-6)&&near(v[2],1,1e-4),'a mirrored curve starts and ends on its points and passes half way at half time');
  for(let i=1;i<v.length;i++)assert.ok(v[i]>=v[i-1],'an eased curve only rises');assert.ok(v[1]<.5&&v[3]>1.5,'level handles ease in and out');
  const arc=[{t:0,v:0,o:[1/3,4/3]},{t:1,v:0,i:[-1/3,4/3]}];assert.ok(near(m.valueAt(arc,.5),1,1e-4),'handles lifted by 4/3 raise the middle of a level stretch by one');
  assert.ok(near(m.segmentAt({t:0,v:0,o:[9,0]},{t:1,v:1,i:[-9,0]},.5),.5,1e-4),'handles longer than their stretch are held inside it');}
 // The LFO: shapes, where it runs, and a depth that follows its points.
 {const sine={d:100,r:1,sync:true,delay:0,fade:0,shape:0,end:0,env:[]};
  assert.ok(near(m.vibratoAt(sine,.25,120),1,1e-9)&&near(m.vibratoAt(sine,.75,120),-1,1e-9),'a sine swings its depth either side');
  assert.ok(near(m.vibratoAt({...sine,shape:1},.125,120),.5,1e-9),'triangle');assert.ok(near(m.vibratoAt({...sine,shape:2},.25,120),.5,1e-9)&&near(m.vibratoAt({...sine,shape:2},.75,120),-.5,1e-9),'saw');
  assert.equal(m.vibratoAt({...sine,shape:3},.25,120),1);assert.equal(m.vibratoAt({...sine,shape:3},.75,120),-1,'square');
  assert.equal(m.vibratoAt({...sine,delay:1},.5,120),0,'nothing before it begins');assert.equal(m.vibratoAt({...sine,end:2},2.25,120),0,'nothing after it ends');assert.ok(m.vibratoAt({...sine,end:2},1.25,120)>0);
  assert.ok(near(m.vibratoAt({...sine,env:[{t:0,v:0},{t:1,v:1}]},.25,120),.25,1e-9),'the depth follows its points');
  const n=m.normalise({notes:[{id:1,s:0,l:2,p:60,vib:{d:100,r:4,sync:true,delay:.5,fade:0,end:1.5}}]}).notes[0];
  assert.deepEqual(m.lfoRun(n),[.5,1.5]);assert.equal(m.lfoCycles(n,120),4);
  const baked=m.bakeLfo(n,120);assert.equal(baked.vib,null);assert.ok(baked.bend.length>=30&&baked.bend.length<=260,'a baked LFO is points');
  for(const t of [.6,.9,1.2,1.45])assert.ok(Math.abs(m.valueAt(baked.bend,t)-m.offsetAt(n,t,120))<.2,'and they draw the same line');assert.ok(near(m.valueAt(baked.bend,1.9),0,.05));}
 // What the plugin reads: a normalised note carries every line, a handle only where there is one.
 {const d=m.normalise({notes:[{id:1,s:0,l:1,p:60,bend:[{t:.5,v:1,o:[.2,1],i:[-.2,-1]}],slide:[{t:0,v:.3}],pan:[{t:0,v:2}],vib:{d:20,shape:9}}],prog:{len:3,degs:[0,9]}});const n=d.notes[0];
  assert.deepEqual(Object.keys(n).sort(),['bend','cc','id','l','p','pan','press','s','slide','v','vib']);assert.deepEqual(n.bend[0].o,[.2,1]);assert.equal(n.pan[0].v,1);assert.equal(n.vib.shape,4,'a shape that is none is the last one there is');assert.deepEqual(n.vib.env,[]);
  assert.deepEqual(d.prog,{len:3,bass:true,rich:false,at:0,chords:[{r:0,q:'maj'},{r:11,q:'dim'}]},'a progression of 2.5.0, kept as degrees, is read as the chords of the key');assert.equal(m.normalise({}).prog,undefined);
  assert.deepEqual(m.normalise({prog:{len:4,rich:1,at:8,chords:[{r:14,q:'maj7',len:2},{r:0,q:'nope'},{r:10,q:'7'}]}}).prog,{len:4,bass:true,rich:true,at:8,chords:[{r:2,q:'maj7',len:2},{r:10,q:'7'}]},'a chord is a root and a kind the page knows');
  assert.deepEqual(Object.keys(m.normalise({notes:[{bend:[{t:1,v:1}]}]}).notes[0].bend[0]).sort(),['b','sm','t','v']);}
 // A point that says nothing is dropped; one that carries a handle is kept.
 {const n={id:1,s:0,l:2,p:60,v:.8,bend:[{t:0,v:0,b:0,sm:false},{t:2,v:0,b:0,sm:true}],press:[],slide:[],pan:[],vib:null};assert.deepEqual(m.tidy(n).bend,[]);
  const curved={...n,bend:[{...n.bend[0],o:[.6,1]},{...n.bend[1],i:[-.6,1]}]};assert.equal(m.tidy(curved).bend.length,2);}
 // The note tools.
 const three=m.normalise({notes:[{id:1,s:0,l:4,p:60},{id:2,s:0,l:4,p:64},{id:3,s:0,l:4,p:67},{id:4,s:5.1,l:1,p:72}]});
 assert.deepEqual(m.quantize(three,[4],.25).notes[3].s,5,'quantize moves the start to the grid');assert.equal(m.quantize(three,[4],.25).notes[3].l,1);
 {const up=m.strum(three,[1,2,3],{dir:'up',step:.125}).notes;assert.deepEqual(up.slice(0,3).map(n=>[n.s,n.s+n.l]),[[0,4],[.125,4],[.25,4]],'a strum spreads the starts and keeps the ends');
  const down=m.strum({...three,notes:up},[1,2,3],{dir:'down',step:.125}).notes;assert.deepEqual(down.slice(0,3).map(n=>n.s),[.25,.125,0],'strummed again the other way, from where the chord began');}
 {const r=m.chop(three,[1],1);const pieces=r.doc.notes.filter(n=>n.p===60);assert.deepEqual(pieces.map(n=>n.s),[0,1,2,3]);assert.ok(pieces.every(n=>near(n.l,.85)),'each piece ends before the next');assert.equal(r.ids.length,4);
  const bent=m.normalise({notes:[{id:1,s:0,l:2,p:60,bend:[{t:2,v:4}]}]});const parts=m.chop(bent,[1],1).doc.notes;assert.ok(near(m.valueAt(parts[1].bend,0),2),'a piece starts where the line was');}
 {const r=m.detune(three,[1],{voices:3,cents:12});const v=r.doc.notes.filter(n=>n.p===60);assert.equal(v.length,3);assert.deepEqual(v.map(n=>m.valueAt(n.bend,1)),[-.12,0,.12]);}
 {const r=m.arpeggiate(three,[1,2,3],{pattern:'updown',rate:.5});const made=r.doc.notes.filter(n=>r.ids.includes(n.id));assert.deepEqual(made.map(n=>n.p),[60,64,67,64,60,64,67,64]);assert.deepEqual(made.map(n=>n.s),[0,.5,1,1.5,2,2.5,3,3.5]);assert.equal(r.doc.notes.length,9,'the chord is replaced by its arpeggio');
  assert.deepEqual(m.arpeggiate(three,[1,2,3],{pattern:'down',rate:1}).doc.notes.slice(1).map(n=>n.p),[67,64,60,67]);}
 {const two=m.normalise({notes:[{id:1,s:0,l:1,p:60},{id:2,s:1,l:1,p:64}]});const r=m.join(two,[1,2]);assert.equal(r.doc.notes.length,1);const n=r.doc.notes[0];assert.equal(n.l,2);assert.equal(m.valueAt(n.bend,.5),0);assert.equal(m.valueAt(n.bend,1.5),4,'the joined note glides to the second pitch');
  const s=m.split(r.doc,1,1);assert.equal(s.doc.notes.length,2);assert.equal(m.valueAt(s.doc.notes[1].bend,0),4,'the right half starts on the pitch the line had');}
 assert.deepEqual(m.simplify([0,1,2,3,4].map(t=>({t,v:t*.5}))).map(q=>q.t),[0,4],'points on one straight line are not needed');assert.equal(m.simplify([{t:0,v:0},{t:1,v:2},{t:2,v:0}]).length,3);
 {const n=m.strokeNote([[2,60],[2.5,60],[3,62],[3.5,62],[4,64]],.25,p=>Math.round(p));assert.equal(n.s,2);assert.equal(n.p,60);assert.equal(n.l,2);assert.equal(m.valueAt(n.bend,2),4,'a stroke of the brush ends where the hand did');assert.ok(n.bend.length<=5);}
 // Chords: of the key, and of every kind for the stamp.
 const c=m.normalise({key:0,scale:'major'}),a=m.normalise({key:9,scale:'minor'}),penta=m.normalise({key:9,scale:'minorPent'}),none=m.normalise({key:2});
 assert.deepEqual([0,1,2,3,4,5,6].map(d=>m.chordLabel(c,d).name),['C','Dm','Em','F','G','Am','Bdim']);assert.deepEqual([0,1,2,3,4,5,6].map(d=>m.chordLabel(c,d).numeral),['I','ii','iii','IV','V','vi','vii°']);
 assert.deepEqual([0,1,2,3,4,5,6].map(d=>m.chordLabel(a,d).name),['Am','Bdim','C','Dm','Em','F','G']);assert.equal(m.harmonyOf(penta).id,'minor');assert.equal(m.harmonyOf(none).id,'major');assert.equal(m.chordLabel(none,0).name,'D');
 assert.deepEqual(m.stampChord(c,60,{family:'key',type:'triad',inv:0}),{pitches:[60,64,67],name:'C',inversions:3});assert.deepEqual(m.stampChord(c,61,{family:'key',type:'triad',inv:0}).pitches,[60,64,67],'in key, the stamp takes the nearest note of the scale');
 assert.equal(m.stampChord(c,60,{family:'key',type:'seventh',inv:0}).name,'Cmaj7');assert.equal(m.stampChord(c,67,{family:'key',type:'seventh',inv:0}).name,'G7');assert.equal(m.stampChord(c,71,{family:'key',type:'seventh',inv:0}).name,'Bm7♭5');
 assert.deepEqual(m.stampChord(c,61,{family:'sevenths',type:'m7',inv:1}),{pitches:[64,68,71,73],name:'C♯m7',inversions:4});assert.ok(m.CHORD_FAMILIES.reduce((n,f)=>n+f.types.length,0)>=24);
 for(const f of m.CHORD_FAMILIES)for(const t of f.types){const r=m.stampChord(c,60,{family:f.id,type:t.id,inv:0});assert.ok(r.pitches.length>=3&&r.name.length>0&&r.pitches.every((p,i)=>!i||p>r.pitches[i-1]),`${f.name} / ${t.name} stamps a chord`);}
 {const r=m.stamp(c,60,2,4,{family:'triads',type:'min',inv:0});assert.deepEqual(r.doc.notes.map(n=>[n.s,n.l,n.p]),[[2,4,60],[2,4,63],[2,4,67]]);assert.ok(r.doc.notes.every(n=>!n.ch),'stamped notes are ordinary notes');}
 // Naming and recognising chords.
 const dmaj=m.normalise({key:2,scale:'major'});const ch=(doc,...degs)=>degs.map(d=>m.keyChord(doc,d));const N=(list)=>list.map(x=>x.name);
 assert.deepEqual([0,1,2,3,4,5,6].map(d=>m.chordName(m.keyChord(dmaj,d,true))),['Dmaj7','Em7','F♯m7','Gmaj7','A7','Bm7','C♯m7♭5'],'the sevenths of D major');assert.deepEqual(ch(c,0,1,6).map(m.chordName),['C','Dm','Bdim']);
 assert.deepEqual([{r:2,q:'maj7'},{r:10,q:'maj7'},{r:0,q:'7'},{r:11,q:'m7'},{r:7,q:'min'},{r:3,q:'maj7'},{r:9,q:'sus4'}].map(x=>m.chordNumeral(dmaj,x)),['I','♭VI','♭VII','vi','iv','♭II','V'],'numerals are counted along the scale of the key, small for minor');assert.deepEqual([{r:5,q:'maj'},{r:0,q:'maj'},{r:7,q:'maj'},{r:10,q:'maj'},{r:2,q:'maj'}].map(x=>m.chordNumeral(a,x)),['VI','III','VII','♭II','IV'],'in A minor, F is VI and C is III');
 assert.deepEqual([m.neededRange(m.normalise({notes:[{s:0,l:1,p:60}]})),m.neededRange(m.normalise({notes:[{s:0,l:1,p:60,bend:[{t:1,v:-3}]}]})),m.neededRange(m.normalise({notes:[{s:0,l:2,p:60,bend:[{t:1,v:11.5}],vib:{d:100,r:4,sync:true}}]})),m.neededRange(m.normalise({mode:'mpe',notes:[]})),m.fitRange(m.normalise({autoRange:false,range:2,notes:[{s:0,l:1,p:60,bend:[{t:1,v:9}]}]})).range],[2,12,24,48,2],'the range a clip needs: the smallest that holds its widest bend, vibrato included; 48 for MPE; a range chosen by hand stays');
 assert.deepEqual(m.identify([50,54,57,61]),{r:2,q:'maj7',exact:true});assert.deepEqual(m.identify([48,52,55,58]),{r:0,q:'7',exact:true});assert.deepEqual(m.identify([57,62,64]),{r:9,q:'sus4',exact:true});
 assert.deepEqual(m.identify([59,62,66,69]),{r:11,q:'m7',exact:true},'B, D, F sharp, A over B is B minor seven');assert.deepEqual(m.identify([62,66,69,71]),{r:2,q:'6',exact:true},'the same notes over D are D six');
 assert.deepEqual(m.identify([64,67,72]),{r:0,q:'maj',exact:true},'an inversion is still its chord');assert.deepEqual(m.identify([36,60,64,67,72]),{r:0,q:'maj',exact:true});assert.deepEqual(m.identify([60,64]),{r:0,q:'maj',exact:false},'a third alone is taken as the chord it hints at');
 assert.equal(m.identify([60,61,62]),null,'three neighbouring notes are no chord');assert.equal(m.identify([60]),null);assert.equal(m.identify([60,72]),null);
 for(const t of m.CHORD_TYPES)for(const root of [48,53,58]){const got=m.identify(t.semis.map(x=>root+x));assert.deepEqual(got,{r:root%12,q:t.id,exact:true},`${t.name} is recognised from its own notes`);}
 // What comes next. Every chord of the key is ranked; the list follows how chords move.
 assert.equal(m.suggest(c,[])[0].name,'C','a progression likes to start at home');assert.equal(m.suggest(c,[]).length,7);
 assert.deepEqual(N(m.suggest(c,ch(c,0,4)).slice(0,2)).sort(),['Am','C'],'after the fifth: the sixth, or home');assert.equal(m.suggest(c,ch(c,3,4))[0].name,'C','the fifth resolves home');
 assert.equal(m.suggest(c,ch(c,0,1))[0].name,'G','after the second comes the fifth');assert.equal(m.suggest(c,ch(c,0,5))[0].name,'F');assert.equal(m.suggest(a,ch(a,3,4))[0].name,'Am');assert.equal(m.suggest(a,ch(a,0,5))[0].name,'G');
 for(const doc of [c,a,penta,none,m.normalise({key:4,scale:'dorian'}),m.normalise({key:7,scale:'harmonic'})])for(let prev=0;prev<7;prev++){const list=m.suggest(doc,ch(doc,0,prev));
  assert.equal(list.at(-1).deg,prev,'staying on the same chord is the last thing suggested');assert.equal(list.at(-1).why,'Stay');assert.ok(list[0].score>=2&&list.every((x,i)=>!i||x.score<=list[i-1].score));assert.ok(m.chordLabel(doc,list[0].deg).plain,'the first suggestion is a plain major or minor chord');assert.ok(list.every(x=>x.why.length>0));}
 {const last=m.suggest(c,ch(c,0,5,3));assert.equal(last[0].name,'G');assert.equal(last[0].why,'Leads back to C','the last chord of a phrase is chosen to turn it round');}
 {const mid=m.suggest(c,ch(c,0,3,0),1);assert.ok(['F','G'].includes(mid[0].name),'a chord in the middle is judged by both neighbours');assert.ok(mid.find(x=>x.name==='Bdim').score<mid[0].score/3);}
 assert.deepEqual(N(m.suggest(c,[],0,true).slice(0,4)),['Cmaj7','Am7','Fmaj7','G7'],'asked for sevenths, the suggestions are the sevenths of the key');
 assert.deepEqual(N(m.borrowed(dmaj)),['B♭','C','Gm']);assert.deepEqual(N(m.borrowed(dmaj,true)),['B♭maj7','C7','Gm7'],'in a major key: the flat sixth, the flat seventh and the minor fourth');assert.deepEqual(N(m.borrowed(a)),['D','E','B♭']);
 {const after=m.suggest(dmaj,[{r:2,q:'maj7'},{r:10,q:'maj7'}],2,true);assert.ok(['A7','Dmaj7'].includes(after[0].name)&&after[0].score>=5,'after a chord from outside the key, the way back is suggested');assert.ok(['Dmaj7','Gmaj7'].includes(m.suggest(dmaj,[{r:0,q:'7'}],1,true)[0].name));}
 // Completing: whole phrases of four, every chord from the key, another idea on another request.
 for(const doc of [c,a,penta]){for(let t=0;t<6;t++){const loop=m.complete(doc,[],t);assert.equal(loop.length,4);assert.ok(loop.every(x=>m.degreeOf(doc,x)>=0&&['maj','min'].includes(x.q)));}
  assert.notDeepEqual(m.complete(doc,[],0),m.complete(doc,[],1));
  for(const start of [[0],[3],[5,3],[0,4,5]]){const done=m.complete(doc,ch(doc,...start));assert.equal(done.length,4);assert.deepEqual(done.slice(0,start.length),ch(doc,...start),'what was chosen is kept');for(let i=1;i<4;i++)assert.notEqual(done[i].r,done[i-1].r,'no chord twice in a row');}
  assert.equal(m.complete(doc,ch(doc,0,4,5,3)).length,8);assert.equal(m.complete(doc,ch(doc,0,4,5,3,0)).length,8);}
 assert.notDeepEqual(m.complete(c,ch(c,0),0),m.complete(c,ch(c,0),1),'asked again, the rest is written another way');assert.ok(m.complete(c,[],0,true).every(x=>m.typeOf(x.q).semis.length===4));
 // Voice leading: each chord sits as near the one before as its notes allow, all in the key.
 {const prog={len:4,bass:true,rich:false,at:0,chords:ch(c,0,4,5,3,1,4,0)};const chords=m.progressionChords(prog);
  for(let i=0;i<chords.length;i++){const x=chords[i];assert.equal(x.pitches.length,4);assert.ok(x.pitches[0]>=36&&x.pitches[0]<48,'the bass note is in the second octave');assert.ok(x.pitches.every(p=>m.inScale(c,p)));assert.ok(x.pitches.slice(1).every(p=>p>=48&&p<=81));
   assert.equal(x.pitches[0]%12,x.chord.r,'the bass note is the root');assert.equal(x.at,i*4);
   if(i){const move=x.pitches.slice(1).reduce((s,p,k)=>s+Math.abs(p-chords[i-1].pitches[k+1]),0);assert.ok(move<=7,`from one chord to the next the three voices move ${move} semitones in all`);}}
  assert.deepEqual(m.progressionChords({...prog,bass:false})[0].pitches,[60,64,67],'the first chord is in root position round middle C');
  const nine=m.voicing({r:0,q:'maj9'},null);assert.equal(nine.length,5);assert.ok(nine.every((p,i)=>p>=48&&p<=84&&(!i||p>nine[i-1])));
  const sukoon=[{r:2,q:'maj7'},{r:10,q:'maj7'},{r:2,q:'maj7'},{r:0,q:'7'},{r:11,q:'m7',len:2},{r:0,q:'7',len:1},{r:9,q:'sus4',len:1}];const sk=m.progressionChords({len:4,bass:true,rich:true,at:0,chords:sukoon});
  assert.deepEqual(sk.map(x=>[x.at,x.len]),[[0,4],[4,4],[8,4],[12,4],[16,2],[18,1],[19,1]],'a chord with a length of its own moves the ones after it');for(const x of sk)assert.deepEqual(m.identify(x.pitches),{r:x.chord.r,q:x.chord.q,exact:true},'every written chord is recognised as itself');}
 // Writing a progression: only the chords that changed, never a note drawn by hand, never a chord note changed by hand elsewhere.
 {const hand=m.normalise({key:0,scale:'major',length:8,notes:[{id:7,s:1,l:1,p:84}]});const prog={len:4,bass:true,rich:false,at:0,chords:ch(c,0,4,5,3)};const at=(doc,s)=>doc.notes.filter(n=>n.ch&&n.s===s);const idsAt=(doc,s)=>at(doc,s).map(n=>n.id);
  let r=m.setProgression(hand,prog);assert.equal(r.doc.notes.filter(n=>n.ch).length,16);assert.equal(r.doc.length,16,'the clip grows to hold the chords');assert.equal(r.doc.notes.filter(n=>!n.ch).length,1);assert.deepEqual(r.doc.prog,prog);assert.deepEqual([r.head,r.tail],[0,0]);
  // The fourth chord is changed by hand in the roll (its top note moved): it stays as it is when the third is replaced.
  const top=Math.max(...at(r.doc,12).map(x=>x.p));const byHand={...r.doc,notes:r.doc.notes.map(n=>n.ch&&n.s===12&&n.p===top?{...n,p:n.p+12}:n)};const kept0=idsAt(byHand,0),kept12=at(byHand,12).map(n=>[n.id,n.p]);
  r=m.setProgression(byHand,{...prog,chords:[prog.chords[0],prog.chords[1],m.keyChord(c,1),prog.chords[3]]});assert.deepEqual([r.head,r.tail],[2,1],'the chords before and after the one that changed are left alone');assert.deepEqual(idsAt(r.doc,0),kept0);assert.deepEqual(at(r.doc,12).map(n=>[n.id,n.p]),kept12);
  assert.deepEqual(at(r.doc,8).map(n=>n.p%12).sort((x,y)=>x-y),[2,2,5,9],'the third chord is now D minor');assert.equal(r.doc.notes.filter(n=>n.ch).length,16);
  // A chord taken out: the chords after it move up, notes and all.
  const second=idsAt(r.doc,4);let t=m.setProgression(r.doc,{...r.doc.prog,chords:r.doc.prog.chords.slice(1)});assert.deepEqual([t.head,t.tail],[0,3]);assert.deepEqual(idsAt(t.doc,0),second);assert.equal(t.doc.notes.filter(n=>n.ch).length,12);assert.deepEqual(at(t.doc,8).map(n=>[n.id,n.p]),kept12);
  // One chord with a length of its own: the ones after it move, nothing else is written.
  t=m.setProgression(r.doc,{...r.doc.prog,chords:r.doc.prog.chords.map((x,i)=>i===1?{...x,len:2}:x)});assert.deepEqual([t.head,t.tail],[1,2]);assert.deepEqual([...new Set(t.doc.notes.filter(n=>n.ch).map(n=>n.s))].sort((x,y)=>x-y),[0,4,6,10]);assert.ok(at(t.doc,4).every(n=>n.l===2));assert.deepEqual(at(t.doc,10).map(n=>[n.id,n.p]),kept12);
  r=m.setProgression(r.doc,{...r.doc.prog,len:8});assert.ok(r.doc.notes.filter(n=>n.ch).every(n=>n.l===8));assert.equal(r.doc.length,32);
  r=m.setProgression(r.doc,{...r.doc.prog,bass:false});assert.equal(r.doc.notes.filter(n=>n.ch).length,12);
  assert.deepEqual(m.transposeProg(r.doc.prog,2).chords.map(m.chordName),['D','A','Em','G']);
  r=m.setProgression(r.doc,{...r.doc.prog,chords:[]});assert.equal(r.doc.notes.length,1);assert.equal(r.doc.notes[0].id,7);assert.equal(r.doc.prog,undefined,'a cleared progression leaves the hand-drawn notes');}
 // Chord notes changed by hand: the progression shows the chord they now make; notes that make no chord are flagged.
 {const two=m.setProgression(m.normalise({key:0,scale:'major'}),{len:4,bass:true,rich:false,at:0,chords:ch(c,0,4)}).doc;const to=[40,64,67,71];let k=0;
  const em={...two,notes:two.notes.map(n=>n.ch&&n.s===4?{...n,p:to[k++]}:n)};assert.deepEqual(m.heardChords(em,em.prog).map(h=>h.same),[true,false]);assert.deepEqual(m.adoptProg(em).chords.map(m.chordName),['C','Em'],'G changed by hand into E minor is E minor');
  assert.deepEqual(m.heardChords(em,m.adoptProg(em)).map(h=>h.same),[true,true]);assert.equal(m.adoptProg(two),two.prog);
  k=0;const odd={...two,notes:two.notes.map(n=>n.ch&&n.s===4?{...n,p:[43,60,61,62][k++]}:n)};assert.deepEqual(m.adoptProg(odd).chords.map(m.chordName),['C','G'],'notes that make no chord leave the chord as it was');assert.equal(m.heardChords(odd,odd.prog)[1].same,false);}
 // Reading chords from notes: notes that start together are a chord and last until the next.
 {const mk=(s,l,ps)=>ps.map(p=>({s,l,p}));const notes=[...mk(0,4,[62,66,69,73]),...mk(4,4,[58,62,65,69]),{s:5.5,l:.5,p:86},...mk(8,2,[59,62,66,69]),...mk(10,1,[60,64,67,70]),...mk(11,1,[57,62,64])].map((n,i)=>({id:i+1,...n}));
  const doc=m.normalise({key:2,scale:'major',notes});const r=m.readChords(doc);assert.deepEqual(r.prog.chords.map(x=>m.chordName(x)+(x.len?'/'+x.len:'')),['Dmaj7','B♭maj7','Bm7/2','C7/1','Asus4/1']);assert.deepEqual([r.prog.len,r.prog.at,r.prog.bass,r.prog.rich],[4,0,false,true]);assert.equal(r.ids.length,19,'the single note of the melody is not part of a chord');
  assert.deepEqual(m.readChords(doc,[10,11,12,13]).prog.chords.map(m.chordName),['Bm7'],'only the selected notes when notes are selected');assert.equal(m.readChords(m.normalise({notes:[{id:1,s:0,l:1,p:60},{id:2,s:2,l:1,p:64}]})),null);}
 // ---- 3.0.0: parts, more kinds of chord, the chords a few notes can be, what comes next by distance, voicings
 {// Parts: a clip always has one; a note without a part belongs to the first; what sounds; a stretch that repeats; a copy; removal.
  const one=m.normalise({notes:[{id:1,s:0,l:1,p:60,pt:1},{id:2,s:1,l:1,p:62,pt:9}],audition:true});assert.deepEqual(one.parts,[{id:1,name:'Part 1',hue:0}]);assert.deepEqual(one.notes.map(n=>n.pt),[undefined,undefined],'a part that is not there is the first part');assert.equal(one.audition,undefined);assert.equal(m.emptyDoc().v,2);
  const two=m.normalise({length:8,parts:[{id:1,name:'Lead'},{id:2,name:'Bass',rep:2,to:[3,3,99],mute:true},{id:2,name:'Twice'},{id:0}],notes:[{id:1,s:0,l:1,p:72},{id:2,s:.5,l:.5,p:36,pt:2},{id:3,s:3,l:.5,p:38,pt:2}]});
  assert.deepEqual(two.parts,[{id:1,name:'Lead',hue:0},{id:2,name:'Bass',hue:1,mute:true,rep:2,to:[3]}],'parts are read with a colour each; a second part of the same number and a part without one are dropped');
  assert.equal(m.partOf(two,two.notes[0]),1);assert.equal(m.partOf(two,two.notes[1]),2);assert.deepEqual([...m.soundingParts(two)],[1]);assert.deepEqual([...m.soundingParts(m.patchPart(two,2,{solo:true}))],[2],'a part on solo sounds alone');
  assert.deepEqual(m.repeatsOf(two,two.parts[1]).map(n=>[n.s,n.p,n.from]),[[2.5,36,2],[4.5,36,2],[6.5,36,2]],'the first two beats play again to the end of the clip; a note beyond them plays once');assert.deepEqual(m.repeatsOf(two,two.parts[0]),[]);
  assert.deepEqual(m.patchPart(two,2,{mute:false,rep:0,to:[]}).parts[1],{id:2,name:'Bass',hue:1},'what is switched off is not kept');
  const added=m.addPart(two);assert.equal(added.id,3);assert.deepEqual(added.doc.parts[2],{id:3,name:'Part 3',hue:2});
  const copy=m.duplicatePart(two,2);assert.equal(copy.doc.parts[2].name,'Bass copy');assert.equal(copy.doc.parts[2].rep,2);assert.deepEqual(copy.doc.parts[2].to,[3]);assert.deepEqual(copy.doc.notes.filter(n=>n.pt===copy.id).map(n=>[n.s,n.p]),[[.5,36],[3,38]]);assert.equal(new Set(copy.doc.notes.map(n=>n.id)).size,5);
  const gone=m.removePart(two,1);assert.deepEqual(gone.parts.map(q=>q.id),[2]);assert.deepEqual(gone.notes.map(n=>[n.p,n.pt]),[[36,undefined],[38,undefined]],'the notes of the part that is now first need no name of it');assert.equal(m.removePart(gone,2),gone,'the last part stays');
  const kept=m.removePart(two,2);assert.deepEqual(kept.notes.map(n=>n.p),[72]);
  // An arpeggio stays in the part of its chord.
  const arp=m.arpeggiate(m.normalise({parts:[{id:1},{id:2}],notes:[{id:1,s:0,l:2,p:60,pt:2},{id:2,s:0,l:2,p:64,pt:2}]}),[1,2]);assert.ok(arp.doc.notes.every(n=>n.pt===2));}
 {// Elevenths, thirteenths and altered chords have names and are recognised.
  assert.equal(m.CHORD_TYPES.length,33);assert.equal(m.WHEEL_KINDS.length,33);assert.equal(new Set(m.WHEEL_KINDS.map(t=>t.id)).size,33,'every kind is on the wheel once');
  assert.equal(m.chordName({r:0,q:'13'}),'C13');assert.equal(m.chordName({r:4,q:'7s9'}),'E7♯9');assert.equal(m.chordName({r:5,q:'maj7s11'}),'Fmaj7♯11');
  assert.deepEqual(m.identify([48,52,58,62,69]),{r:0,q:'13',exact:true});assert.deepEqual(m.identify([40,44,47,50,55]),{r:4,q:'7s9',exact:true});assert.deepEqual(m.identify([58,62,65,67,72]),{r:10,q:'69',exact:true},'B flat six-nine is not taken for the eleventh that has the same notes');}
 {// The chords a few notes can be: one note leaves many, every further note fewer; each says what it still needs.
  const doc=m.normalise({key:0,scale:'major'});const c=m.candidates(doc,[60],{limit:999}),cg=m.candidates(doc,[60,67],{limit:999}),ceg=m.candidates(doc,[60,64,67],{limit:999});
  assert.ok(c.length>cg.length&&cg.length>ceg.length&&ceg.length>5,'more notes, fewer chords');assert.ok(c.every(o=>o.tones.includes(0))&&cg.every(o=>o.tones.includes(0)&&o.tones.includes(7)));
  assert.deepEqual(m.rootsOf(cg).map(n=>n>0),[true,true,true,true,false,true,false,true,true,true,true,true],'no chord on E or on F sharp holds both C and G');
  assert.equal(ceg[0].name,'C');assert.equal(ceg[0].exact,true);assert.match(ceg[0].why,/as they are/);assert.equal(ceg[1].name,'Cmaj7');assert.deepEqual(ceg[1].missing,[11]);assert.equal(ceg[1].why,'Add B');
  assert.match(m.candidates(doc,[52,55,60])[0].why,/with E in the bass/,'an inversion is still the chord');assert.equal(m.candidates(doc,[57,60,64])[0].name,'Am');
  const cgC=cg.find(o=>o.name==='C'),cgCm=cg.find(o=>o.name==='Cm');assert.deepEqual(cgC.missing,[4]);assert.ok(cgC.inKey&&!cgCm.inKey&&cg.indexOf(cgC)<cg.indexOf(cgCm),'with the same notes to add, the chord of the key comes first');
  assert.ok(cg.every((o,i)=>!i||o.score>=cg[i-1].score));assert.deepEqual(m.candidates(doc,[]),[]);
  assert.equal(m.candidates(m.normalise({key:9,scale:'minor'}),[57,60],{limit:999}).find(o=>o.name==='Am').numeral,'i');}
 {// What could come next: three ways of weighing the same chords, and three pools to draw them from.
  const doc=m.normalise({key:0,scale:'major'});const C={r:0,q:'maj'},D={r:2,q:'maj'},G={r:7,q:'maj'};const names=(l)=>l.map(o=>o.name);
  const bal=m.explore(doc,[C],1,{mode:'balanced'}),near=m.explore(doc,[C],1,{mode:'closest'}),far=m.explore(doc,[C],1,{mode:'far'});
  assert.ok(['F','G'].includes(bal[0].name)&&bal[0].from==='key');assert.ok(['Em','Am'].includes(near[0].name)&&near[0].stay===2,'closest: two notes stay');assert.match(near[0].why,/2 notes stay/);assert.ok(far[0].from!=='key','unexpected: a chord from outside the key first');
  assert.ok(!names(bal).includes('C'),'the chord that sounds is not offered again');assert.ok(bal.every((o,i)=>!i||o.score<=bal[i-1].score));
  assert.ok(m.explore(doc,[C],1,{pool:'key'}).every(o=>o.from==='key'));const lent=m.explore(doc,[C],1,{pool:'borrowed'});assert.ok(lent.length>=5&&lent.every(o=>o.from==='borrowed'));assert.ok(names(lent).includes('B♭')&&names(lent).includes('A♭')&&names(lent).includes('Fm'));assert.match(lent[0].why,/From C minor/);
  const all=m.explore(doc,[C],1,{pool:'all'});assert.ok(all.some(o=>o.from==='dominant'&&o.name==='D'&&/Leads to G/.test(o.why)),'the fifth of a chord of the key says where it leads');assert.ok(all.some(o=>o.name==='A'&&/Leads to Dm/.test(o.why)));
  const after=m.explore(doc,[C,D],2,{mode:'balanced'});assert.equal(after[0].name,'G');assert.equal(after[0].why,'Where D leads','a chord from outside the key that is a fifth is expected to resolve');
  assert.equal(m.explore(doc,[C,G],2,{mode:'balanced',rich:true})[0].chord.q.includes('7'),true,'with sevenths, sevenths are offered');
  assert.ok(m.explore(doc,[],0,{mode:'far'})[0].from==='key','a progression starts in the key, whatever the way of going on');
  // A whole phrase by rule: as many chords as asked for, none following itself, another one on another request.
  for(const mode of ['closest','balanced','far']){const made=m.compose(doc,[],{count:8,mode,pool:'all'});assert.equal(made.length,8);for(let i=1;i<8;i++)assert.ok(made[i].r!==made[i-1].r||made[i].q!==made[i-1].q,`${mode}: no chord follows itself`);assert.ok(new Set(made.map(m.chordName)).size>=4,`${mode}: the phrase moves`);}
  assert.notDeepEqual(m.compose(doc,[],{count:8,turn:1}),m.compose(doc,[],{count:8,turn:0}));assert.deepEqual(m.compose(doc,[C,G],{count:2}).slice(0,2),[C,G],'what is there is kept');
  assert.ok(m.compose(doc,[],{count:8,mode:'balanced',pool:'key'}).every(c=>m.chordInKey(doc,c)),'in key means in key');}
 {// Voicings: inversion, close, open and spread, the octave, a bass note.
  const C={r:0,q:'maj'},Cmaj7={r:0,q:'maj7'},B={r:11,q:'min'};
  assert.deepEqual(m.voice(C),[60,64,67]);assert.deepEqual(m.voice(C,{inv:1}),[64,67,72]);assert.deepEqual(m.voice(C,{inv:2}),[67,72,76]);assert.deepEqual(m.voice(C,{inv:9}),[67,72,76],'an inversion beyond the last is the last');
  assert.deepEqual(m.voice(Cmaj7,{style:'open'}),[55,60,64,71],'open: the second note from the top an octave down');assert.deepEqual(m.voice(Cmaj7,{style:'spread'}),[48,55,64,71],'spread: root and fifth below');
  assert.deepEqual(m.voice(C,{oct:1}),[72,76,79]);assert.deepEqual(m.voice(C,{bass:true}),[36,60,64,67]);assert.deepEqual(m.voice(B),[59,62,66],'a root in the upper half of the octave sits below middle C');
  assert.ok(m.voice({r:0,q:'13'},{oct:2}).every(p=>p<=m.TOP),'nothing leaves the keyboard');
  assert.deepEqual(m.chordTones({r:7,q:'7'}),[7,11,2,5]);assert.equal(m.chordInKey(m.normalise({key:0,scale:'major'}),{r:7,q:'7'}),true);assert.equal(m.chordInKey(m.normalise({key:0,scale:'major'}),{r:2,q:'maj'}),false);
  assert.deepEqual(m.FIFTHS.map((r,i)=>i?(r-m.FIFTHS[i-1]+12)%12:7),Array(12).fill(7),'the wheel goes round in fifths');}
}
const browser=await chromium.launch({headless:true,executablePath:process.env.AUTO_CHROMIUM||undefined,args:launchArgs});
// ------------------------------------------------------------------ 2. the preview page
{const errors=[];const page=await browser.newPage({viewport:{width:1180,height:720}});page.on('pageerror',e=>errors.push(String(e)));await page.goto(file);await page.locator('.note').first().waitFor();
 assert.equal(await page.locator('.bar-brand b').textContent(),'Auto Compose');
 assert.equal(await page.locator('.note').count(),9,'the preview clip has nine notes');assert.equal(await page.locator('.note .ribbon').count(),9,'every note is a ribbon');assert.ok(await page.locator('.note.bent').count()>=6,'notes with a bend or a vibrato follow their pitch');
 assert.equal(await page.locator('.empty').count(),0);assert.equal(await page.locator('.inspector').count(),0,'there is no inspector: a note is edited on the note');
 assert.deepEqual(await page.locator('.segmented.tools button').evaluateAll(b=>b.map(x=>x.getAttribute('aria-label'))),['Pencil','Listen','Bend','Select','Cut','Brush','Stamp']);assert.equal(await page.locator('[data-tool=draw]').getAttribute('aria-pressed'),'true','the pencil is in the hand to begin with');
 assert.deepEqual(await page.locator('.side-main').evaluateAll(b=>b.map(x=>x.getAttribute('aria-label'))),['Ramp','LFO','Strum','Join','Chop','Detune','Arp','Quantize','Vary']);
 assert.deepEqual(await page.locator('.lane-head [role=tab]').allTextContents(),['Velocity','Pressure','Slide','Pan','Mod wheel']);
 assert.equal(await page.locator('.chord-panel').count(),0,'the chord panel waits behind its button');assert.equal(await page.locator('.rack .layer').count(),1,'the rack is open, with the piano in it');assert.equal(await page.locator('.rack .layer-words b').textContent(),'Piano');assert.equal(await page.locator('.parts .part').count(),1,'a clip starts with one part');
 // How few things there are to set: the whole page, with the rack open, holds this many controls.
 const controls=await page.locator('button:visible,input:visible').count();assert.ok(controls<=60,`the page shows ${controls} controls`);// 3.1.0 added six: stop, the parts lane, the time signature, Vary and the choices of Vary and Quantize
 // The chord panel opens floating over the roll, on its wheel: twelve roots round the chord, the twelve everyday kinds round them.
 await page.getByRole('button',{name:'Chords',exact:true}).click();assert.equal(await page.locator('.chord-panel.floating .wheel').count(),1,'the chord panel floats over the roll and shows the wheel');
 assert.equal(await page.locator('.wheel [data-root]').count(),12);assert.equal(await page.locator('.wheel [data-kind]').count(),12);assert.equal(await page.locator('.wheel [data-dot],.wheel [data-shape]').count(),0,'nothing else stands on the wheel');
 assert.equal(await page.locator('.voicing').count(),0,'how a chord lies on the keys is one click away');await page.locator('[data-id=voicing]').click();assert.equal(await page.locator('.voicing .dropdown').count(),2);assert.equal(await page.locator('.voicing button:visible').count(),2+2+1,'inversion and voicing, the octave down and up, the bass');await page.locator('[data-id=voicing]').click();
 {const fitsIn=await page.locator('.wheel [data-kind]').evaluateAll(g=>g.every(k=>{const p=k.querySelector('path').getBoundingClientRect(),t=k.querySelector('text').getBoundingClientRect();return t.width<=p.width-6&&t.left>=p.left&&t.right<=p.right;}));assert.ok(fitsIn,'every name on the wheel lies inside its field');}
 assert.equal(await page.locator('.wheel .w-root.on .w-note').textContent(),'A','the key note stands at the top of the wheel and is its first chord');assert.match(await page.locator('.wheel .w-name').textContent(),/^Am$/);
 {const top=await page.locator('.wheel [data-root="9"] path').boundingBox(),box=await page.locator('.wheel').boundingBox();assert.ok(Math.abs(top.x+top.width/2-(box.x+box.width/2))<2&&top.y<box.y+box.height*.35,'the key note is at twelve o\'clock');}
 assert.ok(await page.locator('.chord-box.next .tile').count()>=10,'what could come next: every chord, in a box that scrolls');assert.equal(await page.locator('.chord-box.fits').count(),0);assert.equal(await page.locator('.phrase-chord').count(),4,'and a phrase of four');
 {const box=await page.locator('.chord-box.next .tiles').evaluate(e=>[e.scrollHeight>e.clientHeight,getComputedStyle(e).overflowY]);assert.deepEqual(box,[true,'auto']);}
 // The page fits, and nothing leaves the window, at every size the plugin window can have: with the chord panel open and closed.
 for(const open of ['wheel',false]){if(!open)await page.getByRole('button',{name:'Close the chord panel'}).click();
  for(const [w,h] of [[1600,1000],[1400,860],[1280,800],[1180,720],[1060,680],[980,640],[900,600],[820,540],[760,480]]){await page.setViewportSize({width:w,height:h});await page.waitForTimeout(60);
   const fit=await page.evaluate(()=>{const bar=document.querySelector('.bar');const shown=[...bar.querySelectorAll('button')].filter(b=>b.offsetParent);const strip=[...document.querySelectorAll('.parts button')].filter(b=>b.offsetParent);const right=Math.max(...shown.map(b=>b.getBoundingClientRect().right),...strip.map(b=>b.getBoundingClientRect().right));const panel=document.querySelector('.chord-panel .dock-body');const dock=document.querySelector('.chord-panel');const side=document.querySelector('.side-tools').getBoundingClientRect(),lane=document.querySelector('.lane').getBoundingClientRect(),zoom=document.querySelector('.zoom').getBoundingClientRect();
    return [document.documentElement.scrollWidth<=innerWidth,document.documentElement.scrollHeight<=innerHeight,right<=innerWidth,bar.getBoundingClientRect().height<=56,!panel||panel.scrollHeight<=panel.clientHeight+1,side.bottom<=zoom.top&&zoom.bottom<=lane.top,!dock||(dock.getBoundingClientRect().right<=innerWidth&&dock.getBoundingClientRect().bottom<=innerHeight&&dock.getBoundingClientRect().left>=0)];});
   if(open==='wheel'&&h<800)fit[4]=true;// the wheel keeps a size at which it stays readable: in a lower window its panel scrolls
   assert.deepEqual(fit,[true,true,true,true,true,true,true],`toolbar, parts, page, chord panel and tools fit at ${w}x${h} (chords ${open||'closed'})`);
   if(open==='wheel')assert.ok(await page.locator('.wheel').evaluate(e=>e.getBoundingClientRect().width)>=240,'the wheel is never drawn smaller than its text allows');
   assert.ok(await page.getByRole('button',{name:'Play the clip'}).isVisible()&&await page.locator('[data-id=midi]').isVisible()&&await page.getByRole('button',{name:'Chords',exact:true}).isVisible(),`play, MIDI and chords stay reachable at ${w}`);}}
 await page.setViewportSize({width:1180,height:720});
 // Popovers: output and clip; keys and gestures. A click elsewhere closes them.
 assert.equal(await page.locator('.out-pill,.midi-chip').count(),0,'no pill of numbers and no chip to drag: MIDI is one button');await page.locator('[data-id=midi]').click();assert.match(await page.locator('.popover.output').textContent(),/drag them out of this window.*Read a MIDI file.*Save as a MIDI file.*Glides join notes/s);
 assert.equal(await page.locator('.popover.output [data-id=channel]').count(),0);await page.locator('[data-id=liveMidi]').click();assert.match(await page.locator('.popover.output').textContent(),/Any instrument.*Bend range.*Channel/s,'what the host is sent live is folded away');
 assert.ok(await page.locator('.popover.output button:visible,.popover.output input:visible').count()<=17,'the output panel is short');
 await page.keyboard.press('?');assert.equal(await page.locator('.popover.output').count(),0);assert.match(await page.locator('.popover.help').textContent(),/place a note.*delete it.*Listen tool/s);assert.equal(await page.locator('.popover.help [role=tab]').count(),7,'what the hands do, a page for each kind of work, and the settings');
 {const [x,y]=await tools(page).pos(3,90);await page.mouse.click(x,y,{button:'right'});}assert.equal(await page.locator('.popover').count(),0,'a click on the roll closes the popover');
 // Play moves the playhead on the page's own clock.
 await page.keyboard.press('Space');await page.waitForTimeout(200);assert.equal(await page.locator('.playhead').evaluate(e=>e.style.opacity),'1');await page.keyboard.press('Space');
 // The wheel moves the roll up and down; with Shift sideways; with Ctrl it zooms time.
 {const [x,y]=await tools(page).pos(4,80);await page.mouse.move(x,y);const s=()=>page.locator('.roll').evaluate(e=>[e.scrollLeft,e.scrollTop]);const a=await s();await page.mouse.wheel(0,120);const b=await s();assert.ok(b[1]>a[1]&&b[0]===a[0],'the wheel scrolls up and down');
  await page.keyboard.down('Shift');await page.mouse.wheel(0,120);await page.keyboard.up('Shift');assert.ok((await s())[0]>b[0],'Shift + wheel scrolls sideways');
  const w0=await page.locator('svg.grid').evaluate(e=>e.getBoundingClientRect().width);await page.keyboard.down('Control');await page.mouse.wheel(0,-120);await page.keyboard.up('Control');assert.ok(await page.locator('svg.grid').evaluate(e=>e.getBoundingClientRect().width)>w0,'Ctrl + wheel zooms time');
  await page.keyboard.press('z');}
 assert.deepEqual(errors,[]);await page.close();}
// ------------------------------------------------------------------ 3. against a mocked plugin
const mock=async(width,height)=>{const errors=[];const page=await browser.newPage({viewport:{width,height}});page.on('pageerror',e=>errors.push(String(e)));
 await page.addInitScript(()=>{window.sent=[];window.__JUCE__={backend:{addEventListener:(name,fn)=>{window.nativeState=fn;return 1},removeEventListener:()=>{},emitEvent:(name,value)=>window.sent.push(value)}}});
 await page.goto(file);await page.waitForFunction(()=>window.nativeState);
 const sent=(type)=>page.evaluate(t=>sent.filter(x=>x.type===t),type);const last=()=>page.evaluate(()=>sent.at(-1));
 // What the plugin says about itself with every state: an instrument, with the piano in its rack.
 const PIANO={id:1,kind:'piano',name:'Piano',maker:'Auto Compose',status:'ready',error:'',mute:false,solo:false,gain:0,pan:0,lo:0,hi:127,vlo:1,vhi:127,transpose:0,bend:'mpe',range:2,sendRange:true,copies:1,running:0,peakL:0,peakR:0,load:.004,open:false};
 const state=(more)=>page.evaluate(v=>nativeState({beat:-1,playing:false,host:false,internal:false,bpm:100,sounding:0,message:'',revision:2,instrument:true,volume:0,peak:0,...v}),{rack:[PIANO],...more});
 const load=(clip)=>state({clip:JSON.stringify(clip)});
 // The clip as the page last sent it (a gesture in progress sends after 70 ms).
 const doc=async()=>{await page.waitForTimeout(110);const all=await sent('clip');return all.length?JSON.parse(all.at(-1).json):null;};
 const note=async(id)=>(await doc()).notes.find(n=>n.id===id);
 return {page,errors,sent,last,load,state,PIANO,doc,note,...tools(page)};};
{const {page,errors,sent,last,load,doc,note,pos,click,dbl,dragTo,held}=await mock(1180,720);
 assert.deepEqual(await page.evaluate(()=>sent[0]),{type:'ready'},'the page announces itself');
 assert.equal(await page.locator('.note').count(),0,'nothing is shown before the plugin hands over its clip');assert.equal(await page.locator('.empty').count(),1);assert.equal(await page.locator('.empty li').count(),4,'the empty clip teaches four things');
 const clip={v:1,length:16,loop:true,mode:'mpe',range:48,sendRange:true,channel:1,thru:true,audition:false,tempo:100,key:0,scale:'chromatic',snap:'1/16',notes:[
  {id:1,s:0,l:2,p:72,v:.6},{id:2,s:2,l:2,p:76,v:.8,bend:[{t:.5,v:0},{t:1,v:2,sm:true}]},{id:3,s:4,l:1,p:74,v:.7},{id:4,s:4,l:1,p:77,v:.7},{id:5,s:4,l:1,p:81,v:.7},{id:6,s:6,l:2,p:72,v:.9}]};
 await load(clip);
 // The roll alone for what follows: the instruments are folded away (they have their own part of this suite).
 assert.equal(await page.locator('.rack .layer').count(),1,'the rack shows the piano the plugin reports');await page.getByRole('button',{name:'Instruments',exact:true}).click();assert.equal(await page.locator('.rack').count(),0);
 assert.equal(await page.locator('.note').count(),6,'the clip of the project is shown');assert.equal(await page.locator('.note.bent').count(),1);assert.equal((await sent('clip')).length,0,'taking the clip from the plugin sends nothing back');
 // ---- pencil: a click places a note, a drag sets its length
 await click(8.1,84);let d=await doc();assert.equal(d.notes.length,7);assert.deepEqual((({id,s,l,p})=>[id,s,l,p])(d.notes.at(-1)),[7,8,1,84]);assert.deepEqual(Object.keys(d.notes.at(-1)).sort(),['bend','cc','id','l','p','pan','press','s','slide','v','vib'],'a note carries its lines in the form the processor reads');
 await dragTo(9.05,86,10.55,86);d=await doc();assert.deepEqual((({id,s,l,p})=>[id,s,l,p])(d.notes.at(-1)),[8,9,1.5,86]);assert.equal(d.mode,'mpe');assert.equal(d.range,48);
 // ---- the two ends: sideways for the length, up and down for the pitch; the start trims
 await dragTo(2,72,3,74);let n=await note(1);assert.equal(n.l,3);assert.deepEqual(n.bend.map(q=>[q.t,q.v]),[[3,2]],'the pulled end is one point at the end of the note');assert.deepEqual(Object.keys(n.bend[0]).sort(),['b','sm','t','v'],'a point without handles carries time, value, bow and ease');
 await dragTo(0,72,0,70);n=await note(1);assert.deepEqual(n.bend.map(q=>[q.t,q.v]),[[0,-2],[3,2]],'the start pulled down is a point at the start');
 await dragTo(0,70,.5,70);n=await note(1);assert.equal(n.s,.5);assert.equal(n.l,2.5);assert.deepEqual(n.bend.map(q=>[q.t,q.v]),[[0,-2],[2.5,2]],'pulled sideways the start is trimmed and the end stays');
 // ---- points: double-click adds, drag bends, double-click or right-click removes, Ctrl places it where the pointer is
 await dbl(7,72);n=await note(6);assert.deepEqual(n.bend.map(q=>[q.t,q.v,q.sm]),[[1,0,true]],'a double-click breaks the note with a point on the line');
 await page.mouse.move(...await pos(7,72));await page.mouse.down();await page.mouse.move(...await pos(7,74),{steps:4});assert.match(await page.locator('.tip').textContent(),/D5 \+2 st/,'the point says where it is while it is dragged');await page.mouse.move(...await pos(7,75),{steps:2});await page.mouse.up();
 n=await note(6);assert.deepEqual(n.bend.map(q=>[q.t,q.v]),[[1,3]]);assert.equal(await page.locator('.tip').count(),0);
 await held('Control',()=>dragTo(7,75,7.5,75.4));n=await note(6);assert.ok(n.bend[0].v>3.2&&n.bend[0].v<3.6&&n.bend[0].t===1.5,'Ctrl lands between the notes');
 await page.mouse.click(...await pos(7.5,75,-6.4),{button:'right'});n=await note(6);assert.deepEqual(n.bend,[],'a right-click removes the point');assert.equal(await page.locator('.menu').count(),0,'and opens no menu');
 await held('Control',()=>dbl(7,72,-4));n=await note(6);assert.ok(n.bend.length===1&&n.bend[0].v>.1&&n.bend[0].v<.45,'Ctrl + double-click puts the point where the pointer is');
 await dbl(7,72,-4);n=await note(6);assert.deepEqual(n.bend,[],'a double-click on a point removes it');
 // ---- Alt: a point where the click was; a drag curves the stretch; a double-click straightens it
 await held('Alt',()=>click(6.5,72));n=await note(6);assert.ok(n.bend.length===1&&near(n.bend[0].t,.5)&&n.bend[0].v===0,'Alt + click adds a point there');
 await held('Alt',()=>dragTo(7.25,72,7.25,74));n=await note(6);assert.deepEqual(n.bend.map(q=>q.t),[.5,2],'the curved stretch keeps the two points it hangs between');assert.ok(n.bend[0].o&&n.bend[1].i&&!n.bend[0].i,'the curve is two handles');assert.ok(near(n.bend[0].o[1],2.67)&&near(n.bend[1].i[0],-.5));
 assert.equal(await page.locator('.handle rect').count(),2,'the handles of the selected note are shown');
 {const mid=await page.locator('.note[data-id="6"] .ribbon').getAttribute('d');const ys=[...mid.matchAll(/[ML]([\d.]+),([\d.]+)/g)].map(q=>+q[2]);const b=await page.locator('svg.grid').boundingBox();const top=Math.min(...ys);assert.ok(Math.abs(top-((TOP-74)*RH+RH/2))<1.5,'the middle of the stretch went where the pointer went');}
 await held('Alt',()=>dbl(7.25,74));n=await note(6);assert.deepEqual(n.bend.map(q=>[q.t,q.v,!!q.o,!!q.i]),[[.5,0,false,false]],'Alt + double-click makes the stretch straight again');
 // ---- curve handles on a point: Alt + click gives them, a drag shapes the pair, Alt + click takes them away
 await held('Alt',()=>click(6.5,72));n=await note(6);assert.ok(n.bend[0].i&&n.bend[0].o&&near(n.bend[0].o[0],.5)&&near(n.bend[0].i[0],-.5/3,.002),'Alt + click on a point gives it a pair of handles');
 await dragTo(7,72,7,74);n=await note(6);assert.deepEqual(n.bend[0].o,[.5,2]);assert.deepEqual(n.bend[0].i,[-.5,-2],'dragging one handle moves its twin the other way');
 await held('Alt',()=>dragTo(7,74,7,73));n=await note(6);assert.deepEqual(n.bend[0].o,[.5,1]);assert.equal(n.bend[0].i[1],-2,'with Alt a handle moves alone');
 await page.mouse.click(...await pos(7,73));n=await note(6);assert.ok(!n.bend[0].o&&n.bend[0].i,'a click on a handle takes that handle away');
 await held('Alt',()=>click(6.5,72));n=await note(6);assert.ok(!n.bend[0].i&&!n.bend[0].o);
 await page.mouse.click(...await pos(6.5,72),{button:'right'});assert.deepEqual((await note(6)).bend,[]);
 // ---- a bent note (3.2.2): pressed near one of its pitch points, only that point moves; elsewhere the whole note moves
 await dragTo(2.25,76,2.25,77);n=await note(2);assert.deepEqual([n.s,n.p],[2,77],'a drag on the line away from its points moves the whole note');assert.deepEqual(n.bend.map(q=>[q.t,q.v]),[[.5,0],[1,2]]);
 await dragTo(2.52,77,2.52,79);n=await note(2);assert.deepEqual([n.s,n.p],[2,77]);assert.deepEqual(n.bend.map(q=>[q.t,q.v]),[[.5,2],[1,2]],'pressed beside a point, that point alone goes where the pointer goes');
 await page.keyboard.press('Control+z');await page.keyboard.press('Control+z');n=await note(2);assert.deepEqual([n.s,n.p],[2,76]);
 await dragTo(3.5,78,4.5,78);n=await note(2);assert.deepEqual([n.s,n.p],[3,76],'a whole note moves in time the same way');assert.deepEqual(n.bend.map(q=>[q.t,q.v]),[[.5,0],[1,2]]);
 await dragTo(4.5,78,3.5,78,{hold:420});assert.equal((await note(2)).s,2);
 // ---- the LFO: pulled out of the rail above the selected note, then shaped on the note
 await click(9.75,86);assert.equal(await page.locator('.lfo-rail').count(),1,'the selected note shows a rail to pull an LFO from');
 {const [x,y]=await pos(9.75,86,-21.5);await page.mouse.move(x,y);await page.mouse.down();await page.mouse.move(x,y-16,{steps:3});await page.mouse.move(x,y-32,{steps:3});assert.match(await page.locator('.tip').textContent(),/LFO ±2 st/);await page.mouse.up();}
 n=await note(8);assert.deepEqual(n.vib,{d:200,r:4,sync:true,delay:0,fade:0,shape:0,end:0,env:[]},'pulled up two rows the LFO is two semitones deep, four cycles a beat');
 assert.equal(await page.locator('.lfo-depth').textContent(),'±2 st');assert.equal(await page.locator('.lfo-word').first().textContent(),'6×');assert.equal(await page.locator('.note[data-id="8"].bent').count(),1);
 {const b=await page.locator('.lfo-speed').boundingBox();await page.mouse.move(b.x+b.width/2,b.y+b.height/2);await page.mouse.down();await page.mouse.move(b.x+b.width/2+30,b.y+b.height/2,{steps:3});await page.mouse.move(b.x+b.width/2+52,b.y+b.height/2,{steps:3});await page.mouse.up();}
 n=await note(8);assert.ok(near(n.vib.r*1.5,8,1e-6),'the box dragged sideways sets the number of cycles');
 await page.locator('.lfo-shape').click();n=await note(8);assert.equal(n.vib.shape,1);assert.equal(await page.locator('.lfo-word').nth(1).textContent(),'Triangle');
 await dbl(9.5,88);n=await note(8);assert.deepEqual(n.vib.env.map(q=>[q.t,q.v]),[[0,1],[.5,1],[1.5,1]],'a double-click on the LFO line adds a depth point, and one at each end');assert.equal(await page.locator('.lfo-env').count(),3);
 await dragTo(9.5,88,9.5,87);n=await note(8);assert.ok(near(n.vib.env[1].v,.5,.03),'a depth point pulled half way down halves the depth there');
 await page.mouse.click(...await pos(9.5,87),{button:'right'});n=await note(8);assert.equal(n.vib.env.length,2);
 {const b=await page.locator('.lfo-end').last().boundingBox();const [x]=await pos(10,86);await page.mouse.move(b.x+3,b.y+7);await page.mouse.down();await page.mouse.move(x,b.y+7,{steps:4});await page.mouse.up();}
 n=await note(8);assert.equal(n.vib.end,1,'the end post sets where the LFO stops');
 await page.keyboard.press('l');assert.equal((await note(8)).vib,null,'L takes the LFO off');await page.keyboard.press('l');n=await note(8);assert.ok(n.vib.d===200&&n.vib.shape===1&&near(n.vib.r*1.5,8,1e-6),'and L puts it back as it last was');
 // What else can be done with a note is behind the last button under it (a right-click deletes: it opens no menu).
 const more=async(b,p)=>{if(!(await page.locator('.note.selected').count()))await page.mouse.click(...await pos(b,p));const by=await page.evaluate(()=>{const r=document.querySelector('.roll'),b=document.querySelector('[data-quick=more]').getBoundingClientRect(),v=r.getBoundingClientRect();const d=Math.max(0,b.right-(v.right-60));r.scrollLeft+=d;return d;});
  const box=await page.locator('[data-quick=more]').boundingBox();await page.mouse.click(box.x+box.width/2,box.y+box.height/2);await page.evaluate(d=>{document.querySelector('.roll').scrollLeft-=d;},by);};// the button is reached as a hand would reach it (the roll moved sideways when it lies under the tools), and the roll is put back// by its place, so that the roll is not scrolled to it
 await more(9.3,86);assert.deepEqual(await page.locator('.menu button').allTextContents().then(t=>t.map(x=>x.replace(/(L|Ctrl\+B|Del|Ctrl\+Q)$/,''))),['Remove the LFO','Bake the LFO into points','Copy the pitch line','Duplicate after','Delete']);
 await page.getByRole('menuitem',{name:/Bake the LFO/}).click();n=await note(8);assert.equal(n.vib,null);assert.ok(n.bend.length>=40,'a baked LFO is points of the pitch line');
 await more(9.02,86);await page.getByRole('menuitem',{name:/Simplify/}).click();assert.ok((await note(8)).bend.length<n.bend.length);
 await more(9.02,86);await page.getByRole('menuitem',{name:/Remove the pitch points/}).click();assert.deepEqual((await note(8)).bend,[]);
 // An LFO dragged back to nothing is gone.
 {const [x,y]=await pos(9.75,86,-21.5);await page.mouse.move(x,y);await page.mouse.down();await page.mouse.move(x,y-16,{steps:3});await page.mouse.up();assert.equal((await note(8)).vib.d,100);
  const [x1,y1]=await pos(9.75,87);await page.mouse.move(x1,y1);await page.mouse.down();await page.mouse.move(x1,y1+30,{steps:4});await page.mouse.up();assert.equal((await note(8)).vib,null);}
 // ---- the side tools work on the selected notes; a choice replaces what the tool just did (one undo step)
 const pickChord=async()=>{await held('Control',()=>dragTo(4.05,83,5.2,73));assert.equal(await page.locator('.note.selected').count(),3);};
 const chordOf=async()=>(await doc()).notes.filter(x=>[3,4,5].includes(x.id)).sort((x,y)=>x.id-y.id);
 assert.equal(await page.locator('[data-side=strum]').isDisabled(),false);await page.keyboard.press('Control+d');assert.equal(await page.locator('.note.selected').count(),0,'Ctrl + D lets go of every note');assert.equal(await page.locator('[data-side=strum]').isDisabled(),true,'a tool that needs notes waits for a selection');
 await pickChord();await page.keyboard.press('g');assert.deepEqual((await chordOf()).map(x=>[x.s,x.s+x.l]),[[4,5],[4.125,5],[4.25,5]],'G strums the chord from its lowest note');
 await page.getByRole('button',{name:'Strum: choices'}).click();await page.locator('.side-pop').getByRole('tab',{name:'Down',exact:true}).click();assert.deepEqual((await chordOf()).map(x=>x.s),[4.25,4.125,4]);
 await page.locator('.side-pop').getByRole('tab',{name:'Wide',exact:true}).click();assert.deepEqual((await chordOf()).map(x=>x.s),[4.5,4.25,4]);await page.keyboard.press('Escape');
 await page.keyboard.press('Control+z');assert.deepEqual((await chordOf()).map(x=>[x.s,x.l]),[[4,1],[4,1],[4,1]],'the strum and its two changes of mind are one step back');
 await pickChord();await page.keyboard.press('k');d=await doc();assert.equal(d.notes.filter(x=>x.s>=4&&x.s<5).length,6,'K chops each note into pieces');assert.equal(await page.locator('.note.selected').count(),6);await page.keyboard.press('Control+z');
 await pickChord();await page.keyboard.press('a');d=await doc();assert.deepEqual(d.notes.filter(x=>x.s>=4&&x.s<5).map(x=>[x.s,x.p]),[[4,74],[4.5,77]],'A plays the chord one note at a time');
 await page.getByRole('button',{name:'Arp: choices'}).click();await page.locator('.side-pop').getByRole('tab',{name:'1/16',exact:true}).click();d=await doc();assert.deepEqual(d.notes.filter(x=>x.s>=4&&x.s<5).map(x=>x.p),[74,77,81,74]);
 await page.locator('.side-pop').getByRole('tab',{name:'Down',exact:true}).click();d=await doc();assert.deepEqual(d.notes.filter(x=>x.s>=4&&x.s<5).map(x=>x.p),[81,77,74,81]);await page.keyboard.press('Escape');await page.keyboard.press('Control+z');assert.equal((await doc()).notes.filter(x=>x.s>=4&&x.s<5).length,3);
 await pickChord();await page.keyboard.press('u');d=await doc();assert.equal(d.notes.filter(x=>x.s===4).length,9,'U gives each note three voices');assert.deepEqual(d.notes.filter(x=>x.s===4&&x.p===74).map(x=>x.bend.length?x.bend[0].v:0).sort((x,y)=>x-y),[-.15,0,.15]);await page.keyboard.press('Control+z');
 await click(4.5,74);await page.keyboard.press('r');n=await note(3);assert.deepEqual(n.bend.map(q=>[q.t,q.v]),[[0,2],[.25,0]],'R slides in from the note before');
 await page.getByRole('button',{name:'Ramp: choices'}).click();assert.equal(await page.locator('.side-pop .shape').count(),6);await page.locator('[data-shape=fall]').click();n=await note(3);assert.deepEqual(n.bend.map(q=>[q.t,q.v]),[[.75,0],[1,-2]]);await page.keyboard.press('Escape');await page.keyboard.press('Control+z');assert.deepEqual((await note(3)).bend,[]);
 // The simplest way to bend: select a note, press one of the five buttons under it.
 await click(4.5,74);assert.equal(await page.locator('.quick rect').count(),6,'a selected note shows its five bend buttons and the rest');
 await page.locator('.quick [data-quick=bend]').click();n=await note(3);assert.deepEqual(n.bend.map(q=>[q.t,q.v]),[[.25,2],[.75,2],[1,0]],'Bend: up, hold and back');
 await page.locator('.quick [data-quick=out]').click();n=await note(3);assert.deepEqual(n.bend.map(q=>[q.t,q.v]),[[.75,0],[1,-2]],'Slide out replaces it (no note follows, so it falls)');
 await page.locator('.quick [data-quick=in]').click();n=await note(3);assert.deepEqual(n.bend.map(q=>[q.t,q.v]),[[0,2],[.25,0]],'Slide in comes from the note before');
 await page.locator('.quick [data-quick=vib]').click();n=await note(3);assert.ok(n.vib&&n.vib.d>0&&n.bend.length===2,'Vibrato is added to the bend');
 await page.locator('.quick [data-quick=flat]').click();n=await note(3);assert.deepEqual([n.bend,n.vib],[[],null],'Straight takes bend and vibrato away');
 // The Bend tool: press a note where it should bend and drag.
 await page.keyboard.press('p');assert.equal(await page.locator('[data-tool=point]').getAttribute('aria-label'),'Bend');await dragTo(4.5,74,4.5,76);n=await note(3);assert.deepEqual(n.bend.map(q=>[q.t,q.v,q.sm]),[[.5,2,true]],'one drag with the Bend tool bends the note there');
 await page.keyboard.press('v');await page.locator('.quick [data-quick=flat]').click();assert.deepEqual((await note(3)).bend,[]);
 await held('Control',()=>dragTo(7.8,87,10.7,83));assert.equal(await page.locator('.note.selected').count(),2);await page.keyboard.press('j');d=await doc();n=d.notes.find(x=>x.id===7);assert.equal(d.notes.length,7);assert.equal(n.l,2.5);assert.ok(n.bend.length>=2&&n.bend.at(-1).v===2,'J joins the notes into one that glides to the second pitch');await page.keyboard.press('Control+z');
 await page.keyboard.press('Control+d');{const [x0,y0]=await pos(8.5,84),[x1,y1]=await pos(8.62,84);await page.mouse.move(x0,y0);await page.mouse.down();await page.keyboard.down('Alt');await page.mouse.move(x1,y1,{steps:4});await page.mouse.up();await page.keyboard.up('Alt');}assert.ok(!Number.isInteger((await note(7)).s*4),'Alt, pressed while a note is dragged, moves it off the grid');await page.keyboard.press('Control+d');await page.keyboard.press('q');assert.ok(Number.isInteger((await note(7)).s*4),'Q puts every start back on the grid when nothing is selected');await page.keyboard.press('Control+z');await page.keyboard.press('Control+z');assert.equal((await note(7)).s,8);
 // ---- brush: one note whose pitch follows the hand
 await page.keyboard.press('b');assert.equal(await page.locator('[data-tool=brush]').getAttribute('aria-pressed'),'true');
 {const [x0,y0]=await pos(11.02,84),[x1,y1]=await pos(12,86),[x2,y2]=await pos(13,84);await page.mouse.move(x0,y0);await page.mouse.down();await page.mouse.move(x1,y1,{steps:12});await page.mouse.move(x2,y2,{steps:12});await page.mouse.up();}
 d=await doc();n=d.notes.at(-1);assert.equal(d.notes.length,9);assert.deepEqual([n.s,n.p],[11,84]);assert.ok(near(n.l,1.98,.03));assert.ok(n.bend.length>=3&&n.bend.length<=12&&Math.max(...n.bend.map(q=>q.v))===2&&n.bend.every(q=>Number.isInteger(q.v)),'the stroke is one bent note, on the notes while pitch snap is on');
 await page.keyboard.press('Control+z');assert.equal((await doc()).notes.length,8,'a stroke is one step back');
 // ---- stamp: the chord under the pointer is shown, a click places it, the wheel chooses it
 await page.keyboard.press('s');await page.mouse.move(...await pos(11.02,84));assert.equal(await page.locator('.stamp-ghost').count(),3,'the stamp shows what a click would place');assert.equal(await page.locator('.stamp-name').textContent(),'C');
 await page.mouse.wheel(0,100);assert.equal(await page.locator('.stamp-name').textContent(),'Cmaj7');assert.equal(await page.locator('.stamp-ghost').count(),4);
 await page.keyboard.down('Control');await page.mouse.wheel(0,100);await page.keyboard.up('Control');assert.equal(await page.locator('.stamp-card [data-id=family] .dd-value').textContent(),'Triads');await page.mouse.wheel(0,100);assert.equal(await page.locator('.stamp-name').textContent(),'Cm');
 await page.keyboard.down('Shift');await page.mouse.wheel(0,100);await page.keyboard.up('Shift');assert.equal(await page.locator('.stamp-card [data-id=inversion]').textContent(),'1st');
 await page.mouse.click(...await pos(11.02,84));d=await doc();assert.deepEqual(d.notes.slice(-3).map(x=>[x.s,x.l,x.p]),[[11,4,87],[11,4,91],[11,4,96]],'a click stamps C minor in its first inversion');assert.deepEqual((await sent('preview')).at(-1),{type:'preview',pitches:[87,91,96]},'and the plugin is asked to sound the chord');
 await page.keyboard.press('Control+z');await dragTo(11.02,84,12.05,84);d=await doc();assert.deepEqual(d.notes.slice(-3).map(x=>x.l),[1,1,1],'dragging on sets the length of the chord');await page.keyboard.press('Control+z');assert.equal((await doc()).notes.length,8);
 // ---- cut: a click splits; Ctrl drops what follows
 await page.keyboard.press('c');await click(8.5,84);d=await doc();assert.deepEqual(d.notes.filter(x=>x.p===84).map(x=>[x.s,x.l]),[[8,.5],[8.5,.5]]);
 await held('Control',()=>click(8.25,84));d=await doc();assert.deepEqual(d.notes.filter(x=>x.p===84).map(x=>[x.s,x.l]),[[8,.25],[8.5,.5]],'Ctrl + cut keeps what is before the cut');
 // ---- erase: a right-drag sweeps notes away; X held erases with the left button
 await page.keyboard.press('v');await dragTo(8.6,85.5,8.7,84,{button:'right'});d=await doc();assert.deepEqual(d.notes.filter(x=>x.p===84).map(x=>x.s),[8],'a right-drag erases what it crosses');assert.equal(await page.locator('.menu').count(),0);
 await held('x',()=>click(8.1,84));d=await doc();assert.equal(d.notes.filter(x=>x.p===84).length,0,'X + click erases');assert.equal(d.notes.length,7);
 // ---- keyboard: semitone, octave, grid step, duplicate, delete
 await click(4.5,81);await page.keyboard.press('Shift+ArrowUp');assert.equal((await note(5)).p,82);await page.keyboard.press('Control+ArrowDown');assert.equal((await note(5)).p,70);await page.keyboard.press('Control+ArrowUp');await page.keyboard.press('Shift+ArrowDown');assert.equal((await note(5)).p,81);
 await page.keyboard.press('ArrowRight');assert.equal((await note(5)).s,4.25);await page.keyboard.press('Shift+ArrowLeft');assert.equal((await note(5)).s,3.25);await page.keyboard.press('Control+ArrowRight');assert.equal((await note(5)).s,3.3125);await page.keyboard.press('Control+z');await page.keyboard.press('Control+z');await page.keyboard.press('Control+z');assert.equal((await note(5)).s,4);
 {const top=await page.locator('.roll').evaluate(e=>e.scrollTop);await page.keyboard.press('ArrowDown');assert.ok(await page.locator('.roll').evaluate(e=>e.scrollTop)>top,'the arrows alone move the view');await page.keyboard.press('ArrowUp');}
 await page.keyboard.press('Control+b');d=await doc();assert.deepEqual(d.notes.at(-1).s,5,'Ctrl + B duplicates after the selection');await page.keyboard.press('Delete');assert.equal((await doc()).notes.length,7);
 await dbl(1.75,72);await page.keyboard.press('Alt+ArrowUp');n=await note(1);const mid=n.bend[1];assert.ok(n.bend.length===3,'a point on note 1');await page.keyboard.press('Shift+ArrowUp');assert.ok(near((await note(1)).bend[1].v,mid.v+1,.02),'Shift + arrow moves the selected point a semitone');await page.keyboard.press('Delete');assert.equal((await note(1)).bend.length,2,'Delete removes the selected point, not the note');
 await page.keyboard.press('Shift+p');assert.equal(await page.locator('.nodes').count(),0,'Shift + P hides the points');await page.keyboard.press('Shift+p');assert.ok(await page.locator('.nodes').count()>0);
 // ---- expression lanes: velocity is a stem; pressure, slide and pan are lines drawn under the note
 const lane=async(beat,v)=>{const b=await page.locator('.lane-svg').boundingBox();return [b.x+beat*BW,b.y+4+(1-v)*(b.height-8)];};
 await page.keyboard.press('Control+d');await page.mouse.move(...await lane(6.02,.5));await page.mouse.down();await page.mouse.move(...await lane(6.02,.25),{steps:3});await page.mouse.up();assert.ok(near((await note(6)).v,.25,.03),'dragging in the velocity lane sets the velocity of the note there');
 await page.locator('.lane-head').getByRole('tab',{name:'Pressure'}).click();assert.match(await page.locator('.lane-hint').textContent(),/Click under a note/);
 await page.mouse.click(...await lane(6.5,.5));n=await note(6);assert.ok(n.press.length===1&&n.press[0].t===.5&&near(n.press[0].v,.5,.03),'a click under a note adds a pressure point to it');assert.equal(await page.locator('.note.selected').count(),1);
 await page.mouse.move(...await lane(6.75,.5));await page.mouse.down();await page.mouse.move(...await lane(7.25,.9),{steps:6});await page.mouse.move(...await lane(7.75,.2),{steps:6});await page.mouse.up();n=await note(6);assert.ok(n.press.length>=5&&n.press.every((q,i)=>!i||q.t>n.press[i-1].t)&&near(n.press.at(-1).v,.2,.04),'a drag paints the line');
 await page.keyboard.press('Control+z');assert.equal((await note(6)).press.length,1,'a painted line is one step back');
 await page.mouse.click(...await lane(6.5,.5),{button:'right'});assert.deepEqual((await note(6)).press,[],'a right-click removes the point');
 await page.locator('.lane-head').getByRole('tab',{name:'Slide'}).click();await page.mouse.click(...await lane(7,.75));n=await note(6);assert.ok(n.slide.length===1&&near(n.slide[0].v,.75,.03)&&n.press.length===0);
 await page.locator('.lane-head').getByRole('tab',{name:'Pan'}).click();await page.mouse.click(...await lane(7,.25));await page.mouse.click(...await lane(7.5,.75));n=await note(6);assert.deepEqual(n.pan.map(q=>q.t),[1,1.5]);
 {const [x0,y0]=await lane(6.9,.5),[x1,y1]=await lane(7.8,.5);await page.mouse.move(x0,y0);await page.mouse.down({button:'right'});await page.mouse.move(x1,y1,{steps:4});await page.mouse.up({button:'right'});}assert.deepEqual((await note(6)).pan,[],'a right-drag wipes the points it crosses');
 {const grip=await page.locator('.lane-grip').boundingBox();const h0=(await page.locator('.lane-svg').boundingBox()).height;await page.mouse.move(grip.x+300,grip.y+4);await page.mouse.down();await page.mouse.move(grip.x+300,grip.y-36,{steps:4});await page.mouse.up();assert.ok((await page.locator('.lane-svg').boundingBox()).height>=h0+35,'the top edge of the panel drags it taller');}
 await page.locator('.lane-head').getByRole('tab',{name:'Velocity'}).click();
 // ---- output: pitch wheel, the bend range, and a bend that stops at the range
 await page.locator('[data-id=midi]').click();await page.locator('[data-id=liveMidi]').click();assert.deepEqual(await page.locator('.popover.output [role=tablist]').first().locator('[role=tab]').allTextContents(),['Any instrument','MPE instrument']);assert.equal(await page.locator('.popover.output [aria-label="Bend range"] [aria-selected=true]').textContent(),'Auto');
 await page.locator('.popover.output').getByRole('tab',{name:'Any instrument'}).click();d=await doc();assert.deepEqual([d.mode,d.range],['single',2],'for any instrument the range is the smallest that holds the bends of the clip');assert.equal(await page.locator('.popover.output [data-id=channel]').count(),1);
 await page.keyboard.press('Escape');await dragTo(5,74,5,80);d=await doc();assert.deepEqual(d.notes.find(x=>x.id===3).bend.map(q=>[q.t,q.v]),[[1,6]],'on Auto a bend is not held back');assert.equal(d.range,12,'and the range follows it');
 await page.keyboard.press('Control+z');assert.equal((await doc()).range,2,'undone, the range is back');
 await page.locator('[data-id=midi]').click();await page.locator('[data-id=liveMidi]').click();await page.locator('.popover.output').getByRole('tab',{name:'±2',exact:true}).click();d=await doc();assert.equal(d.range,2);assert.equal(d.autoRange,false);
 // Repeat, the metronome and the tempo stand with the transport in the toolbar; the built-in tone of 2.6.0 is gone (the rack's piano took its place).
 assert.equal(await page.locator('.popover.output [data-id=audition]').count(),0);assert.equal((await doc()).audition,undefined,'a clip written before 3.0.0 loses its audition flag when it is next sent');
 await page.locator('.transport [data-id=loop]').click();assert.equal((await doc()).loop,false);assert.equal(await page.locator('.transport [data-id=loop]').getAttribute('aria-pressed'),'false');
 await page.locator('.transport [data-id=metro]').click();assert.equal((await doc()).metro,true);await page.locator('.transport [data-id=metro]').click();assert.equal((await doc()).metro,false);
 await page.locator('.transport [data-id=tempo] input').fill('90');await page.keyboard.press('Enter');assert.equal((await doc()).tempo,90);
 await page.keyboard.press('Escape');assert.equal(await page.locator('.popover').count(),0);
 await dragTo(5,74,5,80);n=await note(3);assert.deepEqual(n.bend.map(q=>[q.t,q.v]),[[1,2]],'a bend stops at the range the instrument is told');assert.match(await page.locator('.hint-line').textContent(),/Bend range reached: ±2 semitones\. Choose Auto/);await page.keyboard.press('Control+z');
 // ---- messages to the plugin
 await page.evaluate(()=>nativeState({beat:2.5,playing:true,host:true,internal:false,bpm:100,sounding:1,message:'',revision:2}));
 assert.match(await page.locator('.playhead').evaluate(e=>e.style.transform),/translateX\(180px\)/,'the playhead stands where the plugin plays');assert.match(await page.locator('.position').textContent(),/1\.3\.50.*Following the host/s);assert.equal(await page.locator('.transport [data-id=tempo] input').inputValue(),'100');assert.equal(await page.locator('.transport [data-id=tempo] input').isDisabled(),true,'with the host playing, the tempo shown is the host\'s');assert.equal(await page.getByRole('button',{name:'Play the clip'}).isDisabled(),true);
 await page.evaluate(()=>nativeState({beat:-1,playing:false,host:false,internal:false,bpm:100,sounding:0,message:'MIDI file written: C:/x.mid',revision:2}));
 await page.getByRole('button',{name:'Play the clip'}).click();assert.deepEqual(await last(),{type:'play',value:true});
 await page.keyboard.press('Escape');assert.equal((await sent('panic')).length>=1,true,'Esc tells the plugin to stop every note');
 await page.locator('[data-id=midi]').click();await page.locator('[data-id=saveMidi]').click();assert.deepEqual(await last(),{type:'export'});await page.keyboard.press('Escape');
 // Notes go to the host by being dragged out of the window: past its edge the plugin is asked to hand them over as a file
 // that is being dragged, and the notes stay where they were.
 {await page.keyboard.press('v');await page.keyboard.press('Control+a');const before=await doc();const ids=before.notes.map(n=>n.id);const first=before.notes.find(n=>!n.bend.length&&!n.vib&&n.l>=.5);const [x,y]=await pos(first.s+first.l/2,first.p);const drags=(await sent('dragMidi')).length;
  await page.mouse.move(x,y);await page.mouse.down();await page.mouse.move(x+BW,y,{steps:3});assert.equal((await sent('dragMidi')).length,drags,'inside the window a drag moves the notes');assert.equal((await doc()).notes.find(n=>n.id===first.id).s,first.s+1,`the note at ${first.s}, ${first.p} moved`);
  await page.mouse.move(40,y,{steps:2});await page.mouse.move(-60,y,{steps:3});const asked=(await sent('dragMidi')).at(-1);assert.equal((await sent('dragMidi')).length,drags+1,'past the edge of the window they go to the host');assert.deepEqual([...asked.ids].sort((a,b)=>a-b),[...ids].sort((a,b)=>a-b));
  await page.mouse.up();assert.deepEqual((await doc()).notes.map(n=>n.s),before.notes.map(n=>n.s),'and stand where they stood');assert.match(await page.locator('.hint-line').textContent(),/on a track of your DAW/);await page.keyboard.press('Escape');}
 await page.locator('[data-id=midi]').click();assert.match(await page.locator('.popover.output').textContent(),/MIDI file written/,'what the plugin reports is shown');await page.getByRole('button',{name:/Read a MIDI file/}).click();assert.deepEqual(await last(),{type:'import'});await page.keyboard.press('Escape');
 {const keys=page.locator('svg.keys');const b=await keys.boundingBox();await page.mouse.click(b.x+50,b.y+(TOP-72)*RH+RH/2);assert.deepEqual(await last(),{type:'preview',pitch:72},'a key of the piano asks the plugin for that note');}
 // A new clip from the plugin (a project opened, a file read) replaces what is on the page; undo does not reach behind it.
 await load({...clip,notes:[clip.notes[0]]});assert.equal(await page.locator('.note').count(),1);await page.keyboard.press('Control+z');assert.equal(await page.locator('.note').count(),1);
 assert.deepEqual(errors,[]);await page.close();}
// ------------------------------------------------------------------ 4. the chord panel: a palette
// A press plays a chord and shows it on the wheel; only a drag writes notes. The chords of the roll
// are its notes, and what could come next goes by them.
{const {page,errors,sent,load,doc,pos,click}=await mock(1280,780);
 const base={v:2,length:16,loop:true,mode:'single',range:2,tempo:100,key:0,scale:'major',snap:'1/4',parts:[{id:1,name:'Part 1',hue:0}]};
 await load({...base,notes:[]});
 await page.getByRole('button',{name:'Instruments',exact:true}).click();await page.getByRole('button',{name:'Chords',exact:true}).click();assert.equal(await page.locator('.chord-panel.floating').count(),1);
 await page.locator('.roll').evaluate(e=>{e.scrollTop=(108-64)*16-e.clientHeight/2;});// the octaves round middle C in view
 const clips=async()=>(await sent('clip')).length;const heard=async()=>[...(await sent('preview')).at(-1).pitches].sort((a,b)=>a-b);
 const hub=()=>page.locator('.wheel .w-name').textContent();const tile=(name,box='.chord-box.next')=>page.locator(`${box} .tile[data-chord="${name}"]`);const title=()=>page.locator('.chord-box.next h4').textContent();
 const blocks=()=>page.locator('.cblock-main b').allTextContents();const pick=async(id,name)=>{await page.locator(`.chord-panel [data-id=${id}] .dd-button`).click();await page.getByRole('option',{name,exact:true}).click();};
 const carry=async(from,to)=>{await from.scrollIntoViewIfNeeded();const b=await from.boundingBox();const x=b.x+b.width/2,y=b.y+b.height/2;await page.mouse.move(x,y);await page.mouse.down();await page.mouse.move(x+10,y+12,{steps:2});await page.mouse.move(to[0],to[1],{steps:6});await page.mouse.up();};
 const at=async(s)=>(await doc()).notes.filter(n=>n.s===s).map(n=>n.p).sort((a,b)=>a-b);
 // ---- to begin with
 assert.equal(await hub(),'C','the wheel stands on the chord of the key');assert.equal(await title(),'Start with');assert.equal(await page.locator('.chord-track').count(),0,'no chord line while the roll holds no chord');assert.equal(await page.locator('.chord-box.fits').count(),0);
 assert.match(await page.locator('.wheel-hint').textContent(),/Press a chord to hear it\. Drag it into the roll/);assert.equal(await page.locator('.chord-panel [data-id=wheelAdd],.chord-panel [data-id=fill],.chord-panel [data-id=read],.chord-panel [data-id=clear],.chord-panel .suggestion').count(),0,'nothing in the panel writes by a press');
 // ---- a press plays and shows; nothing is written
 {const n=await clips();await tile('G').click();assert.equal(await hub(),'G');assert.deepEqual(await heard(),[55,59,62]);
  await page.locator('.wheel [data-kind="7"]').click();assert.equal(await hub(),'G7');assert.equal((await heard()).length,4);assert.equal(await page.locator('.wheel [data-kind="7"]').getAttribute('aria-pressed'),'true');
  await page.locator('.wheel [data-root="9"]').click();assert.equal(await hub(),'Am','a root of the key brings the chord of the key');await page.locator('.wheel [data-root="1"]').click();assert.equal(await hub(),'C♯m','a root outside it keeps the kind');
  await pick('chordKind','Minor 9');assert.equal(await hub(),'C♯m9','every kind there is, from the list under the wheel');assert.equal(await page.locator('.wheel .w-kind.on').count(),0);
  await page.locator('.wheel [data-root="0"]').click();await page.locator('.wheel [data-kind="maj"]').click();assert.equal(await hub(),'C');
  await page.locator('.wheel [data-id=hub]').click();assert.deepEqual(await heard(),[60,64,67],'the middle plays the chord');
  assert.equal(await clips(),n,'none of that wrote a note');assert.equal(await doc(),null);}
 // ---- a drag writes: into the roll, where it is dropped
 await pick('chordLen','Half a bar');
 await carry(page.locator('.wheel [data-id=hub]'),await pos(.2,64));let d=await doc();assert.deepEqual(d.notes.map(n=>[n.s,n.l,n.p]),[[0,2,60],[0,2,64],[0,2,67]],'dragged into the roll, the chord is its notes where it was dropped, as long as is set');
 assert.equal(await page.locator('.note.selected').count(),3,'in the hand, to be moved or made longer');assert.deepEqual(await blocks(),['C'],'the chord line names what the roll holds');assert.equal(await title(),'Next, after C');assert.equal(d.prog,undefined,'nothing is kept beside the notes');
 await carry(tile('G'),await pos(2.2,59));assert.deepEqual(await at(2),[55,59,62]);assert.deepEqual(await blocks(),['C','G']);assert.equal(await title(),'Next, after G','what comes next goes on from the chords of the roll');
 await carry(tile('Am'),await pos(4.2,72));assert.deepEqual(await at(4),[69,72,76],'in the octave it is dropped at');await page.keyboard.press('Control+z');assert.deepEqual(await at(4),[],'one drop is one step back');
 // ---- onto the chord line: in the place of a chord, or from the bar it is dropped in
 {const b=await page.locator('.cblock-main[data-slot="0"]').boundingBox();await carry(tile('Am'),[b.x+b.width/2,b.y+b.height/2]);assert.deepEqual(await at(0),[57,60,64],'dropped on a chord of the line, it takes its place');assert.deepEqual(await blocks(),['Am','G']);assert.equal((await doc()).notes.length,6);
  const line=await page.locator('.chord-track').boundingBox();await carry(tile('F'),[line.x+6.4*BW,line.y+10]);assert.deepEqual(await at(4),[65,69,72],'dropped on a free stretch of the line, it is written from that bar');assert.deepEqual(await blocks(),['Am','G','F']);}
 // ---- four in a row
 {const names=await page.locator('.phrase-chord').allTextContents();assert.equal(names.length,4);await page.locator('[data-id=phraseAgain]').click();assert.equal((await page.locator('.phrase-chord').allTextContents()).length,4,'another four on request');
  const four=await page.locator('.phrase-chord').allTextContents();await carry(page.locator('[data-id=phrase]'),await pos(8.2,62));d=await doc();assert.deepEqual([8,10,12,14].map(s=>d.notes.filter(n=>n.s===s).length>=3),[true,true,true,true],'four chords, one after another');
  assert.deepEqual((await blocks()).slice(3),four,'the four that were shown');assert.equal(d.length,16);
  for(let i=1;i<4;i++){const a=d.notes.filter(n=>n.s===6+2*i).map(n=>n.p),b=d.notes.filter(n=>n.s===8+2*i).map(n=>n.p);assert.ok(Math.abs(a.reduce((x,y)=>x+y,0)/a.length-b.reduce((x,y)=>x+y,0)/b.length)<7,'each lies near the one before it');}}
 // ---- how a chord lies on the keys
 await page.locator('[data-id=voicing]').click();await pick('inversion','1st inversion');assert.deepEqual(await heard(),[64,67,72],'an inversion is heard at once');await pick('spread','Open');assert.deepEqual(await heard(),[55,64,72]);await pick('spread','Close');
 await page.locator('.voicing [data-id=octDown]').click();assert.deepEqual(await heard(),[52,55,60]);await page.locator('.voicing [data-id=octUp]').click();await page.locator('.voicing [data-id=bass]').click();assert.deepEqual(await heard(),[36,64,67,72],'a bass note under it');
 await page.keyboard.press('Control+z');await carry(page.locator('.wheel [data-id=hub]'),await pos(8.2,54));assert.deepEqual(await at(8),[36,64,67,72],'and it is written as it lies');await page.keyboard.press('Control+z');await page.locator('.voicing [data-id=bass]').click();await pick('inversion','Root position');await page.locator('[data-id=voicing]').click();
 // ---- the notes that are selected: every chord that holds them, in a box that scrolls
 await page.keyboard.press('Escape');await click(.5,60);
 {const head=await page.locator('.chord-box.fits h4').textContent();const count=+head.match(/^(\d+) chords with C$/)[1];assert.ok(count>40);assert.equal(await page.locator('.chord-box.fits .tile').count(),count,'all of them, not the first five');
  assert.deepEqual(await page.locator('.chord-box.fits .tiles').evaluate(e=>[e.scrollHeight>e.clientHeight+20,getComputedStyle(e).overflowY]),[true,'auto']);assert.equal(await page.locator('.chord-box.next').count(),1,'and what could come next stays beside them');
  assert.equal(await title(),'Next, after Am','after the chord the selected note is in');
  const n=await clips();await tile('Fm','.chord-box.fits').click();assert.equal(await hub(),'Fm');assert.equal(await clips(),n);assert.equal(await page.locator('.wheel [data-kind=dim]').getAttribute('class').then(c=>c.includes('off')),true,'kinds that cannot hold the note on this root step back on the wheel (F diminished has no C)');assert.match(await tile('Fm','.chord-box.fits').textContent(),/\+F A♭/,'each says what it still needs');
  await carry(tile('Fm','.chord-box.fits'),await pos(6.2,66));assert.deepEqual(await at(6),[65,68,72],'and is dragged like any other');await page.keyboard.press('Control+z');
  await click(.5,60);await page.locator('.wheel [data-root="5"]').click();const need=(await page.locator('[data-id=complete]').textContent()).replace('+','').trim().split(' ').length;await page.locator('[data-id=complete]').click();d=await doc();assert.equal(d.notes.filter(n=>n.s===0).length,3+need,'the notes a chord still needs are written beside the selected one when that is asked for');await page.keyboard.press('Control+z');}
 // ---- the chord line: a press plays a chord and selects its notes, a right-click removes them
 await page.keyboard.press('Escape');await page.locator('.cblock-main[data-slot="1"]').click();assert.equal(await page.locator('.note.selected').count(),3);assert.deepEqual(await heard(),[55,59,62]);assert.equal(await page.locator('.cblock.chosen').count(),1);assert.equal(await title(),'Next, after G');
 await page.locator('.cblock-main[data-slot="1"]').click({button:'right'});assert.deepEqual(await blocks(),['Am','F']);assert.deepEqual(await at(2),[]);await page.keyboard.press('Control+z');assert.deepEqual(await blocks(),['Am','G','F']);
 // ---- how far the next chord goes
 await page.keyboard.press('Escape');{const usual=await page.locator('.chord-box.next .tile b').allTextContents();await page.locator('.chord-box.next [role=tab]',{hasText:'Surprising'}).click();const far=await page.locator('.chord-box.next .tile b').allTextContents();assert.notDeepEqual(far.slice(0,3),usual.slice(0,3));assert.ok(await page.locator('.chord-box.next .tile.outside').count()>0);await page.locator('.chord-box.next [role=tab]',{hasText:'Usual'}).click();}
 // ---- a clip that comes with chords as notes: the panel goes on from them
 await load({...base,notes:[{id:1,s:0,l:4,p:60},{id:2,s:0,l:4,p:64},{id:3,s:0,l:4,p:67},{id:4,s:4,l:4,p:55},{id:5,s:4,l:4,p:59},{id:6,s:4,l:4,p:62},{id:7,s:8,l:1,p:72}]});
 assert.deepEqual(await blocks(),['C','G'],'chords are read from the notes; a single note is none');assert.equal(await title(),'Next, after G');await click(1,64);assert.equal(await title(),'Next, after C');
 assert.deepEqual(errors,[]);await page.close();}
// ------------------------------------------------------------------ 5. 3.0.0: the right button, parts, the rack, the chord wheel, the chord line
{const {page,errors,sent,last,load,state,PIANO,doc,pos,click,held}=await mock(1400,860);
 const base={v:1,length:16,loop:true,mode:'single',range:2,sendRange:true,channel:1,thru:true,audition:false,tempo:100,key:0,scale:'major',snap:'1/16'};
 await load({...base,notes:[{id:1,s:0,l:1,p:72,v:.8},{id:2,s:1,l:1,p:74,v:.8},{id:3,s:2,l:1,p:76,v:.8},{id:4,s:3,l:1,p:77,v:.8}]});
 let d;
 // ---- the right button: a click deletes the note under it, a drag erases every note it crosses; each is one step back
 await page.mouse.click(...await pos(.5,72),{button:'right'});d=await doc();assert.deepEqual(d.notes.map(n=>n.id),[2,3,4],'a right-click deletes the note');assert.equal(await page.locator('.menu').count(),0,'and opens no menu');
 assert.deepEqual(d.parts,[{id:1,name:'Part 1',hue:0}],'a clip from before 3.0.0 gets one part');assert.equal(d.audition,undefined);
 await page.keyboard.press('Control+z');assert.equal((await doc()).notes.length,4);
 {const [x0,y0]=await pos(1.5,74),[x1,y1]=await pos(2.5,76),[x2,y2]=await pos(3.5,77);await page.mouse.move(x0,y0);await page.mouse.down({button:'right'});await page.mouse.move(x1,y1,{steps:6});await page.mouse.move(x2,y2,{steps:6});await page.mouse.up({button:'right'});}
 d=await doc();assert.deepEqual(d.notes.map(n=>n.id),[1],'a right-drag erases every note the pointer crosses, the first one at the press');await page.keyboard.press('Control+z');assert.equal((await doc()).notes.length,4,'the sweep is one step back');
 {const before=(await sent('clip')).length;await page.mouse.click(...await pos(5,80),{button:'right'});await page.waitForTimeout(120);assert.equal((await sent('clip')).length,before,'a right-click on nothing changes nothing');}
 // ---- parts: a new part, the others dimmed, a press on a dimmed note, name, mute and solo
 await page.locator('[data-id=addPart]').click();d=await doc();assert.equal(d.parts.length,2);assert.equal(d.parts[1].name,'Part 2');assert.equal(d.parts[1].hue,1,'a new part takes the next colour');assert.equal(await page.locator('.part.active .part-main').textContent(),'Part 2');
 assert.equal(await page.locator('.note').count(),0);assert.equal(await page.locator('.ghost').count(),4,'the other part stays in view, dimmed');
 await click(4,60);d=await doc();assert.equal(d.notes.at(-1).pt,2,'a new note belongs to the part that is edited');assert.equal(d.notes[0].pt,undefined);assert.equal(await page.locator('.note').count(),1);
 assert.notEqual(await page.locator('svg.grid').evaluate(e=>e.style.getPropertyValue('--note-rgb')),'242,180,94','its notes are drawn in its colour');
 await click(.5,72);assert.equal(await page.locator('.part.active .part-main').textContent(),'Part 1','a press on a dimmed note makes its part the one that is edited');assert.equal(await page.locator('.note').count(),4);assert.equal(await page.locator('.note.selected').count(),1);assert.equal(await page.locator('.ghost').count(),1);
 await page.locator('.part[data-part="2"] .part-main').dblclick();await page.locator('.part-name').fill('Bass');await page.keyboard.press('Enter');d=await doc();assert.equal(d.parts[1].name,'Bass');
 await page.getByRole('button',{name:'Mute Bass'}).click();d=await doc();assert.equal(d.parts[1].mute,true);assert.equal(await page.locator('.part.silent').count(),1);
 await page.getByRole('button',{name:'Mute Bass'}).click();await page.getByRole('button',{name:'Solo Bass'}).click();d=await doc();assert.equal(d.parts[1].solo,true);assert.equal(d.parts[1].mute,undefined);assert.equal(await page.locator('.part.silent .part-main').textContent(),'Part 1','with a part on solo the others are silent');await page.getByRole('button',{name:'Solo Bass'}).click();
 // The part's menu: a stretch that repeats, the instruments it plays on, its colour, its MIDI, a copy, removal.
 await page.getByRole('button',{name:'Bass: more'}).click();await page.locator('.part-menu').getByRole('tab',{name:'2 bars'}).click();d=await doc();assert.equal(d.parts[1].rep,8);assert.equal(await page.locator('.ghost.again').count(),1,'what repeats is drawn where it plays again');
 await page.locator('.part-menu [data-to="1"]').click();d=await doc();assert.deepEqual(d.parts[1].to,[1],'a part can be sent to one instrument of the rack');await page.locator('.part-menu .play-on').first().click();assert.equal((await doc()).parts[1].to,undefined);
 await page.locator('.part-menu .swatch').nth(3).click();assert.equal((await doc()).parts[1].hue,3);
 assert.equal(await page.locator('.part-menu [data-id=partMidi]').count(),0,'no MIDI button: a part is dragged out of the window by its chip');
 await page.locator('.part-menu [data-id=duplicatePart]').click();d=await doc();assert.equal(d.parts.length,3);assert.equal(d.parts[2].name,'Bass copy');assert.equal(d.parts[2].rep,8);assert.equal(d.notes.filter(n=>n.pt===3).length,1);assert.equal(await page.locator('.part.active .part-main').textContent(),'Bass copy');
 await page.getByRole('button',{name:'Bass copy: more'}).click();await page.locator('.part-menu [data-id=removePart]').click();d=await doc();assert.equal(d.parts.length,2);assert.equal(d.notes.filter(n=>n.pt===3).length,0,'a part goes with its notes');assert.equal(await page.locator('.part.active .part-main').textContent(),'Part 1');
 await page.keyboard.press('Control+z');assert.equal((await doc()).parts.length,3,'and comes back with them');await page.keyboard.press('Control+y');assert.equal((await doc()).parts.length,2);
 // A part as MIDI: its chip dragged out of the window (Shift: every part).
 {const b=await page.locator('.part[data-part="2"] .part-main').boundingBox();await page.mouse.move(b.x+12,b.y+10);await page.mouse.down();await page.mouse.move(b.x+60,b.y+30,{steps:3});const n=(await sent('dragMidi')).length;await page.mouse.move(b.x+60,-40,{steps:3});assert.equal((await sent('dragMidi')).length,n+1);assert.deepEqual((await sent('dragMidi')).at(-1),{type:'dragMidi',part:2},'dragged out of the window, the part alone is handed to the host');await page.mouse.up();
  await page.keyboard.down('Shift');await page.mouse.move(b.x+12,b.y+10);await page.mouse.down();await page.mouse.move(b.x+60,-40,{steps:3});await page.mouse.up();await page.keyboard.up('Shift');assert.deepEqual((await sent('dragMidi')).at(-1),{type:'dragMidi'},'with Shift, the whole clip');}
 // The selected notes as MIDI: dragged out of the window.
 await click(.5,72);await held('Shift',()=>click(1.5,74));assert.equal(await page.locator('.note.selected').count(),2);
 {const [x,y]=await pos(.7,72);await page.mouse.move(x,y);await page.mouse.down();await page.mouse.move(x+30,y,{steps:2});await page.mouse.move(x,-50,{steps:3});await page.mouse.up();assert.deepEqual((await sent('dragMidi')).at(-1),{type:'dragMidi',ids:[1,2]});assert.match(await page.locator('.hint-line').textContent(),/Drop the 2 notes on a track of your DAW/);}
 await page.keyboard.press('Escape');
 // ---- the rack: the page shows what the plugin reports and asks for every change
 const rackSent=async()=>(await sent('rack')).at(-1);
 assert.equal(await page.locator('.rack .layer').count(),1);assert.match(await page.locator('.rack .panel-head').textContent(),/1 sounds/);
 await page.getByRole('button',{name:'Mute Piano'}).click();assert.deepEqual(await rackSent(),{type:'rack',op:'set',id:1,key:'mute',value:true});assert.equal(await page.locator('.layer.muted').count(),0,'the page shows what the plugin reports, not what it asked for');
 await state({rack:[{...PIANO,mute:true}]});assert.equal(await page.locator('.layer.muted').count(),1);assert.match(await page.locator('.rack .panel-head').textContent(),/none sounds/);
 await page.getByLabel('Volume of Piano').fill('-6');assert.deepEqual(await rackSent(),{type:'rack',op:'set',id:1,key:'gain',value:-6});
 await page.locator('[data-id=addInstrument]').click();assert.deepEqual(await last(),{type:'plugins',rescan:false});assert.match(await page.locator('.picker').textContent(),/Looking for your instruments/);
 await state({rack:[PIANO],scanning:2,plugins:[{name:'Kontakt 8',which:'Kontakt 8',path:'C:/VST3/Kontakt 8.vst3',kind:'instrument',maker:'Native Instruments',sub:'Sampler',folder:''},{name:'Omnisphere',which:'Omnisphere',path:'C:/VST3/Spectrasonics/Omnisphere.vst3',kind:'instrument',maker:'Spectrasonics',sub:'Synth',folder:'Spectrasonics'},{name:'Element Stereo',which:'Element Stereo',path:'C:/VST3/WaveShell.vst3',kind:'instrument',maker:'Waves',sub:'Waves',types:'Waves',version:'17.1.42.50',file:'WaveShell.vst3',date:Date.UTC(2026,10,6,12),folder:''},{name:'Codex Stereo',which:'Codex Stereo',path:'C:/VST3/WaveShell.vst3',kind:'instrument',maker:'Waves',sub:'Waves',types:'Waves',version:'17.1.42.50',file:'WaveShell.vst3',date:Date.UTC(2026,10,6,12),folder:''}]});
 assert.deepEqual(await page.locator('.pick-maker b').allTextContents(),['Native Instruments','Spectrasonics','Waves'],'the instruments are grouped by their maker');assert.equal(await page.locator('.pick-card').count(),0,'closed at first');
 assert.match(await page.locator('.pick-maker[data-maker=Waves]').textContent(),/2 instruments/);for(const m of ['Native Instruments','Spectrasonics','Waves'])await page.locator(`.pick-maker[data-maker="${m}"]`).click();
 assert.equal(await page.locator('.pick-card').count(),4,'the instruments of this computer, and nothing that is not one');assert.doesNotMatch(await page.locator('.picker').textContent(),/Not opened yet|effect/);assert.match(await page.locator('.picker [data-id=scanning]').textContent(),/Reading 2 more plugins/);
 {const b=await page.locator('.pick-card').evaluateAll(c=>c.map(x=>{const r=x.getBoundingClientRect();return [Math.round(r.left),Math.round(r.top),Math.round(r.width),Math.round(r.height)];}));assert.ok(b.every((x,i)=>x[0]===b[0][0]&&x[2]===b[0][2]&&x[3]===b[0][3]&&(i===0||x[1]>b[i-1][1])),'one box to a row, every box of one size');}
 {const t=await page.locator('[data-plugin="Element Stereo"]').textContent();assert.match(t,/^\s*E?Element/);assert.match(t,/Stereo/);assert.match(t,/v17\.1\.42\.50 · 6 Nov 2026 · WaveShell\.vst3/,'with its version, when it was installed and its file');assert.doesNotMatch(t,/Element Stereo/,'the channels are a tag, not part of the name');}
 assert.match(await page.locator('[data-plugin="Omnisphere"]').textContent(),/Omnisphere.*Synth/s);await page.locator('.pick-maker[data-maker=Waves]').click();assert.equal(await page.locator('.pick-card').count(),2,'a group closes again');await page.locator('.picker input').fill('omni');assert.equal(await page.locator('.pick-card').count(),1);await page.locator('[data-plugin="Omnisphere"]').click();
 assert.deepEqual(await rackSent(),{type:'rack',op:'add',path:'C:/VST3/Spectrasonics/Omnisphere.vst3',which:'Omnisphere'});assert.equal(await page.locator('.picker').count(),0);
 const OMNI={...PIANO,id:2,kind:'plugin',name:'Omnisphere',maker:'Spectrasonics',bend:'wheel',running:1,load:.12};
 await state({rack:[{...PIANO,mute:true},{...OMNI,status:'loading',running:0}]});assert.match(await page.locator('.layer[data-layer="2"]').textContent(),/Omnisphere.*Loading/s);assert.equal(await page.getByRole('button',{name:'Open Omnisphere'}).isDisabled(),true);
 await state({rack:[{...PIANO,mute:true},OMNI]});assert.match(await page.locator('.layer[data-layer="2"] .layer-words small').textContent(),/Spectrasonics · Pitch wheel/);assert.match(await page.locator('.rack .panel-head').textContent(),/1 sounds/);
 await page.getByRole('button',{name:'Open Omnisphere'}).click();assert.deepEqual(await rackSent(),{type:'rack',op:'edit',id:2});
 // Levels move with the audio and nothing is sent for them.
 {const n=(await sent('rack')).length;await state({rack:[{...PIANO,mute:true},{...OMNI,peakL:.5,peakR:.25}],peak:.5});const w=await page.locator('.layer[data-layer="2"] .layer-meter .meter-fill').evaluateAll(e=>e.map(x=>parseFloat(x.style.width)));assert.ok(w[0]>w[1]&&w[1]>50,'a layer shows its level, left and right');assert.ok(parseFloat(await page.locator('.out-meter .meter-fill').evaluate(e=>e.style.width))>50);assert.equal((await sent('rack')).length,n);}
 // One step away under the name: the way of bending, copies, transposition, keys, the bend range; replace and remove.
 await page.locator('.layer[data-layer="2"] .layer-name').click();assert.equal(await page.locator('.layer-card').count(),1);
 {const card=await page.locator('.layer-card').boundingBox(),rack=await page.locator('.rack').boundingBox();assert.ok(Math.abs((card.x-rack.x)-(rack.x+rack.width-card.x-card.width))<=14,'its settings are one card, centred in the column');}
 await page.locator('.layer-card [data-id=bend2] .dd-button').click();await page.getByRole('option',{name:'Each note (copies)',exact:true}).click();assert.deepEqual(await rackSent(),{type:'rack',op:'set',id:2,key:'bend',value:'copies'});
 await state({rack:[{...PIANO,mute:true},{...OMNI,bend:'copies',copies:3,running:3}]});assert.match(await page.locator('.layer[data-layer="2"] .layer-words small').textContent(),/3 copies/);await page.getByRole('button',{name:'One copy more'}).click();assert.deepEqual(await rackSent(),{type:'rack',op:'set',id:2,key:'copies',value:4});
 await page.getByRole('button',{name:'An octave down'}).click();assert.deepEqual(await rackSent(),{type:'rack',op:'set',id:2,key:'transpose',value:-12});
 await page.locator('.layer-card [data-id=keyRange]').click();await page.getByLabel('Lowest key').fill('C2');await page.keyboard.press('Enter');assert.deepEqual(await rackSent(),{type:'rack',op:'set',id:2,key:'lo',value:36},'a key is typed by its name');
 assert.equal(await page.locator('.layer-card [aria-label="Bend range of the instrument"] [aria-selected=true]').textContent(),'Auto','the bend range follows the clip until one is chosen');await page.locator('.layer-card').getByRole('tab',{name:'±12'}).click();assert.deepEqual(await rackSent(),{type:'rack',op:'set',id:2,key:'range',value:12});await page.locator('.layer-card').getByRole('tab',{name:'Auto'}).click();assert.deepEqual(await rackSent(),{type:'rack',op:'set',id:2,key:'range',value:'auto'});
 await page.locator('.layer-card [data-id=replace]').click();await page.locator('[data-plugin="Kontakt 8"]').click();assert.deepEqual(await rackSent(),{type:'rack',op:'add',path:'C:/VST3/Kontakt 8.vst3',which:'Kontakt 8',id:2});
 await state({rack:[PIANO,{...OMNI,status:'missing',error:'The file is not there.',running:0}]});assert.match(await page.locator('.layer.broken').textContent(),/Not found on this computer.*The file is not there.*kept with the project/s);
 await page.locator('.layer-card [data-id=remove]').click();assert.deepEqual(await rackSent(),{type:'rack',op:'remove',id:2});await state({rack:[PIANO]});assert.equal(await page.locator('.layer-card').count(),0);
 await page.getByLabel('Volume of Auto Compose').fill('-9');assert.deepEqual(await last(),{type:'volume',value:-9});
 // ---- a chord in the hand: it follows the pointer, shows where its notes would fall, and writes nothing when it is let go elsewhere
 await page.getByRole('button',{name:'Chords',exact:true}).click();assert.equal(await page.locator('.chord-panel.floating .wheel').count(),1);
 const hubName=()=>page.locator('.wheel .w-name').textContent();
 await page.locator('.wheel [data-root="9"]').focus();await page.keyboard.press('Enter');assert.equal(await hubName(),'Am','the wheel answers the keyboard');await page.locator('.wheel [data-root="0"]').click();
 {const hub=await page.locator('.wheel [data-id=hub]').boundingBox();const cx=hub.x+hub.width/2,cy=hub.y+hub.height/2;const [x,y]=await pos(5,62);const n=(await doc()).notes.length;
  await page.mouse.move(cx,cy);await page.mouse.down();await page.mouse.move(cx-30,cy+20,{steps:3});assert.equal(await page.locator('.carry').count(),1,'a chord in the hand follows the pointer');assert.match(await page.locator('.carry').textContent(),/C.*Into the roll/s);
  await page.mouse.move(x,y,{steps:8});assert.equal(await page.locator('.stamp-ghost').count(),3,'over the roll its notes are shown where they would fall');assert.match(await page.locator('.carry').textContent(),/its notes here/);await page.mouse.up();
  d=await doc();const made=d.notes.slice(n);assert.deepEqual(made.map(m=>[m.s,m.l]),[[5,4],[5,4],[5,4]]);assert.deepEqual(made.map(m=>m.p),[60,64,67],'dropped, they are written in the octave under the pointer');
  await page.mouse.move(cx,cy);await page.mouse.down();await page.mouse.move(cx+10,cy-140,{steps:5});await page.mouse.up();assert.equal((await doc()).notes.length,n+3,'let go anywhere else, nothing happens');await page.keyboard.press('Control+z');await page.keyboard.press('Escape');}
 await page.locator('.wheel [data-root="5"]').click();
 // ---- the panel: moved by its head, folded, docked in the side column, floating again in a narrow window
 {const head=await page.locator('.dock-head h3').boundingBox();const was=await page.locator('.chord-panel').boundingBox();await page.mouse.move(head.x+30,head.y+8);await page.mouse.down();await page.mouse.move(head.x+30-200,head.y+8+60,{steps:5});await page.mouse.up();const now=await page.locator('.chord-panel').boundingBox();assert.ok(Math.abs(now.x-(was.x-200))<3&&Math.abs(now.y-(was.y+60))<3,'the floating panel goes where its head is dragged');}
 await page.locator('[data-id=fold]').click();assert.equal(await page.locator('.chord-panel .wheel').count(),0);assert.ok((await page.locator('.chord-panel').boundingBox()).height<64,'folded, it is its head');assert.match(await page.locator('.dock-head h3').textContent(),/F$/,'which names the chord on the wheel');await page.locator('[data-id=fold]').click();
 await page.locator('[data-id=float]').click();assert.equal(await page.locator('.dock .chord-panel.docked .wheel').count(),1,'docked, the wheel stands in the side column');assert.deepEqual(await page.locator('.dock>.segmented [role=tab]').allTextContents(),['Instruments','Chords']);assert.ok(await page.locator('.wheel').evaluate(e=>e.getBoundingClientRect().width)>=240);
 await page.locator('.dock>.segmented').getByRole('tab',{name:'Instruments'}).click();assert.equal(await page.locator('.dock .rack').count(),1);assert.equal(await page.locator('.chord-panel').count(),0);await page.locator('.dock>.segmented').getByRole('tab',{name:'Chords'}).click();
 await page.setViewportSize({width:1100,height:780});await page.waitForTimeout(80);assert.equal(await page.locator('.chord-panel.floating').count(),1,'a window too narrow for both lets the chords float');assert.equal(await page.locator('[data-id=float]').count(),0);
 assert.deepEqual(errors,[]);await page.close();}
// ------------------------------------------------------------------ 6. what 3.1.0 added
// The model: a drawn LFO, time signatures, parts as blocks, chords that keep how they lie, scales
// and chords of the user's own, a controller lane, swing and small differences; the settings.
{const m=await import(require('node:url').pathToFileURL(path.resolve(__dirname,'../UI/src/compose/model.js')).href);
 const st=await import(require('node:url').pathToFileURL(path.resolve(__dirname,'../UI/src/compose/settings.js')).href);
 // A drawn LFO.
 {const drawn={d:100,r:1,sync:true,delay:0,fade:0,shape:4,end:0,env:[],wave:[0,1,0,-1]};
  assert.ok(near(m.vibratoAt(drawn,.25,120),1,1e-9)&&near(m.vibratoAt(drawn,.125,120),.5,1e-9)&&near(m.vibratoAt(drawn,.875,120),-.5,1e-9)&&near(m.vibratoAt(drawn,1.25,120),1,1e-9),'a drawn LFO follows its values, with straight lines between them and from the last back to the first');
  assert.equal(m.vibratoAt({...drawn,wave:[]},.25,120),0,'nothing drawn, nothing heard');assert.equal(m.LFO_SHAPES[4],'Drawn');assert.equal(m.defaultWave().length,16);assert.ok(near(m.defaultWave()[4],1,1e-9),'the wave to start from is a sine');
  const n=m.normalise({notes:[{id:1,s:0,l:1,p:60,vib:{d:50,shape:4,wave:[0,2,-3,.5]}}]}).notes[0];assert.deepEqual(n.vib.wave,[0,1,-1,.5],'a wave is kept inside its limits');assert.equal(m.normalise({notes:[{id:1,vib:{d:50,shape:1}}]}).notes[0].vib.wave,undefined);
  assert.deepEqual(m.newLfo(30,{shape:4,wave:[1,-1]}).wave,[1,-1],'a new LFO takes the last wave that was drawn');assert.equal(m.newLfo(30,{shape:1}).wave,undefined);}
 // Time signatures: a bar is so many quarter notes.
 {const three=m.normalise({sig:[3,4]}),seven=m.normalise({sig:[7,8]}),four=m.normalise({});
  assert.equal(m.barOf(three),3);assert.equal(m.unitOf(three),1);assert.equal(m.barOf(seven),3.5);assert.equal(m.unitOf(seven),.5);assert.equal(m.barOf(four),4);assert.equal(four.sig,undefined);assert.equal(m.normalise({sig:[4,5]}).sig,undefined,'a signature that is none is not kept');
  assert.equal(m.gridOf({...three,snap:'bar'}),3,'the bar grid follows the signature');assert.equal(m.gridOf({...four,snap:'bar'}),4);assert.equal(m.gridOf({...three,snap:'1/8'}),.5);
  assert.equal(m.fmtBeat(0,three),'1.1');assert.equal(m.fmtBeat(4,three),'2.2');assert.equal(m.fmtBeat(3.5,seven),'2.1');assert.equal(m.fmtBeat(4.25,seven),'2.2.50');assert.equal(m.fmtBeat(6.5,four),'2.3.50');assert.equal(m.fmtBeat(6.5),'2.3.50','without a clip a bar has four beats');
  const r=m.setProgression(three,{len:3,bass:false,rich:false,at:0,chords:[{r:0,q:'maj'},{r:7,q:'maj'},{r:5,q:'maj'},{r:0,q:'maj'},{r:9,q:'min'},{r:7,q:'maj'}]});assert.equal(r.doc.length,18,'the clip grows by whole bars of its signature');}
 // Parts as blocks in time.
 {const base=m.normalise({length:16,parts:[{id:1,name:'Lead'},{id:2,name:'Bass'}],notes:[{id:1,s:4,l:1,p:72},{id:2,s:6.5,l:1,p:74},{id:3,s:0,l:1,p:36,pt:2},{id:4,s:9,l:2,p:38,pt:2}]});
  assert.deepEqual(m.partSpan(base,base.parts[0]),{from:4,to:8,rep:0,count:2},'a block runs from the bar of its first note to the bar its last note ends in');assert.deepEqual(m.partSpan(base,base.parts[1]),{from:0,to:12,rep:0,count:2});assert.equal(m.partSpan(m.normalise({}),m.normalise({}).parts[0]),null,'a part without notes has no block');
  const moved=m.movePart(base,1,4);assert.deepEqual(moved.notes.filter(n=>!n.pt).map(n=>n.s),[8,10.5],'a block that is moved takes its notes along');assert.deepEqual(moved.notes.filter(n=>n.pt===2).map(n=>n.s),[0,9]);assert.deepEqual(m.movePart(base,1,-100).notes.filter(n=>!n.pt).map(n=>n.s),[0,2.5],'no further back than the beginning');assert.equal(m.movePart(base,1,12).length,20,'the clip grows to hold it');
  const looped=m.loopPart(base,1,16);assert.deepEqual(looped.parts[0],{id:1,name:'Lead',hue:0,rep:4,at:4,end:16},'the right edge pulled out: the part repeats from its block up to there');
  assert.deepEqual(m.repeatsOf(looped,looped.parts[0]).map(n=>[n.s,n.p]),[[8,72],[12,72],[10.5,74],[14.5,74]],'the repeats lie after the block');assert.deepEqual(m.partSpan(looped,looped.parts[0]),{from:4,to:16,rep:4,count:2});
  const short=m.loopPart(base,1,11);assert.deepEqual(m.repeatsOf(short,short.parts[0]).map(n=>[n.s,n.l]),[[8,1],[10.5,.5]],'a repeat that would run past the end of the block ends with it');
  assert.equal(m.loopPart(looped,1,8).parts[0].rep,undefined,'pulled back onto the part, it plays once');assert.equal(m.loopPart(base,1,6),base,'an edge that was not pulled out changes nothing');
  assert.deepEqual(m.movePart(looped,1,-4).parts[0],{id:1,name:'Lead',hue:0,rep:4,end:12},'a block that repeats moves with its repeats');
  const flat=m.flattenPart(looped,1);assert.equal(flat.parts[0].rep,undefined);assert.equal(flat.notes.filter(n=>!n.pt).length,6,'the repeats written out are notes of their own');assert.equal(new Set(flat.notes.map(n=>n.id)).size,flat.notes.length);
  const cut=m.splitPart(base,2,8);assert.equal(cut.doc.parts.length,3);assert.deepEqual(cut.doc.parts[2],{id:3,name:'Bass 2',hue:1},'a block cut in two: the second half is a part of its own, in the same colour');assert.deepEqual(cut.doc.notes.filter(n=>n.pt===3).map(n=>n.id),[4]);assert.deepEqual(cut.doc.notes.filter(n=>n.pt===2).map(n=>n.id),[3]);assert.equal(cut.id,3);
  assert.equal(m.splitPart(base,2,0),null,'a cut with nothing on one side is none');assert.equal(m.splitPart(base,2,40),null);assert.equal(m.splitPart(looped,1,8).doc.notes.filter(n=>n.pt===3).length,4,'a part that repeats is written out before it is cut');
  const joined=m.joinParts(cut.doc,2,3);assert.equal(joined.parts.length,2);assert.deepEqual(joined.notes.filter(n=>n.pt===2).map(n=>n.id).sort(),[3,4],'two blocks joined are one part again');
  const intoFirst=m.joinParts(base,1,2);assert.equal(intoFirst.parts.length,1);assert.ok(intoFirst.notes.every(n=>n.pt===undefined)&&intoFirst.notes.length===4);const fromFirst=m.joinParts(base,2,1);assert.deepEqual(fromFirst.parts.map(q=>q.name),['Bass']);assert.ok(fromFirst.notes.every(n=>n.pt===undefined)&&fromFirst.notes.length===4,'whichever of the two stays');
  const old=m.normalise({length:8,parts:[{id:1,name:'P',rep:2}],notes:[{id:1,s:.5,l:.5,p:60}]});assert.deepEqual(m.repeatsOf(old,old.parts[0]).map(n=>n.s),[2.5,4.5,6.5],'a part of 3.0.0 that repeats its first beats still does');}
 // Chords that keep how they lie on the keys.
 {const doc=m.normalise({key:0,scale:'major'});
  assert.deepEqual(m.normalise({prog:{len:4,chords:[{r:0,q:'maj',inv:1,st:'open',oct:-1},{r:7,q:'maj',inv:9,st:'odd',oct:0}]}}).prog.chords,[{r:0,q:'maj',inv:1,st:'open',oct:-1},{r:7,q:'maj',inv:3}],'a chord of a progression can say its inversion, its voicing and its octave');
  assert.deepEqual(m.withShape({r:0,q:'maj',len:2,inv:2},{inv:1,style:'spread',oct:1}),{r:0,q:'maj',len:2,inv:1,st:'spread',oct:1});assert.deepEqual(m.withShape({r:0,q:'maj',inv:2,st:'open'},{inv:0,style:'close',oct:0}),{r:0,q:'maj'},'set to nothing, a chord says nothing');
  assert.deepEqual(m.shapeOf({r:0,q:'maj',inv:1}),{inv:1,style:'close',oct:0});assert.equal(m.isShaped({r:0,q:'maj'}),false);assert.equal(m.chordFull({r:0,q:'maj',inv:1}),'C/E');assert.equal(m.chordFull({r:0,q:'maj'}),'C');assert.equal(m.chordFull({r:9,q:'m7',inv:3}),'Am7/G');
  assert.deepEqual(m.laid({r:0,q:'maj',inv:1},null),[64,67,72],'a chord that says how it lies is laid that way');assert.deepEqual(m.laid({r:0,q:'maj'},null),m.voicing({r:0,q:'maj'},null),'one that does not is laid next to the chord before it');
  const one=m.setProgression(doc,{len:4,bass:false,rich:false,at:0,chords:[{r:0,q:'maj'},{r:5,q:'maj',inv:2},{r:7,q:'maj'}]});assert.deepEqual(one.doc.notes.filter(n=>n.s===4).map(n=>n.p),[72,77,81],'the second inversion of F is written as it is asked for');
  const two=m.setProgression(one.doc,{...one.doc.prog,chords:[{r:0,q:'maj'},{r:5,q:'maj',inv:1},{r:7,q:'maj'}]});assert.equal(two.head,1);assert.equal(two.tail,1);assert.deepEqual(two.doc.notes.filter(n=>n.s===4).map(n=>n.p).sort((a,b)=>a-b),[69,72,77],'another inversion of the same chord rewrites that chord and no other');
  assert.deepEqual(m.adoptProg({...one.doc,notes:one.doc.notes.map(n=>n.s===4?{...n,p:{72:74,77:77,81:81}[n.p]}:n)}).chords[1],{r:2,q:'min'},'a chord changed by hand into another no longer says how it lies');}
 // A scale of the user's own.
 {const doc=m.normalise({key:2,scale:'custom',steps:[7,0,3,3,12,-1,5],scaleName:'  Mine with a very long name indeed  '});
  assert.deepEqual(doc.steps,[0,3,5,7]);assert.equal(doc.scaleName,'Mine with a very long na');assert.equal(m.scaleOf(doc).id,'custom');assert.ok(m.inScale(doc,62)&&m.inScale(doc,65)&&!m.inScale(doc,64),'it is counted from the key note');assert.equal(m.toScale(doc,64),65);
  assert.equal(m.harmonyOf(doc).id,'minor','with fewer than seven notes its chords come from the scale it is closest to');const seven=m.normalise({scale:'custom',steps:[0,2,3,6,7,8,11]});assert.equal(m.harmonyOf(seven).id,'custom','a scale of seven notes makes its own chords');assert.deepEqual(m.chordSemis(seven,0),[0,3,7]);
  assert.equal(m.normalise({scale:'custom',steps:[0]}).scale,'chromatic','a scale of one note is none');assert.equal(m.normalise({scale:'major',steps:[0,1]}).steps,undefined);assert.deepEqual(m.cleanSteps([4,4,'x',13]),[0,4]);}
 // Chords of the user's own.
 {const before=m.CHORD_TYPES.length,wheel=m.WHEEL_KINDS.length;
  const mine=m.setCustomChords([{suffix:'quartal',semis:[5,10,15]},{name:'',semis:[4]},{suffix:'x',semis:[]},{suffix:'sus2add6',name:'Sus 2 add 6',semis:[2,7,9,2,40]}]);
  assert.deepEqual(mine,[{id:'u-quartal-5-10-15',name:'quartal',suffix:'quartal',semis:[5,10,15]},{id:'u-sus2add6-2-7-9',name:'Sus 2 add 6',suffix:'sus2add6',semis:[2,7,9]}],'a chord needs a name and a note above its root');
  assert.equal(m.CHORD_TYPES.length,before+2);assert.equal(m.WHEEL_KINDS.length,wheel+2);assert.equal(m.chordName({r:2,q:'u-quartal-5-10-15'}),'Dquartal');assert.equal(m.chordFamilies().at(-1).name,'Yours');
  assert.deepEqual(m.identify([62,67,72,77]),{r:2,q:'u-quartal-5-10-15',exact:true},'it is found from its notes like any other');assert.ok(m.candidates(m.normalise({}),[60,62,67,69]).some(c=>c.chord.q==='u-sus2add6-2-7-9'&&c.exact));
  const doc=m.normalise({prog:{len:4,chords:[{r:0,q:'u-quartal-5-10-15'},{r:7,q:'maj'}]}});assert.equal(doc.prog.chords.length,2);const r=m.setProgression(doc,doc.prog,true);assert.deepEqual(r.doc.kinds,[mine[0]],'a clip that uses one carries it along');assert.deepEqual(r.doc.notes.filter(n=>n.s===0&&n.p>=48).map(n=>n.p%12).sort((a,b)=>a-b),[0,3,5,10]);
  assert.deepEqual(m.setCustomChords([]),[]);assert.equal(m.CHORD_TYPES.length,before);assert.equal(m.chordFamilies().some(f=>f.id==='yours'),false);assert.equal(m.normalise({prog:{len:4,chords:[{r:0,q:'u-quartal-5-10-15'}]}}).prog,undefined,'unknown, it is not a chord');
  assert.equal(m.normalise(r.doc).prog.chords[0].q,'u-quartal-5-10-15','the clip brings it back');assert.equal(m.customChords().length,1);m.setCustomChords([]);}
 // One more controller per note; swing; small differences.
 {const d=m.normalise({cc:11,notes:[{id:1,s:0,l:2,p:60,cc:[{t:0,v:2},{t:1,v:.5}]}]});assert.equal(d.cc,11);assert.deepEqual(d.notes[0].cc,[{t:0,v:1},{t:1,v:.5}]);assert.equal(m.ccOf(d).name,'Expression');assert.equal(m.normalise({cc:74}).cc,undefined,'a controller the clip uses for something else is not offered');assert.equal(m.ccOf({}).n,1);
  const [a,b]=m.splitNote(d.notes[0],1.5,9);assert.deepEqual(a.cc,[{t:0,v:1},{t:1,v:.5}]);assert.deepEqual(b.cc,[{t:0,v:.5}],'a note that is cut keeps its controller line on both sides');
  const grid=m.normalise({notes:[{id:1,s:.02,l:1,p:60},{id:2,s:.27,l:1,p:60},{id:3,s:.49,l:1,p:60},{id:4,s:.77,l:1,p:60}]});
  assert.deepEqual(m.quantize(grid,[1,2,3,4],.25).notes.map(n=>n.s),[0,.25,.5,.75]);const swung=m.quantize(grid,[1,2,3,4],.25,.66).notes.map(n=>n.s);assert.ok(near(swung[0],0)&&near(swung[1],.33)&&near(swung[2],.5)&&near(swung[3],.83),'with swing every second step of the grid comes late');
  assert.deepEqual(m.quantize(m.quantize(grid,[1,2,3,4],.25,.66),[1,2,3,4],.25,.66).notes.map(n=>n.s),m.quantize(grid,[1,2,3,4],.25,.66).notes.map(n=>n.s),'quantizing again changes nothing');
  const flat=m.normalise({notes:Array.from({length:24},(_,i)=>({id:i+1,s:i+1,l:1,p:60,v:.7}))});const ids=flat.notes.map(n=>n.id);const v1=m.vary(flat,ids,{vel:.14,time:.04,seed:3}),v2=m.vary(flat,ids,{vel:.14,time:.04,seed:3}),v3=m.vary(flat,ids,{vel:.14,time:.04,seed:4});
  assert.deepEqual(v1,v2,'the same seed makes the same differences');assert.notDeepEqual(v1.notes.map(n=>n.v),v3.notes.map(n=>n.v));assert.ok(v1.notes.every((n,i)=>Math.abs(n.v-.7)<=.141&&Math.abs(n.s-(i+1))<=.0401),'no difference is larger than asked for');
  assert.ok(new Set(v1.notes.map(n=>n.v)).size>8&&new Set(v1.notes.map(n=>Math.round((n.s%1)*1000))).size>8,'and the notes differ from one another');assert.deepEqual(m.vary(flat,[1],{vel:0,time:0,seed:1}).notes[0],flat.notes[0]);assert.deepEqual(m.vary(flat,[1],{vel:.1,time:0,seed:1}).notes[1],flat.notes[1],'only the notes asked for change');}
 // The settings of the page.
 {const s=st.readSettings('{"scale":1.25,"hearBends":false,"keys":{"draw":"d","point":"v","bogus":"q","cut":"??"},"scales":[{"name":"Mine","steps":[0,3,7]},{"name":"","steps":[0,1]},{"name":"One","steps":[0]}],"chords":[{"suffix":"q4","semis":[5,10]}],"arrange":false}');
  assert.equal(s.scale,1.25);assert.equal(s.hearBends,false);assert.equal(s.arrange,false);assert.deepEqual(s.keys,{draw:'d',point:'v'},'only keys of actions there are, one character each');assert.deepEqual(s.scales,[{name:'Mine',steps:[0,3,7]}]);assert.deepEqual(s.chords,[{id:'u-q4-5-10',name:'q4',suffix:'q4',semis:[5,10]}]);
  assert.deepEqual(st.readSettings('nonsense'),st.defaultSettings());assert.deepEqual(st.readSettings('[1]'),st.defaultSettings());assert.equal(st.readSettings('{"scale":3}').scale,1);assert.deepEqual(st.readSettings(st.writeSettings(s)),s,'what is written is read back the same');
  assert.deepEqual(st.readSettings('{"keys":{"draw":"p"}}').keys,{},'a text in which two actions have one key is not believed');
  assert.equal(st.actionOf(s,'d'),'draw');assert.equal(st.actionOf(s,'v'),'point');assert.equal(st.actionOf(st.defaultSettings(),'m'),'draw','M is still a second key for the pencil');assert.equal(st.actionOf(st.defaultSettings(),'9'),null);
  const r=st.assignKey(st.defaultSettings(),'draw','p');assert.deepEqual(r.settings.keys,{draw:'p',point:'v'});assert.equal(r.swapped,'point','a key that another action has changes hands with it');
  const back=st.assignKey(r.settings,'draw','v');assert.deepEqual(back.settings.keys,{},'and back');assert.equal(st.assignKey(st.defaultSettings(),'draw','F1').swapped,null);assert.deepEqual(st.assignKey(st.defaultSettings(),'draw','F1').settings.keys,{});
  assert.equal(st.assignKey(st.defaultSettings(),'draw','m').settings.keys.draw,'m');assert.equal(st.actionOf(st.assignKey(st.defaultSettings(),'fit','m').settings,'m'),'fit','M can be given to something else');}}
// The page, against the mocked plugin.
{const {page,errors,sent,last,load,state,PIANO,doc,note,pos,click,dbl,dragTo,held}=await mock(1280,780);
 const asked=async(type)=>(await sent(type)).at(-1);const pick=async(id,name)=>{await page.locator(`[data-id="${id}"] .dd-button`).click();await page.getByRole('option',{name,exact:true}).click();};
 const clip={v:2,length:16,loop:true,mode:'single',range:2,tempo:120,key:0,scale:'major',snap:'1/4',parts:[{id:1,name:'Lead',hue:0}],notes:[{id:1,s:4,l:2,p:72,v:.7},{id:2,s:8,l:1,p:76,v:.7},{id:3,s:9,l:1,p:74,v:.7},{id:4,s:10,l:1,p:72,v:.7}]};
 await load(clip);await page.getByRole('button',{name:'Instruments',exact:true}).click();
 // ---- play, pause, stop, and the start marker
 const playBtn=page.locator('.transport [data-id=play]'),stopBtn=page.locator('.transport [data-id=stop]');
 assert.equal(await playBtn.getAttribute('aria-label'),'Play the clip');assert.ok(await stopBtn.isDisabled(),'nothing to stop yet');
 await playBtn.click();assert.deepEqual(await last(),{type:'play',value:true});await state({internal:true,playing:true,beat:2});assert.equal(await playBtn.getAttribute('aria-label'),'Pause the clip');assert.match(await page.locator('.position').textContent(),/1\.3.*Playing/s);
 await playBtn.click();assert.deepEqual(await last(),{type:'pause'},'the same button pauses');await state({internal:true,playing:false,paused:true,beat:2});assert.equal(await playBtn.getAttribute('aria-label'),'Go on playing');assert.match(await page.locator('.position').textContent(),/1\.3.*Paused/s);
 assert.equal(await page.locator('.playhead').evaluate(e=>e.style.opacity),'1','paused, the playhead stays where it is');
 await page.keyboard.press('Space');assert.deepEqual(await last(),{type:'play',value:true},'Space goes on');await state({internal:true,playing:true,beat:2.5});
 await page.keyboard.press('Space');assert.deepEqual(await last(),{type:'pause'},'and pauses');await state({internal:true,playing:false,paused:true,beat:2.5});
 await stopBtn.click();assert.deepEqual(await last(),{type:'play',value:false},'stop is its own button');await state({});assert.match(await page.locator('.position').textContent(),/1\.1.*Stopped/s);
 await page.keyboard.press('Space');await state({internal:true,playing:true,beat:1});await page.keyboard.press('Shift+Space');assert.deepEqual(await last(),{type:'play',value:false},'Shift + Space stops');await state({});
 {const ruler=await page.locator('svg.ruler').boundingBox();await page.mouse.click(ruler.x+4*BW+3,ruler.y+12);assert.deepEqual(await last(),{type:'seek',beat:4},'a click in the ruler puts the start marker there, on the grid');
  assert.equal(await page.locator('svg.ruler').getAttribute('data-start'),'4');assert.equal(await page.locator('.start-line').count(),1);assert.match(await page.locator('.position').textContent(),/2\.1.*Stopped/s,'stopped, the position is where Play will start');
  assert.equal((await doc()),null,'which leaves the clip as it is');
  await page.mouse.click(ruler.x+6*BW,ruler.y+12,{button:'right'});assert.deepEqual(await last(),{type:'seek',beat:0},'a right-click puts it back at the beginning');assert.equal(await page.locator('.start-line').count(),0);
  await page.mouse.move(ruler.x+16*BW-3,ruler.y+8);await page.mouse.down();await page.mouse.move(ruler.x+14*BW,ruler.y+8,{steps:4});await page.mouse.move(ruler.x+12*BW+2,ruler.y+8,{steps:4});await page.mouse.up();assert.equal((await doc()).length,12,'the flag at the end of the clip is dragged for its length');
  await page.keyboard.press('Control+z');assert.equal((await doc()).length,16);assert.equal((await sent('seek')).length,2,'and dragging it moved no marker');}
 // ---- a bend is heard while it is pulled
 await click(4.5,72);await dragTo(6,72,6,74);
 {const all=await sent('audition');assert.ok(all.length>=3,'pulling an end sends what is heard');assert.deepEqual(all.at(-1),{type:'audition',off:true},'and letting go ends it');const on=all.filter(a=>!a.off);assert.ok(on.every(a=>a.pitch===72)&&on.at(-1).offset===2,'the note, at the pitch the handle is at');
  assert.equal((await note(1)).bend.at(-1).v,2);await page.keyboard.press('Control+z');}
 // ---- time signatures
 await pick('sig','3/4');let d=await doc();assert.deepEqual(d.sig,[3,4]);assert.equal(await page.locator('svg.ruler text').count(),7,'the ruler counts bars of three beats');assert.equal(await page.locator('#bars').getAttribute('width'),String(3*BW));
 await state({internal:true,playing:true,beat:4});assert.match(await page.locator('.position').textContent(),/2\.2/,'and so does the position');await state({});
 await pick('sig','6/8');d=await doc();assert.deepEqual(d.sig,[6,8]);assert.equal(await page.locator('#bars').getAttribute('width'),String(3*BW),'six eighths are three quarters long');assert.equal(await page.locator('#bars line').count(),3,'on the quarter grid, three lines to the bar');
 await pick('sig','4/4');assert.equal((await doc()).sig,undefined,'4/4 is what a clip has when it says nothing');
 // ---- one more controller, drawn like pressure
 await page.locator('.lane-head [role=tab]',{hasText:'Mod wheel'}).click();assert.match(await page.locator('.lane-hint').textContent(),/mod wheel/);
 {const lane=await page.locator('.lane-svg').boundingBox();await click(4.5,72);await page.mouse.click(lane.x+5*BW,lane.y+lane.height/2);const n=await note(1);assert.equal(n.cc.length,1);assert.ok(near(n.cc[0].t,1)&&n.cc[0].v>.3&&n.cc[0].v<.7,'a click under the note draws its controller line');}
 await pick('ccNumber','Expression (CC 11)');assert.equal((await doc()).cc,11);assert.deepEqual(await page.locator('.lane-head [role=tab]').allTextContents(),['Velocity','Pressure','Slide','Pan','Expression']);
 // 3.2.0: several controllers at once. What was drawn for the mod wheel stays with the note and goes on sounding; the lane is empty for the new one.
 {let n=await note(1);assert.deepEqual(n.cc,[]);assert.equal(n.ccx['1'].length,1,'the line of the controller the lane showed is kept beside it');
  const lane=await page.locator('.lane-svg').boundingBox();await page.mouse.click(lane.x+5.5*BW,lane.y+lane.height/4);n=await note(1);assert.equal(n.cc.length,1);assert.equal(n.ccx['1'].length,1,'and another is drawn while the first stays');}
 await pick('ccNumber','Mod wheel (CC 1) •');{const d=await doc();assert.equal(d.cc,undefined);const n=d.notes.find(x=>x.id===1);assert.ok(near(n.cc[0].t,1),'turned back, its line is in the lane again');assert.equal(n.ccx['11'].length,1);}
 await page.locator('[data-id="ccNumber"] .dd-button').click();assert.equal(await page.getByRole('option',{name:'Expression (CC 11) •',exact:true}).count(),1,'a dot marks the controllers that hold lines');await page.keyboard.press('Escape');await page.locator('.lane-head [role=tab]',{hasText:'Velocity'}).click();
 // ---- a drawn LFO
 await click(4.5,72);await page.keyboard.press('l');for(let i=0;i<4;i++)await page.locator('[data-role=lfo-shape]').click();
 {let n=await note(1);assert.equal(n.vib.shape,4);assert.equal(n.vib.wave.length,16,'the fifth shape is drawn: it starts as a sine');assert.equal(await page.locator('.wave-editor').count(),1,'and its editor opens');
  await page.locator('.wave-editor [data-wave=Square]').click();n=await note(1);assert.deepEqual(n.vib.wave,[1,1,1,1,1,1,1,1,-1,-1,-1,-1,-1,-1,-1,-1]);
  const w=await page.locator('.wave-draw').boundingBox();await page.mouse.move(w.x+8,w.y+w.height-4);await page.mouse.down();await page.mouse.move(w.x+w.width/2,w.y+w.height/2,{steps:6});await page.mouse.move(w.x+w.width-8,w.y+4,{steps:6});await page.mouse.up();n=await note(1);
  assert.ok(n.vib.wave[0]<-.8&&n.vib.wave[15]>.8&&Math.abs(n.vib.wave[8])<.25,'a drag across the bars draws the wave');for(let i=1;i<16;i++)assert.ok(n.vib.wave[i]>=n.vib.wave[i-1]-1e-9,'every bar the drag passed is set');
  await page.keyboard.press('Control+z');assert.deepEqual((await note(1)).vib.wave.slice(0,2),[1,1],'one drag is one step back');
  await page.locator('.wave-editor [aria-label=Close]').click();assert.equal(await page.locator('.wave-editor').count(),0);await page.locator('[data-role=lfo-wave]').click({force:true});assert.equal(await page.locator('.wave-editor').count(),1,'the small wave on the note opens it again');
  await page.locator('[data-role=lfo-shape]').click();assert.equal((await note(1)).vib.shape,0);assert.equal(await page.locator('.wave-editor').count(),0);await page.keyboard.press('l');assert.equal((await note(1)).vib,null);}
 // ---- swing and small differences
 await page.keyboard.press('Control+a');
 await page.locator('.side-tool:has([data-side=quantize]) .side-more').click();await page.locator('.side-pop [role=tab]',{hasText:'66%'}).click();d=await doc();assert.ok(near(d.notes.find(n=>n.id===3).s,9.32)&&d.notes.find(n=>n.id===2).s===8,'Quantize with swing moves every second step of the grid late');
 await page.locator('.side-pop [role=tab]',{hasText:'Off'}).click();assert.equal((await doc()).notes.find(n=>n.id===3).s,9);await page.keyboard.press('Escape');await page.keyboard.press('Control+a');
 await page.locator('.side-tool:has([data-side=vary]) .side-more').click();await page.locator('.side-pop .choice-row',{hasText:'Velocity'}).locator('[role=tab]',{hasText:'More'}).click();d=await doc();
 assert.ok(new Set(d.notes.map(n=>n.v)).size>=3&&d.notes.every(n=>Math.abs(n.v-.7)<=.141),'Vary makes the notes differ a little in loudness');const first=d.notes.map(n=>n.v);await page.keyboard.press('Escape');await page.keyboard.press('Control+a');await page.keyboard.press('y');assert.notDeepEqual((await doc()).notes.map(n=>n.v),first,'every press makes other differences');
 await page.keyboard.press('Control+z');await page.keyboard.press('Control+z');assert.deepEqual((await doc()).notes.map(n=>n.v),[.7,.7,.7,.7]);await page.keyboard.press('Escape');
 // ---- the parts as blocks in time
 assert.equal(await page.locator('.arrange').count(),0,'one part: no lane until it is asked for');await page.locator('[data-id=arrange]').click();assert.equal(await page.locator('.ablock').count(),1);assert.deepEqual(JSON.parse((await asked('settings')).json).arrange,true,'what is asked for is remembered');
 const block=(id)=>page.locator(`.ablock-main[data-block="${id}"]`);const blockBox=async(id)=>{const lane=await page.locator('.arrange').boundingBox();const b=await block(id).boundingBox();return {from:(b.x-lane.x)/BW,to:(b.x+b.width-lane.x)/BW,b};};
 {const b=await blockBox(1);assert.ok(near(b.from,4,.02)&&near(b.to,12,.03),'the block runs from the bar of the first note to the bar the last note ends in');
  await page.mouse.move(b.b.x+30,b.b.y+6);await page.mouse.down();await page.mouse.move(b.b.x+30+2*BW,b.b.y+6,{steps:4});await page.mouse.move(b.b.x+30+4*BW+5,b.b.y+6,{steps:4});await page.mouse.up();d=await doc();assert.deepEqual(d.notes.map(n=>n.s),[8,12,13,14],'a block that is dragged takes its notes along, by whole bars');assert.equal(d.length,16);
  await page.keyboard.press('Control+z');assert.deepEqual((await doc()).notes.map(n=>n.s),[4,8,9,10],'one drag is one step back');
  const edge=await page.locator('.ablock-edge').boundingBox();await page.mouse.move(edge.x+3,edge.y+6);await page.mouse.down();await page.mouse.move(edge.x+3+2*BW,edge.y+6,{steps:4});await page.mouse.move(edge.x+3+4*BW,edge.y+6,{steps:4});await page.mouse.up();d=await doc();
  assert.deepEqual(d.parts[0],{id:1,name:'Lead',hue:0,rep:8,at:4,end:16},'its right edge pulled out: the part repeats up to there');assert.equal(await page.locator('.ablock.looping').count(),1);assert.equal(await page.locator('.ghost.again').count(),1,'what it repeats is shown in the roll, dimmed');
  const e2=await page.locator('.ablock-edge').boundingBox();await page.mouse.move(e2.x+3,e2.y+6);await page.mouse.down();await page.mouse.move(e2.x+3-2*BW,e2.y+6,{steps:4});await page.mouse.move(e2.x+3-4*BW,e2.y+6,{steps:4});await page.mouse.up();assert.equal((await doc()).parts[0].rep,undefined,'pulled back, it plays once');
  await block(1).focus();await page.keyboard.press('ArrowRight');assert.deepEqual((await doc()).notes.map(n=>n.s),[8,12,13,14],'the arrow keys move a block by a bar');await page.keyboard.press('ArrowLeft');assert.deepEqual((await doc()).notes.map(n=>n.s),[4,8,9,10]);
  await page.keyboard.press('c');const c=await blockBox(1);await page.mouse.click(c.b.x+4*BW+4,c.b.y+6);d=await doc();assert.equal(d.parts.length,2,'with the Cut tool a click on a block cuts the part in two');assert.equal(d.parts[1].name,'Lead 2');assert.deepEqual(d.notes.filter(n=>n.pt===2).map(n=>n.id),[2,3,4]);assert.equal(await page.locator('.ablock').count(),2);
  assert.equal(await page.locator('.part.active .part-main').textContent(),'Lead 2');await page.keyboard.press('v');
  const two=await blockBox(2);assert.ok(near(two.from,8,.02)&&near(two.to,12,.03));await page.keyboard.down('Shift');await page.mouse.move(two.b.x+20,two.b.y+6);await page.mouse.down();await page.mouse.move(two.b.x+20+2*BW,two.b.y+6,{steps:4});await page.mouse.move(two.b.x+20+4*BW,two.b.y+6,{steps:4});await page.mouse.up();await page.keyboard.up('Shift');d=await doc();
  assert.equal(d.parts.length,3,'Shift + drag takes a copy along');assert.deepEqual(d.notes.filter(n=>n.pt===3).map(n=>n.s),[12,13,14]);assert.deepEqual(d.notes.filter(n=>n.pt===2).map(n=>n.s),[8,9,10]);
  await page.locator('.part[data-part="2"] .part-more').click();await page.locator('.part-menu [data-join="3"]').click();d=await doc();assert.equal(d.parts.length,2,'two parts are joined from the menu of one');assert.equal(d.notes.filter(n=>n.pt===2).length,6);
  {const rr=await page.locator('svg.ruler').boundingBox();await page.mouse.click(rr.x+12*BW+2,rr.y+12);}await page.locator('.part[data-part="2"] .part-more').click();await page.locator('.part-menu [data-id=splitPart]').click();d=await doc();assert.equal(d.parts.length,3,'and a part is cut at the start marker from its menu');assert.deepEqual(d.notes.filter(n=>n.pt===3).map(n=>n.s),[12,13,14]);
  await page.locator('.part[data-part="1"] .part-more').click();await page.locator('.part-menu [role=tab]',{hasText:'1 bar'}).click();d=await doc();assert.deepEqual(d.parts[0],{id:1,name:'Lead',hue:0,rep:4,at:4},'the menu repeats a part from the bar it begins in');await page.locator('.part-menu [data-id=flattenPart]').click();d=await doc();assert.equal(d.parts[0].rep,undefined);assert.equal(d.notes.filter(n=>n.pt===undefined).length,3,'and writes the repeats out');
  await page.locator('[data-id=arrange]').click();assert.equal(await page.locator('.arrange').count(),0);assert.equal(JSON.parse((await asked('settings')).json).arrange,false);await page.locator('[data-id=arrange]').click();}
 await load({...clip,notes:[]});await page.getByRole('button',{name:'Chords',exact:true}).click();
 // ---- a chord of the user's own
 {await page.locator('[data-id=ownChords]').click();assert.equal(await page.locator('.chord-maker').count(),1);assert.ok(await page.locator('[data-id=chordSave]').isDisabled(),'a chord needs a name');
  await page.locator('.chord-maker input').fill('q4');assert.ok(await page.locator('[data-id=chordSave]').isDisabled());assert.match(await page.locator('[data-id=chordKnown]').textContent(),/major already/,'notes that are a chord there is already are not added a second time');
  for(const x of [4,7,5,10,15])await page.locator(`.chord-maker [data-interval="${x}"]`).click();assert.equal(await page.locator('[data-id=chordKnown]').count(),0);await page.locator('[data-id=chordSave]').click();
  const s=JSON.parse((await asked('settings')).json);assert.deepEqual(s.chords,[{id:'u-q4-5-10-15',name:'q4',suffix:'q4',semis:[5,10,15]}],'it is kept in the settings of the user');await page.waitForTimeout(60);assert.match(await page.locator('.wheel .w-name').textContent(),/q4$/,'and stands on the wheel');
  assert.equal(await page.locator('.chord-panel [data-id=chordKind] .dd-value').textContent(),'q4','among the kinds of chord');const [x,y]=await pos(2.2,66);const hub=await page.locator('.wheel [data-id=hub]').boundingBox();await page.mouse.move(hub.x+hub.width/2,hub.y+hub.height/2);await page.mouse.down();await page.mouse.move(hub.x,hub.y+90,{steps:3});await page.mouse.move(x,y,{steps:6});await page.mouse.up();
  d=await doc();assert.equal(d.notes.length,4);assert.match((await page.locator('.cblock-main b').allTextContents()).at(-1),/q4$/,'dropped into the roll, it is known there by its name');
  await page.locator('.chord-maker [aria-label="Delete the chord q4"]').click();assert.deepEqual(JSON.parse((await asked('settings')).json).chords,[]);await page.locator('[data-id=ownChords]').click();}
 await page.getByRole('button',{name:'Close the chord panel'}).click();
 // ---- a scale of the user's own
 {await pick('scale','Your scales…');assert.equal(await page.locator('.scale-panel').count(),1);assert.equal(await page.locator('.scale-panel .step.on').count(),7,'it starts from the scale of the clip');
  await page.locator('.scale-panel [data-step="4"]').click();await page.locator('.scale-panel [data-step="3"]').click();await page.locator('.scale-panel [data-step="11"]').click();assert.ok(await page.locator('[data-id=scaleSave]').isDisabled());await page.locator('.scale-panel input').fill('Dorian-ish');await page.locator('[data-id=scaleSave]').click();
  d=await doc();assert.equal(d.scale,'custom');assert.deepEqual(d.steps,[0,2,3,5,7,9]);assert.equal(d.scaleName,'Dorian-ish');assert.deepEqual(JSON.parse((await asked('settings')).json).scales,[{name:'Dorian-ish',steps:[0,2,3,5,7,9]}],'saved, it is in the settings of the user');
  assert.equal(await page.locator('[data-id=scale] .dd-value').textContent(),'Yours · Dorian-ish');assert.equal(await page.locator('svg.keys rect.out').count()>0,true,'and the roll locks to it');
  await page.keyboard.press('Escape');await pick('scale','Major');d=await doc();assert.equal(d.scale,'major');assert.equal(d.steps,undefined);await pick('scale','Yours · Dorian-ish');assert.deepEqual((await doc()).steps,[0,2,3,5,7,9],'it stands in the list of scales');await pick('scale','No scale lock');}
 // ---- the rack: how an instrument bends was listened to, its output, its memory
 await page.getByRole('button',{name:'Instruments',exact:true}).click();
 {const SYNTH={...PIANO,id:2,kind:'plugin',name:'Synth',maker:'Maker',bend:'mpe',running:1,mpe:'no',out:2,memory:238.4,autoRange:true,wheel:-1,needed:2};const OWN={...PIANO,mpe:'yes',out:0,memory:-1};const note=()=>page.locator('[data-id=bendNote]');
  await state({rack:[OWN,SYNTH],outs:[]});await page.locator('.layer[data-layer="2"] .layer-name').click();assert.equal(await note().getAttribute('data-mpe'),'no');assert.match(await note().textContent(),/moved all its notes with one bend\. Switch MPE on in it and press Listen/);assert.match(await note().getAttribute('class'),/warn/);
  await page.locator('[data-id=probe]').click();assert.deepEqual(await asked('rack'),{type:'rack',op:'probe',id:2});
  await state({rack:[OWN,{...SYNTH,mpe:'range',mpeRange:24}],outs:[]});assert.match(await note().textContent(),/only ±24\. Set its bend range for MPE to 48/,'an instrument that bends note by note with another range is told which');
  await state({rack:[OWN,{...SYNTH,mpe:'first'}],outs:[]});assert.match(await note().textContent(),/silent on the channels MPE uses/);
  await state({rack:[OWN,{...SYNTH,mpe:'yes'}],outs:[]});assert.match(await note().textContent(),/Every note bends by itself/);assert.match(await note().getAttribute('class'),/ok/);
  // Through its pitch wheel: the range follows the clip, or what the instrument was heard to keep.
  await state({rack:[OWN,{...SYNTH,bend:'wheel',wheel:0,needed:12}],outs:[]});assert.match(await note().textContent(),/Glides of any width play/);assert.equal(await page.locator('.layer-card [aria-label="Bend range of the instrument"] [aria-selected=true]').textContent(),'Auto');
  await state({rack:[OWN,{...SYNTH,bend:'wheel',wheel:2,needed:12}],outs:[]});assert.match(await note().textContent(),/bends ±2 at most, and the clip has wider glides\. Raise the bend range in the instrument, then press Listen/,'an instrument that keeps a small range of its own says so when the clip needs more');assert.match(await note().getAttribute('class'),/warn/);
  await state({rack:[OWN,{...SYNTH,bend:'wheel',wheel:12,needed:12}],outs:[]});assert.match(await note().textContent(),/It bends ±12/);
  assert.match(await page.locator('[data-id=memory]').textContent(),/about 238 MB/);assert.match(await page.locator('[data-id=outNote]').textContent(),/Out 3 is off in the host/);
  await state({rack:[OWN,{...SYNTH,mpe:'yes'}],outs:[3]});assert.equal(await page.locator('[data-id=outNote]').count(),0,'with the output switched on in the host there is nothing to say');
  await pick('out2','Out 5');assert.deepEqual(await asked('rack'),{type:'rack',op:'set',id:2,key:'out',value:4});await page.locator('.layer[data-layer="2"] .layer-name').click();
  await page.locator('.layer[data-layer="1"] .layer-name').click();assert.equal(await page.locator('[data-id=memory]').count(),0,'the piano loads nothing');assert.equal(await page.locator('[data-id=bendNote],[data-id=probe]').count(),0);await page.locator('.layer[data-layer="1"] .layer-name').click();}
 await page.getByRole('button',{name:'Instruments',exact:true}).click();
 // ---- settings: keys, and the size of the page
 await load(clip);await page.getByRole('button',{name:'Keys and gestures'}).click();await page.locator('.popover.help [role=tab]',{hasText:'Settings'}).click();
 {assert.equal(await page.locator('.key-set').count(),19);await page.locator('.key-set[data-action=draw]').click();assert.equal(await page.locator('.key-set.waiting kbd').textContent(),'…');await page.keyboard.press('p');
  assert.deepEqual(JSON.parse((await asked('settings')).json).keys,{draw:'p',point:'v'},'a key that another action has changes hands with it');assert.equal(await page.locator('.key-set[data-action=point] kbd').textContent(),'V');assert.equal(await page.locator('.key-set.changed').count(),2);
  await page.locator('.popover.help [aria-label=Close]').click();await page.keyboard.press('v');assert.equal(await page.locator('.segmented.tools button.active').getAttribute('data-tool'),'point','the key does what it was given');await page.keyboard.press('p');assert.equal(await page.locator('.segmented.tools button.active').getAttribute('data-tool'),'draw');
  assert.match(await page.locator('[data-tool=draw]').getAttribute('title'),/^Pencil \(P\)/,'and the toolbar says so');
  await page.getByRole('button',{name:'Keys and gestures'}).click();await page.locator('.popover.help [role=tab]',{hasText:'View'}).click();assert.match(await page.locator('.gestures').textContent(),/P H V E C B S/);await page.locator('.popover.help [role=tab]',{hasText:'Settings'}).click();await page.locator('.key-set[data-action=fit]').click();await page.keyboard.press('Escape');assert.equal(await page.locator('.key-set.waiting').count(),0,'Esc leaves a key as it is');
  await page.locator('[data-id=resetKeys]').click();assert.deepEqual(JSON.parse((await asked('settings')).json).keys,{});
  await page.locator('.settings [data-id=hearBends]').click();assert.equal(JSON.parse((await asked('settings')).json).hearBends,false);await page.locator('.popover.help [aria-label=Close]').click();const heard=(await sent('audition')).length;await click(4.5,72);await dragTo(6,72,6,74);assert.equal((await sent('audition')).length,heard,'switched off, a bend is pulled in silence');await page.keyboard.press('Control+z');
  // The whole page larger: it still fills the window, and a click still lands where it points.
  await page.getByRole('button',{name:'Keys and gestures'}).click();await page.locator('.popover.help [role=tab]',{hasText:'Settings'}).click();await page.locator('.settings .segmented [role=tab]',{hasText:'125%'}).click();assert.equal(JSON.parse((await asked('settings')).json).scale,1.25);await page.locator('.popover.help [aria-label=Close]').click();await page.waitForTimeout(80);
  const app=await page.locator('.app').boundingBox();assert.ok(near(app.width,1280,1)&&near(app.height,780,1),`the page fills the window at 125% (${app.width} x ${app.height})`);assert.equal(await page.evaluate(()=>document.documentElement.scrollWidth<=window.innerWidth+1&&document.documentElement.scrollHeight<=window.innerHeight+1),true);
  const grid=await page.locator('svg.grid').boundingBox();const scroll=await page.locator('.roll').evaluate(e=>[e.scrollLeft,e.scrollTop]);const k=1.25;const row=Math.floor((400-grid.y)/k/RH);const x=grid.x+(2.3*BW)*k,y=grid.y+(row*RH+RH/2)*k;// a row in the middle of the window
  {const count=(await doc()).notes.length;await page.mouse.click(x,y);const all=(await doc()).notes;const n=all.at(-1);assert.equal(all.length,count+1);assert.deepEqual([n.s,n.p],[2,TOP-row],'a click lands on the beat and the key under the pointer');await page.keyboard.press('Control+z');}
  assert.ok(await page.locator('.app').evaluate(e=>e.className.includes('mw1099')),'at 125% a window of 1280 is as narrow to the page as one of 1024');
  await page.locator('[data-id=snap] .dd-button').click();await page.waitForTimeout(200);const list=await page.locator('.dd-list').boundingBox(),btn=await page.locator('[data-id=snap] .dd-button').boundingBox();assert.ok(list.x<=btn.x+2&&list.x+list.width>=btn.x+btn.width-2&&list.x+list.width<=1281&&Math.abs(list.y-(btn.y+btn.height+4))<4,`a list opens under its button at any size (${JSON.stringify(btn)} ${JSON.stringify(list)})`);assert.equal(await page.locator('.dd-list').evaluate(e=>Math.round(e.currentCSSZoom*100)),125,'drawn as large as the page');await page.keyboard.press('Escape');
  const ruler=await page.locator('svg.ruler').boundingBox();await page.mouse.click(ruler.x+2*BW*k+2,ruler.y+12*k);assert.deepEqual(await last(),{type:'seek',beat:2},'and the ruler is read at that size too');
  await page.getByRole('button',{name:'Chords',exact:true}).click();assert.equal(await page.locator('.chord-panel').count(),1);await page.getByRole('button',{name:'Chords',exact:true}).click();
  await page.setViewportSize({width:1600,height:1000});await page.waitForTimeout(80);await page.getByRole('button',{name:'Keys and gestures'}).click();await page.locator('.popover.help [role=tab]',{hasText:'Settings'}).click();await page.locator('.settings .segmented [role=tab]',{hasText:'100%'}).click();assert.equal(JSON.parse((await asked('settings')).json).scale,1);}
 // What the plugin kept comes back with the clip.
 await state({clip:JSON.stringify(clip),settings:JSON.stringify({scale:1,hearBends:true,keys:{fit:'9'},scales:[{name:'Kept',steps:[0,4,7]}],chords:[]})});await page.locator('.popover.help [aria-label=Close]').click().catch(()=>{});
 await pick('scale','Yours · Kept');assert.deepEqual((await doc()).steps,[0,4,7],'the settings the plugin kept are the page\'s');
 assert.deepEqual(errors,[]);await page.close();}
// ------------------------------------------------------------------ 7. what 3.2.0 added
// The model: legato, the speed of an LFO over time, a note carried on, the chords the roll holds.
{const m=await import(require('node:url').pathToFileURL(path.resolve(__dirname,'../UI/src/compose/model.js')).href);
 const doc=m.normalise({notes:[{id:1,s:0,l:1,p:66,bend:[{t:.75,v:0},{t:1,v:-2,sm:true}]},{id:2,s:1,l:1,p:64},{id:3,s:2,l:1,p:64},{id:4,s:3,l:1,p:60},{id:5,s:4,l:2,p:67,bend:[{t:0,v:-7},{t:.5,v:0}]},{id:6,s:7,l:1,p:60,bend:[{t:.5,v:0},{t:1,v:2}]},{id:7,s:8.5,l:1,p:62}]});
 assert.deepEqual(m.legatoChains(doc).map(c=>c.map(n=>n.id)),[[1,2],[4,5]],'a note that glides into the next, or a note that slides in from the one before, is played on; a key struck again, a gap, are not');
 assert.equal(m.glidesInto(doc,doc.notes[1],doc.notes[2]),false);assert.equal(m.glidesInto(doc,doc.notes[5],doc.notes[6]),false);assert.deepEqual(m.legatoChains({...doc,legato:false}),[]);
 assert.equal(m.neededRange(doc),12,'the range a glide through two notes needs is counted from where it began');assert.equal(m.neededRange({...doc,legato:false}),12);assert.equal(m.neededRange(m.normalise({notes:[{id:1,s:0,l:1,p:60,bend:[{t:.5,v:0},{t:1,v:2}]},{id:2,s:1,l:1,p:62,bend:[{t:.5,v:0},{t:1,v:2}]},{id:3,s:2,l:1,p:64}]})),12,'two steps of two semitones in one breath need more than two');
 // The speed of an LFO.
 const spd=[{t:0,v:1},{t:2,v:3}];assert.ok(near(m.speedArea(spd,1),1.5,1e-9)&&near(m.speedArea(spd,2),4,1e-9)&&near(m.speedArea(spd,3),7,1e-9)&&m.speedArea([],1.5)===1.5,'how far an LFO has turned is the area under its speed');assert.ok(near(m.speedAt(spd,1),2,1e-9)&&m.speedAt([],3)===1&&m.speedAt(spd,9)===3);
 const fast={d:100,r:1,sync:true,delay:0,fade:0,shape:2,end:0,env:[],spd};assert.ok(near(m.vibratoAt(fast,1,120),m.vibratoAt({...fast,spd:undefined},1.5,120),1e-9),'the page draws what the plugin plays');
 assert.equal(m.lfoCycles({s:0,l:2,vib:fast,bend:[]},120),4);assert.deepEqual(m.normalise({notes:[{id:1,vib:{d:50,spd:[{t:1,v:40},{t:0,v:.01}]}}]}).notes[0].vib.spd,[{t:0,v:1/16},{t:1,v:16}],'speed points are kept in order, from a sixteenth to sixteen times');
 // A note carried on to another pitch.
 const on=m.extendNote({id:1,s:0,l:1,p:60,v:.8,bend:[],press:[],slide:[],pan:[],cc:[],vib:null},3,4,.25);assert.equal(on.l,3);assert.deepEqual(on.bend.map(q=>[q.t,q.v]),[[1,0],[1.25,4]],'it holds, glides, and holds the new pitch');
 assert.deepEqual(m.extendNote({id:1,s:0,l:1,p:60,v:.8,bend:[],press:[],slide:[],pan:[],cc:[],vib:null},2,0).bend,[],'carried on at its own pitch it is only longer');
 // The chords the roll holds.
 const roll=m.normalise({key:0,scale:'major',parts:[{id:1,name:'A'},{id:2,name:'B'}],notes:[{id:1,s:0,l:4,p:60},{id:2,s:0,l:4,p:64},{id:3,s:.1,l:4,p:67},{id:4,s:4,l:2,p:55},{id:5,s:4,l:2,p:59},{id:6,s:4,l:2,p:62},{id:7,s:8,l:1,p:72},{id:8,s:9,l:1,p:48,pt:2},{id:9,s:9,l:1,p:55,pt:2}]});
 assert.deepEqual(m.chordsInRoll(roll,1).map(c=>[c.s,c.len,m.chordName(c.chord),c.ids.length]),[[0,4,'C',3],[4,2,'G',3]],'notes of a part that start together are a chord, as long as they last or until the next');assert.deepEqual(m.chordsInRoll(roll,2).map(c=>m.chordName(c.chord)),['C5']);assert.equal(m.chordsInRoll(roll).length,3);}
// The page.
{const {page,errors,sent,last,load,state,doc,note,pos,click,dbl,dragTo,held}=await mock(1280,780);
 const asked=async(type)=>(await sent(type)).at(-1);
 const clip={v:2,length:16,loop:true,mode:'single',range:2,autoRange:true,tempo:120,key:0,scale:'chromatic',snap:'1/16',parts:[{id:1,name:'Lead',hue:0}],notes:[{id:1,s:0,l:2,p:72,v:.7},{id:2,s:0,l:2,p:76,v:.7},{id:3,s:0,l:2,p:79,v:.7},{id:4,s:4,l:2,p:74,v:.7,bend:[{t:1,v:0},{t:2,v:-2,sm:true}]},{id:5,s:6,l:2,p:72,v:.7},{id:6,s:9,l:3,p:77,v:.7,vib:{d:60,r:2,sync:true,delay:0,fade:0,shape:0,end:0,env:[]}}]};
 await load(clip);await page.getByRole('button',{name:'Instruments',exact:true}).click();
 // ---- the Listen tool: beside the pencil; a press plays what sounds there and names it
 assert.deepEqual(await page.locator('.segmented.tools button').evaluateAll(b=>b.slice(0,2).map(x=>x.dataset.tool)),['draw','listen'],'the Listen tool stands beside the pencil');
 await page.keyboard.press('h');assert.equal(await page.locator('[data-tool=listen]').getAttribute('aria-pressed'),'true');
 {const [x,y]=await pos(1,84);const n=(await sent('clip')).length;await page.mouse.move(x,y);await page.mouse.down();assert.deepEqual(await asked('listen'),{type:'listen',notes:[[72,0],[76,0],[79,0]]},'every note under the line');
  assert.equal(await page.locator('.heard line').count(),1);assert.equal(await page.locator('.heard text').textContent(),'C','and the chord they make');
  const [x2]=await pos(5.5,84);await page.mouse.move(x2,y,{steps:4});assert.deepEqual(await asked('listen'),{type:'listen',notes:[[74,-1]]},'moved along, what sounds there, at the pitch it has there');assert.equal(await page.locator('.heard text').textContent(),'C♯5');
  const [x3]=await pos(3,84);await page.mouse.move(x3,y,{steps:2});assert.deepEqual(await asked('listen'),{type:'listen',off:true},'where nothing sounds, nothing');await page.mouse.up();assert.equal(await page.locator('.heard').count(),0);assert.equal((await sent('clip')).length,n,'listening changes nothing');
  await click(1,76);assert.deepEqual((await sent('listen')).at(-2),{type:'listen',notes:[[76,0]]},'a press on a note plays that note alone');assert.deepEqual(await asked('listen'),{type:'listen',off:true});assert.equal(await page.locator('.note.selected').count(),0);}
 await page.keyboard.press('v');
 // ---- legato: a note that glides into the next is tied to it; the MIDI panel switches it off
 assert.equal(await page.locator('.tie').count(),1,'the place where one note is played on as the next is marked');
 await page.locator('[data-id=midi]').click();assert.equal(await page.locator('.popover.output [data-id=legato]').getAttribute('aria-checked'),'true');await page.locator('.popover.output [data-id=legato]').click();assert.equal((await doc()).legato,false);assert.equal(await page.locator('.tie').count(),0);
 await page.locator('.popover.output [data-id=legato]').click();assert.equal((await doc()).legato,undefined);await page.keyboard.press('Escape');
 // ---- the arrow after a note: it goes on to another pitch
 await click(6.5,72);assert.equal(await page.locator('.extend').count(),1);
 {const b=await page.locator('.extend').boundingBox();const [x,y]=await pos(10,75);await page.mouse.move(b.x+b.width/2,b.y+b.height/2);await page.mouse.down();await page.mouse.move(b.x+30,b.y,{steps:3});await page.mouse.move(x,y,{steps:6});await page.mouse.up();
  const n=await note(5);assert.equal(n.l,4);assert.deepEqual(n.bend.map(q=>[q.t,q.v]),[[2,0],[2.25,3]],'dragged, the note is longer and glides to the pitch under the pointer');assert.equal((await doc()).notes.length,6,'one note still');
  assert.ok((await sent('audition')).some(a=>a.pitch===72&&a.offset===3),'and is heard on the way');await page.keyboard.press('Control+z');assert.equal((await note(5)).l,2);}
 // ---- several notes: the end of one sets the length of all
 await click(1,72);await held('Shift',()=>click(1,76));await held('Shift',()=>click(1,79));await dragTo(2,79,3,79);{const d=await doc();assert.deepEqual([1,2,3].map(i=>d.notes.find(n=>n.id===i).l),[3,3,3],'with a chord selected, the end of one note sets the length of all');await page.keyboard.press('Control+z');}
 // ---- vibrato: its depth at each end, its speed over time
 await page.keyboard.press('Escape');await click(10.125,77.6);assert.equal(await page.locator('.note.selected').count(),1);assert.equal((await doc()).notes.length,6);assert.equal(await page.locator('[data-role=lfo-depth]').count(),2,'a dot at each end of the vibrato');
 {const b=await page.locator('[data-role=lfo-depth][data-index="0"]').boundingBox();await page.mouse.move(b.x+b.width/2,b.y+b.height/2);await page.mouse.down();await page.mouse.move(b.x+b.width/2,b.y+b.height/2+6,{steps:2});await page.mouse.move(b.x+b.width/2,b.y+b.height/2+40,{steps:4});await page.mouse.up();
  const v=(await note(6)).vib;assert.equal(v.env.length,2);assert.ok(v.env[0].v<.1&&v.env[1].v===1&&v.env[1].t===3,'the first pulled down: the vibrato grows from nothing to its full depth');assert.equal(await page.locator('[data-role=env]').count(),2);
  {const q=await page.locator('[data-role=env][data-index="1"]').boundingBox();await page.mouse.move(q.x+q.width/2,q.y+q.height/2);await page.mouse.down();await page.mouse.move(q.x+q.width/2,q.y-4*RH,{steps:6});await page.mouse.up();
   let e=(await note(6)).vib.env;assert.ok(e[1].v>4,'3.2.2: a depth point goes past the depth the vibrato started with, as far as it is pulled');assert.equal(await page.locator('.lfo-mirror').count(),1,'its mirror is drawn dashed below');
   const r=await page.locator('[data-role=env][data-index="1"]').boundingBox();await page.mouse.move(r.x+r.width/2,r.y+r.height/2);await page.mouse.down();await page.mouse.move(r.x+r.width/2,r.y+9*RH,{steps:8});await page.mouse.up();e=(await note(6)).vib.env;assert.ok(e[1].v<-1,'and below the middle: the wave turns over');
   await page.keyboard.press('Control+z');await page.keyboard.press('Control+z');}
  const strip=await page.locator('[data-role=lfo-strip]').boundingBox();assert.ok(strip.width>200&&strip.height>=18,'a strip over it for its speed');const sx=strip.x+strip.width*2/3,sy=strip.y+3;await page.mouse.dblclick(sx,sy);let s=(await note(6)).vib.spd;assert.equal(s.length,3);assert.ok(near(s[1].t,2)&&s[1].v>1.5,'a double-click in the strip is a speed point: up is faster');assert.deepEqual([s[0],s[2]],[{t:0,v:1},{t:3,v:1}],'the first one comes with a point at each end, so that it bends the line and does not lift all of it');
  assert.ok(await page.locator('.strip-tick').count()>=6,'a tick where every swing begins');const p=await page.locator('[data-role=lfo-spd]').nth(1).boundingBox();await page.mouse.move(p.x+p.width/2,p.y+p.height/2);await page.mouse.down();await page.mouse.move(p.x+p.width/2-BW,strip.y+strip.height+20,{steps:5});await page.mouse.up();s=(await note(6)).vib.spd;assert.ok(near(s[1].t,1)&&near(s[1].v,1/16,.002),'dragged down and along: slower, earlier, down to a sixteenth');assert.deepEqual([s[0],s[2]],[{t:0,v:1},{t:3,v:1}],'and only that point moved');
  {const e=await page.locator('[data-role=lfo-spd]').nth(2).boundingBox();await page.mouse.move(e.x+e.width/2,e.y+e.height/2);await page.mouse.down();await page.mouse.move(e.x+e.width/2-BW,strip.y-30,{steps:5});await page.mouse.up();s=(await note(6)).vib.spd;assert.ok(near(s[2].t,3)&&near(s[2].v,16,.01),'the end point stays at the end and goes up to sixteen times');}
  for(let i=0;i<3;i++)await page.locator('[data-role=lfo-spd]').first().click({button:'right'});assert.equal((await note(6)).vib.spd,undefined,'a right-click takes a point away');}
 // ---- pitch points selected together
 await page.keyboard.press('Escape');await dbl(.5,72);await page.mouse.up();await dbl(1.5,72);await page.mouse.up();
 {let n=await note(1);assert.equal(n.bend.length,2);const [x0,y0]=await pos(.2,73.5),[x1,y1]=await pos(1.8,70.5);await page.keyboard.down('Control');await page.mouse.move(x0,y0);await page.mouse.down({button:'right'});await page.mouse.move((x0+x1)/2,(y0+y1)/2,{steps:3});await page.mouse.move(x1,y1,{steps:3});await page.mouse.up({button:'right'});await page.keyboard.up('Control');
  assert.equal(await page.locator('.point.selected').count(),2,'Ctrl + right-drag puts a box round pitch points');const [px,py]=await pos(.5,72);await page.mouse.move(px,py);await page.mouse.down();await page.mouse.move(px,py-RH,{steps:3});await page.mouse.move(px,py-2*RH,{steps:3});await page.mouse.up();
  n=await note(1);assert.deepEqual(n.bend.map(q=>q.v),[2,2],'one of them dragged moves them all');await page.keyboard.press('Delete');assert.deepEqual((await note(1)).bend,[],'Delete removes them all');assert.equal((await doc()).notes.length,6,'and no note');}
 // ---- the ruler: a drag marks a stretch that repeats
 {const r=await page.locator('svg.ruler').boundingBox();await page.mouse.move(r.x+4*BW+2,r.y+12);await page.mouse.down();await page.mouse.move(r.x+5*BW,r.y+12,{steps:3});await page.mouse.move(r.x+8*BW+3,r.y+12,{steps:4});await page.mouse.up();
  assert.deepEqual(await asked('loop'),{type:'loop',from:4,to:8},'a drag in the ruler marks the stretch that repeats');assert.equal(await page.locator('[data-id=loopBand]').count(),1);assert.equal(await page.locator('.loop-shade').count(),1);assert.equal((await sent('seek')).length,0,'and moves no start marker');
  await state({loop:[2,6]});assert.ok(Math.abs((await page.locator('[data-id=loopBand]').boundingBox()).x-(r.x+2*BW))<1.5,'the stretch is where the plugin says it is');
  await page.mouse.click(r.x+3*BW,r.y+12,{button:'right'});assert.deepEqual(await asked('loop'),{type:'loop',from:0,to:0},'a right-click takes it away');assert.equal(await page.locator('[data-id=loopBand]').count(),0);
  await page.mouse.click(r.x+3*BW+2,r.y+12);assert.deepEqual(await asked('seek'),{type:'seek',beat:3},'a click is still where Play starts');await page.mouse.click(r.x+3*BW,r.y+12,{button:'right'});assert.deepEqual(await asked('seek'),{type:'seek',beat:0});}
 // ---- a middle-click curves a stretch; Ctrl + R opens the choices of the ramp; a new clip
 await click(5,74);{const [x,y]=await pos(5.6,72.75);await page.mouse.click(x,y,{button:'middle'});assert.equal((await note(4)).bend.at(-1).sm,false,'a middle-click on a stretch straightens it');await page.mouse.click(x,y,{button:'middle'});assert.equal((await note(4)).bend.at(-1).sm,true,'and curves it again');}
 await page.keyboard.press('Control+r');assert.equal(await page.locator('.side-pop .shapes').count(),1,'Ctrl + R: the ready-made slides');await page.keyboard.press('Escape');
 await page.locator('[data-id=midi]').click();await page.locator('[data-id=newClip]').click();{const d=await doc();assert.deepEqual([d.notes.length,d.tempo,d.parts.length],[0,120,1],'a new clip keeps the tempo and is empty');await page.keyboard.press('Control+z');assert.equal((await doc()).notes.length,6,'and the old one comes back');}
 assert.deepEqual(errors,[]);await page.close();}
// ---- 3.2.0, the three things 3.1.0 left: a part in further places, several controllers at once, a signature that changes.
{const m=await import(require('node:url').pathToFileURL(path.resolve(__dirname,'../UI/src/compose/model.js')).href);
 // A part stands in further places: the same notes, not a copy.
 const d0=m.normalise({length:16,parts:[{id:1,name:'A'},{id:2,name:'B',rep:2,at:8,end:12}],notes:[{id:1,s:4,l:1,p:60},{id:2,s:5,l:1,p:62},{id:3,s:8,l:1,p:40,pt:2}]});
 let d=m.placePart(d0,1,12);assert.deepEqual(d.parts[0].also,[8],'where it stands once more is kept as a distance from where it stands');assert.equal(d.length,16);
 assert.deepEqual(m.repeatsOf(d,d.parts[0]).map(n=>[n.s,n.p,n.from]),[[12,60,1],[13,62,2]],'there it plays what it plays');
 assert.equal(m.placePart(d,1,12),d,'not twice in one place');assert.equal(m.placePart(d,1,4),d,'and not where it stands already');
 d=m.placePart(d,1,0);assert.deepEqual(d.parts[0].also,[-4,8]);assert.equal(m.movePart(d,1,-4),d,'a part does not move so far that one of its places would begin before the clip');
 d=m.placePart(d,1,20);assert.deepEqual(d.parts[0].also,[-4,8,16]);assert.equal(d.length,24,'the clip grows to hold it');
 d=m.movePlace(d,1,2,16);assert.deepEqual(d.parts[0].also,[-4,8,12]);d=m.movePlace(d,1,0,null);assert.deepEqual(d.parts[0].also,[8,12],'a place is moved and taken away');
 d=m.movePart(d,1,4);assert.deepEqual(m.repeatsOf(d,d.parts[0]).map(n=>n.s),[16,17,20,21],'moved, the part takes its places along');
 {const flat=m.flattenPart(d,1);assert.equal(flat.notes.filter(n=>m.partOf(flat,n)===1).length,6);assert.equal(flat.parts[0].also,undefined,'written out, they are notes of their own');}
 {const e=m.placePart(d0,2,16);assert.deepEqual(m.repeatsOf(e,e.parts[1]).map(n=>n.s),[10,16,18],'what a part repeats is repeated in its further places');assert.equal(e.length,20);
  assert.deepEqual(m.normalise(JSON.parse(JSON.stringify(e))).parts[1].also,[8]);assert.deepEqual(m.normalise({parts:[{id:1,also:[0,'x',5000,2,2]}],notes:[]}).parts[0].also,[2],'only distances that mean something are read');}
 // Several controllers at once.
 const c0=m.normalise({notes:[{id:1,s:0,l:2,p:60,cc:[{t:0,v:.5},{t:2,v:1}]},{id:2,s:2,l:2,p:62}]});
 let c=m.turnLane(c0,11);assert.equal(c.cc,11);assert.deepEqual(c.notes[0].cc,[]);assert.deepEqual(c.notes[0].ccx,{1:[{t:0,v:.5},{t:2,v:1}]},'the lane turned to another controller: what was drawn stays with the note');assert.equal(c.notes[1].ccx,undefined);
 assert.deepEqual([...m.controllersUsed(c)],[1]);c={...c,notes:c.notes.map(n=>n.id===1?{...n,cc:[{t:1,v:1}]}:n)};assert.deepEqual([...m.controllersUsed(c)].sort((a,b)=>a-b),[1,11]);
 {const back=m.turnLane(c,1);assert.equal(back.cc,undefined);assert.deepEqual(back.notes[0].cc,[{t:0,v:.5},{t:2,v:1}]);assert.deepEqual(back.notes[0].ccx,{11:[{t:1,v:1}]},'turned back, each line is where it was drawn');}
 {const r=m.normalise(JSON.parse(JSON.stringify({...c,notes:[{...c.notes[0],ccx:{...c.notes[0].ccx,11:[{t:0,v:0}],5:[{t:0,v:1}]}}]})));assert.deepEqual(Object.keys(r.notes[0].ccx),['1'],'a clip is read with its further controllers: not the lane\'s own, not one that is not offered');}
 {const four={...c,notes:c.notes.map(n=>n.id===2?{...n,ccx:{2:[{t:0,v:1}],4:[{t:0,v:1}]}}:n)};assert.equal(m.controllersUsed(four).size,4);assert.equal(m.turnLane(four,7),null,'four controllers at most');assert.equal(m.turnLane(four,2).cc,2);}
 {const cut=m.split(c,1,1).doc.notes;assert.deepEqual(cut[0].ccx,{1:[{t:0,v:.5}]});assert.deepEqual(cut[1].ccx['1'].map(q=>[q.t,q.v]),[[0,.75],[1,1]],'a note cut in two takes the lines of every controller along');}
 // A signature that changes at a bar line.
 let s=m.normalise({length:24,notes:[],sigs:[{bar:4,sig:[6,8]},{bar:2,sig:[3,4]},{bar:3,sig:[3,4]},{bar:0,sig:[5,4]},{bar:6,sig:[13,4]}]});
 assert.deepEqual(s.sigs,[{bar:2,sig:[3,4]},{bar:3,sig:[3,4]},{bar:4,sig:[6,8]}],'changes are read in order; one at the first bar, and one in a signature that is not offered, are none');
 assert.deepEqual(m.sigSegments(s).map(x=>[x.bar,x.beat,x.sig.join('/'),x.len]),[[0,0,'4/4',4],[2,8,'3/4',3],[4,14,'6/8',3]],'a signature holds from its bar on');
 assert.deepEqual([0,7.9,8,10.9,11,14,16.9,17].map(b=>m.barAt(s,b).index),[0,1,2,2,3,4,4,5]);assert.deepEqual([m.barAt(s,12).start,m.barOf(s,12),m.barOf(s),m.unitOf(s,15),m.unitOf(s)],[11,3,4,.5,1]);
 assert.deepEqual([m.fmtBeat(0,s),m.fmtBeat(9,s),m.fmtBeat(13,s),m.fmtBeat(14.5,s),m.fmtBeat(17,s)],['1.1','3.2','4.3','5.2','6.1'],'the position counts bars and beats as they are there');
 assert.deepEqual([m.nearBar(s,9.4),m.nearBar(s,9.6),m.ceilBar(s,11),m.ceilBar(s,11.1)],[8,11,11,14]);assert.deepEqual(m.barLines(s,20).map(b=>b.beat),[0,4,8,11,14,17]);assert.deepEqual(m.barLines(s,20).filter(b=>b.change).map(b=>b.index),[2,4]);
 {let t=m.setSigAt(m.emptyDoc(),[3,4],0);assert.deepEqual([t.sig,t.sigs],[[3,4],undefined],'chosen in the first bar it is the signature of the clip');t=m.setSigAt(t,[4,4],6.5);assert.deepEqual(t.sigs,[{bar:2,sig:[4,4]}],'chosen in a later bar it holds from that bar on');
  t=m.setSigAt(t,[5,4],7);assert.deepEqual(t.sigs,[{bar:2,sig:[5,4]}]);t=m.setSigAt(t,[3,4],6);assert.equal(t.sigs,undefined,'set back to what holds before it, the change is gone');t=m.setSigAt(t,[4,4],0);assert.equal(t.sig,undefined);}
 {const p=m.normalise({length:24,sigs:[{bar:1,sig:[3,4]}],notes:[{id:1,s:5,l:3,p:60}]});assert.deepEqual([m.partSpan(p,p.parts[0]).from,m.partSpan(p,p.parts[0]).to],[4,10],'the block of a part ends on the bar lines that are there');}}
// The page.
{const {page,errors,sent,load,state,doc,note,pos,click}=await mock(1280,780);const asked=async(type)=>(await sent(type)).at(-1);
 const pick=async(id,name)=>{await page.locator(`[data-id="${id}"] .dd-button`).click();await page.getByRole('option',{name,exact:true}).click();};
 await load({v:2,length:16,tempo:120,key:0,scale:'chromatic',snap:'1/16',parts:[{id:1,name:'Lead',hue:0},{id:2,name:'Bass',hue:1}],notes:[{id:1,s:0,l:1,p:72,v:.7},{id:2,s:2,l:1,p:74,v:.7},{id:3,s:0,l:4,p:48,v:.7,pt:2}]});
 await page.getByRole('button',{name:'Instruments',exact:true}).click();
 // ---- a signature from the bar of the start marker on
 const ruler=await page.locator('svg.ruler').boundingBox();await page.mouse.click(ruler.x+8*BW+3,ruler.y+12);assert.deepEqual(await asked('seek'),{type:'seek',beat:8});
 await pick('sig','3/4');let d=await doc();assert.deepEqual([d.sig,d.sigs],[undefined,[{bar:2,sig:[3,4]}]],'with the start marker in the third bar, the signature chosen holds from that bar on');
 assert.match(await page.locator('.ruler .sig-mark').textContent(),/^3\/4/,'the ruler says where it changes');assert.equal(await page.locator('pattern').count(),2);assert.equal(await page.locator('#bars1').getAttribute('width'),String(3*BW));assert.equal(await page.locator('#bars1').getAttribute('x'),String(8*BW),'and the bars are drawn as long as they are');
 assert.equal(await page.locator('[data-id="sig"] .dd-button').textContent(),'3/4');await page.mouse.click(ruler.x+2,ruler.y+12,{button:'right'});assert.equal(await page.locator('[data-id="sig"] .dd-button').textContent(),'4/4','the list shows the signature where the marker stands');
 await page.locator('.ruler .sig-mark').click({button:'right'});d=await doc();assert.equal(d.sigs,undefined,'a right-click on the mark takes the change away');assert.equal(await page.locator('pattern').count(),1);
 // ---- a part once more
 if(!await page.locator('.arrange').count())await page.locator('[data-id=arrange]').click();assert.equal(await page.locator('.ablock').count(),2);
 {const lane=await page.locator('.arrange').boundingBox();const b=await page.locator('.ablock-main[data-block="2"]').boundingBox();await page.keyboard.down('Control');await page.mouse.move(b.x+20,b.y+6);await page.mouse.down();await page.mouse.move(b.x+20+3*BW,b.y+6,{steps:4});await page.mouse.move(b.x+20+8*BW+4,b.y+6,{steps:4});await page.mouse.up();await page.keyboard.up('Control');
  d=await doc();assert.deepEqual(d.parts[1].also,[8],'Ctrl + drag: the part stands there as well');assert.deepEqual(d.notes.map(n=>n.s),[0,2,0],'and its notes stay where they are');assert.equal(await page.locator('.ablock.linked').count(),1);
  const again=await page.locator('.ablock-main[data-again="0"]').boundingBox();assert.ok(near((again.x-lane.x)/BW,8,.03)&&near(again.width/BW,4,.03),'a block with a dashed edge, as long as the part');assert.equal(await page.locator('.ghost.again').count(),1,'what it plays there is shown in the roll, dimmed');
  await page.mouse.move(again.x+20,again.y+6);await page.mouse.down();await page.mouse.move(again.x+20+2*BW,again.y+6,{steps:4});await page.mouse.move(again.x+20+4*BW+4,again.y+6,{steps:4});await page.mouse.up();d=await doc();assert.deepEqual(d.parts[1].also,[12],'the further place is moved by a drag');
  await page.locator('.ablock-main[data-again="0"]').click({button:'right'});d=await doc();assert.equal(d.parts[1].also,undefined,'and taken away by a right-click');assert.equal(await page.locator('.ablock.linked').count(),0);}
 assert.deepEqual(errors,[]);await page.close();}
// ---- 3.2.1: notes as tubes; a note added grows in, a note deleted folds away; a clip handed over arrives still.
{const {page,errors,load,doc,click}=await mock(1180,720);
 await load({v:2,length:16,tempo:120,key:0,scale:'chromatic',snap:'1/4',notes:[{id:1,s:0,l:2,p:72,v:.7},{id:2,s:4,l:2,p:74,v:.7}]});await page.waitForTimeout(50);
 assert.equal(await page.locator('.note.born').count(),0,'a clip the plugin hands over is not animated');assert.equal(await page.locator('.note .note-edge').count(),2);
 {const d=await page.locator('.note[data-id="1"] .ribbon').getAttribute('d');const xs=[...d.matchAll(/[ML]([\d.]+),/g)].map(q=>+q[1]);const b=await page.locator('svg.grid').boundingBox();
  assert.ok(Math.min(...xs)>0&&Math.max(...xs)<2*BW,'the line of a tube is pulled in at both ends, so its round ends sit on the note');}
 await click(8.5,76);assert.equal((await doc()).notes.length,3);assert.equal(await page.locator('.note.born').count(),1,'a note that is drawn grows in');assert.equal(await page.locator('.note-spark').count(),1);
 assert.ok((await page.evaluate(()=>document.getAnimations().map(a=>a.animationName))).includes('note-in'));
 await click(4.5,74,{button:'right'});assert.equal((await doc()).notes.length,2);assert.equal(await page.locator('.note-gone').count(),1,'a note that is deleted folds away');assert.ok(await page.locator('.gone-spark').count()>=4,'with a few sparks');
 assert.equal(await page.locator('.note').count(),2,'and is no longer a note');await page.waitForTimeout(900);assert.equal(await page.locator('.note-gone').count(),0,'and is gone once it has gone');assert.equal(await page.locator('.note.born').count(),0);
 await page.keyboard.press('Control+z');assert.equal(await page.locator('.note.born').count(),1,'a note brought back by undo grows in again');
 assert.deepEqual(errors,[]);await page.close();}
await browser.close();console.log('PASS: Auto Compose: model (Bezier and shaped segments, LFO shapes, run and depth points, quantize, strum, chop, detune, arpeggio, join, split, simplify, bake, brush stroke, stamp chords, recognising chords, suggestions, completion, voice leading, writing only what changed, reading chords from notes, parts, elevenths to altered chords, the chords a few notes can be, what comes next by distance, phrases by rule, voicings); page fits 760x480 to 1600x1000 with the chord panel open and closed; pencil, ends, start trim, points, Ctrl and Alt gestures, curve handles, stretch of a bent note, LFO rail, depth, cycles, shape, depth points and run, bake and simplify, side tools and their choices as one undo step, brush, bend buttons and Bend tool, stamp and wheel, cut, erase, keyboard, velocity, pressure, slide and pan lanes, output for any instrument with an automatic bend range, the MIDI panel, notes dragged out of the window, messages to the plugin; chord panel: every chord that fits in a box, what comes next, a phrase, voicing, a chord pressed is only heard, a chord carried into the roll and onto the chord line, chords of the roll replaced and removed; 3.0.0: right-click deletes and right-drag erases, parts (new, dimmed, press to edit, name, mute, solo, repeat, routing, colour, MIDI of a part, copy, removal), selected notes as MIDI, the rack (mute, level, add from cards of instruments only, loading, open, levels, copies, transposition, keys, range, replace, missing, remove, volume), the chord wheel (root, kind, keyboard, next by distance, in key, length), chords from notes (dots and the selection, the missing note), a chord carried into the roll, onto the ruler and the chord line, the panel moved, folded, docked and floating; 3.1.0: drawn LFO, time signatures, parts as blocks (span, move, repeat, cut, join), chords that keep their inversion and voicing, scales and chords of the user, a controller lane, swing, small differences, the settings and their keys; on the page pause, stop, the start marker, a bend heard while pulled, the signature, the controller lane, the wave editor, the parts lane, a chord heard first, the scale and chord editors, MPE, output and memory of a layer, keys that change hands, the page at 125 %; 3.2.0: notes played on as one (legato), the speed of an LFO over time, a note carried on to another pitch, the chords the roll holds; on the page the Listen tool, the ties, the arrow after a note, the length of a chord set together, the depth of a vibrato at each end and its speed strip, pitch points selected together, the stretch that repeats, a new clip; a part in further places, several controllers at once, a signature that changes at a bar line; 3.2.1: notes as tubes, a note growing in when added and folding away when deleted, instruments grouped by maker one box to a row.');
})().catch(e=>{console.error(e);if(e&&e.actual!==undefined)console.error('actual: '+JSON.stringify(e.actual)+'\nexpected: '+JSON.stringify(e.expected));process.exit(1);});
