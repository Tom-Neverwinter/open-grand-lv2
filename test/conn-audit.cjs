/** Replay the shipped engine without a browser. Node 18+; see docs/conn-audit.md.
 * This exercises the C++ MIDI path in the embedded binary, not the page's DOM.
 * Use --strict to treat open audit findings as failures.
 */
'use strict';
const fs = require('node:fs');
const path = require('node:path');
const assert = require('node:assert/strict');
const html = fs.readFileSync(path.join(__dirname, '../demo/open-grand.html'), 'utf8');
function payload(id) {
  const tag = '<script id="' + id + '" type="text/plain">';
  assert(html.includes(tag), 'Build the web demo first');
  return Buffer.from(html.split(tag)[1].split('</script>')[0], 'base64');
}
const moduleWasm = new WebAssembly.Module(payload('wasm')), params = payload('params'), imports = {};
for (const {module: m, name} of WebAssembly.Module.imports(moduleWasm))
  (imports[m] ??= {})[name] = () => 8; // same unused WASI stubs as web/index.html
const e = new WebAssembly.Instance(moduleWasm, imports).exports;
e._initialize();
const at = e.create();
assert.equal(e.paramsSize(), params.length);
new Uint8Array(e.memory.buffer).set(params, at);
const rate = 48000;
e.start(rate);
e.control(2, 0); // dry
e.control(10, 3);
const cc = (id, value) => e.midi(0xb0, id, value);
const key = (channel, pitch, down = true) => e.midi((down ? 0x90 : 0x80) + channel - 1, pitch, down ? 96 : 0);
function rms(blocks) {
  let sum = 0;
  for (let i = 0; i < blocks; ++i) {
    e.run(128);
    for (const address of [e.leftChannel(), e.rightChannel()]) {
      for (const x of new Float32Array(e.memory.buffer, address, 128)) sum += x*x;
    }
  }
  assert(Number.isFinite(sum));
  return Math.sqrt(sum / (blocks * 256));
}
const range = (a,b) => Array.from({length:b-a+1}, (_,i)=>a+i);
const tabs = [14,15,...range(20,31),...range(70,81),85,86,87,89,90,...range(102,118)];
function setup(...enabled) {
  cc(120,0);
  cc(82,5); // Full, as specified on p. 23B
  for (const id of tabs) cc(id, enabled.includes(id) ? 127 : 0);
  rms(80);
}
function level(id, pitch) {
  setup(id);
  key(id < 29 ? 2 : 1, pitch);
  rms(60);
  return rms(120);
}
// Independent transcription, Conn 544/552 Type 1 p. 23B, pulse speaker.
// Columns start at F2 and alternate F/C. Blank cells are never test targets.
const chart = {
  90: [-9,-8,-5,-3,-1,0,0,-1,-4,-5],
  103: [2,0,1,-1,-2,-6,-8,-11,-15,-17],
  104: [-7,-8,-6,-7,-6,-8,-8,-10,-12,-12],
  105: [-11,-13,-11,-12,-11,-13,-13,-15,-17,-18],
  106: [-22,-20,-17,-16,-11,-13,-10,-12,-18,-13],
  24: [-2,-1,.5,2,3,1,0,-4],
  25: [2,-1,1,-1,-2,-5,-7,-11],
  26: [-10,-12,-10,-11,-11,-13,-14,-17],
  27: [-10,-6,-4,-2,-3,-11,-16,-22]
};
const ref = level(90,72);
assert(ref > 0);
let count = 0, worst = 0, outside = 0, findings = 0;
function report(ok, name) {
  console.log(ok ? 'PASS' : 'REVIEW', name);
  if (!ok) findings++;
}
for (const [id, row] of Object.entries(chart)) {
  row.forEach((target,i) => {
    const pitch = 41 + 12*Math.floor(i/2) + 7*(i%2);
    const error = 20*Math.log10(level(+id,pitch)/ref) - target;
    if (Math.abs(error)>3) {
      console.log('CC',id,'MIDI',pitch,'error dB',error.toFixed(2));
      outside++;
    }
    worst = Math.max(worst,Math.abs(error));
    count++;
  });
}
report(!outside, count+' relative pulse readings, '+outside+' outside ±3 dB, max error '+worst.toFixed(2)+' dB');
setup(112);
key(1,60); key(4,60); rms(80);
const before = rms(60);
assert(before > 0.001);
key(4,60,false); rms(375);
report(rms(60) > before*.9, 'Channel 1 survives a channel 4 release on the same solo pitch');
setup(112);
key(1,60); rms(80); cc(123,0); rms(375);
report(rms(60) > before*.9, 'Channel 1 survives All Notes Off on unused channel 4');
setup(22);
key(3,36); rms(750);
const tail = rms(40);
key(3,43);
const retrigger = rms(40);
report(retrigger <= tail*1.1, 'Higher pedal leaves the held low string bass decay alone (design check)');
setup(106);
cc(82,3); key(1,60); rms(80);
report(rms(60) < 1e-6, 'Tibia modifier mutes Vox as implied by the web tooltip (check intended routing)');
console.log(findings, 'open checks');
if (findings && process.argv.includes('--strict')) process.exitCode = 1;
