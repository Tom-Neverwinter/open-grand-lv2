// The Yamaha PSR-36 and PSR-16. Every control of the two panels, laid out after photographs of the family's own,
// with names, choices and behaviour from the owner's guides. Yamaha never printed the notes of the rhythms,
// basses and chords, so those patterns are this page's own.
// The engine has the voices, bass, chords and drums. This file is the player that sits inside.

// Settings by MIDI controller, so that a music program saves them. From 52 on they are the engine's (Keyboards::Panel).
const PSR_CC = {bank: 40, tempo: 41, rhythm: 42, variation: 43, drumVolume: 44, bassPattern: 45, chordPattern: 46, abcVolume: 47, mode: 48, duet: 49,
  voice: 52, bassVoice: 53, chordVoice: 54, sustain: 55, spectrum: 56, brilliance: 57, envelope: 58, vibrato: 59, detune: 60, synthesizer: 61};
// Each button's upper voice, then its lower one
const PSR_VOICES = [['Brass 1', 'Brass 2'], ['Sax', 'Horn'], ['Wah Brass', 'Flute'], ['Oboe', 'Clarinet'], ['Cello', 'Strings'], ['Synth Organ', 'Jazz Organ'],
  ['Pipe Organ 1', 'Pipe Organ 2'], ['Fantasy', 'Cosmic'], ['Bluesynth', 'Popsynth'], ['Slapsynth', 'Funksynth'], ['Percus 1', 'Percus 2'], ['Elec. Piano', 'Piano'],
  ['Banjo', 'Harpsichord'], ['Elec. Guitar', 'Jazz Guitar'], ['Music Box', 'Vibes'], ['Koto', 'Bells']];
const PSR_START = {1: 24, 2: 24, 4: 23, 5: 26, 6: 29, 7: 30, 18: 1, 19: 4, 20: 6, 21: 7, 22: 8, 23: 10, 24: 12, 25: 27};  // the voice of each Instrument value
const PSR_BASSES = ['Bass 1', 'Bass 2', 'E. Bass 1', 'E. Bass 2', 'Tuba', 'Music Box', 'Synth 1', 'Synth 2'];
const PSR_CHORDS = ['Piano', 'E. Piano', 'Organ', 'Guitar', 'Brass', 'Strings', 'Synth 1', 'Synth 2'];
const PSR_MODES = ['Off', 'Single Finger', 'Fingered', 'Manual Bass', 'Keyboard Split'];
// Over the keys of the PSR-36 from A♯ (70). The order was read from small drawings, and some are uncertain.
const PSR_DRUMS = ['Low bongo', 'Bass drum', 'Tom 3', 'High bongo', 'Tom 2', 'Low conga', 'Tom 1', 'Snare drum', 'High conga', 'Snare 2', 'Low timbale', 'Rim shot', 'High timbale',
  'Closed hi-hat', 'Open hi-hat', 'Low cowbell', 'Ride cymbal', 'High cowbell', 'Cymbal 2', 'Cymbal 1', 'Claves', 'Triangle', 'Shaker', 'Tambourine', 'Hand clap'];
const ACCENT = 95, CANCEL = 96, BD = 71, SD = 77, RIM = 81, HH = 83, OPEN = 84, RIDE = 86, CRASH = 89, TOMS = [76, 74, 72];

// One bar each: name, tempo, steps per beat, beats, own bass pattern, own chord pattern, and a line per drum. X is louder.
const PSR_RHYTHMS = {
  disco: ['Disco', 120, 4, 4, 6, 1, {[BD]: 'X...X...X...X...', [SD]: '....X.......X...', [HH]: 'x.x.x.x.x.x.x.x.', [OPEN]: '..x...x...x...x.'}],
  pops: ['Pops', 112, 4, 4, 2, 4, {[BD]: 'X.......X.x.....', [SD]: '....X.......X...', [HH]: 'x.x.x.x.x.x.x.x.'}],
  sixteen: ['16 Beat', 100, 4, 4, 5, 4, {[BD]: 'X..x....x.X.....', [SD]: '....X..x.x..X..x', [HH]: 'xxxxxxxxxxxxxxxx'}],
  rock: ["Rock'n'Roll", 160, 4, 4, 4, 2, {[BD]: 'X.......X.x.....', [SD]: '....X.......X.x.', [RIDE]: 'x.x.x.x.x.x.x.x.'}],
  reggae: ['Reggae', 132, 4, 4, 2, 1, {[BD]: '........X.......', [SD]: '........X.......', [RIM]: '...x......x.....', [HH]: 'x.x.x.x.x.x.x.x.'}],
  country: ['Country', 184, 4, 4, 0, 1, {[BD]: 'X.......X.......', [SD]: '..x.X.x...x.X.x.', [HH]: '....x.......x...'}],
  bigband: ['Big Band', 160, 3, 4, 4, 4, {[BD]: 'X.....X.....', [SD]: '...x....xX..', [RIDE]: 'x..x.xx..x.x'}],
  swing: ['Swing', 144, 3, 4, 4, 1, {[BD]: 'X.....x.....', [HH]: '...x.....x..', [RIDE]: 'x..x.xx..x.x'}],
  slowrock: ['Slow Rock', 72, 3, 4, 2, 2, {[BD]: 'X.....X.x...', [SD]: '...X.....X..', [HH]: 'xxxxxxxxxxxx'}],
  metal: ['Heavy Metal', 138, 4, 4, 7, 3, {[BD]: 'X.x...x.X.x.....', [SD]: '....X.......X...', [OPEN]: 'x...x...x...x...', [CRASH]: 'x...............'}],
  salsa: ['Salsa', 176, 4, 4, 5, 4, {[BD]: 'X.....x.X.....x.', 75: '......x.......x.', 78: '....X.......X...', 87: 'x...x.x.x...x.x.', 90: '..x.x...x..x..x.'}],
  tango: ['Tango', 124, 4, 4, 0, 3, {[BD]: 'X...x...X...x...', [SD]: 'x...x...x...x.xx'}],
  rhumba: ['Rhumba', 112, 4, 4, 5, 4, {[BD]: 'X.....x.X.....x.', 70: 'x.xxx.xxx.xxx.xx', 90: 'x..x..x...x.x...', 92: 'x.x.x.x.x.x.x.x.'}],
  samba: ['Samba', 208, 4, 4, 2, 4, {[BD]: 'X..xX..xX..xX..x', 92: 'xxxxxxxxxxxxxxxx', 75: '..x..x....x..x..', 82: 'x.x..x.x.x..x.x.'}],
  bossa: ['Bossanova', 132, 4, 4, 2, 4, {[BD]: 'X..xX..xX..xX..x', [RIM]: 'x..x..x...x..x..', [HH]: 'x.x.x.x.x.x.x.x.'}],
  march: ['March/Polka', 120, 4, 4, 0, 1, {[BD]: 'X.......X.......', [SD]: '....X..x....X.xx', [CRASH]: 'x...............'}],
  waltz: ['Waltz', 132, 4, 3, 0, 1, {[BD]: 'X...........', [SD]: '....x...x...', [HH]: '....x...x...'}],
};
// By beat and length, with the tone of the chord: 0 root, 1 third, 2 fifth, 3 octave, 4 sixth
const PSR_BASSLINES = [[[0, 0, 1.5], [2, 2, 1.5]], [[0, 0, .9], [1, 0, .9], [2, 2, .9], [3, 2, .9]], [[0, 0, 1.4], [1.5, 2, .5], [2, 2, 1.4], [3.5, 0, .5]], [[0, 0, .9], [1, 2, .9], [2, 3, .9], [3, 2, .9]],
  [[0, 0, .9], [1, 1, .9], [2, 2, .9], [3, 4, .9]], [[0, 0, 1.4], [1.5, 2, 1.4], [3, 3, .9]], [[0, 0, .4], [.5, 3, .4], [1, 0, .4], [1.5, 3, .4], [2, 0, .4], [2.5, 3, .4], [3, 0, .4], [3.5, 3, .4]],
  [[0, 0, .4], [.5, 0, .4], [1, 0, .4], [1.5, 0, .4], [2, 0, .4], [2.5, 0, .4], [3, 0, .4], [3.5, 0, .4]]];
