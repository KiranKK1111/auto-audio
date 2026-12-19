// Interface preview checks (bridge 7, product 3.2.2): Auto Mixer opens on a landing page with two
// equal choices and nothing else; after the choice two equal tabs switch between vocal and instrument
// mixing, each with its own deck, controls and modules. Then, as before: automatic by default, neutral controls, the
// header (level tabs, snapshots, undo, bypass), the tonal-balance graph with hover readout, the
// metering strip under it, the automatic card (state, action, what is at work, three facts), the
// macro deck (rotary knob: pointer, keyboard, fine step, numeric entry, release); the page holds
// still through a whole pass and no part lies over another at any size; no list of findings and
// no list of tracks on the main page; the Advanced / Expert workspace (Controls |
// Modules, secondary tab strip, graph-first module area, custom dropdowns, module switch, lock,
// release, reset); snapshots, reference recording, undo / cancel / bypass, both products; no page
// scrolling at the five sizes of the UI brief with and without the workspace, nor at the smallest
// plugin window (640 by 520) and at 720 by 560; on the master the loudness scale at every level, with
// its history; no runtime errors.
// Set AUTO_CHROMIUM to a local Chromium executable, or install Playwright browsers.
const {chromium}=require(require.resolve('playwright',{paths:[require('node:path').resolve(__dirname,'../UI'),__dirname]}));const path=require('node:path');const assert=require('node:assert/strict');
const launchArgs=['--no-sandbox','--disable-dev-shm-usage','--disable-gpu',...(process.platform==='linux'?['--single-process']:[])];
const ROLES=['Auto','Vocal','Drums','Bass','Guitar','Keys','Strings','Percussion','Texture','Effects','Full mix'];
const STYLES=['Auto','Transparent','Balanced','Warm','Punchy','Wide','Dynamic','Loud'];
const PROFILES=['Auto','Streaming','Video','Apple Music','Club','Radio','Dynamic acoustic','Classical','Film / broadcast','Short-form','Custom'];
(async()=>{const errors=[];const browser=await chromium.launch({headless:true,executablePath:process.env.AUTO_CHROMIUM||undefined,args:launchArgs});const page=await browser.newPage({viewport:{width:1280,height:800}});page.on('pageerror',e=>errors.push(String(e)));await page.goto('file://'+path.resolve(__dirname,'../UI/dist/index.html'));
const noOverflow=async()=>assert.deepEqual(await page.evaluate(()=>{const d=document.querySelector('.dialog');const m=document.querySelector('main');return [document.documentElement.scrollWidth>innerWidth,document.documentElement.scrollHeight>innerHeight,document.body.scrollHeight>innerHeight,d?d.scrollWidth>d.clientWidth+1:false,m.scrollHeight>m.clientHeight+1,m.scrollWidth>m.clientWidth+1];}),[false,false,false,false,false,false]);
// Where the parts of the main page stand. `apart` is true when no card lies over another one.
const layout=()=>page.evaluate(()=>{const r=s=>{const e=document.querySelector(s);if(!e)return null;const b=e.getBoundingClientRect();return [b.left,b.top,b.right,b.bottom].map(Math.round);};const o={hdr:r('.hdr'),graph:r('.graph-card'),meters:r('.meters'),auto:r('.auto-card'),deck:r('.deck'),primary:r('.auto-card .primary'),listen:r('.auto-card .listen-mode'),facts:r('.auto-facts'),tabs:r('.hdr-center')};const cards=[o.graph,o.meters,o.auto,o.deck].filter(Boolean);let apart=true;for(let i=0;i<cards.length;i++)for(let j=i+1;j<cards.length;j++){const a=cards[i],b=cards[j];if(a[0]<b[2]&&b[0]<a[2]&&a[1]<b[3]&&b[1]<a[3])apart=false;}return {...o,apart};});
const sizes=[[900,600],[1100,700],[1280,800],[1440,900],[1600,1000]];
const allSizes=async()=>{for(const [w,h] of sizes){await page.setViewportSize({width:w,height:h});await page.waitForTimeout(80);await noOverflow();assert.equal((await layout()).apart,true,`no card lies over another at ${w}x${h}`);}await page.setViewportSize({width:1280,height:800});};
// The plugin window can be as small as 640 by 520. There and at 720 by 560 the whole page is on one
// screen: the document does not scroll, nor does the page inside it, no card lies over another, and
// the state, the action, the facts, the deck and the level tabs are all in view.
const smallSizes=[[640,520],[720,560]];
const allSmall=async(what)=>{for(const [w,h] of smallSizes){await page.setViewportSize({width:w,height:h});await page.waitForTimeout(80);await noOverflow();assert.equal(await page.evaluate(()=>document.documentElement.scrollHeight<=innerHeight&&document.documentElement.scrollWidth<=innerWidth),true,`${what}: the document does not scroll at ${w}x${h}`);const missing=await page.evaluate(()=>['.hdr','.state-pill','.graph-card','.meters','.auto-card','.auto-card .primary','.auto-card .scope','.auto-facts','.deck','.deck .knob-row','.deck-tools'].filter(s=>{const e=document.querySelector(s);if(!e)return true;const b=e.getBoundingClientRect();return !(b.width>0&&b.height>0&&b.left>=0&&b.top>=0&&b.right<=innerWidth+.5&&b.bottom<=innerHeight+.5);}));assert.deepEqual(missing,[],`${what}: everything essential is on screen at ${w}x${h}`);assert.equal((await layout()).apart,true,`${what}: no card lies over another at ${w}x${h}`);}await page.setViewportSize({width:1280,height:800});};
// Where the loudness scale of the master stands (null for a part that is not shown).
const loud=()=>page.evaluate(()=>{const r=s=>{const e=document.querySelector(s);if(!e)return null;const b=e.getBoundingClientRect();return b.width>0&&b.height>0?{l:b.left,t:b.top,r:b.right,b:b.bottom,w:b.width,h:b.height}:null;};return {scale:r('.auto-card .loudness'),bar:r('.auto-card .loud-track'),goal:r('.auto-card .loud-goal'),hist:r('.auto-card .loud-hist'),values:r('.auto-card .loud-values'),scope:r('.auto-card .scope'),card:r('.auto-card'),facts:r('.auto-facts'),vw:innerWidth,vh:innerHeight};});
const shot=async(name)=>{if(process.env.AUTO_SCREENSHOTS){for(const [w,h] of sizes){await page.setViewportSize({width:w,height:h});await page.waitForTimeout(120);await page.screenshot({path:`${process.env.AUTO_SCREENSHOTS}/${name}-${w}x${h}.png`});}await page.setViewportSize({width:1280,height:800});}};
const pick=async(dropdown,label)=>{await dropdown.locator('.dd-button').click();const list=page.locator('ul.dd-list[role=listbox]');await list.waitFor();await list.getByRole('option',{name:label,exact:true}).click();await list.waitFor({state:'detached'});};
const pickCard=async(scope,id)=>{const card=scope.locator('.fx-card[data-id='+id+']');const prev=scope.getByRole('button',{name:'Previous cards'}),next=scope.getByRole('button',{name:'Next cards'});for(let i=0;i<20&&!(await card.count());i++){if(await prev.count()&&!(await prev.isDisabled()))await prev.click();else break;}for(let i=0;i<20&&!(await card.count());i++){await next.click();}await card.click();};
const options=async(dropdown)=>{await dropdown.locator('.dd-button').click();const list=page.locator('ul.dd-list[role=listbox]');await list.waitFor();const texts=await list.getByRole('option').allTextContents();await page.keyboard.press('Escape');await list.waitFor({state:'detached'});return texts;};
// Simple mode by default: knobs at their neutral defaults, nothing explanatory.
assert.match(await page.locator('h1').textContent(),/Auto Mixer/);
// The landing page of a new instance: one question, two equal choices, nothing else.
assert.equal(await page.locator('.chooser h2').textContent(),'What is on this track?');
assert.deepEqual(await page.locator('.chooser .kind .kind-name').allTextContents(),['A voice','An instrument']);
{const boxes=await page.locator('.chooser .kind').evaluateAll(els=>els.map(e=>{const b=e.getBoundingClientRect();return [Math.round(b.width),Math.round(b.height)];}));assert.deepEqual(boxes[0],boxes[1],'the two choices are the same size');
 const go=await page.locator('.chooser .kind-go').evaluateAll(els=>els.map(e=>{const b=e.getBoundingClientRect();return [Math.round(b.width),Math.round(b.height),getComputedStyle(e).backgroundImage];}));assert.deepEqual(go[0],go[1],'and their buttons look alike: '+JSON.stringify(go));}
assert.equal(await page.getByRole('tablist',{name:'Mixing'}).count(),0,'no tabs on the landing page');
assert.equal(await page.locator('.chooser').getByText(/Suggested|Its deck|Only here/).count(),0,'no suggestion line, no deck preview, no module list');
assert.equal(await page.locator('main .knob, .stage, .deck').count(),0,'nothing but the choice until it is made');
// What the instance stands on is asked on the same page: one track (as it starts), a group of tracks, or the whole song.
assert.deepEqual(await page.locator('.chooser-scope [role=tab]').allTextContents(),['One track','A group','The whole song']);assert.equal(await page.locator('.chooser-scope [role=tab][aria-selected=true]').textContent(),'One track');
await page.locator('.chooser-scope').getByRole('tab',{name:'A group'}).click();assert.equal(await page.locator('.chooser h2').textContent(),'What plays through this group?');assert.equal(await page.locator('.chooser .kind').count(),2,'a group is still a group of voices or of instruments');await page.locator('.chooser-scope').getByRole('tab',{name:'One track'}).click();assert.equal(await page.locator('.chooser h2').textContent(),'What is on this track?');
await noOverflow();for(const [w,h] of sizes){await page.setViewportSize({width:w,height:h});await page.waitForTimeout(60);await noOverflow();}await page.setViewportSize({width:1280,height:800});
await page.keyboard.press('i');// I and V choose, as the buttons say
// One track, a group, the whole song: three icons beside the tabs, named in their tips and in the card.
{const scope=page.getByRole('tablist',{name:'This instance stands on'});assert.equal(await scope.getByRole('tab').count(),3);assert.equal(await scope.locator('[aria-selected=true]').getAttribute('title').then(t=>/^One track/.test(t)),true);
 await scope.getByRole('tab',{name:'A group'}).click();assert.deepEqual(await page.getByRole('tablist',{name:'Mixing'}).getByRole('tab').allTextContents(),['Vocal group','Instrument group'],'on a group bus the two tabs name groups');assert.match(await page.locator('.auto-card').textContent(),/Instrument group/);
 await scope.getByRole('tab',{name:'The whole song'}).click();assert.equal(await page.locator('.scope-name').textContent(),'Whole-song mixing');assert.equal(await page.getByRole('tablist',{name:'Mixing'}).count(),0,'the whole song is neither a voice nor an instrument');assert.match(await page.locator('.auto-card').textContent(),/Whole song/);await noOverflow();
 await scope.getByRole('tab',{name:'One track'}).click();assert.equal(await page.locator('.scope-name').count(),0);}
{const tabs=page.getByRole('tablist',{name:'Mixing'}).getByRole('tab');assert.deepEqual(await tabs.allTextContents(),['Vocal mixing','Instrument mixing']);
 const boxes=await tabs.evaluateAll(els=>els.map(e=>{const b=e.getBoundingClientRect();return [Math.round(b.width),Math.round(b.height)];}));assert.deepEqual(boxes[0],boxes[1],'the two tabs have one width and one height');
 assert.equal(await page.getByRole('tab',{name:'Instrument mixing'}).getAttribute('aria-selected'),'true');}
assert.match(await page.locator('.deck-head').textContent(),/Instrument deck/);
assert.equal(await page.getByText(/how it works|bridge|samples latency|deterministic/i).count(),0);
assert.deepEqual(await page.getByRole('tablist',{name:'Control level'}).getByRole('tab').allTextContents(),['Simple','Advanced','Expert']);
const knobs=page.locator('main .knob svg[role=slider]');
assert.equal(await knobs.count(),6,'Simple mixer shows Intensity, Focus, Punch, Warmth, Width, Air');
for(const k of await knobs.all()){const now=Number(await k.getAttribute('aria-valuenow'));const label=await k.getAttribute('aria-label');assert.equal(now,label==='Intensity'?1:0,`${label} starts neutral`);}
assert.equal(await page.locator('main .knob-hint.auto').count(),6,'Every untouched knob says auto');
assert.equal(await page.locator('.open-panel').count(),0,'No workspace button in Simple');
assert.equal(await page.locator('.meters .readout').count(),6,'Metering strip: five readouts and the output meters');
assert.ok((await page.locator('.meters').textContent()).includes('—'),'Unmeasured values show a placeholder, never a number');
await noOverflow();
// The automatic pass runs by itself and reaches a verified result without touching any control.
// While it does (waiting, listening, applied and checked), every part of the page stays where it is.
const seen=new Set();const first=await layout();
for(let i=0;i<200&&!(await page.getByRole('button',{name:'Auto mix again',exact:true}).count()&&/Verified/.test(await page.locator('.auto-head small').textContent()));i++){seen.add(JSON.stringify(await layout()));await page.waitForTimeout(100);}
seen.add(JSON.stringify(await layout()));
assert.equal(seen.size,1,'Nothing on the page moves or changes size from waiting through listening to the verified result: '+[...seen].join(' | '));
assert.equal(first.apart,true);assert.equal(first.facts[1],first.meters[1],'The facts of the automatic card start level with the meter strip');assert.equal(first.auto[3],first.meters[3],'The automatic card ends level with the meter strip');assert.equal(first.graph[2],first.meters[2],'Graph and meter strip are equally wide');
await page.getByRole('button',{name:'Auto mix again',exact:true}).waitFor({timeout:20000});
assert.equal(await page.locator('.findings').count(),0,'No list of findings on the main page');
assert.equal(await page.locator('.session, .track-list').count(),0,'No list of tracks on the main page');
assert.match(await page.locator('.auto-card').textContent(),/Track balanced.*Verified against the source/s,'One line says what happened');
assert.equal(await page.locator('.state-pill').textContent(),'Balanced');
assert.deepEqual(await page.locator('.auto-facts .fact label').allTextContents(),['Analysed','Confidence','Song'],'Three facts, always three');
assert.match(await page.locator('.auto-facts .fact-session').textContent(),/4 tracks/,'The session is one figure');
assert.match(await page.locator('.auto-facts .fact-session').getAttribute('title'),/3 other tracks/,'What the figure means is a hover away');
assert.ok(await page.locator('.chain .chain-chip').count()>=5,'The mixer shows what is at work');
assert.ok(await page.locator('.chain .chain-chip.acting').count()>=1,'A chip lights while its module acts');
assert.equal(await page.locator('.chain .chain-chip em').count(),0,'Chips carry no changing figures, so they never change size');
assert.match(await page.locator('.chain .chain-chip',{hasText:'Compressor'}).getAttribute('title'),/Controlled peaks/,'The reason behind a module is on its chip');
assert.match(await page.locator('.meters').textContent(),/-20\.2.*LUFS/s,'Input loudness measured');
assert.equal(await page.locator('.output-meters .level-meter').count(),2,'L and R output meters');
assert.ok(await page.locator('.output-meters .hold').count()>=1,'Peak hold on the output meters');
assert.equal(await page.locator('main .legend .sw.out').count(),1,'Output spectrum legend once a pass is applied');
await allSizes();await allSmall('Auto Mixer, Simple');
await shot('mixer');
// Hover readout on the main graph.
const graph=page.locator('main .eq-graph svg');const gb=await graph.boundingBox();
await page.mouse.move(gb.x+gb.width*.5,gb.y+gb.height*.5);await page.locator('main .hover-readout').waitFor({timeout:2000}).catch(()=>{});// the readout is drawn with the next frame
assert.equal(await page.locator('main .hover-readout').count(),1,'Hover shows a readout');
assert.match(await page.locator('main .hover-readout').textContent(),/Hz.*in .*dB.*EQ/s,'Readout: frequency, input level, EQ gain');
await page.mouse.move(5,5);
// Rotary knob: keyboard, fine step, pointer drag, numeric entry, release, reset, wheel only when focused.
const focus=page.locator('main .knob[data-id=focus] svg[role=slider]');
const fbox=await focus.boundingBox();
await page.mouse.move(fbox.x+fbox.width/2,fbox.y+fbox.height/2);await page.mouse.wheel(0,-200);
assert.equal(Number(await focus.getAttribute('aria-valuenow')),0,'The wheel ignores an unfocused knob');
await focus.focus();await page.keyboard.press('ArrowUp');
const coarse=Number(await focus.getAttribute('aria-valuenow'));assert.ok(coarse>0,'Arrow key raises the knob');
await page.keyboard.press('Shift+ArrowUp');
assert.ok(Number(await focus.getAttribute('aria-valuenow'))-coarse<coarse*.5,'Shift makes a fine step');
assert.equal(await page.getByRole('button',{name:'Release Focus'}).count(),1,'A moved knob offers its automatic value back');
await page.getByRole('button',{name:'Release Focus'}).click();
assert.equal(Number(await focus.getAttribute('aria-valuenow')),0,'Release returns to automatic');
await page.mouse.move(fbox.x+fbox.width/2,fbox.y+fbox.height/2);await page.mouse.down();await page.mouse.move(fbox.x+fbox.width/2,fbox.y+fbox.height/2-60,{steps:6});await page.mouse.up();
assert.ok(Number(await focus.getAttribute('aria-valuenow'))>.3,'Dragging up raises the knob');
await focus.focus();await page.keyboard.press('Backspace');
assert.equal(Number(await focus.getAttribute('aria-valuenow')),0,'Backspace resets to the automatic value');
await focus.dblclick();
const entry=page.locator('main .knob[data-id=focus] input.knob-entry');assert.equal(await entry.count(),1,'Double-click opens numeric entry');
await entry.fill('0.5');await page.keyboard.press('Enter');
assert.equal(Number(await focus.getAttribute('aria-valuenow')),.5,'Typed value applied');
await focus.dblclick({modifiers:['Alt']});
assert.equal(Number(await focus.getAttribute('aria-valuenow')),0,'Alt+double-click resets');
// Advanced: the main page keeps its deck; the workspace button sits under the Auto action.
await page.getByRole('tab',{name:'Advanced'}).click();
assert.equal(await page.locator('main .knob svg[role=slider]').count(),6,'Main page keeps the macro deck');
assert.equal(await page.locator('.auto-card .open-panel').count(),1,'The workspace button sits in the automatic card');
await allSizes();await allSmall('Auto Mixer, Advanced');
// In Advanced the main graph itself is editable: nudge a band on the main page and the field is held.
const mainMid=page.locator('main').getByRole('group',{name:'Equaliser graph'}).getByRole('slider',{name:'Mid bell',exact:true});
await mainMid.focus();await page.keyboard.press('ArrowUp');
assert.ok(Number(await mainMid.getAttribute('aria-valuenow'))>0,'The main graph edits the equaliser directly');
assert.equal(await page.locator('main .eq-graph .ed-node.held').count(),1,'The nudged band is held');
await mainMid.dblclick();assert.equal(await page.locator('main .eq-graph .ed-node.held').count(),0,'Double-click returns it to automatic');
assert.equal(await page.locator('.deck-reset.ghost').count(),1,'The deck reserves its reset slot while nothing is moved');
const dialog=page.getByRole('dialog');
await page.getByRole('button',{name:/Advanced controls/}).click();await dialog.waitFor();
assert.deepEqual(await dialog.getByRole('tablist',{name:'Panel sections'}).getByRole('tab').allTextContents(),['Controls','Modules'],'Only Controls and Modules');
assert.deepEqual(await dialog.locator('.cards-strip .fx-card b').allTextContents(),['Character','Space','Level & Image','Source'],'Control group cards, centred, no arrows for five or fewer');assert.equal(await dialog.getByRole('button',{name:'Next cards'}).count(),0);
assert.equal(await dialog.locator('.workspace .knob svg[role=slider]').count(),4,'Picked group shows its knobs');
await pickCard(dialog,'source');
const role=dialog.locator('.dropdown[data-id=role]');assert.equal(await role.count(),1,'Track role dropdown in the Source group');
assert.deepEqual(await options(role),ROLES.filter(r=>r!=='Vocal'),'Dropdown lists every kind of instrument (a voice has its own tab); Escape closes only the list');
assert.equal(await page.getByRole('dialog').count(),1,'The workspace stays open after closing a list with Escape');
await pick(role,'Drums');assert.match(await role.locator('.dd-value').textContent(),/Drums/);
await role.locator('.dd-button').focus();await page.keyboard.press('ArrowDown');await page.locator('ul.dd-list[role=listbox]').waitFor();await page.keyboard.press('ArrowDown');await page.keyboard.press('Enter');
assert.match(await role.locator('.dd-value').textContent(),/Bass/,'Keyboard navigation in the dropdown');
await role.locator('.dd-button').focus();await page.keyboard.press('ArrowDown');await page.locator('ul.dd-list[role=listbox]').waitFor();await page.keyboard.press('Home');await page.keyboard.press('ArrowDown');await page.keyboard.press('Enter');
assert.match(await role.locator('.dd-value').textContent(),/Drums/,'The keyboard steps over the choice that is not offered');
await dialog.getByRole('button',{name:/Reference recording/}).click();
assert.match(await dialog.locator('div.reference').textContent(),/Reference mix/);
assert.equal(await page.locator('main .legend .sw.ref').count(),1,'Reference curve legend on the main page');
await dialog.getByRole('button',{name:'Clear reference'}).click();
assert.equal(await dialog.locator('div.reference').count(),0);
await pickCard(dialog,'character');
const punch=dialog.locator('.workspace .knob[data-id=punch] svg[role=slider]');await punch.focus();await page.keyboard.press('ArrowUp');
assert.ok(Number(await punch.getAttribute('aria-valuenow'))>0,'Workspace knobs edit the same controls');
assert.ok(Number(await page.locator('main .knob[data-id=punch] svg[role=slider]').getAttribute('aria-valuenow'))>0,'The main page reflects it');
assert.match(await dialog.locator('.fx-card[data-id=character]').textContent(),/1 moved/,'The group card shows how many controls moved');
await dialog.getByRole('button',{name:/Group to automatic/}).click();
assert.equal(Number(await punch.getAttribute('aria-valuenow')),0,'A group can return to automatic');
await allSizes();
await shot('mixer-controls');
// Modules: secondary strip of every module that exists on a track; graph-first module area.
await dialog.getByRole('tab',{name:'Modules'}).click();
assert.equal(await dialog.locator('.cards').getAttribute('data-count'),'15','Every instrument module has a card (limiter and glue are master-only, the de-esser belongs to vocal mixing)');
assert.ok(!(await dialog.locator('.cards').getAttribute('data-ids')).includes('limiter')&&!(await dialog.locator('.cards').getAttribute('data-ids')).includes('deesser'));
assert.equal(await dialog.locator('.cards-strip .fx-card').count(),5,'Five cards at a time');assert.equal(await dialog.getByRole('button',{name:'Next cards'}).count(),1,'Arrows page the strip');
await dialog.getByRole('button',{name:'Next cards'}).click();assert.equal(await dialog.locator('.fx-card[data-id=repair]').count(),0,'Next scrolls one card');await dialog.getByRole('button',{name:'Previous cards'}).click();
await pickCard(dialog,'compressor');
assert.equal(await dialog.locator('.comp-graph').count(),1,'Compressor workspace shows the transfer curve');
await dialog.getByRole('switch',{name:'Compressor module',exact:true}).click();
assert.equal(await dialog.locator('.module-chip.off').count(),1,'Module bypass from the module card');
assert.equal(await dialog.locator('.fx-card[data-id=compressor].off').count(),1,'The card shows the bypass');
await dialog.getByRole('switch',{name:'Compressor module',exact:true}).click();
assert.equal(await dialog.locator('.module-chip.off').count(),0);
const thr=dialog.getByRole('group',{name:'Compressor transfer curve'}).getByRole('slider',{name:'Threshold',exact:true});await thr.focus();await page.keyboard.press('ArrowLeft');
assert.ok(Number(await thr.getAttribute('aria-valuenow'))<-16,'Threshold handle moves on the curve');
assert.equal(await dialog.locator('.workspace .knob[data-id=field-threshold].held').count(),1,'The contextual knob follows the handle');
const ratioHandle=dialog.getByRole('group',{name:'Compressor transfer curve'}).getByRole('slider',{name:'Ratio',exact:true});await ratioHandle.focus();await page.keyboard.press('ArrowUp');
assert.ok(Number(await ratioHandle.getAttribute('aria-valuenow'))>1.6,'Ratio handle steepens the curve');
await dialog.getByRole('button',{name:'Release Threshold'}).click();await dialog.getByRole('button',{name:'Release Ratio'}).click();
assert.equal(await dialog.locator('.workspace .knob.held').count(),0,'Release returns the fields to automatic');
await pickCard(dialog,'eq');
assert.equal(await dialog.locator('.eq-graph.interactive .ed-node').count(),8,'Eight draggable bands');
const midNode=dialog.getByRole('group',{name:'Equaliser graph'}).getByRole('slider',{name:'Mid bell',exact:true});await midNode.focus();await page.keyboard.press('ArrowUp');
assert.equal(await dialog.locator('.ed-node.held').count(),1,'A nudged band is held');assert.ok(Number(await midNode.getAttribute('aria-valuenow'))>0,'Arrow up raises the band gain');
assert.equal(await dialog.locator('.workspace .knob[data-id=field-midDb].held').count(),1,'Contextual knobs show the selected band');
const nodeBox=await midNode.boundingBox();await page.mouse.move(nodeBox.x+nodeBox.width/2,nodeBox.y+nodeBox.height/2);await page.mouse.down();await page.mouse.move(nodeBox.x+nodeBox.width/2+80,nodeBox.y+nodeBox.height/2-25,{steps:8});await page.mouse.up();
assert.ok(Number(await midNode.getAttribute('aria-valuenow'))>1,'Dragging a band up raises its gain');assert.ok(Number(await dialog.locator('.workspace .knob[data-id=field-midHz] svg[role=slider]').getAttribute('aria-valuenow'))>350,'Dragging a band right raises its frequency');
await midNode.dblclick();assert.equal(await dialog.locator('.ed-node.held').count(),0,'Double-click returns the band to automatic');
const lpNode=dialog.getByRole('group',{name:'Equaliser graph'}).getByRole('slider',{name:'Low-pass',exact:true});assert.equal(await dialog.locator('.eq-graph .ed-node.lp.active').count(),0,'The low-pass is off at 20 kHz');await lpNode.click();assert.ok(Number(await lpNode.getAttribute('aria-valuenow'))<19000,'Clicking an off filter activates it');await lpNode.dblclick();
const airNode=dialog.getByRole('group',{name:'Equaliser graph'}).getByRole('slider',{name:'Air',exact:true});await airNode.focus();await page.keyboard.press('ArrowRight');assert.ok(Number(await dialog.locator('.workspace .knob[data-id=field-airHz] svg[role=slider]').getAttribute('aria-valuenow'))>12000,'Shelf bands move in frequency too');await airNode.dblclick();
const gainKnob=dialog.locator('.workspace .knob[data-id=field-midDb] svg[role=slider]');await gainKnob.focus();await page.keyboard.press('ArrowUp');assert.equal(await dialog.locator('.workspace .knob[data-id=field-midDb].held').count(),1);await page.keyboard.press('ArrowDown');assert.equal(await dialog.locator('.workspace .knob[data-id=field-midDb].held').count(),0,'A value brought back to its automatic value is released by itself');
await pickCard(dialog,'dynamicEq');assert.equal(await dialog.locator('.dyn-graph .ed-node').count(),4,'Dynamic EQ shows four bands');assert.equal(await dialog.locator('.knob-matrix .km-cell .knob').count(),16,'Dynamic EQ values as a band × parameter matrix');
const band=dialog.getByRole('group',{name:'Dynamic EQ graph'}).getByRole('slider',{name:'Band 2',exact:true});await band.focus();await page.keyboard.press('ArrowDown');assert.ok(Number(await band.getAttribute('aria-valuenow'))>0,'Arrow down deepens a dynamic band');
assert.equal(await dialog.locator('.workspace .knob[data-id=field-dyn2Depth].held').count(),1,'Band 2 knobs are contextual');
await pickCard(dialog,'multiband');const lowX=dialog.getByRole('group',{name:'Multiband graph'}).getByRole('slider',{name:'Low crossover',exact:true});const before=Number(await lowX.getAttribute('aria-valuenow'));await lowX.focus();await page.keyboard.press('ArrowRight');assert.ok(Number(await lowX.getAttribute('aria-valuenow'))>before,'Arrow right moves the crossover up');
await lowX.focus();await page.keyboard.press('End');
for(let i=0;i<40;i++)await page.keyboard.press('ArrowRight');
const hiX=dialog.getByRole('group',{name:'Multiband graph'}).getByRole('slider',{name:'High crossover',exact:true});
assert.ok(Number(await lowX.getAttribute('aria-valuenow'))*2<=Number(await hiX.getAttribute('aria-valuenow'))+1,'Crossovers keep their order and an octave apart');
await dialog.locator('.bands-graph .band-area').nth(1).click();
assert.equal(await dialog.locator('.workspace .knob[data-id=field-midComp]').count(),1,'Clicking a band shows its amount');
await pickCard(dialog,'eq');
await dialog.getByRole('button',{name:'Lock Equaliser'}).click();
assert.equal(await dialog.locator('.module-chip.locked').count(),1,'Module lock from the module card');
assert.equal(await dialog.locator('.fx-card[data-id=eq].locked').count(),1);
await dialog.getByRole('button',{name:'Unlock Equaliser'}).click();
await pickCard(dialog,'compressor');
const ratio=dialog.locator('.workspace .knob[data-id=field-ratio] svg[role=slider]');
await ratio.focus();await page.keyboard.press('ArrowUp');
assert.equal(await dialog.locator('.workspace .knob.held').count(),1,'A moved field is held');
assert.equal(await dialog.getByRole('button',{name:'Release Ratio'}).count(),1,'A held knob offers its automatic value');
assert.match(await dialog.locator('.module-chip').textContent(),/manual/,'A manual field marks its module manual, not locked');
assert.ok(await dialog.locator('.controller .knob-hint.auto').count()>=3,'Untouched module values show their auto pill');
await dialog.getByRole('button',{name:/Module to automatic/}).click();
assert.equal(await dialog.locator('.workspace .knob.held').count(),0,'Module reset returns every field to automatic');
await pickCard(dialog,'repair');
assert.equal(await dialog.locator('.workspace .flag-wrap').count(),1,'The repair module shows its de-click switch');
await pickCard(dialog,'stereo');assert.equal(await dialog.locator('.stereo-panel').count(),1,'Stereo tools');
await pickCard(dialog,'output');assert.equal(await dialog.locator('.level-panel .lp-row').count(),4,'Output module shows in and out levels');
await allSizes();
await shot('mixer-modules');
await dialog.getByRole('button',{name:/All to automatic/}).click();
for(const k of await page.locator('main .knob svg[role=slider]').all()){const now=Number(await k.getAttribute('aria-valuenow'));const label=await k.getAttribute('aria-label');assert.equal(now,label==='Intensity'?1:0,`${label} neutral after reset`);}
await page.keyboard.press('Escape');
assert.equal(await page.getByRole('dialog').count(),0,'Escape closes the workspace');
// Snapshots on the main page.
await page.getByRole('button',{name:'Snapshot B'}).click();
assert.equal(await page.getByRole('button',{name:'Snapshot B'}).getAttribute('aria-pressed'),'true');
// Expert: the same workspace; every flag field appears in the module areas.
await page.getByRole('tab',{name:'Expert'}).click();
assert.equal(await page.locator('main .knob svg[role=slider]').count(),6,'Main page unchanged in Expert');
await page.getByRole('button',{name:/Expert view/}).click();
await dialog.waitFor();
assert.deepEqual(await dialog.getByRole('tablist',{name:'Panel sections'}).getByRole('tab').allTextContents(),['Controls','Modules'],'No analysis or log tabs in Expert');
await dialog.getByRole('tab',{name:'Modules'}).click();
await pickCard(dialog,'stereo');
assert.ok(await dialog.locator('.workspace .flag-wrap').count()>=2,'Expert shows every switch of the stereo module');
await allSizes();
await page.getByRole('button',{name:'Close'}).click();
// Undo restores and pauses; Auto runs again; pressing again during listening cancels.
await page.getByRole('tab',{name:'Simple'}).click();
await page.getByRole('button',{name:'Undo',exact:true}).click();
assert.match(await page.locator('.auto-card').textContent(),/Paused.*Previous settings restored/s);
assert.equal(await page.getByRole('button',{name:'Undo',exact:true}).isDisabled(),true);
await page.getByRole('button',{name:'Auto mix',exact:true}).click();
await page.getByRole('button',{name:'Cancel',exact:true}).click();
assert.match(await page.locator('.auto-card').textContent(),/Analysis cancelled/);
await page.getByRole('button',{name:'Auto mix',exact:true}).click();
await page.getByRole('button',{name:'Auto mix again',exact:true}).waitFor({timeout:20000});
// Bypass is a toggle, not a setting.
await page.getByRole('button',{name:'Bypass',exact:true}).click();
assert.match(await page.locator('.bypass-toggle.off').textContent(),/Original/);
await page.getByRole('button',{name:'Bypass',exact:true}).click();
assert.match(await page.locator('.bypass-toggle.on').textContent(),/Processing/);
// The other tab: vocal mixing has its own deck, its own controls and its own modules.
await page.getByRole('tab',{name:'Vocal mixing'}).click();
assert.deepEqual(await page.locator('main .knob b').allTextContents(),['Intensity','Presence','Body','Air','De-ess','Room'],'The vocal deck');
assert.match(await page.locator('.deck-head').textContent(),/Vocal deck/);
await page.getByRole('button',{name:'Auto mix again',exact:true}).waitFor({timeout:20000});
assert.match(await page.locator('.subtitle').textContent(),/Lead vocal · Voice/);
assert.ok((await page.locator('.chain .chain-chip').allTextContents()).includes('De-esser'),'A voice gets its de-esser');
await page.getByRole('tab',{name:'Advanced'}).click();await page.getByRole('button',{name:/Advanced controls/}).click();await dialog.waitFor();
assert.deepEqual(await dialog.locator('.cards-strip .fx-card b').allTextContents(),['Voice','Space','Level & Image','Reference'],'Vocal control groups');
assert.equal(await dialog.locator('.workspace .knob[data-id=deEss]').count(),1,'De-ess is a control of the voice');assert.equal(await dialog.locator('.dropdown[data-id=role]').count(),0,'A voice has no kind of instrument to choose');
await dialog.getByRole('tab',{name:'Modules'}).click();
{const ids=await dialog.locator('.cards').getAttribute('data-ids');assert.ok(ids.includes('deesser')&&!ids.includes('transient')&&!ids.includes('limiter'),'Vocal modules: the de-esser, no transient shaper');}
await allSizes();await shot('mixer-vocal');
await page.keyboard.press('Escape');await page.getByRole('tab',{name:'Simple'}).click();
// Auto Master: tone and dynamics deck, style / delivery dropdowns, custom targets, master modules.
await page.getByRole('button',{name:'Auto Master',exact:true}).click();assert.match(await page.locator('h1').textContent(),/Auto Master/);
assert.deepEqual(await page.locator('main .knob b').allTextContents(),['Intensity','Loud','Low','Mid','High','Dynamics','Width']);
await page.getByRole('button',{name:'Auto master again',exact:true}).waitFor({timeout:20000});
assert.match(await page.locator('.meters').textContent(),/Goal -12\.6 LUFS/);
assert.match(await page.locator('.meters').textContent(),/Ceiling -1\.0 dBTP/);
assert.match(await page.locator('.meters').textContent(),/Range.*LU/s);
assert.deepEqual(await page.locator('.auto-facts .fact label').allTextContents(),['Analysed','Confidence','Tracks']);
assert.equal(await page.locator('.findings, .session, .chain').count(),0);
await allSizes();await allSmall('Auto Master, Simple');
// The loudness scale is always there: whole when its card has the room, one row (label, bar with the
// goal mark, the two values) when it has not. At the default window (980 by 720) and at 900 by 600, at
// every level, it is shown, inside the window and its card, clear of the facts, and nothing scrolls.
for(const level of ['Simple','Advanced','Expert']){await page.getByRole('tab',{name:level,exact:true}).click();for(const [w,h] of [[980,720],[900,600]]){await page.setViewportSize({width:w,height:h});await page.waitForTimeout(80);const b=await loud();const at=`${level} at ${w}x${h}`;
 assert.ok(b.scale&&b.scale.w>40&&b.scale.h>=10,`the loudness scale is shown in ${at}`);assert.ok(b.bar&&b.bar.w>40&&b.bar.h>=10,`its bar is shown in ${at}`);assert.ok(b.goal&&b.goal.h>=10,`the goal mark is on it in ${at}`);
 assert.ok(b.scale.l>=0&&b.scale.t>=0&&b.scale.r<=b.vw&&b.scale.b<=b.vh,`the loudness scale is inside the window in ${at}`);
 assert.ok(b.scale.l>=b.card.l&&b.scale.r<=b.card.r&&b.scale.b<=b.facts.t+.5,`the loudness scale is inside its card and clear of the facts in ${at}`);
 assert.ok(b.scale.t>=b.scope.t-.5&&b.scale.b<=b.scope.b+.5&&b.bar.t>=b.scope.t-.5&&b.bar.b<=b.scope.b+.5,`nothing of the loudness scale is cut off by its place in the card in ${at}`);
 assert.ok(b.hist||b.values,`the scale has its history or, in one row, its two values in ${at}`);
 await noOverflow();}}
await page.setViewportSize({width:1280,height:800});await page.getByRole('tab',{name:'Advanced',exact:true}).click();await allSmall('Auto Master, Advanced');await page.getByRole('tab',{name:'Simple',exact:true}).click();
// At 1280 by 800 the scale carries its history: the short-term loudness of the last half minute as one
// path in the same well and on the same axis, directly above the bar, the goal line through both.
{const b=await loud();assert.equal(await page.locator('.auto-card .loud-hist path').count(),1,'the history is one path');
 assert.ok(b.hist&&b.hist.h>=30&&b.hist.w>100,'the history has its room at 1280x800');
 const d=await page.locator('.auto-card .loud-hist path.loud-trail').getAttribute('d');assert.ok((d.match(/[ML]/g)||[]).length>=8,'the history holds the short-term loudness measured during the pass: '+d.slice(0,60));
 assert.ok(Math.abs(b.hist.b-b.bar.t)<=1.5&&b.hist.l>=b.scale.l&&b.hist.r<=b.scale.r,'the history stands directly above the bar, in the same well');
 assert.ok(b.goal.t<=b.hist.t+1&&b.goal.b>=b.bar.b-1,'the goal is a line through the history and the bar');}
await page.getByRole('tab',{name:'Advanced'}).click();
assert.ok((await page.locator('.auto-card').textContent()).indexOf('Advanced controls')>=0,'Workspace button under the Auto master action');
const style=page.locator('.auto-card .dropdown[data-id=style]'),profile=page.locator('.auto-card .dropdown[data-id=profile]');
assert.deepEqual(await options(style),STYLES);assert.deepEqual(await options(profile),PROFILES);
await pick(profile,'Custom');
assert.equal(await page.locator('main .knob[data-id=targetLufs]').count(),1,'Custom profile reveals the loudness target');
assert.equal(await page.locator('main .knob[data-id=ceiling]').count(),1,'Custom profile reveals the ceiling');
await allSizes();await allSmall('Auto Master, Advanced with the custom profile');
await shot('master');
await page.getByRole('button',{name:/Advanced controls/}).click();
await dialog.waitFor();
assert.deepEqual(await dialog.locator('.cards-strip .fx-card b').allTextContents(),['Tone','Dynamics & Loudness','Stereo & Output','Direction'],'Master control groups');
await pickCard(dialog,'tone');assert.equal(await dialog.locator('.controller .knob[data-id=field-hpf]').count(),1,'Filters reachable from the Tone group');
await pickCard(dialog,'image');
assert.equal(await dialog.getByRole('switch',{name:'True-peak limiting',exact:true}).getAttribute('aria-checked'),'true');
assert.equal(await dialog.getByRole('switch',{name:'Limiter',exact:true}).getAttribute('aria-checked'),'true');
assert.equal(await dialog.locator('.dropdown[data-id=monoBass]').count(),1);
await pickCard(dialog,'direction');
assert.equal(await dialog.locator('.dropdown[data-id=style]').count(),1,'Direction group holds style and profile');
assert.equal(await dialog.locator('.workspace .knob[data-id=targetLufs]').count(),1,'Custom targets in the Direction group');
await allSizes();
await shot('master-controls');
await dialog.getByRole('tab',{name:'Modules'}).click();
assert.equal(await dialog.locator('.cards').getAttribute('data-count'),'16','Room and tempo delay are track-only');assert.ok(!(await dialog.locator('.cards').getAttribute('data-ids')).includes('space'));
await pickCard(dialog,'limiter');
assert.equal(await dialog.locator('.limiter-panel').count(),1,'Limiter display');
assert.match(await dialog.locator('.limiter-panel').textContent(),/True peak.*dBTP.*Ceiling.*Goal/s);
await pickCard(dialog,'glue');
assert.equal(await dialog.getByRole('group',{name:'Glue transfer curve'}).count(),1,'Glue uses the compressor workspace');
await pickCard(dialog,'multiband');
assert.equal(await dialog.locator('.bands-graph .band-gr').count(),3,'Per-band gain-reduction bars');
await allSizes();
await shot('master-modules');
await page.keyboard.press('Escape');
assert.deepEqual(errors,[]);await browser.close();console.log('PASS: automatic by default with neutral controls, header / graph with hover readout / metering strip / macro deck / automatic card with chain and three facts, a page that holds still through a pass with no card over another, rotary knob interaction (keyboard, fine step, drag, numeric entry, release, reset, wheel only when focused), Advanced / Expert workspace (Controls | Modules, card strip of five with arrows, controller box with graph left and controls right, dropdowns with keyboard, module switch / lock / release / reset), snapshots, reference, undo / cancel / bypass, both products, no page scrolling at the five brief sizes with and without the workspace, nor at 640x520 and 720x560; the loudness scale at every level at 980x720 and 900x600, with its history at 1280x800; no runtime errors.');})().catch(e=>{console.error(e);process.exit(1)});
