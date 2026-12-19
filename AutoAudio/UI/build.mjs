// Builds the two pages the plugins embed: dist/index.html (Auto Mixer and Auto Master) and
// dist/compose.html (Auto Compose). Each is one self-contained file: its stylesheet and its script
// are inlined, nothing is loaded at run time. Opened in a browser, each is an interactive preview.
import {build} from 'esbuild';
import {readFileSync,writeFileSync,mkdirSync} from 'node:fs';
mkdirSync('dist',{recursive:true});
// The processing-value table is generated from the C++ source of truth (Source/Core/Fields.h), so the
// design preview and the browser suites exercise exactly the fields the plugin exposes.
const header=readFileSync('../Source/Core/Fields.h','utf8');
const constants={'limits::minGainDb':-24,'limits::maxManualSaturationDb':6,'limits::maxManualSpace':.5,'limits::maxManualDelayMix':.4,'limits::masterCeilingDbTP':-1};
const num=(t)=>{t=t.trim();if(constants[t]!==undefined)return constants[t];return Number(t.replace(/f$/,''));};
const fields=[];
for(const m of header.matchAll(/AA_FIELD\((\w+), "([^"]*)", "([^"]*)", "([^"]*)", ([^,]+), ([^,]+), \w+\)/g))fields.push({id:m[1],group:m[2],label:m[3],unit:m[4],lo:num(m[5]),hi:num(m[6]),flag:false});
for(const m of header.matchAll(/AA_FLAG\((\w+), "([^"]*)", "([^"]*)", \w+\)/g))fields.push({id:m[1],group:m[2],label:m[3],unit:'',lo:0,hi:1,flag:true});
for(const m of header.matchAll(/AA_ARRAY\((\w+), "([^"]*)", "([^"]*)", "([^"]*)", ([^,]+), ([^,]+), \w+, \d+\)/g))fields.push({id:m[1],group:m[2],label:m[3],unit:m[4],lo:num(m[5]),hi:num(m[6]),flag:false});
// Keep the header's declaration order (matches the C++ table).
const order=[...header.matchAll(/AA_(?:FIELD|FLAG|ARRAY)\((\w+),/g)].map(m=>m[1]);
fields.sort((a,b)=>order.indexOf(a.id)-order.indexOf(b.id));
if(fields.length<60||fields.some(f=>!isFinite(f.lo)||!isFinite(f.hi)))throw new Error('Fields.h could not be parsed: '+JSON.stringify(fields.filter(f=>!isFinite(f.lo)||!isFinite(f.hi))));
const groups=[...new Set(fields.map(f=>f.group))];
writeFileSync('src/fields.json',JSON.stringify({fields,groups},null,0));
// One page = one script + one stylesheet (which imports the design system in src/system).
const common={bundle:true,minify:true,write:false,legalComments:'eof',logLevel:'warning'};
async function page({script,style,out,title}){
 const js=(await build({...common,entryPoints:[script],format:'iife',loader:{'.css':'empty'},define:{'process.env.NODE_ENV':'"production"'},target:['chrome100','safari15']})).outputFiles[0].text.replaceAll('</script','<\/script');
 const css=(await build({...common,entryPoints:[style],target:['chrome120']})).outputFiles[0].text.replaceAll('</style','<\/style');
 const html=`<!doctype html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>${title}</title><style>${css}</style></head><body><div id="root"></div><script>${js}</script></body></html>`;
 writeFileSync(`dist/${out}`,html);
 return `${out} ${(html.length/1024).toFixed(0)} kB (css ${(css.length/1024).toFixed(0)} kB)`;
}
// `node build.mjs index` or `node build.mjs compose` builds one page; without a name, both.
const pages=[{name:'index',script:'src/App.jsx',style:'src/style.css',out:'index.html',title:'Auto Audio · Mixer & Master'},
 {name:'compose',script:'src/compose/Compose.jsx',style:'src/compose/compose.css',out:'compose.html',title:'Auto Compose'}];
const only=process.argv[2];const built=[];
for(const p of pages)if(!only||only===p.name)built.push(await page(p));
if(!built.length)throw new Error(`No page is called "${only}" (index, compose)`);
console.log(`fields.json: ${fields.length} fields in ${groups.length} groups\n${built.join('\n')}`);