const PSR_COMPS = [[[0, 3.9]], [[1, .4], [3, .4]], [[.5, .3], [1.5, .3], [2.5, .3], [3.5, .3]], [[0, .4], [1, .4], [2, .4], [3, .4]], [[0, .9], [1.5, .4], [2.5, .9]]];
const PSR_KINDS = {maj: [0, 4, 7], min: [0, 3, 7], 7: [0, 4, 7, 10], min7: [0, 3, 7, 10], maj7: [0, 4, 7, 11], sus4: [0, 5, 7], dim: [0, 3, 6], aug: [0, 4, 8]};
// The songs on the plate. The guide of the PSR-36 names William Tell as its demonstration and prints Greensleeves with its
// chords as an exercise. The PSR-16 played Mozart. Each had only the one. The others are extras of this page.
// A tune is key*sixteenths, 0 rests, with a chord for every `unit` sixteenths. The others are MIDI files in the page.
const PSR_SONGS = {
  tell: {title: 'William Tell Overture', by: 'G. Rossini', tempo: 138, voice: 2, score: true},
  mozart: {title: 'Sonata in C, K. 545', by: 'W. A. Mozart', tempo: 132, voice: 24, midi: 'mozart'},
  sleeves: {title: 'Greensleeves', by: 'Traditional', rhythm: 'waltz', tempo: 126, voice: 6, unit: 12, chords: 'Amin Dmaj Gmaj Emin Amin Fmaj E7 E7 Amin Dmaj Gmaj Emin Amin E7 Amin Amin Cmaj Cmaj Gmaj Emin Amin Fmaj E7 E7 Cmaj Cmaj Gmaj Emin Amin E7 Amin Amin',
    tune: '72*8 74*4 76*6 78*2 76*4 74*8 71*4 67*6 69*2 71*4 72*8 69*4 69*6 68*2 69*4 71*8 68*4 64*12 72*8 74*4 76*6 78*2 76*4 74*8 71*4 67*6 69*2 71*4 72*6 71*2 69*4 68*6 66*2 68*4 69*12 69*12 79*12 79*6 78*2 76*4 74*8 71*4 67*6 69*2 71*4 72*8 69*4 69*6 68*2 69*4 71*8 68*4 64*12 79*12 79*6 78*2 76*4 74*8 71*4 67*6 69*2 71*4 72*6 71*2 69*4 68*6 66*2 68*4 69*12 69*12'},
  rag: {title: 'The Entertainer', by: 'S. Joplin', tempo: 80, voice: 24, midi: 'joplinData'},
  deck: {title: 'Deck the Halls', by: 'Traditional', tempo: 120, voice: 11, midi: 'deck'},
  carol: {title: 'Good King Wenceslas', by: 'Traditional', tempo: 120, voice: 14, midi: 'carol'},
  voltage: {title: 'Voltage After Midnight', by: '', tempo: 120, voice: 18, midi: 'voltage'},
};

// William Tell in the key, speed, order and sounds of the PSR-36's own demonstration, after a recording of it.
// Each line: the part, the sixteenth it starts at, then key*sixteenths. 0 rests, + joins keys, (…)n repeats, with A a different ending each time.
// Parts: a voice number for the melody, b the bass, c the chords, and d the drums, where a word is a pattern of eight sixteenths:
// k bass drum, s snare, h hi-hat, together K (with hi-hat) and S (with hi-hat), B both, t and l the falling toms.
const TELL_LOW = '60*1 60*1 (60*2 60*1 60*1)2 65*2 67*2 69*2 60*1 60*1 60*2 60*1 60*1 65*2 69*2 67*2 64*2 60*2 60*1 60*1 (60*2 60*1 60*1)2 65*2 67*2 69*2 65*2 72*5 70*1 69*1 67*1 65*2 69*2 65*2';
const TELL_BASS = '(41*2 0*2 36*2 0*2)3 36*2 0*2 43*2 0*2 (41*2 0*2 36*2 0*2)2 36*2 0*2 43*2 0*2 41*2 0*2 36*2 0*2';
const TELL_SONG = [
  ['2', 0, '72*6 72*1 72*1 72*6 72*1 72*1 (72*2 69*2 65*2 69*2 72*2 69*2 72*2 77*2)2 72*8 72*8 (72*2 72*1 72*1)4 72*12'],
  ['2', 32, '57*6 57*1 57*1 57*6 57*1 57*1 57*2 55*2 53*2 55*2 57*2 60*2 58*2 57*2 (55*2 55*1 55*1)4 55*12'],
  ['2', 94, TELL_LOW], ['16', 158, TELL_LOW, 12],
  ['2', 222, '69*1 69*1 (69*2 69*1 69*1 69*2 69*1 69*1 69*2 74*2 69*2 74*2 69*2 74*2 A)4', ['69*2 67*2 65*2 64*2 62*2 69*1 69*1', '72*2 71*2 72*2 71*2 72*2 69*1 69*1', '69*2 67*2 65*2 64*2 62*2 69*1 69*1', '72*2 71*2 72*4']],
  ['2', 350, '64+67*1 64+67*1 (64+67*2 64+67*1 64+67*1 64+67*2 65+69*2 67+70*2 60+67*2 60+67*2 67+70*2 A)2', ['65+69*2 60+65*1 60+65*1 60+65*2 65+69*2 64+67*2 60+64*2 60+64*2 64+67*1 64+67*1', '69*2 65*2 65*2 69*2 67*2 72*2 72*2 72*2']],
  ['2', 400, '53*2 55*2 57*2 59*2 60*6'],
  ['2', 414, TELL_LOW], ['16', 477, '72*1 74*1 76*1 (77*8 81*6 79*2 77*2 76*2 77*2 74*2 72*6 76*1 77*1 72*6 76*2 A)2', ['70*2 69*2 70*4 69*8 67*2 64*2 0*1 72*1 74*1 76*1', '70*2 69*2 70*2 72*2 67*2 69*2 70*2 69*2 65*4']],
  ['16', 480, '(69*4 0*4 69*4 0*2 69*2 70*6 0*2 69*4 0*4 70*6 0*10 67*8 0*8)2'],
  ['2', 605, '60*1 60*2 60*1 60*1 60*2 60*1 60*1 65*2 67*2 69*22 0*2 72*2 (72*2 72*1 72*1)4 72*12'],
  ['2', 624, '57*2 58*2 60*4 53*2 55*2 57*4'],
  ['2', 670, TELL_LOW], ['16', 734, TELL_LOW, 12],
  ['16', 800, '(72*1 74*1 76*1 77*1 76*1 77*1 79*1 81*1 82*2 82*2 82*2 82*2 82*2 82*2 82*2 82*2 A)2', ['65*1 67*1 69*1 70*1 69*1 70*1 72*1 74*1']],
  ['16', 808, '60*2 61*2 62*2 63*2 64*2 67*2 60*2 64*2 0*16 60*2 61*2 62*2 63*2 64*2 67*2 60*2 64*2'],
  ['16', 856, '81*4 76*4 (77*4 79*4 81*4 76*4)1 77*4 79*4 (80*2)4 80*2 77*2 73*2 77*2 (81*2)4 81*2 77*2 72*2 77*2 (81*2)4 81*2 78*2 74*2 78*2 (83*2)4 83*2 80*2 77*2 80*2 84*2 83*2 82*2 81*2 79*2 77*2 76*2 74*2 72*2 71*2 70*2 69*2 67*2 65*2 64*2 67*2 65*2 60*8'],
  ['16', 888, '(73*2)4 0*8 (72*2)4 0*8 (74*2)4 0*8 (74*2)4'],
  ['16', 992, '57+65*2 55+67*2 57+60+69*4 60*8 57+65*2 58+67*2 60+69+72*4 57+65+69*2 55+67*2 57+60+65+69*20'],
  ['16', 1040, '60*1 62*1 63*1 64*1 65*1 66*1 67*1 68*1 69*1 70*1 71*1 72*1 73*1 74*1 75*1 76*1 (77*4 76*4)4 77*4 57+65*4 57+65*4 57+60+65*12'],
  ['16', 1056, '(69*4 70*4)4'],
  ['b', 96, TELL_BASS], ['b', 160, TELL_BASS],
  ['b', 224, '38*4 0*3 38*5 0*4 38*4 0*3 38*5 0*2 45*1 0*1 38*4 0*3 38*5 0*4 43*4 0*2 43*1 36*6 0*1 42*1 43*1 (38*4 0*3 38*5 0*4)3 43*4 0*2 43*2 36*4'],
  ['b', 352, '36*2 0*2 43*2 0*2 36*2 0*2 36*2 0*2 41*2 0*2 36*2 0*2 36*2 38*2 40*2 36*2 36*2 0*2 43*2 0*2 36*2 0*2 43*2 0*2 41*2 0*2 36*2 0*2 36*2 38*2 40*2 36*2'],
  ['b', 416, TELL_BASS],
  ['b', 480, '(41*4 0*3 41*5 0*4 34*4 0*3 34*1 41*4 0*2 35*1 36*1 36*4 0*3 36*1 41*4 0*4 A)2', ['43*4 0*3 36*3 0*3 38*1 39*1 40*1', '36*4 0*3 36*1 41*5 0*1 35*1 36*1']],
  ['b', 640, '36*2 37*2 38*2 39*2 40*2 41*2 42*2 43*2 36*8'], ['b', 672, TELL_BASS], ['b', 736, TELL_BASS],
  ['b', 800, '(41*2 0*2 36*2 0*2 36*2 0*2 43*2 0*2 36*2 0*2 43*2 0*2 A)2', ['41*2 0*2 48*2 36*2', '41*5 0*1 33*1 40*1']],
  ['b', 864, '38*4 0*3 36*1 41*5 0*3 38*4 0*3 36*1 37*5 0*3 37*4 0*3 37*1 41*5 0*3 41*4 0*2 41*1 38*5 0*4 38*4 0*3 38*1 40*5 0*3 40*4 0*3 40*1 41*5 0*1 35*1 36*1 41*4 0*3 41*1 36*5 0*3 36*4 0*3 36*1 41*3'],
  ['b', 1040, '36*3 0*4 36*2 48*1 46*2 0*1 38*1 39*1 40*1 41*4 0*3 36*1 41*5 0*3 41*4 0*3 36*1 41*5 36*1 39*1 40*1 41*5 0*3 41*5 0*3 41*3'],
  ['c', 224, '(62+65*2 62+65*1 62+65*1)12 (59+62*2 59+62*1 59+62*1)2 (60+64*2 60+64*1 60+64*1)2 (62+65*2 62+65*1 62+65*1)12 (59+62*2 59+62*1 59+62*1)2 (60+64*2 60+64*1 60+64*1)2'],
  ['c', 480, '(60+65*2 60+65*1 60+65*1)4 (62+65*2 62+65*1 62+65*1)2 (60+65*2 60+65*1 60+65*1)2 (60+64*2 60+64*1 60+64*1)2 (60+65*2 60+65*1 60+65*1)2 (59+65*2 59+65*1 59+65*1)2 (60+64*2 60+64*1 60+64*1)2 (60+65*2 60+65*1 60+65*1)4 (62+65*2 62+65*1 62+65*1)2 (60+65*2 60+65*1 60+65*1)2 (60+64*2 60+64*1 60+64*1)2 (60+65*2 60+65*1 60+65*1)2 (59+65*2 59+65*1 59+65*1)2 (60+64*2 60+64*1 60+64*1)2'],
  ['d', 80, 'B..B.B.. B....... (k.h.B.h.)15 k.h.t..l (Khhhshhk Khhhshhh)7 Khhhshhk t..l.... (k.h.B.h.)16 (Khhhshhk Khhhshhh)8 (B...B...)4 (B.......)3 B...t..l (k.h.B.h.)23 k...s.kk (Khhhshhk Khhhshhh)8 k.......'],
  ['d', 888, 't..l.... ........ t..l.... ........ t..l.... ........ ....t..l'],
  ['d', 1024, 'B..B.B.. B...t..l'],
  ['d', 1093, 'l....... l'],
  ['d', 1040, 'k......k k.k.ssss (Khhhshhk Khhhshhh)2 k...k... k...'],
];
function readScore(lines) {  // to [sixteenth, key, sixteenths, part]: 0 the melody, 13 the bass, 14 the chords, 15 the drums, 'voice' a change of voice
  const out = [], drum = {k: [BD], s: [SD], h: [HH], K: [BD, HH], S: [SD, HH], B: [BD, SD], t: [95], l: [96]};
  for (const [part, start, text, up] of lines) {
    let at = start;
    if (+part) out.push([at, +part, 0, 'voice']);
    const words = text.replace(/\(([^)]*)\)(\d+)/g, (_, inner, n) => Array.from({length: +n}, (_, i) => inner.replace(/\bA\b/, up?.[i] ?? '')).join(' ')).split(' ').filter(Boolean);
    for (const word of words) {
      if (part === 'd') { [...word].forEach((c, i) => drum[c]?.forEach(key => out.push([at + i, key, 1, 15]))); at += word.length; continue; }
      const [keys, long] = word.split('*');
      if (keys !== '0') for (const key of keys.split('+')) out.push([at, +key + (up > 0 ? up : 0), +long - .35, part === 'b' ? 13 : part === 'c' ? 14 : 0]);
      at += +long;
    }
  }
  return out.sort((a, b) => a[0] - b[0] || (b[3] === 'voice') - (a[3] === 'voice'));
}

