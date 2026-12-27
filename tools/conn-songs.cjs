/* Rebuild with node tools/conn-songs.cjs. Quarter-note beats, zero-based bars.
 * Wenceslas: traditional Tempus adest floridum, 17-bar G tune cross-checked
 * against https://abcnotation.com/tunePage?a=colinhume.com/ABC.txt/0541 .
 * All registrations, accompaniments, interludes and the second tune are original.
 * See src/organ.h (Organ::tabs, rhythms) and docs/conn-audit.md for CC meanings.
 */
const fs = require('node:fs'), path = require('node:path'), assert = require('node:assert/strict');
const {Midi} = require('../web/tonejs-midi-2.0.28.js');
const tabs = [14,15,20,21,22,23,24,25,26,27,28,29,30,31,85,86,87,89,90,
  ...Array.from({length:17},(_,i)=>102+i), ...Array.from({length:12},(_,i)=>70+i)];
function piece(title,bpm) {
  const midi=new Midi();
  midi.header.name=title;
  midi.header.setTempo(bpm);
  midi.header.timeSignatures.push({ticks:0,timeSignature:[4,4]});
  const tracks=['Solo','Lower','Pedals'].map((name,i)=>{
    const t=midi.addTrack(); t.channel=i; t.name='Conn 553 | '+name; return t;
  });
  const ticks=x=>Math.round(x*midi.header.ppq);
  function notes(ch,at,d,keys,vel=90) {
    for(const k of [keys].flat()){
      assert(k>=[48,41,36][ch] && k<=[89,84,48][ch],String([at,ch,k]));
      tracks[ch].addNote({ticks:ticks(at),durationTicks:ticks(d),midi:k,velocity:vel/127});
    }
  }
  const cc=(at,number,value)=>tracks[0].addCC({ticks:ticks(at),number,value:value/127});
  const scenes=[];
  function scene(bar,name,stops,modifier=0,rhythm=0) {
    midi.header.meta.push({type:'marker',text:name,ticks:ticks(bar*4)});
    const next={9:(bpm-40)/1.5,82:modifier,3:rhythm};
    assert(Number.isInteger(next[9]));
    for(const id of tabs) next[id]=stops.includes(id)?127:0;
    scenes.push({bar,next});
  }
  function save(file){
    let previous={};
    for(const {bar,next} of scenes.sort((a,b)=>a.bar-b.bar)){
      for(const id of [...tabs,82,9,3]) if(previous[id]!==next[id]) cc(bar*4,id,next[id]);
      previous=next;
    }
    for(const t of tracks){
      const end={};
      for(const n of t.notes){
        assert(n.ticks >= (end[n.midi]||0),'overlap '+[t.name,n.midi,n.ticks]);
        end[n.midi]=n.ticks+n.durationTicks;
      }
    }
    fs.writeFileSync(path.join(__dirname,'../web',file+'.mid'),midi.toArray());
    console.log(file,tracks.map(t=>t.notes.length));
  }
  return {scene,save,cc,solo:notes.bind(null,0),lower:notes.bind(null,1),bass:notes.bind(null,2)};
}

