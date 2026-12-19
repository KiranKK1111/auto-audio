// Typed description of the C++ <-> JavaScript contract (UI bridge 7) and shared formatting.
// Bridge 7: `mixScope` ('track' | 'group' | 'song') in the state; the page sends {type:'scope', value}
// when the user says what the instance stands on (one track, a group bus, the bus of the whole song).
// Bridge 6: `mixKind` ('' | 'vocal' | 'instrument') and `suggestedKind` in the state; the page sends
// {type:'kind', value} when the user chooses on the landing page or with the tabs.
// The plugin sends `state` objects about 15 times a second: the full state
// (PluginProcessor::snapshot) when something may have changed it and four times a second besides,
// and in between a small one marked `partial` that carries only what moves with the audio
// (PluginProcessor::liveSnapshot: meters, reductions, progress), merged into the last full state.
// The page sends `command` objects (PluginProcessor::command). Nothing here is simulated: every
// number comes from the analysis worker, the engine's gain-reduction counters or the plan.
/**
 * @typedef {Object} Meter          Long-term measurement (Analysis.h)
 * @property {number} lufs           integrated loudness, LUFS (-100 = none)
 * @property {number} shortTerm      3 s loudness, LUFS
 * @property {number} peak           sample peak, dBFS
 * @property {number} livePeak       recent peak, dBFS
 * @property {number} truePeak       4x oversampled peak, dBTP
 * @property {number} crest          dB
 * @property {number} correlation    -1..1
 * @property {number} levelSpread    dB
 * @property {number} lra            LU
 * @property {number} activeSeconds
 * @property {number[]} spectrum     24 bands, dB
 * @property {boolean} valid
 *
 * @typedef {Object} Control         One host parameter (also a Controls member)
 * @property {string} id
 * @property {string} name
 * @property {string} unit
 * @property {number} lo
 * @property {number} hi
 * @property {number} value
 * @property {number} default
 * @property {string[]} [choices]
 * @property {boolean} toggle
 *
 * @typedef {Object} Field           One processing value (Fields.h)
 * @property {string} id
 * @property {string} group          module, in processing order
 * @property {string} label
 * @property {string} unit
 * @property {number} lo
 * @property {number} hi
 * @property {boolean} flag
 * @property {number} auto           the plan's value
 * @property {number} value          the effective value
 * @property {boolean} held          manually held
 *
 * @typedef {Object} State
 * @property {'mixer'|'master'} mode
 * @property {'waiting'|'listening'|'verifying'|'ready'|'paused'|'standby'} status  standby: another Auto Mixer comes before this one on the same channel
 * @property {{tracks:number,coordinator:boolean}} session  tracks that play this song together, this one included (bridge 5; replaces the `tracks` list)
 * @property {boolean} standby
 * @property {boolean} followed      another instance stands by after this one
 * @property {boolean} [partial]     true on the small live state
 * @property {Meter} before
 * @property {Meter} after
 * @property {Meter} analysis
 * @property {Control[]} controls
 * @property {Field[]} fields
 * @property {{id:string,active:boolean,locked:boolean,off:boolean}[]} groups
 * @property {string[]} order
 * @property {number} compressorDb   current broadband gain reduction, dB
 * @property {number} expanderDb
 * @property {number} riderDb        current level-rider gain, dB (signed)
 * @property {number} glueDb
 * @property {number} deesserDb
 * @property {number[]} dynamicGr    current reduction of the four dynamic bands, dB
 * @property {number[]} bandGr       current reduction of the three multiband bands, dB
 * @property {number[]} peaks        input L, input R, output L, output R, dBFS (-100 = none)
 * @property {number} limiterNowDb
 * @property {number} limiterPeakDb
 */
export const BRIDGE=7,PRODUCT='3.2.2';
export const native=!!window.__JUCE__?.backend;
export const fmt=(v,unit)=>{if(v===undefined||v===null||!isFinite(v))return '—';const a=Math.abs(v);const digits=unit==='Hz'||unit==='ms'?(a>=100?0:1):a>=10?1:2;const s=v.toFixed(digits);return (v>0&&(unit==='dB'||unit==='dBTP')?'+':'')+s;};
export const fmtHz=(hz)=>!isFinite(hz)?'—':hz>=1000?(hz/1000).toFixed(hz>=10000?0:1)+' kHz':Math.round(hz)+' Hz';
export const fmtDb=(v,digits=1)=>v>-95&&isFinite(v)?v.toFixed(digits):'—';
export const clamp=(v,lo,hi)=>Math.max(lo,Math.min(hi,v));
