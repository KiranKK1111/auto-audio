// Exhaustive surface test (bridge 7, product 3.2.2; Auto Mixer once as instrument mixing and once as vocal mixing) against a mocked JUCE backend built from the
// generated field table (UI/src/fields.json, derived from Source/Core/Fields.h). For BOTH products:
// every host control (knob / dropdown / switch on the main page or in its workspace group) emits a
// `param` command with its id; every module tab can be switched off and on (`module`), locked
// (`lock`) and picked; every applicable field, whether it is a knob, a graph node, a crossover
// handle or a switch, emits `set` with its id and can be released (`release`); modules that do not
// exist in the product are not shown.
const path=require('node:path');const assert=require('node:assert/strict');
const {chromium}=require(require.resolve('playwright',{paths:[path.resolve(__dirname,'../UI'),__dirname]}));
const TABLE=require('../UI/src/fields.json');
const launchArgs=['--no-sandbox','--disable-dev-shm-usage','--disable-gpu',...(process.platform==='linux'?['--single-process']:[])];
const control=(id,name,lo,hi,def,unit='',extra={})=>({id,name,lo,hi,value:def,default:def,unit,toggle:false,...extra});
const shared=[control('intensity','Intensity',0,2,1,'x'),control('input','Input trim',-12,12,0,'dB'),control('width','Width',-1,1,0),control('air','Air',-1,1,0),control('dcFilter','DC filter',0,1,0,'',{toggle:true})];
const mixerControls=[...shared,control('output','Output trim',-12,12,0,'dB'),control('focus','Focus',-1,1,0),control('punch','Punch',-1,1,0),control('warmth','Warmth',-1,1,0),control('reverb','Room',-1,1,0),control('delay','Delay',-1,1,0),control('deEss','De-ess',-1,1,0),control('role','Track role',0,10,0,'',{choices:['Auto','Vocal','Drums','Bass','Guitar','Keys','Strings','Percussion','Texture','Effects','Full mix']})];
const masterControls=[...shared,control('output','Output trim',-12,0,0,'dB'),control('style','Style',0,7,0,'',{choices:['Auto','Transparent','Balanced','Warm','Punchy','Wide','Dynamic','Loud']}),control('profile','Delivery profile',0,10,0,'',{choices:['Auto','Streaming','Video','Apple Music','Club','Radio','Dynamic acoustic','Classical','Film / broadcast','Short-form','Custom']}),control('targetLufs','Custom loudness',-30,-5,-14,'LUFS'),control('ceiling','Custom ceiling',-3,0,-1,'dBTP'),control('loud','Loud',-6,6,0,'dB'),control('low','Low',-6,6,0,'dB'),control('mid','Mid',-6,6,0,'dB'),control('midHz','Mid frequency',100,8000,800,'Hz'),control('high','High',-8,8,0,'dB'),control('presence','Presence',-1,1,0),control('body','Body',-1,1,0),control('calm','Calm',0,1,0),control('dynamics','Dynamics',-1,1,0),control('lowComp','Low band',0,2,1,'x'),control('midComp','Mid band',0,2,1,'x'),control('highComp','High band',0,2,1,'x'),control('thick','Thick',0,1,0),control('monoBass','Mono bass',0,2,0,'',{choices:['Auto','On','Off']}),control('truePeak','True-peak limiting',0,1,1,'',{toggle:true}),control('unity','Loudness-matched compare',0,1,0,'',{toggle:true}),control('softClip','Soft clip',0,1,0,'',{toggle:true}),control('limiter','Limiter',0,1,1,'',{toggle:true})];
const NEUTRAL={scAmount:1,scDepth:6,hpf:20,lpf:20000,midHz:350,bodyHz:120,lowHz:180,presenceHz:3000,highHz:6000,airHz:12000,attack:20,release:160,width:1,highWidth:1,expandThreshold:-70,ceiling:-1,target:-14,spaceDecay:.5,ratio:1,lowBandRatio:1,glueRatio:1,lowComp:1,midComp:1,highComp:1,dyn1Hz:500,dyn2Hz:2000,dyn3Hz:6000,calmHz:3500,dyn1Q:2,dyn2Q:2,dyn3Q:2,calmQ:1.2,dyn1Threshold:-12,dyn2Threshold:-12,dyn3Threshold:-12,calmThreshold:-9,eqOn:1,compOn:1,spaceOn:1,widthOn:1,limiterOn:1,truePeak:1};
// Values an automatic pass could plausibly have decided, so editors show something to drag.
const AUTO={gainDb:-1.8,hpf:72,bodyDb:-1.4,bodyHz:285,ratio:1.6,threshold:-16,dyn1Hz:90,dyn1Depth:2.6,calmDepth:1.5,crossLow:150,crossHigh:3800,lowBandRatio:1.5,space:.08,deess:.15,delayMs:250,delayMix:.1,saturationDb:1,transientAttack:1.5,expandDb:2,rider:.2,humHz:50,declick:1,clipLevel:.9,glueRatio:1.3,width:.9,highWidth:1.1,pan:.2,outputDb:-1,peakReserve:.5};
const autoOf=(f)=>fieldsMock.find(x=>x.id===f.id).auto; // the raw table has no automatic value
const fieldsMock=TABLE.fields.map(f=>{const auto=AUTO[f.id]??NEUTRAL[f.id]??(f.flag?0:Math.max(f.lo,Math.min(f.hi,0)));return {...f,auto,value:auto,held:false};});
const GROUP_NAMES={repair:'Repair',hum:'Hum removal',gain:'Gain',eq:'Equaliser',dynamicEq:'Dynamic EQ',expander:'Expander',rider:'Level rider',transient:'Transient shaper',compressor:'Compressor',multiband:'Multiband',glue:'Glue',saturation:'Saturation',deesser:'De-esser',space:'Room',delay:'Tempo delay',stereo:'Stereo',output:'Output',limiter:'Limiter'};
const HIDDEN_GROUPS={master:['space','delay'],mixer:['limiter','glue'],vocal:['limiter','glue','transient'],instrument:['limiter','glue','deesser']};
// What each kind of mixing leaves out of its controls: a voice has no punch and no kind of instrument; an instrument has no de-esser.
const KIND_WITHOUT={vocal:['punch','role'],instrument:['deEss']};const HIDDEN_FIELDS={master:['pan','multibandOn','sidechain','scAmount','scDepth'],mixer:['softClip']};
const EQ_NODE={hpf:'High-pass',lowHz:'Low shelf',lowDb:'Low shelf',bodyDb:'Body bell',bodyHz:'Body bell',midDb:'Mid bell',midHz:'Mid bell',presenceHz:'Presence',presenceDb:'Presence',highHz:'High shelf',highDb:'High shelf',airHz:'Air',airDb:'Air',lpf:'Low-pass'};
const DYN_NODE=(id)=>{const m=id.match(/^dyn(\d)/);return m?'Band '+m[1]:id.startsWith('calm')?'Calm band':null;};
const BAND_OF={lowComp:0,midComp:1,highComp:2};
const meter={lufs:-21,shortTerm:-20,peak:-5,livePeak:-6,truePeak:-4.9,crest:12,correlation:.95,lowCorrelation:.8,sideRatio:.05,levelSpread:9,lra:7.2,activeSeconds:20,spectrum:Array(24).fill(-32),valid:true};
(async()=>{const browser=await chromium.launch({headless:true,executablePath:process.env.AUTO_CHROMIUM||undefined,args:launchArgs});const page=await browser.newPage({viewport:{width:1280,height:800}});await page.addInitScript(()=>{window.sent=[];window.__JUCE__={backend:{addEventListener:(name,fn)=>{window.nativeState=fn;return 1},removeEventListener:()=>{},emitEvent:(name,value)=>window.sent.push(value)}}});await page.goto('file://'+path.resolve(__dirname,'../UI/dist/index.html'));await page.waitForFunction(()=>window.nativeState);
const last=()=>page.evaluate(()=>sent.at(-1));const count=()=>page.evaluate(()=>sent.length);
const pickCard=async(scope,id)=>{const card=scope.locator('.fx-card[data-id='+id+']');const prev=scope.getByRole('button',{name:'Previous cards'}),next=scope.getByRole('button',{name:'Next cards'});for(let i=0;i<20&&!(await card.count());i++){if(await prev.count()&&!(await prev.isDisabled()))await prev.click();else break;}for(let i=0;i<20&&!(await card.count());i++){await next.click();}await card.click();};
const pickIndex=async(dropdown,index)=>{await dropdown.locator('.dd-button').click();const list=page.locator('ul.dd-list[role=listbox]');await list.waitFor();await list.getByRole('option').nth(index).click();await list.waitFor({state:'detached'});};
let totals={params:0,fields:0,modules:0};
for(const [product,kind] of [['mixer','instrument'],['mixer','vocal'],['master','']]){const label=kind||product;
 const all=product==='master'?masterControls:mixerControls;const controls=product==='master'?all:all.filter(c=>!KIND_WITHOUT[kind].includes(c.id));
 const groups=TABLE.groups.map(id=>({id,active:['gain','eq','compressor','dynamicEq','multiband'].includes(id),locked:false,off:false}));
 const base={mode:product,bridge:7,product:'3.2.2',mixKind:kind,suggestedKind:'',name:product==='master'?'Stereo mix':'Guitar',status:'ready',holding:false,signal:true,bypass:false,message:'',verification:'Verified over 8 s.',character:'Mixed character · centred · harmonic',before:{...meter},after:{...meter,lufs:-20},analysis:{...meter},progress:1,reasons:['Set level by -1.8 dB.'],version:1,rules:6,committed:true,verified:true,fromSession:false,confidence:1,coverage:20,canUndo:true,target:-14,ceiling:-1,limiterPeakDb:0,limiterNowDb:0,compressorDb:0,expanderDb:0,riderDb:0,glueDb:0,deesserDb:0,dynamicGr:[0,0,0,0],bandGr:[0,0,0],peaks:[-10,-11,-12,-13],latency:88,codecRisk:false,sampleRate:44100,blockSize:512,session:{tracks:1,coordinator:false},standby:false,followed:false,controls:all,fields:fieldsMock,groups,context:{role:'Auto',style:'Auto',profile:'Auto',reference:{valid:false,name:'',lufs:-100,spectrum:Array(24).fill(-100)}},uiMode:'expert',listenMode:'quick',heardSeconds:0,slot:0,log:[],history:[],targetSpectrum:[],order:TABLE.groups,cpu:1,dropped:0,matchDb:0,referenceBusy:false};
 await page.evaluate(s=>{window.base=s;nativeState(s)},base);
 await page.getByRole('tab',{name:'Expert'}).click();
 await page.evaluate(()=>nativeState({...base}));
 if(await page.getByRole('dialog').count())await page.keyboard.press('Escape');
 await page.getByRole('button',{name:/Expert view/}).click();const dialog=page.getByRole('dialog');await dialog.waitFor();
 await dialog.getByRole('tab',{name:'Controls'}).click();
 // ---- every host control emits param with its id
 for(const c of controls){
  // Prefer the workspace copy (the main page sits under the overlay while the workspace is open).
  const inWs=dialog.locator(`.workspace [data-id=${c.id}]`);
  let found=!!(await inWs.count());
  if(!found)for(const card of await dialog.locator('.cards-strip .fx-card').all()){if(await card.getAttribute('aria-selected')==='true')continue;await card.click();if(await inWs.count()){found=true;break;}}
  if(!found&&(c.id==='targetLufs'||c.id==='ceiling')){await pickIndex(dialog.locator('.workspace .dropdown[data-id=profile]'),10);await page.evaluate(()=>nativeState({...base,controls:base.controls.map(x=>x.id==='profile'?{...x,value:10}:x)}));found=!!(await inWs.count());}
  let target=found?inWs:null;
  if(!target&&!c.choices&&!c.toggle&&await page.locator(`main [data-id=${c.id}]`).count())target=page.locator(`main [data-id=${c.id}]`);
  assert.ok(target,`${product}: control ${c.id} is reachable`);
  const before=await count();
  if(c.choices){await pickIndex(target,1);}
  else if(c.toggle){await target.click();}
  else{await target.locator('svg[role=slider]').focus();await page.keyboard.press('ArrowUp');}
  const sent=await last();
  assert.ok((await count())>before&&sent.type==='param'&&sent.id===c.id,`${product}: ${c.id} emits param (got ${JSON.stringify(sent)})`);
  totals.params++;
 }
 // ---- modules
 await dialog.getByRole('tab',{name:'Modules'}).click();
 const visible=TABLE.groups.filter(g=>!HIDDEN_GROUPS[kind||product].includes(g));
 const ids=(await dialog.locator('.cards').getAttribute('data-ids')).split(' ');
 assert.deepEqual(ids,visible,`${product}: ${visible.length} module cards in processing order`);
 for(const g of HIDDEN_GROUPS[kind||product])assert.ok(!ids.includes(g),`${product}: ${g} is hidden`);
 const reveal=async(sel)=>{const el=dialog.locator(sel);if(await el.count()&&await el.isVisible())return el;const more=dialog.locator('details.ws-more');if(await more.count()&&!(await more.evaluate(d=>d.open)))await more.locator('summary').click();return dialog.locator(sel);};
 for(const g of visible){
  const name=GROUP_NAMES[g];
  await pickCard(dialog,g);
  const sw=dialog.getByRole('switch',{name:name+' module',exact:true});
  await sw.click();let m=await last();assert.deepEqual(m,{type:'module',group:g,value:false},`${product}: ${g} switches off`);
  await page.evaluate(id=>nativeState({...base,groups:base.groups.map(x=>x.id===id?{...x,off:true}:x)}),g);
  assert.equal(await dialog.locator('.module-chip.off').count(),1,`${product}: ${g} shows as bypassed`);
  await sw.click();m=await last();assert.deepEqual(m,{type:'module',group:g,value:true},`${product}: ${g} switches on`);
  await page.evaluate(()=>nativeState({...base}));
  await dialog.getByRole('button',{name:`Lock ${name}`}).click();m=await last();assert.deepEqual(m,{type:'lock',group:g,value:true},`${product}: ${g} locks`);
  totals.modules++;
  // ---- every applicable field of the module emits set
  for(const f of TABLE.fields.filter(f=>f.group===g&&!HIDDEN_FIELDS[product].includes(f.id))){
   const before=await count();
   if(f.flag){await (await reveal(`.workspace [data-id=field-${f.id}]`)).click();}
   else if(g==='eq'){await dialog.getByRole('group',{name:'Equaliser graph'}).getByRole('slider',{name:EQ_NODE[f.id],exact:true}).click();if(process.env.AUTO_DEBUG)console.log(f.id,'after node click',JSON.stringify(await page.evaluate(()=>sent.slice(-2))),'knobs',await dialog.locator(`.workspace .knob[data-id=field-${f.id}]`).count());await dialog.locator(`.workspace .knob[data-id=field-${f.id}] svg[role=slider]`).focus();if(process.env.AUTO_DEBUG)console.log(f.id,'focused',await page.evaluate(()=>document.activeElement&&document.activeElement.getAttribute('aria-label')),'value',await page.evaluate(()=>document.activeElement&&document.activeElement.getAttribute('aria-valuenow')));await page.keyboard.press(autoOf(f)>=f.hi-1e-6?'ArrowDown':'ArrowUp');if(process.env.AUTO_DEBUG)console.log(f.id,'after key',JSON.stringify(await page.evaluate(()=>sent.slice(-2))));}
   else if(g==='dynamicEq'){await dialog.getByRole('group',{name:'Dynamic EQ graph'}).getByRole('slider',{name:DYN_NODE(f.id),exact:true}).click();await dialog.locator(`.workspace .knob[data-id=field-${f.id}] svg[role=slider]`).focus();await page.keyboard.press(autoOf(f)>=f.hi-1e-6?'ArrowDown':'ArrowUp');}
   else if(f.id==='crossLow'||f.id==='crossHigh'){await dialog.getByRole('group',{name:'Multiband graph'}).getByRole('slider',{name:f.id==='crossLow'?'Low crossover':'High crossover',exact:true}).focus();await page.keyboard.press('ArrowRight');}
   else if(BAND_OF[f.id]!==undefined){await dialog.locator('.bands-graph .band-area').nth(BAND_OF[f.id]).click();await dialog.locator(`.workspace .knob[data-id=field-${f.id}] svg[role=slider]`).focus();await page.keyboard.press('ArrowUp');}
   else{const k=await reveal(`.workspace .knob[data-id=field-${f.id}]`);await k.locator('svg[role=slider]').focus();await page.keyboard.press(autoOf(f)>=f.hi-1e-6?'ArrowDown':'ArrowUp');}
   const sent=await last();
   assert.ok((await count())>before&&sent.type==='set'&&sent.field===f.id&&isFinite(sent.value)&&sent.value>=f.lo-1e-6&&sent.value<=f.hi+1e-6,`${product}: field ${f.id} emits set within range (got ${JSON.stringify(sent)}; last commands ${JSON.stringify(await page.evaluate(()=>sent.slice(-5)))}; knob ${f.flag?'(switch)':await dialog.locator(`.workspace .knob[data-id=field-${f.id}] svg[role=slider]`).getAttribute('aria-valuenow')})`);
   // the plugin echoes the held value; the knob or switch must then offer release
   await page.evaluate(({id,v})=>nativeState({...base,fields:base.fields.map(x=>x.id===id?{...x,value:v,held:true}:x)}),{id:f.id,v:sent.value});
   const releaseBtn=dialog.getByRole('button',{name:`Release ${f.label}`});
   assert.equal(await releaseBtn.count(),1,`${product}: ${f.id} offers release when held`);
   await releaseBtn.click();const r=await last();assert.deepEqual(r,{type:'release',field:f.id},`${product}: ${f.id} releases`);
   await page.evaluate(()=>nativeState({...base}));
   totals.fields++;
  }
 }
 await page.keyboard.press('Escape');
 await page.getByRole('tab',{name:'Simple'}).click();
}
await browser.close();
console.log(`PASS: ${totals.params} host controls emit param, ${totals.modules} modules switch / lock, ${totals.fields} field edits emit set and release across both products; product-specific modules hidden.`);})().catch(e=>{console.error(e);process.exit(1)});