{
  const {scene,solo,lower,bass,save}=piece('Good King Wenceslas - Lanterns in the Snow',136);
  // The opening chime and the last response share a falling D-B-A-G figure.
  scene(0,'Ice bells',[20,29,89,112,75,80]);
  for(let i=0;i<4;i++){
    const a=4*i;
    bass(a,3.7,[43,40,36,38][i]);
    lower(a,3.65,[[55,62],[55,59],[52,60],[54,60]][i]);
    const calls=[[74,71,69,67],[76,74,71,67],[79,76,74,72],[69,71,72,74]];
    calls[i].forEach((n,j)=>solo(a+[0,1.5,2,3][j],j===0?1.24:.41,n));
  }
  const tune=['GGGA','GGD-','EDEF','G-G-','GGGA','GGD-','EDEF','G-G-',
    'dcBA','BAG-','EDEF','G-G-','DDEF','GGA-','dcBA','G-c-','G---'];
  const pitch={D:62,E:64,F:66,G:67,A:69,B:71,c:72,d:74};
  const harmony={G:[43,50,55,59,62],D:[38,50,54,57,62],C:[36,48,52,55,60],
    e:[40,47,52,55,59],b:[47,50,54,59,62],a:[45,48,52,57,60],s:[38,50,55,57,60]};
  const changes=['GD','GG','CD','GG','eD','eG','aD','GG','GD','be','CD','GG','De','sD','GD','eC','GG'];
  for(const [verse,start] of [[0,4],[1,25]]){
    if(!verse)scene(4,'Clockwork procession',[20,21,29,30,74,112,79],0,4);
    else scene(25,'Fanfare',[15,20,25,29,30,87,90,112,114,79],5,5);
    tune.forEach((bar,i)=>{
      if(i===8) scene(start+i,'Answer from the gallery',verse?[15,20,26,29,30,85,87,104,106,112,114,78]:[20,25,29,85,89,102,112,75],0,verse?5:4);
      if(i===12) scene(start+i,'Processional cadence',verse?[14,15,20,25,26,29,30,86,87,90,103,111,112,114,116]:[15,20,25,29,30,89,104,112,114],5,verse?5:4);
      const at=4*(start+i);
      for(let j=0;j<4;j++) {
        if(bar[j]==='-')continue;
        let len=1; while(bar[j+len]==='-')len++;
        const n=pitch[bar[j]];
        solo(at+j,len-(len>1?.19:.12),verse && (i<8 || i>=14)?[n,n+12]:n,102);
      }
      for(let half=0;half<2;half++){
        const a=at+half*2,[root,...chord]=harmony[changes[i][half]];
        bass(a,verse?.72:1.6,root);
        if(verse) bass(a+1.5,.35,root===43?38:root);
        const pattern=verse?[0,2,1,3,2,1]:[0,1,2,3];
        pattern.forEach((step,k)=>lower(a+(verse?[0,.25,.5,1,1.25,1.5][k]:k*.5),verse?.2:.37,chord[step],74));
        if(i===16 && half===1) solo(a+.15,.57,verse?86:74,72);
      }
    });
  }
  scene(21,'Quiet crossing',[20,23,29,85,89,105,112,114,81]);
  [[40,55,59,76,74],[36,52,60,72,71],[45,52,60,69,72],[38,54,60,74,78]].forEach(([r,l,h,u,v],i)=>{
    const a=84+4*i; bass(a,3.4,r);lower(a,3.5,[l,h]);solo(a,2.4,u);solo(a+2.5,1.1,v);
  });
  scene(42,'Last light',[20,29,89,112,75,80]);
  [86,83,81,79].forEach((k,i)=>solo(168+i*.5,.4,k));
  lower(168,5.8,[50,55,59]);bass(168,5.8,43);solo(170,4,[67,74,79]);
  save('Good-King-Wenceslas');
}

