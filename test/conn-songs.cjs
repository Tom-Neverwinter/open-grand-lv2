/** Verify the annotated MIDI files using the actual packaged AudioWorklet.
 * node test/conn-songs.cjs --wav
 */
const fs=require('node:fs'), path=require('node:path'), vm=require('node:vm');
const assert=require('node:assert/strict');
const root=path.join(__dirname,'..');
const html=fs.readFileSync(path.join(root,'demo/Conn-553.html'),'utf8');
const script=id=>html.split('<script id="'+id+'" type="text/plain">')[1].split('</script>')[0];
const bytes=id=>Uint8Array.from(Buffer.from(script(id),'base64')).buffer;
const sampleRate=48000;
for(const [id,name,count] of [['deck','Deck-the-Halls',799],['carol','Good-King-Wenceslas',642],['voltage','Voltage-After-Midnight',984]]){
  let Processor, done=false, attacks=0, controls=0;
  const state={}, held=new Set();
  class AudioWorkletProcessor {
    port={postMessage(event){
      if(event.done)done=true;
      if(event.registration) {state[event.registration[0]]=event.registration[1]; controls++;}
      if(!event.played)return;
      const [a,k,v]=event.played, key=(a&15)*256+k;
      assert.equal(held.has(key),!v,'overlap or orphan release '+key);
      if(v) {held.add(key);attacks++;} else held.delete(key);
    }};
  }
  const env=vm.createContext({sampleRate,currentFrame:0,AudioWorkletProcessor,
    registerProcessor(n,p){Processor=p;},Midi:require('../web/tonejs-midi-2.0.28.js').Midi});
  vm.runInContext(script('worklet'),env);
  vm.runInContext(fs.readFileSync(path.join(root,'web/score.js'),'utf8'),env);
  assert.equal(env.readMidi(bytes('joplinData')).registration,undefined);
  assert(Buffer.from(bytes(id)).equals(fs.readFileSync(path.join(root,'web',name+'.mid'))));
  const score=env.readMidi(bytes(id));
  assert.equal(score.length,count);
  const events=score.flatMap(([t,k,v,l,c])=>[[t,144|c,k,v],[t+l,128|c,k,0]]);
  const song=env.addRegistration(env.scheduleScore(events),score.registration);
  assert.equal(song.filter(x=>x[0]===0&&x[1]===176).length,51);
  const duration=song.at(-1)[0];
  const p=new Processor({processorOptions:{wasm:bytes('wasm'),params:bytes('params')}});
  const send=data=>p.port.onmessage({data});
  send({control:[10,3]});send({control:[2,25]});send({song,duration,serial:1,speed:1});
  const l=new Float32Array(128),r=new Float32Array(128);
  const frames=Math.ceil((duration/1000+3)*sampleRate/128)*128;
  const wav=Buffer.alloc(44+frames*4);
  let peak=0,sum=0;
  for(let i=0;i<frames;i+=128){
    env.currentFrame=i;
    p.process([],[[l,r]]);
    for(let j=0;j<128;j++){
      const a=l[j],b=r[j];
      peak=Math.max(peak,Math.abs(a),Math.abs(b));
      sum+=a*a+b*b;
      wav.writeInt16LE(Math.round(a*32767),44+4*(i+j));
      wav.writeInt16LE(Math.round(b*32767),46+4*(i+j));
    }
  }
  assert(done && !held.size && !p.active.size);
  assert.equal(controls,score.registration.length);
  assert.equal(attacks,count);
  assert.equal(state[3],0);
  assert(peak>.01 && peak<1);
  console.log({name,attacks,controls,peak,rms:Math.sqrt(sum/(2*frames)),duration});
  if(process.argv.includes('--wav')){
    wav.write('RIFF');wav.writeUInt32LE(wav.length-8,4);wav.write('WAVEfmt ',8);
    wav.writeUInt32LE(16,16);wav.writeUInt16LE(1,20);wav.writeUInt16LE(2,22);
    wav.writeUInt32LE(sampleRate,24);wav.writeUInt32LE(sampleRate*4,28);
    wav.writeUInt16LE(4,32);wav.writeUInt16LE(16,34);wav.write('data',36);
    wav.writeUInt32LE(wav.length-44,40);
    fs.writeFileSync(path.join(root,'demo',name+'.wav'),wav);
  }
  send({song,duration,position:12000,speed:1,serial:2});
  assert.equal(state[3],id==='voltage'?5:4);
  send({song:[]});
  assert.equal(held.size,0);
}
