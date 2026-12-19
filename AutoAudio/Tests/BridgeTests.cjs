// Native bridge contract (bridge 7) against a mocked JUCE backend: outbound commands
// (ready / auto / undo / bypass / param / set / release / lock / module / slot / mode / reset /
// reference / clearReference) and rendering of native state objects for both products, including
// the live meter fields (peaks, per-stage reduction) and the Advanced / Expert workspace. Before the
// first native state arrives the page claims nothing.
const path=require('node:path');const assert=require('node:assert/strict');
const {chromium}=require(require.resolve('playwright',{paths:[path.resolve(__dirname,'../UI'),__dirname]}));
const launchArgs=['--no-sandbox','--disable-dev-shm-usage','--disable-gpu',...(process.platform==='linux'?['--single-process']:[])];
const control=(id,name,lo,hi,def,unit='',extra={})=>({id,name,lo,hi,value:def,default:def,unit,toggle:false,...extra});
const mixerControls=[control('intensity','Intensity',0,2,1,'x'),control('input','Input trim',-12,12,0,'dB'),control('output','Output trim',-12,12,0,'dB'),control('width','Width',-1,1,0),control('air','Air',-1,1,0),control('dcFilter','DC filter',0,1,0,'',{toggle:true}),control('focus','Focus',-1,1,0),control('punch','Punch',-1,1,0),control('warmth','Warmth',-1,1,0),control('reverb','Room',-1,1,0),control('delay','Delay',-1,1,0),control('role','Track role',0,10,0,'',{choices:['Auto','Vocal','Drums','Bass','Guitar','Keys','Strings','Percussion','Texture','Effects','Full mix']}),control('deEss','De-ess',-1,1,0)];
const masterControls=[control('intensity','Intensity',0,2,1,'x'),control('input','Input trim',-12,12,0,'dB'),control('output','Output trim',-12,0,0,'dB'),control('width','Width',-1,1,0),control('air','Air',-1,1,0),control('dcFilter','DC filter',0,1,0,'',{toggle:true}),control('style','Style',0,7,0,'',{choices:['Auto','Transparent','Balanced','Warm','Punchy','Wide','Dynamic','Loud']}),control('profile','Delivery profile',0,10,0,'',{choices:['Auto','Streaming','Video','Apple Music','Club','Radio','Dynamic acoustic','Classical','Film / broadcast','Short-form','Custom']}),control('targetLufs','Custom loudness',-30,-5,-14,'LUFS'),control('ceiling','Custom ceiling',-3,0,-1,'dBTP'),control('loud','Loud',-6,6,0,'dB'),control('low','Low',-6,6,0,'dB'),control('mid','Mid',-6,6,0,'dB'),control('midHz','Mid frequency',100,8000,800,'Hz'),control('high','High',-8,8,0,'dB'),control('presence','Presence',-1,1,0),control('body','Body',-1,1,0),control('calm','Calm',0,1,0),control('dynamics','Dynamics',-1,1,0),control('lowComp','Low band',0,2,1,'x'),control('midComp','Mid band',0,2,1,'x'),control('highComp','High band',0,2,1,'x'),control('thick','Thick',0,1,0),control('monoBass','Mono bass',0,2,0,'',{choices:['Auto','On','Off']}),control('truePeak','True-peak limiting',0,1,1,'',{toggle:true}),control('unity','Loudness-matched compare',0,1,0,'',{toggle:true}),control('softClip','Soft clip',0,1,0,'',{toggle:true}),control('limiter','Limiter',0,1,1,'',{toggle:true})];
const fields=[{id:'gainDb',group:'gain',label:'Gain',unit:'dB',lo:-24,hi:24,flag:false,auto:-1.4,value:-1.4,held:false},{id:'eqOn',group:'eq',label:'EQ on',unit:'',lo:0,hi:1,flag:true,auto:1,value:1,held:false},{id:'hpf',group:'eq',label:'High-pass',unit:'Hz',lo:20,hi:250,flag:false,auto:72,value:72,held:false},{id:'ratio',group:'compressor',label:'Ratio',unit:':1',lo:1,hi:6,flag:false,auto:1.6,value:1.6,held:false},{id:'threshold',group:'compressor',label:'Threshold',unit:'dB',lo:-48,hi:0,flag:false,auto:-16,value:-16,held:false}];
const groups=['repair','hum','gain','eq','dynamicEq','expander','rider','transient','compressor','multiband','glue','saturation','deesser','space','delay','stereo','output','limiter'].map(id=>({id,active:id==='gain'||id==='eq'||id==='compressor',locked:false,off:false}));
(async()=>{const browser=await chromium.launch({headless:true,executablePath:process.env.AUTO_CHROMIUM||undefined,args:launchArgs});const page=await browser.newPage({viewport:{width:1280,height:800}});await page.addInitScript(()=>{window.sent=[];window.__JUCE__={backend:{addEventListener:(name,fn)=>{window.nativeState=fn;return 1},removeEventListener:()=>{},emitEvent:(name,value)=>window.sent.push(value)}}});await page.goto('file://'+path.resolve(__dirname,'../UI/dist/index.html'));await page.waitForFunction(()=>window.nativeState);
const pickCard=async(scope,id)=>{const card=scope.locator('.fx-card[data-id='+id+']');const prev=scope.getByRole('button',{name:'Previous cards'}),next=scope.getByRole('button',{name:'Next cards'});for(let i=0;i<20&&!(await card.count());i++){if(await prev.count()&&!(await prev.isDisabled()))await prev.click();else break;}for(let i=0;i<20&&!(await card.count());i++){await next.click();}await card.click();};
const pick=async(dropdown,label)=>{await dropdown.locator('.dd-button').click();const list=page.locator('ul.dd-list[role=listbox]');await list.waitFor();await list.getByRole('option',{name:label,exact:true}).click();await list.waitFor({state:'detached'});};
assert.equal(await page.locator('.preview-banner').count(),0);
assert.deepEqual(await page.evaluate(()=>sent[0]),{type:'ready',bridge:7});
assert.equal(await page.locator('.subtitle').count(),0,'nothing is claimed before the first native state');
assert.equal(await page.locator('.knob, .segmented').count(),0,'no controls before the first native state');
assert.equal(await page.locator('.findings, .session').count(),0);
await page.evaluate(()=>nativeState({partial:true,peaks:[-3,-3,-3,-3],compressorDb:3}));
assert.equal(await page.locator('.knob, .segmented').count(),0,'a live state before the first full state is ignored');
assert.ok((await page.locator('.meters').textContent()).includes('—'),'placeholders until something is measured');
const meter={lufs:-21,shortTerm:-20,peak:-5,livePeak:-6,truePeak:-4.9,crest:12,correlation:.95,lowCorrelation:.8,sideRatio:.05,levelSpread:9,lra:7.2,activeSeconds:20,spectrum:Array(24).fill(-32),valid:true};
const base={mode:'mixer',bridge:7,product:'3.2.2',mixKind:'instrument',suggestedKind:'',suggestedBy:'',name:'Guitar',status:'waiting',holding:false,signal:false,bypass:false,message:'Waiting for audio. Play the song to start automatically.',verification:'',character:'Waiting for audio',before:{...meter,valid:false,lufs:-100},after:{...meter,valid:false},analysis:{...meter},progress:0,reasons:[],version:0,rules:6,committed:false,verified:false,fromSession:false,confidence:0,coverage:0,canUndo:false,target:-14,ceiling:-1,limiterPeakDb:0,limiterNowDb:0,compressorDb:0,expanderDb:0,riderDb:0,glueDb:0,deesserDb:0,dynamicGr:[0,0,0,0],bandGr:[0,0,0],peaks:[-100,-100,-100,-100],latency:88,codecRisk:false,sampleRate:44100,blockSize:512,session:{tracks:1,coordinator:false},standby:false,followed:false,controls:mixerControls,fields,groups,context:{role:'Auto',style:'Auto',profile:'Auto',reference:{valid:false,name:'',lufs:-100,spectrum:Array(24).fill(-100)}},uiMode:'simple',listenMode:'quick',heardSeconds:0,slot:0,log:[],history:[],targetSpectrum:[],order:groups.map(g=>g.id),cpu:1,dropped:0,matchDb:0,referenceBusy:false};
const last=()=>page.evaluate(()=>sent.at(-1));
// A new instance: the landing page asks what is on the track; the choice is sent as a command.
await page.evaluate(s=>nativeState({...s,mixKind:'',suggestedKind:'vocal',suggestedBy:'name'}),base);
assert.equal(await page.locator('.chooser .kind').count(),2);assert.equal(await page.getByRole('tablist',{name:'Mixing'}).count(),0,'no tabs on the landing page');
assert.equal(await page.locator('main .knob, .stage').count(),0,'the landing page shows the choice alone');
await page.locator('.chooser-scope').getByRole('tab',{name:'The whole song'}).click();assert.deepEqual(await last(),{type:'scope',value:'song'},'the whole song is chosen on the landing page');
await page.locator('.chooser .kind[data-kind=vocal]').click();assert.deepEqual(await last(),{type:'kind',value:'vocal'});
await page.keyboard.press('i');assert.deepEqual(await last(),{type:'kind',value:'instrument'},'I chooses instrument mixing');
await page.evaluate(s=>nativeState({...s,mixKind:'vocal'}),base);
assert.equal(await page.locator('.chooser').count(),0);assert.deepEqual(await page.locator('main .knob b').allTextContents(),['Intensity','Presence','Body','Air','De-ess','Room'],'the plugin answers and the page shows the vocal deck');
await page.getByRole('tab',{name:'Instrument mixing'}).click();assert.deepEqual(await last(),{type:'kind',value:'instrument'},'a tab asks the plugin to switch');
await page.getByRole('tab',{name:'Vocal mixing'}).click();assert.deepEqual(await last(),{type:'kind',value:'vocal'},'the tab that is shown can be pressed to make it the choice (the plugin ignores what is already chosen)');
// What the instance stands on (bridge 7): asked of the plugin, shown as the plugin reports it.
await page.getByRole('tablist',{name:'This instance stands on'}).getByRole('tab',{name:'A group'}).click();assert.deepEqual(await last(),{type:'scope',value:'group'});assert.equal(await page.locator('.scope-name').count(),0,'the page waits for the plugin');
await page.evaluate(s=>nativeState({...s,mixKind:'vocal',mixScope:'group'}),base);assert.deepEqual(await page.getByRole('tablist',{name:'Mixing'}).getByRole('tab').allTextContents(),['Vocal group','Instrument group']);assert.deepEqual(await page.locator('main .knob b').allTextContents(),['Intensity','Presence','Body','Air','De-ess','Room'],'a group of voices keeps the vocal deck');
await page.evaluate(s=>nativeState({...s,mixKind:'vocal',mixScope:'song'}),base);assert.equal(await page.locator('.scope-name').textContent(),'Whole-song mixing');assert.equal(await page.getByRole('tablist',{name:'Mixing'}).count(),0);assert.ok(!(await page.locator('main .knob b').allTextContents()).includes('De-ess'),'the whole song has the deck of an instrument: no de-esser');
await page.getByRole('tablist',{name:'This instance stands on'}).getByRole('tab',{name:'One track'}).click();assert.deepEqual(await last(),{type:'scope',value:'track'});
await page.evaluate(s=>{window.base=s;nativeState(s)},base);
assert.match(await page.locator('.auto-card').textContent(),/Play the song/);
assert.match(await page.locator('.subtitle').textContent(),/^Guitar$/);
assert.equal(await page.locator('main .knob svg[role=slider]').count(),6);
await page.getByRole('button',{name:'Auto mix',exact:true}).click();assert.deepEqual(await last(),{type:'auto'});
await page.evaluate(()=>nativeState({...base,status:'listening',signal:true,progress:.4,peaks:[-12,-13,-100,-100]}));
assert.match(await page.locator('.auto-card').textContent(),/40%/);
assert.equal(await page.locator('.auto-card [role=progressbar]').getAttribute('aria-valuenow'),'40');
await page.getByRole('button',{name:'Cancel',exact:true}).click();assert.deepEqual(await last(),{type:'auto'});
// Knob -> param command with the real value; the state echoes it back.
const punch=page.locator('main .knob[data-id=punch] svg[role=slider]');await punch.focus();await page.keyboard.press('ArrowUp');
let sent=await last();assert.equal(sent.type,'param');assert.equal(sent.id,'punch');assert.ok(sent.value>0&&sent.value<=1,'param carries the control value');
await page.evaluate(v=>nativeState({...base,controls:base.controls.map(c=>c.id==='punch'?{...c,value:v}:c)}),sent.value);
assert.equal(Number(await punch.getAttribute('aria-valuenow')),Number(sent.value.toFixed(3)),'native value is shown');
await punch.dblclick();await page.locator('main .knob[data-id=punch] input.knob-entry').fill('-0.25');await page.keyboard.press('Enter');
assert.deepEqual(await last(),{type:'param',id:'punch',value:-0.25},'numeric entry sends the typed value');
// Mode, snapshots, the workspace and its commands. The plugin echoes the chosen mode in every state;
// the mock does the same here.
await page.getByRole('tab',{name:'Advanced'}).click();assert.deepEqual(await last(),{type:'mode',value:'advanced'});
await page.evaluate(()=>nativeState({...base,uiMode:'advanced'}));
await page.getByRole('button',{name:'Snapshot C'}).click();assert.deepEqual(await last(),{type:'slot',value:2});
await page.getByRole('button',{name:/Advanced controls/}).click();
const dialog=page.getByRole('dialog');await dialog.waitFor();
await pickCard(dialog,'source');
await pick(dialog.locator('.dropdown[data-id=role]'),'Drums');sent=await last();assert.deepEqual(sent,{type:'param',id:'role',value:2});
await dialog.getByRole('button',{name:/Reference recording/}).click();assert.deepEqual(await last(),{type:'reference'});
await page.evaluate(()=>nativeState({...base,uiMode:'advanced',referenceBusy:true}));assert.match(await dialog.textContent(),/Measuring reference/);
await page.evaluate(()=>nativeState({...base,uiMode:'advanced',context:{...base.context,reference:{valid:true,name:'Song B',lufs:-11.2,spectrum:Array(24).fill(-30)}}}));
assert.match(await dialog.locator('div.reference').textContent(),/Song B · -11\.2 LUFS/);
await dialog.getByRole('button',{name:'Clear reference'}).click();assert.deepEqual(await last(),{type:'clearReference'});
await dialog.getByRole('tab',{name:'Modules'}).click();
assert.equal(await dialog.locator('.cards').getAttribute('data-count'),'3','one card per group that has fields in this mock');
await pickCard(dialog,'compressor');
await dialog.getByRole('switch',{name:'Compressor module',exact:true}).click();assert.deepEqual(await last(),{type:'module',group:'compressor',value:false});
await page.evaluate(()=>nativeState({...base,uiMode:'advanced',groups:base.groups.map(g=>g.id==='compressor'?{...g,off:true}:g)}));
assert.equal(await dialog.locator('.module-chip.off').count(),1,'bypass shown from native state');
await page.evaluate(()=>nativeState({...base,uiMode:'advanced'}));
await pickCard(dialog,'eq');
await dialog.getByRole('button',{name:'Lock Equaliser'}).click();assert.deepEqual(await last(),{type:'lock',group:'eq',value:true});
assert.equal(await dialog.locator('.eq-graph.interactive').count(),1,'equaliser graph from native fields');
const hp=dialog.getByRole('group',{name:'Equaliser graph'}).getByRole('slider',{name:'High-pass',exact:true});await hp.focus();await page.keyboard.press('ArrowRight');sent=await last();assert.equal(sent.type,'set');assert.equal(sent.field,'hpf');assert.ok(sent.value>72,'a graph node sends set for its field');
await pickCard(dialog,'compressor');
const ratio=dialog.locator('.workspace .knob[data-id=field-ratio] svg[role=slider]');await ratio.focus();await page.keyboard.press('ArrowUp');sent=await last();assert.equal(sent.type,'set');assert.equal(sent.field,'ratio');assert.ok(sent.value>1.6&&sent.value<2,'set carries the field value');
await page.evaluate(v=>nativeState({...base,uiMode:'advanced',compressorDb:2.4,peaks:[-12,-13,-14,-15],fields:base.fields.map(f=>f.id==='ratio'?{...f,value:v,held:true}:f),groups:base.groups.map(g=>g.id==='compressor'?{...g,locked:true}:g)}),sent.value);
assert.equal(await dialog.locator('.workspace .knob.held').count(),1);assert.equal(await dialog.locator('.module-chip.locked').count(),1);
assert.match(await dialog.locator('.ctl-head .gr-meter').textContent(),/2\.4/,'live reduction from the engine');
assert.match(await dialog.locator('.graph-foot').textContent(),/2\.4 dB now/,'reduction bar under the plot');
await dialog.getByRole('button',{name:'Release Ratio'}).click();assert.deepEqual(await last(),{type:'release',field:'ratio'});
await dialog.getByRole('button',{name:/All to automatic/}).click();assert.deepEqual(await last(),{type:'reset'});
await page.keyboard.press('Escape');assert.equal(await page.getByRole('dialog').count(),0);
// Committed state with session reasons, the session figure, live meters and the chain.
const tracks={tracks:2,coordinator:false};
await page.evaluate(t=>nativeState({...window.committed={...base,uiMode:'advanced',status:'ready',signal:true,committed:true,verified:true,fromSession:true,version:3,coverage:20,confidence:1,canUndo:true,character:'Mixed character · centred · harmonic',before:{...base.before,valid:true,lufs:-21},after:{...base.after,valid:true,lufs:-22.4,peak:-9,correlation:.94},peaks:[-10,-11,-12,-13],compressorDb:1.5,deesserDb:.7,reasons:['Set level by -1.4 dB: measured -21.0 LUFS, treated as a general element (reference -22 LUFS).','Eased masking of Vocal near 1240 Hz: up to 2.0 dB, only while this band builds.'],verification:'Verified over 8 s: crest 12.0 → 11.6 dB, correlation 0.95 → 0.94, loudness -21.0 → -22.4 LUFS.',session:t}}),tracks);
assert.equal(await page.locator('.findings, .session, .track-list').count(),0,'no list of findings or tracks');
assert.match(await page.locator('.subtitle').textContent(),/Guitar · Mixed character/);
assert.match(await page.locator('.auto-facts .fact-session').textContent(),/2 tracks/,'the session is one figure');
assert.match(await page.locator('.auto-facts').textContent(),/Analysed.*20 s.*Confidence.*100%/s);
assert.deepEqual(await page.locator('.chain .chain-chip').allTextContents(),['Gain','Equaliser','Compressor'],'one chip per module at work');
assert.deepEqual(await page.locator('.chain .chain-chip.acting').allTextContents(),['Compressor'],'the chip of a module that acts right now is lit');
assert.match(await page.locator('.chain .chain-chip',{hasText:'Gain'}).getAttribute('title'),/Set level by -1\.4 dB/,'the reason is on the chip');
assert.match(await page.locator('.meters').textContent(),/-21\.0.*LUFS.*Out -22\.4 LUFS/s);
// Live states in between carry only what moves; everything else stays as the full state left it.
const where=()=>page.evaluate(()=>['.graph-card','.meters','.auto-card','.deck','.auto-card .primary','.hdr-center'].map(s=>{const b=document.querySelector(s).getBoundingClientRect();return [b.left,b.top,b.right,b.bottom].map(Math.round).join(',');}).join(' '));
const settledAt=await where();
await page.evaluate(()=>nativeState({partial:true,signal:true,progress:1,peaks:[-10,-11,-30,-31],compressorDb:0,riderDb:.3,before:{...committed.before},after:{...committed.after}}));
assert.equal(await page.locator('main .knob svg[role=slider]').count(),6,'a live state keeps the controls of the full state');
assert.deepEqual(await page.locator('.chain .chain-chip.acting').allTextContents(),[],'live reduction arrives with the live state');
assert.ok((await page.locator('.output-meters .level-meter .fill').evaluateAll(els=>els.map(e=>parseFloat(e.style.width))))[0]<60,'meters follow the live state');
assert.equal(await where(),settledAt,'a lit or unlit chip moves nothing');
// A new pass empties the plugin's meters for a few seconds: the last measurement stays on screen,
// the title and the pill stay, and nothing moves.
await page.evaluate(()=>nativeState({...committed,status:'verifying',progress:.25,verified:false,version:4,message:'Whole-song balance applied; verifying the result.',before:{...committed.before,valid:false,lufs:-100},after:{...committed.after,valid:false,lufs:-100}}));
assert.match(await page.locator('.meters').textContent(),/-21\.0.*LUFS.*Out -22\.4 LUFS/s,'readouts keep the last measurement while a pass is checked');
assert.equal(await page.locator('main .legend .lg.off').count(),0,'the spectra stay');
assert.match(await page.locator('.auto-card').textContent(),/Track balanced.*Checking the result · 25%/s,'a background check is one line, not a new state');
assert.equal(await page.locator('.auto-card [role=progressbar]').getAttribute('aria-valuenow'),'25');
assert.equal(await page.locator('.state-pill').textContent(),'Balanced');
assert.equal(await where(),settledAt,'checking a pass moves nothing');
// Two on one channel: the second one stands by and says so.
await page.evaluate(()=>nativeState({...committed,status:'standby',standby:true,session:{tracks:1,coordinator:false}}));
assert.match(await page.locator('.auto-card').textContent(),/Already on this track.*Another Auto Mixer comes before this one.*keeps its last settings/s);
assert.equal(await page.locator('.state-pill').textContent(),'Standing by');
assert.equal(await page.locator('.auto-card .primary').isDisabled(),true,'a standing-by instance does not listen');
assert.equal(await where(),settledAt,'standing by moves nothing');
await page.evaluate(()=>nativeState({...committed,followed:true}));
assert.match(await page.locator('.auto-card').textContent(),/A second Auto Mixer follows on this track/);
await page.evaluate(()=>nativeState({...committed}));
const fills=await page.locator('.output-meters .level-meter .fill').evaluateAll(els=>els.map(e=>parseFloat(e.style.width)));
assert.ok(fills.length===2&&fills[0]>70&&fills[1]>70,'output meters follow the engine peaks');
assert.equal(await page.locator('.state-pill').textContent(),'Balanced');
await page.getByRole('tab',{name:'Expert'}).click();assert.deepEqual(await last(),{type:'mode',value:'expert'});
await page.evaluate(()=>nativeState({...base,uiMode:'expert',canUndo:true}));
await page.getByRole('button',{name:/Expert view/}).click();await dialog.waitFor();
assert.deepEqual(await dialog.getByRole('tablist',{name:'Panel sections'}).getByRole('tab').allTextContents(),['Controls','Modules']);
await page.keyboard.press('Escape');
await page.getByRole('button',{name:'Undo',exact:true}).click();assert.deepEqual(await last(),{type:'undo'});
await page.getByRole('button',{name:'Bypass',exact:true}).click();assert.deepEqual(await last(),{type:'bypass',value:true});
await page.evaluate(()=>nativeState({...base,uiMode:'expert',bypass:true}));
assert.match(await page.locator('.bypass-toggle.off').textContent(),/Original/);
await page.getByRole('button',{name:'Bypass',exact:true}).click();assert.deepEqual(await last(),{type:'bypass',value:false});
// Master state: style / profile dropdowns, derived goal, ceiling, range, encoded-peak flag, limiter.
await page.getByRole('tab',{name:'Advanced'}).click();
await page.evaluate(c=>nativeState({...base,uiMode:'advanced',mode:'master',controls:c,name:'Stereo mix',status:'verifying',progress:.5,committed:true,version:1,target:-11.8,ceiling:-1,limiterPeakDb:2.3,limiterNowDb:1.1,compressorDb:.8,bandGr:[1.2,.3,.1],codecRisk:true,character:'Dense full mix · wide · harmonic',before:{...base.before,valid:true,lufs:-16.9,truePeak:-.6,crest:10.4},after:{...base.after,valid:true,lufs:-12.1,truePeak:-1.05,crest:9.3,lra:5.4},reasons:['Loudness goal -11.8 LUFS from a 10 dB crest factor, 7 dB level spread, 5 LU loudness range and 0.83 spectral density.'],delegating:true}),masterControls);
assert.match(await page.locator('h1').textContent(),/Auto Master/);
assert.match(await page.locator('.meters').textContent(),/-12\.1.*Goal -11\.8 LUFS.*-1\.05.*Ceiling -1\.0 dBTP · encoded-peak risk.*Range.*5\.4.*LU/s);
assert.match(await page.locator('.auto-card').textContent(),/Master ready.*Checking the result · 50%/s);
assert.match(await page.locator('.auto-facts .fact-link').textContent(),/Tracks.*Linked/s,'the link to the tracks is one word');
assert.equal(await page.locator('.session, .chain, .findings').count(),0);
await pick(page.locator('.auto-card .dropdown[data-id=style]'),'Warm');assert.deepEqual(await last(),{type:'param',id:'style',value:3});
await pick(page.locator('.auto-card .dropdown[data-id=profile]'),'Custom');assert.deepEqual(await last(),{type:'param',id:'profile',value:10});
await page.evaluate(c=>nativeState({...base,uiMode:'advanced',mode:'master',controls:c.map(x=>x.id==='profile'?{...x,value:10}:x),context:{...base.context,profile:'Custom',profileLufs:-10,profileCeiling:-.5}}),masterControls);
assert.equal(await page.locator('main .knob[data-id=targetLufs]').count(),1,'custom targets appear on the deck');
await page.getByRole('button',{name:/Advanced controls/}).click();await dialog.waitFor();
await dialog.getByRole('tab',{name:'Modules'}).click();
assert.ok(!(await dialog.locator('.cards').getAttribute('data-ids')).includes('space'),'track-only modules hidden on the master');
for(const [w,h] of [[900,600],[1100,700],[1280,800],[1440,900],[1600,1000]]){await page.setViewportSize({width:w,height:h});await page.waitForTimeout(80);assert.equal(await page.evaluate(()=>{const m=document.querySelector('main');return document.documentElement.scrollHeight>innerHeight||document.documentElement.scrollWidth>innerWidth||m.scrollHeight>m.clientHeight+1;}),false,`no page scrolling at ${w}x${h}`);}
await page.keyboard.press('Escape');
await browser.close();console.log('PASS: native-mode rendering, ready/auto/undo/bypass/param/set/release/lock/module/slot/mode/reset/reference commands through the workspace, numeric entry, live meters (peaks, reduction, chain), live states merged into the full state, readouts and layout held through a background check, the session as one figure, standing by, master metrics and dropdowns, nothing claimed before native state, no page scrolling at the five brief sizes. Native OS WebView embedding remains a separate host test.');})().catch(e=>{console.error(e);process.exit(1)});