{
  const {scene,solo,lower,bass,save}=piece('Voltage After Midnight',124);
  // D minor, hand-voiced sevenths and ninths. Delayed offbeats against straight drums.
  const voicings=[[38,53,57,60,64],[46,53,57,60,62],[43,53,58,62,65],[45,55,57,61,64]];
  const hooks=[
    [[0,69,2],[3,72,1],[5,76,2],[8,74,3],[12,69,1],[14,65,1]],
    [[1,65,2],[4,69,1],[6,72,3],[10,74,1],[12,72,2]],
    [[0,70,2],[3,74,2],[6,77,1],[8,79,2],[11,77,1],[14,74,2]],
    [[0,73,3],[4,76,1],[7,79,2],[10,76,2],[13,73,1],[15,69,1]]
  ];
  scene(0,'Relay clicks',[20,22,29,73,112],4);
  for(let i=0;i<40;i++){
    const a=i*4, j=i%4, [r,...chord]=voicings[j];
    if(i===4)scene(i,'Ignition',[20,22,25,29,74,112,79],2,5);
    if(i===12)scene(i,'Chrome chorus',[20,21,22,26,29,30,87,102,112,114,79],0,5);
    if(i===20)scene(i,'Power cut',[20,29,89,106,112,81],4);
    if(i===24)scene(i,'Pulse train',[20,22,26,29,71,112,77,79],0,10);
    if(i===28)scene(i,'Rotor lift',[15,20,22,25,29,30,87,104,112,114,78,79],5,5);
    if(i===36)scene(i,'Runout',[20,22,29,89,73,112],0,5);
    if(i===39)scene(i,'Brake',[20,29,87,106,112,114],0);
    if(i>=20 && i<24){
      bass(a,3.7,r); lower(a,3.82,chord);
      solo(a,1.42,[77,76,74,73][j]); solo(a+2,.86,[72,69,70,69][j]);
      continue;
    }
    if(i===39){
      bass(a,1.25,45);lower(a,1.25,chord);solo(a,1.25,73);
      bass(a+1.5,3.5,38); lower(a+1.5,3.5,[53,57,60,64]);solo(a+1.5,3.5,[69,74]);break;
    }
    const fifth=r+7>48?r-5:r+7;
    const pickup=[45,42,44,37][j];
    const line=i<4?[[0,r,3],[6,fifth,1],[10,r,2]]:[[0,r,2],[3,r,1],[6,fifth,1],[8,r,2],[11,fifth,1],[14,pickup,1]];
    for(const [s,n,l] of line)bass(a+s/4,l*.21,n,105);
    for(const s of (i<4?[2,10]:j===3?[2,5,10,12,14]:[2,6,9,14])){
      lower(a+s/4+(s%2?.035:0),s===9?.34:.18,chord,79);
    }
    if(i<4){solo(a+3,.18,chord[3]+12);solo(a+3.5,.21,chord[2]+12);continue;}
    if(i>=24 && i<28) {solo(a,1.75,chord[1]+12);solo(a+2,1.69,chord[3]+12);continue;}
    for(const [s,n,l] of hooks[j]){
      if(i>=36 && s>8)continue;
      const high=i>=12&&i<20 || i>=32&&i<36;
      const keys=high && s%4===0 && n<=77 ? [n,n+12] : n;
      solo(a+s/4+(s%2?.026:0),l*.24-.055,keys,98);
    }
  }
  save('Voltage-After-Midnight');
}