const PSR_HINT = 'The whole panel works. For a band: set Mode to Single Finger, press Start and hold a key on the left. The rhythms are our own, as Yamaha never printed its notes. ';
let panel = null;  // the player of the PSR on the page, or null
const isPsr = value => value in PSR_START;
function psrPanel(model, map) {
  const big = model === 36, limit = 54;  // the accompaniment's keys: C to F♯, 19 of them
  const order = big ? ['disco', 'pops', 'sixteen', 'rock', 'reggae', 'country', 'bigband', 'swing', 'slowrock', 'metal', 'salsa', 'rhumba', 'samba', 'bossa', 'march', 'waltz']
    : ['disco', 'pops', 'sixteen', 'rock', 'reggae', 'country', 'bigband', 'swing', 'slowrock', 'tango', 'salsa', 'rhumba', 'samba', 'bossa', 'march', 'waltz'];
  const state = {bank: PSR_START[instrument] % 2, tempo: 60, rhythm: 0, variation: 0, drumVolume: 100, bassPattern: 0, chordPattern: 0, abcVolume: 90, mode: 0, duet: 0,
    voice: PSR_START[instrument], bassVoice: 1, chordVoice: 1, sustain: 0, spectrum: 1, brilliance: 3, envelope: 1, vibrato: 1, detune: 1, synthesizer: 0};
  const shows = {}, show = name => shows[name]?.forEach(f => f(state[name]));
  const watch = (name, f) => { (shows[name] ??= []).push(f); f(state[name]); };
  const tell = name => send({midi: [0xb0, PSR_CC[name], state[name]]});
  const set = (name, value) => { state[name] = value; show(name); start(); tell(name); };
  const rhythm = () => PSR_RHYTHMS[order[state.rhythm]];

  // --- The player
  let on = true, running = false, armed = false, part = 'main', count = 0, step = 0, due = 0, timer, tapping = false, percussion = false, programming = false, custom = null, useCustom = false;
  let chord = null, demo = null, recording = null, sequence = null, replaying = false, accent = false, wiping = false;
  const held = new Set(), echo = new Set(), taken = new Map(), later = [], bassOn = new Set(), chordOn = new Set(), pairs = new Map(), lamps = {};
  const lamp = (name, lit) => lamps[name]?.classList.toggle('lit', !!lit);
  const raw = (channel, key, velocity) => send({midi: [(velocity ? 0x90 : 0x80) | channel, key, velocity]});
  const hit = (key, velocity = 90) => { const level = Math.round(velocity * state.drumVolume / 127); if (level) raw(15, key, level); };
  const quietly = (channel, set) => { for (const key of set) raw(channel, key, 0); set.clear(); };
  const sound = (channel, set, key, velocity = 100) => { const level = Math.round(velocity * state.abcVolume / 127); if (level) { raw(channel, key, level); set.add(key); } };
  const hush = () => { quietly(13, bassOn); quietly(14, chordOn); later.length = 0; };
  const tones = () => PSR_KINDS[chord.kind];
  const bassKey = degree => { const low = 36 + (chord.root + 8) % 12 - 8, t = tones(); return Math.max(28, low) + [0, t[1], t[2], 12, 9][degree]; };
  const chordKeys = () => tones().map(t => 55 + (chord.root + t + 5) % 12).sort((a, b) => a - b);
  // Five variations of each rhythm: as it is, with tambourine, with a cowbell, on the ride, and all of it with a busier foot.
  function drumLines() {
    const [, , per, beats, , , lines] = rhythm(), length = per * beats;
    if (useCustom && custom) return custom;
    const out = {...lines}, v = big ? state.variation : 0, every = f => Array.from({length}, (_, i) => f(i % per, Math.floor(i / per)) ? 'x' : '.').join('');
    if (v === 1 || v === 4) out[93] = every((s, b) => s === 0 && b % 2 === 1 || s === per - 1);
    if (v === 2) out[87] = every(s => s === 0);
    if (v === 3 || v === 4) { const top = out[HH] ?? every(s => s === 0); delete out[HH]; out[RIDE] ??= top; }
    if (v === 4) out[BD] = [...(out[BD] ?? '.'.repeat(length))].map((c, i) => c === '.' && i % length === length - per / 2 - (per % 2) / 2 ? 'x' : c).join('');
    return out;
  }
  function fill(s, length) {  // down the toms
    if (s % 2 && s < length / 2) return;
    hit(s < length / 2 ? SD : TOMS[Math.min(2, Math.floor((s / length - .5) * 6))], s % 4 ? 80 : 110);
    if (s === 0) hit(BD, 110);
  }
  function accompany(s, per, beats) {
    if (!chord || !(state.mode === 1 || state.mode === 2 || demo || replaying)) return;
    const [, , , , ownBass, ownChord] = rhythm(), at = beat => Math.floor(beat) * per + Math.round(beat % 1 * per), length = per * beats;
    const until = (channel, set, key, beatsLong) => later.push([count + Math.max(1, Math.round(beatsLong * per)), channel, set, key]);
    for (const [beat, degree, long] of PSR_BASSLINES[(ownBass + state.bassPattern) % 8]) if (beat < beats && at(beat) === s) {
      quietly(13, bassOn);
      const key = bassKey(degree);
      sound(13, bassOn, key);
      until(13, bassOn, key, long);
    }
    const v = state.chordPattern, keys = chordKeys();
    if (v === 7) return;
    if (v === 5 || v === 6) {
      const half = s % per === 0 ? 0 : s % per === Math.round(per / 2) ? 1 : -1;
      if (half < 0) return;
      const i = 2 * Math.floor(s / per) + half, key = v === 5 ? [keys[0], keys[2], keys[1], keys[2]][i % 4] : [keys[0], keys[1], keys[2], keys[0] + 12][i % 8 < 4 ? i % 4 : 3 - i % 4];
      quietly(14, chordOn);
      sound(14, chordOn, key, 85);
      return until(14, chordOn, key, .45);
    }
    for (const [beat, long] of PSR_COMPS[(ownChord + v) % 5]) if (beat < beats && at(beat) === s) {
      quietly(14, chordOn);
      for (const key of keys) { sound(14, chordOn, key, 60); until(14, chordOn, key, Math.min(long, beats - .1)); }
    }
  }
  const singing = new Set(), awaited = new Set();
  function sing(key, lit) {
    if (lit) singing.add(key); else if (!singing.delete(key)) return;
    light(key, lit, 'demo');
    raw(0, key, lit ? 90 : 0);
  }
  // `place` counts the sixteenths, whatever the rhythm divides a beat into.
  function playDemo() {
    const width = 4 / rhythm()[2], beat = 15000 / 2 / state.tempo, {events, chords, unit, length} = demo;
    if (demo.place >= length) return stop();
    if (chords && demo.place % unit < width) { const [, root, kind] = chords[Math.floor(demo.place / unit) % chords.length].match(/^([A-G])(.+)$/); chord = {root: 'C D EF G A B'.indexOf(root), kind}; }
    const soon = (steps, f) => { const id = setTimeout(() => { awaited.delete(id); f(); }, steps * beat); awaited.add(id); };
    for (; demo.next < events.length && events[demo.next][0] < demo.place + width; demo.next++) {
      const [at, key, long, part] = events[demo.next], wait = Math.max(0, at - demo.place);
      if (part === 'voice') { if (state.voice !== key) set('voice', key); }
      else if (part === 15) hit(key, key === HH ? 75 : 127);
      else if (part === 13) { quietly(13, bassOn); sound(13, bassOn, key); later.push([count + long, 13, bassOn, key]); }
      else if (part === 14) { sound(14, chordOn, key, 55); later.push([count + long, 14, chordOn, key]); }
      else if (wait) soon(wait, () => sing(key, true)); else sing(key, true);
      soon(wait + (part === 0 ? long : long * .92), () => sing(key, false));
    }
    demo.place += width;
  }
  function readSong({tune, midi, tempo, score}) {
    if (score) return readScore(TELL_SONG);
    if (midi) return readMidi(bytes(midi)).filter(([, key]) => key >= 21 && key <= 108).map(([ms, key, , long]) => [ms * tempo / 15000, key, long * tempo / 15000]).sort((a, b) => a[0] - b[0]);
    let at = 0;
    return tune.split(' ').flatMap(word => { const [key, long] = word.split('*').map(Number), from = at; at += long; return key ? [[from, key, long]] : []; });
  }
  function beatOnce() {
    const [, , per, beats] = rhythm(), length = per * beats, s = step % length;
    for (let i = later.length; i--;) if (later[i][0] <= count) { const [[, channel, set, key]] = later.splice(i, 1); if (set.delete(key)) raw(channel, key, 0); }
    if (demo) { playDemo(); if (!running) return; }
    if (replaying) { const now = sequence.events.filter(([at]) => at === count % sequence.length); if (now.length) chord = now.at(-1)[1]; }
    if (s % per === 0) { lamp('tempo', true); setTimeout(() => lamp('tempo', false), 90); }
    if (part === 'ending' && step >= length) { if (step === length) { hit(CRASH, 110); hit(BD, 120); accompany(0, per, beats); } }
    else if (part === 'intro' && big && step < length) { if (s % per === 0) hit(RIM, 110); }
    else if (part !== 'main') fill(s, length);
    else if ((!percussion || programming) && !demo?.solo) {
      const lines = programming ? custom : drumLines(), at = programming || useCustom && custom ? step % (2 * length) : s;
      for (const key in lines) if (key !== String(ACCENT)) { const c = lines[key][at % lines[key].length]; if (!echo.delete(+key) && (c === 'x' || c === 'X')) hit(+key, c === 'X' || lines[ACCENT]?.[at] === 'x' ? 118 : 88); }
      if (programming && s % per === 0) hit(RIM, s ? 45 : 80);
    }
    if (!programming && part !== 'intro' && !(part === 'ending' && step >= length)) accompany(s, per, beats);
    step++;
    count++;
    if (part === 'fill' && step >= length || part === 'intro' && step >= (big ? 2 : 1) * length) part = 'main', step = 0;
    if (part === 'ending' && step >= 2 * length) stop();
  }
  function tick() {
    if (!running) return;
    const now = performance.now(), wait = () => 30000 / state.tempo / rhythm()[2];  // the tempo is kept halved, to fit a controller
    if (now - due > 400) due = now;  // the page was asleep
    while (running && due <= now) { beatOnce(); due += wait(); }
    if (running) timer = setTimeout(tick, Math.max(1, due - performance.now()));
  }
  // shortcut: the page keeps the time, so in a music program the rhythm stops with the window. Move it into the engine if that matters.
  function go(first = 'main') {
    armed = tapping = false;
    if (running) return;
    running = true;
    part = first;
    step = count = 0;
    echo.clear();
    refresh();
    Promise.resolve(start()).then(() => { if (running && node) { clearTimeout(timer); due = performance.now(); tick(); } else running = false; });
  }
  function stop() {
    running = armed = tapping = programming = false;
    clearTimeout(timer);
    hush();
    awaited.forEach(clearTimeout);
    awaited.clear();
    [...singing].forEach(key => sing(key, false));
    if (demo) { demo = null; chord = null; for (const name of ['voice', 'bank', 'rhythm', 'tempo', 'bassVoice', 'chordVoice']) set(name, before[name]); }
    if (recording) finishRecording();
    replaying = false;
    for (const name of ['tempo', 'program', 'sequencer']) lamp(name, false);
    refresh();
  }
  let before = {};

  // --- What the hands play. True when a key does not sound as melody.
  function findChord() {
    const down = [...held].sort((a, b) => a - b);
    if (!down.length) return;
    let next = null;
    if (state.mode === 1) {  // the highest key names the chord. A black key to its left makes it minor, a white one a seventh
      const root = down.pop(), minor = down.some(isBlack), seventh = down.some(key => !isBlack(key));
      next = {root: root % 12, kind: minor && seventh ? 'min7' : minor ? 'min' : seventh ? '7' : 'maj'};
    } else {
      const notes = new Set(down.map(key => key % 12));
      for (const key of down) for (const [kind, shape] of Object.entries(PSR_KINDS)) if (!next && shape.length === notes.size && shape.every(t => notes.has((key + t) % 12))) next = {root: key % 12, kind};
    }
    if (!next) return;
    chord = next;
    status(`Chord: ${'C C♯ D E♭ E F F♯ G A♭ A B♭ B'.split(' ')[chord.root]}${{maj: '', min: 'm', 7: '7', min7: 'm7'}[chord.kind] ?? ' ' + chord.kind}`);
    if (recording && running) { const room = big ? 100 : 24; if (recording.length < room) recording.push([count, chord]); else stop(); }
    if (!running) { hush(); sound(13, bassOn, bassKey(0)); for (const key of chordKeys()) sound(14, chordOn, key, 60); }  // without a rhythm the chord just sounds
  }
  function drumKey(key) {
    if (key === ACCENT) { accent = true; if (!programming) return; }
    if (key === CANCEL) return wiping = true;
    if (key < ACCENT) hit(key, accent ? 118 : 95);
    if (!programming || !running) return;
    const [, , per, beats] = rhythm(), length = 2 * per * beats, late = due - performance.now() < 15000 / state.tempo / per, at = (step - !late + length) % length;
    if (wiping) return delete custom[key];
    if (!custom[key] && Object.keys(custom).filter(k => k !== String(ACCENT)).length >= 8 && key !== ACCENT) return status('A pattern holds eight different drums. Hold Cancel (the last key) and press a drum to remove it.');
    const line = [...(custom[key] ?? '.'.repeat(length))];
    line[at] = 'x';
    custom[key] = line.join('');
    if (late) echo.add(key);  // already heard, a moment early
  }
  function play(key, velocity) {
    if (!on) return taken.set(key, 'off');
    if (big && (percussion || programming) && key >= 70) { taken.set(key, 'drum'); drumKey(key); return true; }
    if (armed && (key <= limit || replaying)) go();
    if (key <= limit && state.mode) {
      taken.set(key, 'left');
      held.add(key);
      if (state.mode < 3) findChord();
      else if (state.mode === 3) { quietly(13, bassOn); sound(13, bassOn, key); }
      else if (chordOn.size < 4) sound(14, chordOn, key, 100);
      return true;
    }
    if (big && state.duet && chord && (state.mode === 1 || state.mode === 2)) {  // the next note of the chord below
      const below = Array.from({length: 9}, (_, i) => key - 3 - i).find(k => tones().some(t => (chord.root + t) % 12 === k % 12));
      if (pairs.has(key)) raw(0, pairs.get(key), 0);
      if (below) { pairs.set(key, below); raw(0, below, velocity); }
    }
    return false;
  }
  function release(key) {
    if (pairs.has(key)) { raw(0, pairs.get(key), 0); pairs.delete(key); }
    const as = taken.get(key);
    taken.delete(key);
    if (key === ACCENT) accent = false;
    if (key === CANCEL) wiping = false;
    if (as === 'left') {
      held.delete(key);
      if (state.mode === 3 && bassOn.delete(key)) raw(13, key, 0);
      if (state.mode === 4 && chordOn.delete(key)) raw(14, key, 0);
      if (state.mode < 3 && !running && !held.size) hush();
    }
    return !!as;
  }

  // --- The buttons
  function finishRecording() {
    const [, , per, beats] = rhythm(), bar = per * beats;
    if (recording.length) { sequence = {events: recording, length: Math.max(bar, Math.ceil(count / bar) * bar)}; status(`${recording.length} chords stored. Press Play, then Start.`); }
    recording = null;
    lamp('sequencer', false);
  }
  const acts = {
    start: () => { part = 'main'; go(); },
    synchro: () => { if (!running) { armed = !armed; status(armed ? 'The rhythm starts with the next key on the left.' : ''); clearInterval(timer); if (armed) blink(); } },
    stop,
    intro: () => running ? big && !demo && !programming && (part = 'ending', step = 0) : go('intro'),
    fill: () => running ? (part = 'fill', step = 0) : go('fill'),
    percussion: () => { percussion = !percussion; status(percussion ? 'The keys on the right are drums now.' : ''); },
    program: () => {
      if (programming) return stop();
      const {[ACCENT]: marks, ...lines} = drumLines(), [, , per, beats] = rhythm();
      stop();
      custom = Object.fromEntries(Object.entries(lines).map(([key, line]) => [key, line.toLowerCase().padEnd(2 * per * beats, line.toLowerCase())]));
      if (marks) custom[ACCENT] = marks;
      programming = true;
      lamp('program', true);
      status('Tap the drum keys on the right in time. Clear starts empty, Stop or Program ends.');
      go();
    },
    clear: () => { if (programming) custom = {}; },
    play: () => { if (!custom) return status('Press Program first, and tap a pattern of your own.'); useCustom = true; if (programming) stop(); go(); },
    record: () => {
      if (recording) return stop();
      stop();
      if (state.mode !== 2) set('mode', 1);
      recording = [];
      armed = true;
      lamp('sequencer', true);
      blink();
      status('Play chords on the left keys. Record or Stop ends.');
    },
    replay: () => {
      if (!sequence) return status('Press Record first, and play some chords.');
      stop();
      replaying = armed = true;
      lamp('sequencer', true);
      blink();
      status('Press Start or any key to begin.');
    },
    demo: () => demo ? stop() : playSong(big ? 'tell' : 'mozart'),
    pitch: by => { setControl(7, Math.max(428, Math.min(452, values[7] + by))); status(`Tuning: A = ${values[7]} Hz`); },  // half a semitone either way
    tempo: by => { set('tempo', Math.max(20, Math.min(120, state.tempo + by))); status(`Tempo: ${2 * state.tempo}`); },
    midi: () => HOST ? status('In a music program, choose the MIDI keyboard there.') : $('connect').click(),
  };
  function playSong(id) {
    stop();
    before = {...state};
    const song = PSR_SONGS[id];
    useCustom = false;
    if (song.rhythm) set('rhythm', order.indexOf(song.rhythm));
    else if (rhythm()[2] !== 4) set('rhythm', order.indexOf('pops'));
    set('tempo', song.tempo / 2);
    set('voice', song.voice);
    if (song.score) { set('bassVoice', 1); set('chordVoice', 5); }
    set('bank', song.voice % 2);
    const events = readSong(song), chords = song.chords?.split(' ');
    demo = {id, events, chords, unit: song.unit, solo: !song.rhythm, place: 0, next: 0, length: chords ? chords.length * song.unit : Math.max(...events.map(([at, , long]) => at + long))};
    status(`Playing: ${song.title}`);
    go();
    refresh();
  }
  function blink() { if (armed) { lamp('tempo', true); setTimeout(() => lamp('tempo', false), 90); timer = setTimeout(blink, 30000 / state.tempo); } }
  const pressed = {start: () => running, synchro: () => armed && !replaying && !recording, percussion: () => percussion, program: () => programming, record: () => !!recording, replay: () => replaying, demo: () => !!demo, play: () => useCustom};
  const buttons = {};
  let songList;
  function refresh() {
    songList?.querySelectorAll('[data-id]').forEach(e => e.setAttribute('aria-pressed', demo?.id === e.dataset.id));
    for (const name in buttons) if (pressed[name]) buttons[name].setAttribute('aria-pressed', pressed[name]()); }

  // --- Drawing. Places are pixels of the two photographs, colours too. `X` and `Y` turn them into pixels here,
  // where the whole keyboard is 1500 wide. The panel is somewhat larger than life, so that it can be read:
  // the PSR-36 has narrower loudspeakers for it, the PSR-16 less empty space between its groups.
  const deck = div('deck'), strip = div('strip');
  const lay = (from, to) => v => { const i = Math.max(1, from.findIndex((x, k) => k && v <= x) + 0 || from.length - 1); return to[i - 1] + (v - from[i - 1]) * (to[i] - to[i - 1]) / (from[i] - from[i - 1]); };
  const X = big ? v => 180 + (v - 240) * 1.566 : lay([5, 27, 120, 142, 283, 311, 447, 476, 556, 561, 583, 617, 682, 708, 748, 779], [0, 34, 241, 262, 577, 606, 910, 936, 1115, 1126, 1176, 1208, 1353, 1376, 1466, 1500]);
  const Y = big ? v => 26 + (v - 165) * 1.58 : v => 40 + (v - 29) * 2.45;
  const put = (e, x, y, w, h, on = deck) => { Object.assign(e.style, {left: x + 'px', top: y + 'px', width: w + 'px', ...(h ? {height: h + 'px'} : {})}); on.append(e); return e; };
  const pen = make('canvas').getContext('2d');
  // Printed words, narrowed to the room they have. `x` is their left edge, or their middle.
  function text(words, x, y, room = 60, kind = '', {size = 8.8, weight = 400, middle = false, wide = 1} = {}, on = deck) {
    pen.font = `${weight} ${size}px Arial, Helvetica, sans-serif`;
    const width = pen.measureText(words).width, squeeze = Math.min(wide, room / width), e = make('div', {className: 'lab ' + kind, textContent: words});
    Object.assign(e.style, {fontSize: size + 'px', fontWeight: weight, transform: `scaleX(${squeeze.toFixed(3)})`, transformOrigin: middle ? 'center' : 'left'});
    return put(e, middle ? x - width / 2 - 1 : x, y - size / 2, width + 2, size, on);
  }
  const powered = () => on || (status('Slide Power on first.'), false);
  // A flat bar in a black slot
  function button(name, label, colour, x, y, w, act, on = deck, h = big ? 7.5 : 8.5) {
    const e = make('button', {className: 'psr-button ' + colour, title: label, onclick: () => { if (!powered()) return; start(); act ? act() : acts[name](); refresh(); }});
    e.setAttribute('aria-label', label);
    if (pressed[name]) buttons[name] = e;
    return put(e, x, y - h / 2, w, h, on);
  }
  // A slider. `x`, `top` and `bottom` are its slot and `mark` its lowest mark, in photo pixels. The marks are `gap` apart.
  // On the PSR-36 the line at the top of the cap points at them, on the PSR-16 the middle of the cap.
  const gap = big ? 6.7 : 6.3;
  function slide(title, x, top, bottom, mark, count, value, act, {from = 0, line = '', marks = count} = {}) {
    const input = make('input', {type: 'range', min: from, max: from + count - 1, value}), cap = div('cap ' + line), e = div('slot', cap, input);
    const y0 = Y(top), height = Y(bottom) - y0, step = (Y(1) - Y(0)) * gap * (marks - 1) / (count - 1), size = big ? Y(bottom) - Y(mark) : 34, rest = big ? height - size : Y(mark) - y0 - size / 2, point = big ? 1 : size / 2;
    input.setAttribute('aria-label', title);
    e.title = title;
    cap.style.height = size + 'px';
    const show = v => { input.value = v; cap.style.top = rest - (input.value - from) * step + 'px'; };
    const move = v => { v = Math.max(from, Math.min(from + count - 1, Math.round(v))); if (v !== +input.value) { show(v); act(v); } };
    input.oninput = () => { show(+input.value); act(+input.value); };
    let hold = null;
    e.onpointerdown = event => {
      if (event.button) return;
      event.preventDefault();
      e.setPointerCapture(event.pointerId);
      const box = e.getBoundingClientRect(), scale = box.height / height, y = (event.clientY - box.top) / scale, top = parseFloat(cap.style.top), was = +input.value;
      if (y < top || y > top + size) move(count === 2 ? 2 * from + 1 - was : from + (rest + point - y) / step);  // beside the cap: it comes along
      hold = {y: event.clientY, value: +input.value, scale, was, still: true};
    };
    e.onpointermove = event => { if (!hold) return; const by = (hold.y - event.clientY) / hold.scale; if (Math.abs(by) > 2) hold.still = false; if (!hold.still) move(hold.value + by / step); };
    e.onpointerup = e.onpointercancel = event => {
      if (hold?.still && count === 2 && hold.value === hold.was && event.type === 'pointerup') move(2 * from + 1 - hold.was);  // a click flips a switch
      hold = null;
    };
    put(e, X(x), y0, big ? 17 : 14, height);
    show(value);
    return show;
  }
  const setting = (name, title, x, top, bottom, mark, count, options = {}) => watch(name, slide(title, x, top, bottom, mark, count, state[name], v => { set(name, v); if (name === 'mode') { hush(); chord = null; } }, options));
  const volume = (name, title, x, top, bottom, mark) => watch(name, slide(title, x, top, bottom, mark, 128, state[name], v => set(name, v), {marks: 5}));
  const master = (x, top, bottom, mark) => {
    const [, , min, max] = CONTROLS.find(c => c[1] === 0), show = slide('Master volume', x, top, bottom, mark, max - min + 1, values[0], v => setControl(0, v), {from: min, marks: 5});
    (dials[0] ??= []).push(show);
  };
  const power = (x, top, bottom, mark) => slide('Power', x, top, bottom, mark, 2, 1, v => {
    if (!v) { for (const [key, sources] of Object.entries(holders)) if (sources.size && !taken.has(+key)) raw(0, +key, 0); stop(); percussion = useCustom = false; }
    on = !!v;
    for (const part of [deck, strip]) part.classList.toggle('dead', !on);
    refresh();
  }, {line: 'pink'});
  const light_ = (name, x, y) => put(lamps[name] = div('led'), X(x), Y(y), big ? 13 : 11, 5);
  const choices = (words, x, mark, room, first = 0) => words.forEach((word, i) => { const y = Y(mark - gap * (i + first)); if (big) put(div('point'), X(x) - 5, y - 1, 3, 2); else put(div('rule teal'), X(x), y + 4, room, 1); text(word.toUpperCase(), X(x), y, room, 'mark', {size: 8.3}); });
  const scale = (x, mark, width) => { for (let i = 0; i < 5; i++) put(div('rule ' + (big ? 'tick' : 'teal')), X(x), Y(mark - gap * i), width, 1); text('MAX', X(x), Y(mark - gap * 4) - 6, width, 'mark', {size: 7}); text('MIN', X(x), Y(mark) + 7, width, 'mark', {size: 7}); };
  const voices = place => PSR_VOICES.forEach(([upper, lower], i) => {
    const [x, y] = place(i), room = big ? 44 : 42;
    const e = button('voice' + i, `${upper} / ${lower}`, 'green', x, y, big ? 33 : 35, () => { set('voice', 2 * i + (state.bank ? 1 : 2)); if (demo) before.voice = state.voice; });
    const a = text(upper.toUpperCase(), x, y - (big ? 16.3 : 17), room, 'upper', {size: 8.2}), b = text(lower.toUpperCase(), x, y - (big ? 8.7 : 9.3), room, 'lower', {size: 8.2});
    watch('voice', v => { const mine = Math.ceil(v / 2) === i + 1; e.setAttribute('aria-pressed', mine); a.classList.toggle('chosen', mine && v % 2 === 1); b.classList.toggle('chosen', mine && v % 2 === 0); });
  });
  const rhythms = place => order.forEach((id, i) => {
    const [label, speed] = PSR_RHYTHMS[id], [x, y] = place(i);
    const e = button('rhythm' + i, label, 'blue', x, y, big ? 32 : 34, () => {
      if (demo && PSR_RHYTHMS[id][3] !== rhythm()[3]) return status('As the guide says: three beats and four do not fit together. Choose another rhythm.');
      if (demo) demo.solo = false;
      if (PSR_RHYTHMS[id][2] !== rhythm()[2] || PSR_RHYTHMS[id][3] !== rhythm()[3]) { if (programming) return; custom = null; step = 0; }
      useCustom = false;
      set('rhythm', i);
      if (!running || !demo) set('tempo', speed / 2);
      if (demo) before.rhythm = i;
    });
    const print = text(label.toUpperCase(), x, y - (big ? 10 : 11), big ? 44 : 40, 'mark');
    watch('rhythm', v => { e.setAttribute('aria-pressed', v === i); print.classList.toggle('chosen', v === i); });
  });
  const hold = (e, act) => {  // held down, it goes on
    let again;
    e.onpointerdown = () => { again = setTimeout(function more() { act(); again = setTimeout(more, 70); }, 450); };
    e.onpointerup = e.onpointerleave = e.onpointercancel = () => clearTimeout(again);
    return e;
  };
  const arrows = (name, x, y, low, w, label, colour = 'cream') => {
    [1, -1].forEach((by, i) => hold(button(name + by, `${label} ${by > 0 ? 'up' : 'down'}`, colour, X(x), Y(i ? low : y), w, () => acts[name](by)), () => on && acts[name](by)));
    [1, -1].forEach(by => put(div('arrow' + (by < 0 ? ' down' : '')), X(x), (Y(y) + Y(low)) / 2 - (by > 0 ? 7 : -2), 6, 5));
  };
  const bankSwitch = (x, top, bottom, mark) => watch('bank', slide('Upper or lower voices', x, top, bottom, mark, 2, state.bank, v => { set('bank', v); set('voice', 2 * Math.ceil(state.voice / 2) - v); }));
  const onOff = (x, top, bottom, mark, line = '') => watch('synthesizer', slide('Digital Synthesizer', x, top, bottom, mark, 2, 0, v => set('synthesizer', v), {line}));
  // The pale plates between the synthesizer's sliders, with the marks of the slider before them
  const plate = (x, top, bottom, mark, words, width) => { const e = put(div('plate'), X(x), Y(top), width, Y(bottom) - Y(top)); words.forEach((word, i) => { const y = Y(mark - gap * i) - Y(top); put(div('rule dark'), 0, y, words.length > 2 ? width : 3, 1, e); text(word, width / 2, y + (words.length > 2 ? 5 : 0), width - 5, 'ink', {size: 7, middle: true}, e); }); };
  // The model's name: broad letters with a line inside
  const LETTERS = {P: 'M3 24V3H22Q26 3 26 6V11Q26 14 22 14H9', S: 'M27 3H7Q3 3 3 6V9Q3 12.5 7 12.5H23Q27 12.5 27 16V18Q27 21.5 23 21.500H1', R: 'M3 24V3H23Q27 3 27 6V10Q27 13.5 23 13.500H10L27 23', 3: 'M0 3H22Q26 3 26 6V18Q26 21.5 22 21.500H0M5 12.500H25',
    6: 'M27 3H7Q3 3 3 7V18Q3 21.5 7 21.500H23Q27 21.5 27 18V15.500Q27 12.5 23 12.500H4', 1: 'M0 3H4Q7 3 7 6V24', '-': 'M0 12.500H7'};
  function logo(digits, x, y, width) {
    let at = 0;
    const drawn = [...'PSR-' + digits].map(c => { const path = `<g transform="translate(${at})"><path d="${LETTERS[c]}"/>${c === '-' ? '' : `<path class="inner" d="${LETTERS[c]}"/>`}</g>`; at += {'-': 12, 1: 14, 3: 31}[c] ?? 32; return path; }).join('');
    const e = make('div', {className: 'logo', innerHTML: `<svg viewBox="-1 0 ${at} 25" preserveAspectRatio="none" fill="none">${drawn}</svg>`});
    return put(e, X(x), Y(y), width, width * 25 / at * (big ? 1 : .98));
  }

  if (big) {
    put(div('grille'), 0, 0, 176, Y(333)); put(div('grille'), 1324, 0, 176, Y(333));
    put(div('panel-top'), 180, 0, 1140, 24); put(div('face'), 180, 24, 1140, Y(333) - 24);
    text('YAMAHA', X(253), Y(178), 84, 'yamaha', {size: 23, weight: 700, wide: .86}); logo('36', 315, 171.5, 241);
    light_('power', 253, 200); text('POWER', X(253), Y(208), 40, 'khaki'); text('MASTER', X(277), Y(207), 40, 'khaki'); text('VOLUME', X(277), Y(213), 40, 'khaki');
    power(254, 227, 319, 288); choices(['OFF', 'ON'], 267, 288, 13); master(277.5, 227, 319, 288); scale(289, 288, 15);
    text('AUTO BASS CHORD', X(320), Y(207.5), 120, 'khaki', {size: 9.5});
    text('PATTERN VARIATION', X(341), Y(215), 66, 'khaki', {size: 8}); text('VOICE VARIATION', X(396), Y(215), 66, 'khaki', {size: 8});
    [['VOLUME', 320], ['BASS', 343], ['CHORD', 367], ['BASS', 390], ['CHORD', 425], ['MODE', 459]].forEach(([word, x]) => text(word, X(x), Y(222), 30, 'khaki', {size: 8}));
    const numbers = ['1', '2', '3', '4', '5', '6', '7', '8'];
    volume('abcVolume', 'Auto Bass Chord volume', 320, 227, 319, 288); scale(332, 288, 13);
    setting('bassPattern', 'Bass pattern', 343.5, 227, 319, 288, 8); choices(numbers, 357.5, 288, 8);
    setting('chordPattern', 'Chord pattern', 366.5, 227, 319, 288, 8); choices(numbers, 380.5, 288, 8);
    setting('bassVoice', 'Bass voice', 390, 227, 319, 288, 8, {from: 1}); choices(PSR_BASSES, 404.5, 288, 27);
    setting('chordVoice', 'Chord voice', 424.5, 227, 319, 288, 8, {from: 1}); choices(PSR_CHORDS, 439, 288, 26);
    setting('mode', 'Auto Bass Chord mode', 458.5, 227, 319, 288, 5); choices(PSR_MODES, 473, 288, 49);
    text('RHYTHM', X(515), Y(173), 60, 'khaki', {size: 9.5});
    text('VOLUME', X(515), Y(222), 30, 'khaki', {size: 8}); text('VARIATION', X(538), Y(222), 38, 'khaki', {size: 8});
    volume('drumVolume', 'Rhythm volume', 516, 227, 319, 288); scale(528, 288, 13);
    setting('variation', 'Rhythm variation', 539, 227, 319, 288, 5); choices(numbers.slice(0, 5), 552.5, 288, 8);
    text('CUSTOM', X(566), Y(201), 40, 'teal', {weight: 700}); text('DRUMMER', X(566), Y(206.5), 40, 'teal', {weight: 700}); light_('program', 567, 213.5);
    [['program', 'PROGRAM', 219, 230.5], ['clear', 'CLEAR', 233.5, 247.8], ['play', 'PLAY', 250.7, 265.2]].forEach(([name, label, top, y]) => { put(div('plate'), X(566.5), Y(top), 34, Y(y) - Y(top) + 4); text(label, X(567.5), Y(y - 6), 30, 'ink', {size: 7.5}); button(name, label, 'green', X(567), Y(y), 32); });
    light_('tempo', 567, 284); text('TEMPO', X(567), Y(293), 40, 'khaki'); arrows('tempo', 567, 300, 317.3, 32, 'Tempo');
    put(div('pcm'), X(597), Y(172.5), 81, 11);
    text('PCM/STEREO', X(597) + 40.5, Y(176), 74, 'badge', {size: 9, weight: 700, middle: true, wide: 1.3});
    rhythms(i => [X(598 + Math.floor(i / 8) * 31), Y(196 + i % 8 * 17.330)]);
    text('ORCHESTRA', X(679), Y(173), 80, 'khaki', {size: 9.5});
    [['DUET', 747], ['SUSTAIN', 768.5], ['SELECT', 793]].forEach(([word, x]) => text(word, X(x), Y(189), 34, 'khaki', {size: 8}));
    const upper = (name, title, x, count) => setting(name, title, x, 194, 241, 210, count);
    upper('duet', 'Duet', 747, 2); choices(['OFF', 'ON'], 760.5, 210, 14); upper('sustain', 'Sustain', 770, 3); choices(['OFF', '1', '2'], 783.5, 210, 14); bankSwitch(793, 194, 241, 210);
    put(div('bank silver'), X(807), Y(210 - gap) - 2, 15, 4); put(div('bank gold'), X(807), Y(210) - 2, 15, 4);
    text('DIGITAL SYNTHESIZER', X(679), Y(248), 196, 'teal', {size: 11, weight: 800, wide: 1.450});
    onOff(677.5, 259, 319, 288, 'teal-line'); plate(689, 259, 319, 288, ['OFF', 'ON'], 17);
    ['spectrum', 'brilliance', 'envelope', 'vibrato', 'detune'].forEach((name, i) => { const x = 700.5 + i * 22.6; setting(name, name[0].toUpperCase() + name.slice(1), x, 259, 319, 288, 5, {from: 1, line: 'teal-line'}); text(name.toUpperCase(), X(x) + 8.5, Y(255.5), 33, 'teal', {size: 7.5, middle: true}); if (i < 4) plate(x + 11.3, 259, 319, 288, numbers.slice(0, 5), 17); else choices(numbers.slice(0, 5), x + 14, 288, 6); });
    voices(i => [X(821.5 + Math.floor(i / 8) * 31.5), Y(196 + i % 8 * 17.330)]);
    text('CHORD SEQUENCER', X(904), Y(173), 92, 'khaki', {size: 9.5}); light_('sequencer', 905, 179.5);
    text('RECORD', X(905), Y(188.5), 34, 'mark'); button('record', 'Record chords', 'red', X(905), Y(195), 33); text('PLAY', X(936), Y(188.5), 34, 'mark'); button('replay', 'Play the recorded chords', 'green', X(936), Y(195), 33);
    put(div('rule groove'), X(902), Y(246), 86, 1);
    text('MIDI', X(903), Y(275.5), 34, 'khaki'); button('midi', 'Connect a MIDI keyboard', 'blue', X(903), Y(282.5), 33); text('DEMONSTRATION', X(934), Y(275.5), 50, 'khaki'); button('demo', 'Demonstration', 'amber', X(934), Y(282.5), 33);
    text('PITCH', X(903), Y(293), 34, 'khaki'); arrows('pitch', 903, 300, 317.3, 33, 'Pitch');
    for (const [x, top] of [[304, 216], [506, 166], [663, 166], [887.5, 166]]) put(div('rule groove'), X(x), Y(top), 1, Y(331) - Y(top));
    text('AUTO BASS CHORD', 82, 9, 70, 'mark', {size: 7.5}, strip);
    [['fill', 'FILL IN', 'amber', 324], ['synchro', 'SYNCHRO START', 'cream', 393], ['start', 'START', 'cream', 462], ['stop', 'STOP', 'red', 517], ['intro', 'INTRO/ENDING', 'amber', 568], ['percussion', 'KEYBOARD PERCUSSION', 'green', 628]].forEach(([name, label, colour, x], i, all) => {
      button(name, label, colour, x * 1.255, 11, 25, null, strip);
      text(label, x * 1.255 + 30, 11, ((all[i + 1]?.[3] ?? 720) - x) * 1.255 - 36, 'mark', {size: 8}, strip);
    });
  } else {
    put(div('rest'), X(142), 9, X(640) - X(142), 14);
    text('YAMAHA', X(27.5), Y(28), 110, 'yamaha', {size: 24, weight: 700, wide: .86}); logo('16', 27, 34.5, 199);
    ['32 PRESET VOICES', 'FM DIGITAL SYNTHESIZER', '16 RHYTHMS', 'CHORD SEQUENCER'].forEach((words, i) => { put(div('bead'), X(26), Y(70 + i * 5) - 2.5, 5, 5); text(words, X(30.5), Y(70 + i * 5), 130, 'mark', {size: 8}); });
    const T = 44.5, B = 86.5, M = 77.6;
    light_('power', 142, 34); text('POWER', X(141), Y(41.5), 24, 'mark', {size: 7.5}); text('MASTER VOLUME', X(154.5), Y(41.5), 52, 'mark', {size: 7.5});
    power(142, T, B, M); choices(['OFF', 'ON'], 149.2, M, 12); master(156, T, B, M); scale(163.5, M, 13);
    text('AUTO BASS CHORD', X(199), Y(34), 110, 'teal', {size: 9, weight: 700});
    [['VOLUME', 197.5, 27], ['BASS VOICE', 211.5, 41], ['CHORD VOICE', 232, 41], ['MODE', 253.5, 34]].forEach(([word, x, room]) => text(word, X(x), Y(41.5), room, 'mark', {size: 7.5}));
    volume('abcVolume', 'Auto Bass Chord volume', 198, T, B, M); scale(205, M, 12);
    setting('bassVoice', 'Bass voice', 212, T, B, M, 5, {from: 1}); choices(PSR_BASSES.slice(0, 5), 219.2, M, 27);
    setting('chordVoice', 'Chord voice', 232.5, T, B, M, 5, {from: 1}); choices(PSR_CHORDS.slice(0, 5), 239.7, M, 28);
    setting('mode', 'Auto Bass Chord mode', 253.5, T, B, M, 4); choices(PSR_MODES.slice(0, 4), 261, M, 49);
    text('RHYTHM', X(311), Y(34), 60, 'teal', {size: 9, weight: 700}); light_('tempo', 330, 33);
    const row = i => Y(48.2 + i * 11.6), cell = (column, i) => [X(311.3 + column * 20.350), row(i)], places = [...Array(6).keys()].map(c => [c, 0]).concat([...Array(5).keys()].map(c => [c, 1]), [...Array(5).keys()].map(c => [c, 2]));
    rhythms(i => cell(...places[i]));
    text('TEMPO', cell(5, 1)[0], row(1) - 11, 34, 'mark'); arrows('tempo', 413, 59.8, 71.4, 34, 'Tempo', 'olive');
    [['synchro', 'SYNCHRO START', 'cream', 0], ['start', 'START', 'cream', 1], ['stop', 'STOP', 'red', 2], ['intro', 'INTRO', 'amber', 4], ['fill', 'FILL IN', 'amber', 5]].forEach(([name, label, colour, c]) => { const [x, y] = cell(c, 3); button(name, label, colour, x, y, 34); text(label, x, y - 11, 42, 'mark'); });
    text('VOLUME', X(434), Y(41.5), 27, 'mark', {size: 7.5}); volume('drumVolume', 'Rhythm volume', 434.5, T, B, M); scale(441.7, M, 12);
    text('ORCHESTRA', X(476), Y(34), 80, 'teal', {size: 9, weight: 700});
    voices(i => [X(477) + i % 4 * 46.5, row(Math.floor(i / 4))]);
    text('SELECT', X(561), Y(41.5), 27, 'mark', {size: 7.5}); text('SUSTAIN', X(574.5), Y(41.5), 29, 'mark', {size: 7.5});
    bankSwitch(561.5, T, B, M); put(div('bank green'), X(561.5) + 16, Y(M - gap) - 2, 11, 4); put(div('bank silver'), X(561.5) + 16, Y(M) - 2, 11, 4);
    setting('sustain', 'Sustain', 574.5, T, B, M, 3); choices(['OFF', '1', '2'], 581.7, M, 15);
    text('DIGITAL SYNTHESIZER', X(617), Y(33.5), 146, 'teal', {size: 9.5, weight: 800, wide: 1.3});
    onOff(617, T, B, M); plate(624, T, B, M, ['OFF', 'ON'], 15);
    ['spectrum', 'brilliance', 'envelope', 'vibrato'].forEach((name, i) => { const x = 631.7 + i * 14.2; setting(name, name[0].toUpperCase() + name.slice(1), x, T, B, M, 5, {from: 1}); text(name.toUpperCase(), X(x) + 7, Y(41), 30, 'teal', {size: 7.5, middle: true}); if (i < 3) plate(x + 7, T, B, M, ['1', '2', '3', '4', '5'], 15); else choices(['1', '2', '3', '4', '5'], x + 7.5, M, 6); });
    text('CHORD SEQUENCER', X(708), Y(33.5), 78, 'teal', {size: 9, weight: 700});
    text('RECORD', X(709), row(0) - 11, 38, 'mark'); button('record', 'Record chords', 'red', X(709), row(0), 39); text('PLAY', X(730), row(0) - 11, 38, 'mark'); button('replay', 'Play the recorded chords', 'green', X(730), row(0), 39); light_('sequencer', 746, 32.5);
    put(div('rule groove'), X(711), Y(58.5), 72, 1);
    text('PITCH', X(709), row(2) - 12, 38, 'mark'); arrows('pitch', 709, 71.4, 83, 39, 'Pitch', 'olive'); text('DEMONSTRATION', X(730), row(3) - 11, 46, 'mark'); button('demo', 'Demonstration', 'amber', X(730), row(3), 39);
  }
  // A small plate with the songs. A click brings it close.
  const own = big ? 'tell' : 'mozart', extra = Object.keys(PSR_SONGS).filter(id => id !== own), title = id => PSR_SONGS[id].title.toUpperCase();
  const small = make('button', {className: 'songs', title: 'Songs: click to see them larger', onclick: () => songList.showModal()}, make('b', {textContent: 'SONGS'}), ...[own, ...extra].map(id => make('i', {textContent: title(id)})));
  small.setAttribute('aria-label', 'Songs');
  if (big) put(small, X(901), Y(204), 88, 58); else put(small, X(84), Y(62), 74, 60);
  $('songs')?.remove();
  const row_ = id => { const e = make('button', {onclick: () => { if (!powered()) return; start(); if (demo?.id === id) stop(); else playSong(id); }}, make('b', {textContent: PSR_SONGS[id].title}), make('small', {textContent: PSR_SONGS[id].by})); e.dataset.id = id; return e; };
  const close = make('button', {textContent: 'Close', className: 'close', onclick: () => songList.close()});
  songList = make('dialog', {id: 'songs', className: big ? '' : 'sixteen', onclick: event => { if (event.target === songList) songList.close(); }}, make('div', {},
    make('h2', {textContent: `PSR-${model} songs`}), make('h3', {textContent: 'Built into the real one (Demonstration)'}), row_(own),
    ...(big ? [make('h3', {textContent: 'Taught in its owner’s guide'}), row_('sleeves')] : []),
    make('h3', {textContent: 'More songs'}), ...extra.filter(id => !big || id !== 'sleeves').map(row_), close));
  songList.setAttribute('aria-label', 'Songs');
  document.body.append(songList);
  // Over the keys: the accompaniment's note names, and on the PSR-36 pictures of the drums
  const PICTURES = {bongo: '<path d="M2 6l1 6h4l1-6M10 5l1 7h5l1-7"/><ellipse cx="5" cy="5.5" rx="3" ry="1.5"/><ellipse cx="13.5" cy="4.5" rx="3.5" ry="1.7"/>', conga: '<path d="M2 4q0 5 1.5 9h3Q8 9 8 4M10 3q0 6 1.5 10h4Q17 9 17 3"/><ellipse cx="5" cy="3.5" rx="3" ry="1.3"/><ellipse cx="13.5" cy="2.7" rx="3.5" ry="1.5"/>',
    bass: '<circle cx="11" cy="7.5" r="5.5"/><circle cx="11" cy="7.5" r="3.7"/><path d="M1 11l5-3" stroke-width="1.5"/>', tom: '<ellipse cx="6" cy="4.5" rx="5" ry="2"/><path d="M1 4.500V10q5 4 10 0V4.5"/>', snare: '<ellipse cx="9" cy="6" rx="6.5" ry="2"/><path d="M2.5 6v4q6.5 4 13 0V6M3 1l7 4.500M16 1L9.5 5.5"/>', snare2: '<ellipse cx="7" cy="6" rx="5.5" ry="2"/><path d="M1.5 6v4q5.5 3.5 11 0V6M2 1l6 4.5"/>',
    timbale: '<path d="M1 4h7v6H1zM10 3h8v8h-8zM4.5 10v4M14 11v3"/>', rim: '<ellipse cx="9" cy="8" rx="7" ry="2.3"/><path d="M2 8v3q7 4 14 0V8M1 4l15 3" stroke-width="1.3"/>', closed: '<path d="M2 6.500q7-3 14 0zM2 7.500q7 3 14 0zM9 2v2.500M9 9.500V14"/>', open: '<path d="M2 4.500q7-3 14 0zM2 9q7 3 14 0zM9 1v1.500M9 11v3"/>', bell: '<path d="M6 3h6l3 9H3zM9 1v2"/>', ride: '<path d="M1.5 5.500q7.5-3.5 15 0-7.5 2-15 0zM9 2v2M9 6.500V14M5 14l4-3 4 3"/>', cymbal: '<path d="M1 8L13 3.500Q9 8.5 1 8zM8 6.500V14"/>',
    claves: '<path d="M2 11L15 4M3 4l13 7" stroke-width="2"/>', triangle: '<path d="M14 11.500L9 2.5 3.5 12H12"/>', shaker: '<rect x="2" y="4" width="14" height="6" rx="3"/><path d="M5 6h0M8 8h0M11 6h0M13 8h0" stroke-width="1.5"/>', tambourine: '<circle cx="9" cy="7.5" r="5.5"/><path d="M4 4l1.5 1.500M14 4l-1.5 1.500M4 11l1.5-1.500M14 11l-1.5-1.5" stroke-width="1.6"/>', clap: '<path d="M4 13V7l2-5 1.5.5L7 6l4-3.5 1 1L9.5 7l5-2 .5 1.300L11 9l3 .5-.5 1.500L9 13z"/>'};
  const DRAWN = ['bongo', 'bass', 'tom3', 'bongo', 'tom2', 'conga', 'tom1', 'snare', 'conga', 'snare2', 'timbale', 'rim', 'timbale', 'closed', 'open', 'bell', 'ride', 'bell', 'cymbal2', 'cymbal1', 'claves', 'triangle', 'shaker', 'tambourine', 'clap'];
  const mark = (key, content, title) => { const e = map[key], label = make('div', {className: 'over', innerHTML: content, title}); label.style.left = (key < 70 ? parseFloat(e.style.left) + parseFloat(e.style.width) / 2 : 56.2 + (key - 70) * 1.643) + '%'; return label; };  // the drums are evenly spaced, not over the middles of their keys
  const picture = name => { const [, kind, number] = name.match(/^(snare2|\D+)(\d?)$/); return `<svg viewBox="0 0 18 15">${PICTURES[kind]}${number ? `<text x="13" y="13">${number}</text>` : ''}</svg>`; };
  strip.append(div('marks', ...[36, 38, 40, 41, 43, 45, 47, 48, 50, 52, 53].map(key => mark(key, 'C D EF G A B'[key % 12], 'Auto Bass Chord')),
    ...(big ? [mark(54, '▼', 'The accompaniment ends here'), ...DRAWN.map((name, i) => mark(70 + i, picture(name), PSR_DRUMS[i])), mark(ACCENT, '&gt;', 'Accent'), mark(CANCEL, '<small>CANCEL</small>', 'Cancel')] : [mark(54, '<b>┐ AUTO BASS CHORD</b>', 'The accompaniment ends here')])));
  lamps.power.classList.add('lit');
  refresh();
  return {deck, strip, play, release, stop, state, set, acts, sync: () => Object.keys(PSR_CC).forEach(tell),
    restore: (cc, value) => { const name = Object.keys(PSR_CC).find(name => PSR_CC[name] === cc); if (name) { state[name] = value; show(name); } }};
}
