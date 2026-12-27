/* Local score readers. All times in ms. channel is zero-based.
 * Joplin: Mutopia-2016/11/25-263, public domain, maintained by Chris Sawer
 * https://www.mutopiaproject.org/cgibin/piece-info.cgi?id=263
 * Keep the two original staves separate for organ registration comparisons.
 */
function readMidi(buffer) {
  const header = new DataView(buffer);
  if (header.byteLength < 14 || header.getUint32(0) !== 0x4d546864 ||
      header.getUint16(8) > 1 || !header.getUint16(12) || header.getUint16(12) >= 32768)
    throw Error('Choose a standard format 0 or 1 MIDI file with metrical timing.');
  const midi = new Midi(buffer);
  const notes = [];
  // Only the explicit three-track format in tools/conn-songs.cjs opts in.
  // Do not treat unrelated CCs (e.g. pan or bank select) as organ controls.
  if (midi.tracks.length===3 && ['Solo','Lower','Pedals'].every((name,i)=>
      midi.tracks[i].name==='Conn 553 | '+name && midi.tracks[i].channel===i)) {
    const allowed = [3,9,14,15,20,21,22,23,24,25,26,27,28,29,30,31,82,85,86,87,89,90,
      ...Array.from({length:12},(_,i)=>70+i), ...Array.from({length:17},(_,i)=>102+i)];
    notes.registration = allowed.flatMap(id=>(midi.tracks[0].controlChanges[id] || [])
      .map(cc=>[cc.time*1000,176,id,Math.round(cc.value*127)]));
  }
  for (const track of midi.tracks) {
    if (track.channel === 9) continue; // General MIDI drums
    // Bake sustain into durations. Other controllers stay outside the note stream.
    const pedal = track.controlChanges[64] || [];
    let i = 0;
    for (const n of [...track.notes].sort((a,b) => a.time+a.duration-b.time-b.duration)) {
      let end = n.time + n.duration;
      while (i < pedal.length && pedal[i].time <= end) ++i;
      if (i && pedal[i-1].value >= .5) {
        let j = i;
        while (j < pedal.length && pedal[j].value >= .5) ++j;
        if (pedal[j]) end = pedal[j].time;
      }
      notes.push([1000*n.time, n.midi, Math.max(1, Math.round(127*n.velocity)), 1000*(end-n.time), track.channel]);
    }
  }
  return notes;
}

// MusicXML 4.0 score-partwise timing: divisions per quarter, backup/forward,
// simultaneous chord members and sounding ties. Read in written order.
// https://www.w3.org/2021/06/musicxml40/musicxml-reference/elements/
function readScore(text) {
  if (/<!ENTITY/i.test(text)) throw Error('XML entities are unsupported.');
  const doc = new DOMParser().parseFromString(text, 'application/xml');
  if (doc.documentElement.localName !== 'score-partwise') throw Error('Use uncompressed partwise MusicXML or export MIDI.');
  const notes = [], tempos = new Map([[0,120]]);
  const value = (el, name, fallback = 0) => Number(el.querySelector(name)?.textContent ?? fallback);
  let part = 0;
  for (const staff of doc.querySelectorAll('score-partwise > part')) {
    let divisions = 1, bar = 0, transpose = 0;
    const tied = new Map();
    for (const measure of staff.querySelectorAll('measure')) {
      let cursor = bar, last = bar;
      for (const el of measure.children) {
        const tag = el.localName;
        if (tag === 'attributes') {
          divisions = value(el,'divisions',divisions);
          if (!(divisions > 0)) throw Error('Invalid score divisions.');
          if (el.querySelector('transpose')) transpose = value(el,'chromatic') + 12*value(el,'octave-change');
        }
        const bpm = Number(el.querySelector('sound[tempo]')?.getAttribute('tempo') ?? el.getAttribute('tempo'));
        if (bpm > 0) tempos.set(cursor + value(el,'offset')/divisions,bpm);
        const length = value(el,'duration') / divisions;
        if (tag === 'backup') cursor -= length;
        if (tag === 'forward') cursor += length;
        if (tag === 'note' && length > 0) {
          if (!el.querySelector('chord')) { last = cursor; cursor += length; }
          const p = el.querySelector('pitch');
          if (p) {
            const pitch = 12*(1+value(p,'octave')) + {C:0,D:2,E:4,F:5,G:7,A:9,B:11}[p.querySelector('step').textContent] + value(p,'alter') + transpose;
            const channel = Math.min(2,part + value(el,'staff',1)-1);
            const id = [channel,value(el,'voice'),pitch].join('/');
            const previous = el.querySelector('tie[type="stop"]') && tied.get(id);
            const note = previous || [last, pitch, 87, last+length, channel];
            if (previous) previous[3] = last+length;
            else notes.push(note);
            if (el.querySelector('tie[type="start"]')) tied.set(id,note);
            else tied.delete(id);
          }
        }
        bar = Math.max(bar,cursor);
      }
    }
    part++;
  }
  const map = [...tempos].sort((a,b)=>a[0]-b[0]);
  let time = 0, beat = 0, scale = 500;
  for (const change of map) {
    time += (change[0]-beat)*scale;
    beat = change[0]; scale = 60000/change[1];
    change.push(time);
  }
  function ms(q) {
    let lo = 0, hi = map.length;
    while (lo+1<hi) { const mid = (lo+hi)>>1; if (map[mid][0]<=q) lo=mid; else hi=mid; }
    const [at,bpm,start] = map[lo];
    return start+(q-at)*60000/bpm;
  }
  return notes.map(([at,key,v,end,ch])=>[ms(at),key,v,ms(end)-ms(at),ch]);
}

// Both the player and the WAV test must use the same note ownership rules.
// In Mutopia 263, at + length can differ from the next attack by a few ulps.
// Group practically simultaneous events before sorting releases ahead of attacks.
// A fixed anchor avoids a non-transitive fuzzy comparator. Times are milliseconds.
function scheduleScore(events) {
  events.sort((a,b)=>a[0]-b[0]);
  let anchor = -Infinity;
  for (const event of events) {
    if (event[0]-anchor > 1e-7) anchor = event[0];
    else event[0] = anchor;
  }
  events.sort((a,b)=>a[0]-b[0] || a[1]-b[1]);
  // Only the last release silences layered tracks routed to the same key.
  const owners = new Map();
  return events.filter(([,a,k,v])=>{
    const id = ((a&15)<<8)|k, count = (owners.get(id)||0) + (v ? 1 : -1);
    owners.set(id,count);
    return v || count===0;
  });
}

// Releases first, registration second, new attacks last. Tempo precedes rhythm.
function addRegistration(song, controls) {
  const priority = a => a[1]===176 ? (a[2]===3 ? 2 : 1) : a[3] ? 3 : 0;
  return song.concat(controls).sort((a,b)=>a[0]-b[0] || priority(a)-priority(b));
}