// Deck the Halls, traditional Nos Galan. G melody, 16-bar form. New interlocking eighths, contrary motion and A-major reprise.
{
  const {scene,solo,lower,bass,save}=piece('Deck the Halls - Frost and Fire',142);
  // Scale steps 1..8 from G4. A suffix is a duration in eighth notes.
  const head=['5:3 4 3:2 2:2','1:2 2:2 3:2 1:2','2 3 4 2 3:3 2','1:2 0:2 1:4'];
  const tune=[...head,...head,'2:3 3 4:2 2:2','3:3 4 5:2 2:2','3 4 5:2 6 7 8:2',
    '7:2 6:2 5:4',head[0],head[1],'6 6 6 6 5:3 4','3:2 2:2 1:4'];
  const scale=[0,2,4,5,7,9,11];
  const note=(degree,key)=>key+scale[(degree+6)%7]+12*Math.floor((degree-1)/7);
  const chords={
    G:[43,50,55,59,62],C:[36,48,52,55,60],D:[38,50,54,57,62],
    e:[40,47,52,55,59],a:[45,48,52,57,60],b:[47,50,54,59,62],
    s:[38,50,55,57,60],B:[47,50,55,59,62]
  };
  const changes=['GD','CG','aB','DG','Ge','CG','aG','DG','Da','GD','GC','bD','GD','CG','aD','DG'];
  // The pedal and lower part answer the delayed high notes in groups of 3+3+2.
  function ring(bar, pitches, root, low) {
    const a=bar*4;
    [0,.75,1.5,2,2.75,3.5].forEach((t,i)=>solo(a+t,.24,pitches[i],94));
    [0,1.5,3].forEach((t,i)=>bass(a+t,i===2?.48:.88,root));
    [0.5,1.25,2.5,3.25].forEach((t,i)=>lower(a+t,.2,[low[i%2],low[2]],70));
  }
  scene(0,'Copper bells',[20,29,75,89,112,79]);
  ring(0,[86,79,83,81,79,74],43,[55,59,62]);
  ring(1,[86,79,83,88,86,83],40,[52,55,59]);
  ring(2,[84,79,76,81,79,76],36,[52,55,60]);
  ring(3,[81,78,74,69,74,78],38,[54,57,62]);
  for(const [v,start] of [[0,4],[1,26]]){
    const up=v*2, key=67+up;
    scene(start,'The doors open',v?[15,20,25,29,30,87,90,112,114,79]:[20,21,26,29,74,112,79],0,v?5:4);
    tune.forEach((bar,i)=>{
      const at=4*(start+i);
      if(i===4)scene(start+i,'Gallery echo',v?[20,22,25,29,87,102,104,112,114]:[20,25,29,89,102,112,75],0,v?5:4);
      if(i===8)scene(start+i,'Rising arches',v?[15,20,25,29,30,85,87,104,106,112,114,78]:[20,26,29,30,87,104,112,114,78],0,v?5:0);
      if(i===12)scene(start+i,'Brass and bells',v?[14,15,20,25,26,29,30,86,87,90,103,111,112,114,116]:[15,20,25,29,30,87,90,112,114,79],5,5);
      let cursor=0;
      for(const token of bar.split(' ')){
        const [degree,d=1]=token.split(':').map(Number), n=note(degree,key);
        const length=d/2;
        const accent=v && (i<4 || i>=12) && n+12<=89;
        const keys=accent?[n,n+12]:n;
        // Give the bridge a rising countermelody and leave air on the echoes.
        solo(at+cursor,length*(i>=8&&i<12?.91:d===1?.69:.81),keys,d===1?88:104);
        cursor+=length;
      }
      assert.equal(cursor,4);
      if(i%4===3 && i!==11){
        [5,3,2].forEach((step,j)=>solo(at+2.5+.5*j,.25,note(step,key)+12,79));
      }
      for(let h=0;h<2;h++){
        const a=at+h*2,[r,...triad]=chords[changes[i][h]];
        const root=r+up>48?r+up-12:r+up;
        const tones=triad.map(n=>n+up);
        const bridge=i>=8&&i<12;
        if(bridge){
          bass(a,1.73,root);
          lower(a,1.8,[tones[0],tones[2]]);
          lower(a+.5,.34,tones[3]);lower(a+1,.7,tones[1]);
        } else {
          bass(a,v?.52:.77,root);
          const fifth=root>41?root-5:root+7;
          bass(a+(v?.75:1),v?.29:.45,fifth);
          if(v)bass(a+1.5,.31,root);
          const line=(i+h)%2?[3,2,1,2,0,1]:[0,1,2,1,3,2];
          const grid=v?[0,.25,.5,1,1.25,1.5]:[0,.5,1,1.5];
          grid.forEach((t,j)=>lower(a+t,v?.17:.32,tones[line[j]],76));
        }
      }
    });
  }
  scene(20,'Snowfall',[20,23,29,89,105,112,75,81],4);
  [[40,52,59,83,81],[36,52,60,79,76],[43,55,59,74,79],[38,54,57,81,78]].forEach(([r,x,y,u,v],i)=>{
    const a=80+4*i; bass(a,3.25,r);lower(a,3.7,[x,y]);solo(a,1.69,u);solo(a+2,1.12,v);
  });
  scene(24,'Lift to A',[15,20,29,30,74,112,114,79],2);
  ring(24,[83,78,74,81,78,74],47,[54,59,62]);
  ring(25,[83,80,76,83,86,88],40,[56,59,64]);
  scene(42,'Clock tower',[15,20,25,29,30,87,90,112,114,75],5);
  ring(42,[88,81,85,83,81,76],45,[57,61,64]);
  ring(43,[86,81,78,83,80,76],38,[54,57,62]);
  scene(44,'Final peal',[14,15,20,25,29,30,87,90,103,112,114,116,80],5);
  for(const [t,r,lo,hi,len] of [[176,40,[52,56,62],[71,76],.62],[177,40,[52,56,62],[68,74],.58],
    [178,45,[52,57,61],[69,76,81],4.75]]){
    bass(t,len,r);lower(t,len,lo);solo(t,len,hi);
  }
  save('Deck-the-Halls');
}
