/** Render the built-in Mutopia performance through the offline player's worklet.
 * Run node test/entertainer.cjs [--wav] after web/build.py.
 */
const fs = require('node:fs'), path = require('node:path'), vm = require('node:vm');
const assert = require('node:assert/strict');
const root = path.join(__dirname,'..');
const html = fs.readFileSync(path.join(root,'demo/Conn-553.html'),'utf8');
const script = name => html.split('<script id="'+name+'" type="text/plain">')[1].split('</script>')[0];
const data = name => Uint8Array.from(Buffer.from(script(name),'base64')).buffer;
const sampleRate = 48000;
let Processor, ended = false, presses = 0;
class AudioWorkletProcessor {
  port = {postMessage(event) {
    if (event.done) ended = true;
    if (event.played?.[2]) presses++;
  }};
}
const env = vm.createContext({sampleRate, currentFrame:0, AudioWorkletProcessor,
  registerProcessor(name, P) { Processor = P; }, Midi:require('../web/tonejs-midi-2.0.28.js').Midi});
vm.runInContext(script('worklet'),env);
vm.runInContext(fs.readFileSync(path.join(root,'web/score.js'),'utf8'),env);
const score = env.readMidi(data('joplinData'));
assert.equal(score.length,2621);
const p = new Processor({processorOptions:{wasm:data('wasm'), params:data('params')}});
const send = data => p.port.onmessage({data});
send({control:[10,3]});
send({control:[2,25]});
// Optional listening comparison. Only omit sub-C2 doubles in this piece.
const reduced = process.argv.includes('--light-bass');
const selected = reduced ? score.filter(([at,k,,len,ch]) => !(ch===1 && k<36 &&
  score.some(([t,p,,d,c]) => c===ch && t===at && d===len && p===k+12))) : score;
assert.equal(selected.length, reduced ? 2619 : 2621);
const events = selected.flatMap(([at,k,v,len,ch])=>[[at,144|ch,k,v],[at+len,128|ch,k,0]]);
const song = env.scheduleScore(events);
// Detect silent retriggers even when total note-on counts and end state pass.
const expected = new Set();
for (const [ms,a,k,v] of song) {
  const id = (a&15)*256+k;
  assert.equal(expected.has(id), !v, 'unpaired event at '+ms+' ms on '+id);
  if (v) expected.add(id); else expected.delete(id);
}
assert.equal(expected.size,0);
const duration = song.at(-1)[0];
assert(Math.abs(duration-252917)<2);
send({song,duration,serial:1});
const left = new Float32Array(128), right = new Float32Array(128);
const frames = Math.ceil((duration/1000+3)*sampleRate/128)*128;
const wav = process.argv.includes('--wav') ? Buffer.alloc(44+frames*4) : null;
let peak=0, energy=0;
for (let i=0;i<frames;i+=128) {
  env.currentFrame=i;
  p.process([],[[left,right]]);
  for (let j=0;j<128;j++) {
    const a = left[j], b = right[j];
    peak = Math.max(peak,Math.abs(a),Math.abs(b));
    energy += a*a+b*b;
    if (wav) {
      wav.writeInt16LE(Math.round(a*32767),44+(i+j)*4);
      wav.writeInt16LE(Math.round(b*32767),46+(i+j)*4);
    }
  }
}
assert(ended && !p.active.size);
assert.equal(presses,selected.length);
assert(peak>0.01 && peak<1);
console.log({presses, duration, peak, rms:Math.sqrt(energy/(2*frames))});
if (wav) {
  wav.write('RIFF'); wav.writeUInt32LE(wav.length-8,4); wav.write('WAVEfmt ',8);
  wav.writeUInt32LE(16,16); wav.writeUInt16LE(1,20); wav.writeUInt16LE(2,22);
  wav.writeUInt32LE(sampleRate,24); wav.writeUInt32LE(sampleRate*4,28);
  wav.writeUInt16LE(4,32); wav.writeUInt16LE(16,34); wav.write('data',36);
  wav.writeUInt32LE(wav.length-44,40);
  fs.writeFileSync(path.join(root, reduced ? 'demo/The-Entertainer-Light-Bass.wav' : 'demo/The-Entertainer-Conn-553-v2.wav'),wav);
}
send({song,duration,position:duration-1,loop:true});
p.process([],[[left,right]]);
assert.equal(p.index,0);
assert(p.position<3);
send({song:[]});
assert.equal(p.active.size,0);
