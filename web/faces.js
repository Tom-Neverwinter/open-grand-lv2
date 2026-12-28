// The look of each instrument, after its real counterpart. Everything drawn as a control works.
// Whatever plays a note is a .key with its MIDI number in data-key, so mouse, touch, letters,
// MIDI and songs treat a string, a bar or a tine just like a piano key.
const isBlack = key => [1, 3, 6, 8, 10].includes(key % 12);
const div = (className, ...children) => make('div', {className}, ...children);
const art = (html, className = 'art') => make('div', {className, innerHTML: html});
const at = (e, left, top, width, height) => {
  Object.assign(e.style, {left: left + '%', top: top + '%', width: width + '%', height: height + '%'});
  return e;
};
function sounding(map, key, className, extra = {}) {
  const e = make('div', {className: 'key ' + className}, make('span'));
  e.dataset.key = key;
  Object.assign(e.dataset, extra);
  map[key] ??= e;
  return e;
}

// --- Knobs, sliders and pedals. Each is a real range input or button under its drawing.
let dials = {};  // by control index, or 'vibrato'. The page calls them when a value changes
function dial(kind, label, index) {
  const vibrating = index === 'vibrato', c = vibrating ? null : CONTROLS.find(c => c[1] === index);
  const [min, max, step] = vibrating ? [0, 127, 1] : c.slice(2, 5);
  const input = make('input', {type: 'range', min, max, step});
  input.setAttribute('aria-label', label);
  const e = make('label', {className: kind}, div('dial', input), make('b', {textContent: label}));
  const show = value => { input.value = value; e.style.setProperty('--at', (value - min) / (max - min)); };
  (dials[index] ??= []).push(show);
  show(vibrating ? 0 : values[index]);
  input.oninput = () => vibrating ? vibrato(+input.value) : setControl(index, +input.value);
  return e;
}
const knob = (label, index) => dial('knob', label, index);
// A control of the instrument's own panel, moved by a MIDI controller. The engine forgets it with the instrument.
function own(kind, label, index, max, start, scale = 1) {
  const cc = +index.slice(2), input = make('input', {type: 'range', min: 0, max, step: 1});
  input.setAttribute('aria-label', label);
  const e = make('label', {className: kind}, div('dial', input), make('b', {textContent: label}));
  const show = value => { input.value = Math.round(value / scale); e.style.setProperty('--at', input.value / max); };
  (dials[index] ??= []).push(show);
  show(start * scale);
  input.oninput = () => { show(input.value * scale); globalThis.start(); send({midi: [0xb0, cc, input.value * scale]}); };
  input.ondblclick = () => { input.value = start; input.oninput(); };
  return e;
}
const panelKnob = (label, index, start = 64) => String(index).startsWith('cc') ? own('knob', label, index, 127, start) : dial('knob', label, index);
function lever(label, index, names, start) {
  const e = own('lever80', label, index, names.length - 1, start, Math.floor(127 / (names.length - 1))), input = e.querySelector('input');
  const say = () => input.setAttribute('aria-valuetext', names[input.value]);
  dials[index].push(say);
  input.addEventListener('input', say);  // after oninput
  say();
  return e;
}
function foot(cc, name) {
  const e = make('button', {className: 'foot', title: name});
  e.dataset.cc = cc;
  e.setAttribute('aria-label', name);
  e.setAttribute('aria-pressed', false);
  e.onclick = () => {
    const on = e.getAttribute('aria-pressed') !== 'true';
    if (cc === 64) return pedal(on ? 127 : 0);
    e.setAttribute('aria-pressed', on);
    start();
    send({midi: [0xb0, cc, on ? 127 : 0]});
  };
  return e;
}
const three = () => div('feet', foot(67, 'Soft pedal'), foot(66, 'Sostenuto pedal'), foot(64, 'Sustain pedal'));
const two = () => div('feet', foot(67, 'Soft pedal'), foot(64, 'Sustain pedal'));

// --- Instruments with a keyboard
// A real white key is 23.5 mm wide and shows 150 mm of its length: `ratio` is length over width.
// `left` and `right` are the parts of the case beside the keys, in % of its width.
function clavier(map, first, last, ratio) {
  const place = div('keys');
  keyboard(place, map, first, last, 0, true);
  place.style.aspectRatio = whites(first, last) / ratio;
  return place;
}
const whites = (first, last) => Array.from({length: last - first + 1}, (_, i) => +!isBlack(first + i)).reduce((a, b) => a + b);
// One string, hammer or reed above every key. It moves when the key sounds.
function above(map, first, last, className, left = 0, right = left) {
  const place = div('wires'), count = whites(first, last);
  let white = 0;
  place.style.left = left + '%';
  place.style.right = right + '%';
  for (let key = first; key <= last; key++) {
    const e = div(key < 45 ? 'wire bass' : 'wire');
    e.style.left = (isBlack(key) ? white : white++ + .5) * 100 / count + '%';
    map[key].twin = e;
    place.append(e);
  }
  return div(className, place);
}
const name = (text, className = 'name') => div(className, text);
function piano(first, last, {left = 0, right = left, ratio = 6.4}, build) {
  const count = whites(first, last), part = 1 - (left + right) / 100;
  return {first, last, wide: count / part, widest: count * 30 / part, build(stage, map) {
    const keys = clavier(map, first, last, ratio), block = width => { const e = div('cheek'); e.style.width = width + '%'; return e; };
    stage.append(...build(map, div('row', block(left), keys, block(right))));
  }};
}

const GRAND = piano(21, 108, {left: 6}, (map, keys) => [above(map, 21, 108, 'strings plate', 6), div('felt'), div('fall', name('Open Grand')), keys, div('slip'), three()]);
const UPRIGHT = piano(21, 108, {left: 6}, (map, keys) => [
  div('front', div('panel-wood'), div('panel-wood desk', name('Old Upright')), div('panel-wood')), div('fall'), keys, div('slip'), two()]);
const HONKY = piano(21, 108, {left: 6}, (map, keys) => [
  div('front', above(map, 21, 108, 'strings tacks', 6)), div('fall', name('Honky-Tonk Saloon')), keys, div('slip'), two()]);
const FORTE = piano(29, 89, {left: 5, ratio: 5.8}, (map, keys) => [above(map, 29, 89, 'strings board', 5), div('fall', name('Fortepiano · Wien')), keys, div('slip'),
  div('feet knees', foot(64, 'Knee lever: lifts the dampers'), foot(67, 'Knee lever: moderator'))]);
const HARPSICHORD = piano(29, 89, {left: 5, ratio: 5.4}, (map, keys) => [above(map, 29, 89, 'strings painted', 5), div('fall', name('MUSICA LÆTITIÆ COMES')), keys, div('slip')]);
// The strings of a clavichord run across, and its keys take only the left half of the case.
const CLAVICHORD = piano(36, 84, {left: 7, right: 38, ratio: 5.6}, (map, keys) => {
  const lines = div('across');
  for (let key = 36; key <= 84; key++) { const e = map[key].twin = div('line'); e.style.top = 4 + (key - 36) * 92 / 48 + '%'; lines.append(e); }
  keys.lastChild.classList.add('soundboard');
  return [lines, keys, div('slip')];
});
const TOY = piano(60, 96, {left: 4, ratio: 4.8}, (map, keys) => [
  art('<svg viewBox="0 0 400 120" preserveAspectRatio="none"><path d="M0 120V44C0 14 40 6 110 6c90 0 90 44 170 48 60 3 120-6 120 34v32z" fill="#e0342f"/><path d="M12 120V50c0-24 36-32 98-32 82 0 86 44 168 48 56 3 110-6 110 26v28z" fill="#ffd23f"/></svg>', 'art toplid'),
  above(map, 60, 96, 'strings rods', 4), div('fall', name('Toy Piano')), keys, div('slip')]);
const CELESTA = piano(60, 108, {left: 14}, (map, keys) => [div('front', div('panel-wood'), div('panel-wood desk', name('Celesta')), div('panel-wood')), div('fall'), keys, div('slip'), div('feet', foot(64, 'Sustain pedal'))]);
// --- Three electric pianos drawn after photographs: the case is one picture, the working controls lie on it.
// Grained vinyl: light on a bumpy surface, as a tile that repeats without a seam.
const grain = (size, fine, shine) => 'data:image/svg+xml,' + encodeURIComponent(`<svg xmlns="http://www.w3.org/2000/svg" width="${size}" height="${size}"><filter id="g" x="0" y="0" width="1" height="1"><feTurbulence type="fractalNoise" baseFrequency="${fine}" numOctaves="2" seed="4" stitchTiles="stitch"/><feSpecularLighting surfaceScale="2.2" specularConstant="${shine}" specularExponent="16" lighting-color="#dfe6ff"><feDistantLight azimuth="255" elevation="48"/></feSpecularLighting></filter><rect width="${size}" height="${size}" filter="url(#g)"/></svg>`);
document.documentElement.style.setProperty('--vinyl', `url("${grain(180, .42, .2)}")`);
const vinyl = id => `<pattern id="${id}" width="180" height="180" patternUnits="userSpaceOnUse"><image href="${grain(180, .42, .2)}" width="180" height="180"/></pattern>`;
// controls: [element, x, y] in the units of the picture, by their middles
function drawn(className, wide, high, picture, controls = []) {
  const e = div(className, art(`<svg viewBox="0 0 ${wide} ${high}" aria-hidden="true">${picture}</svg>`));
  e.style.aspectRatio = `${wide} / ${high}`;
  for (const [control, x, y] of controls) { Object.assign(control.style, {left: x * 100 / wide + '%', top: y * 100 / high + '%'}); control.classList.add('set'); e.append(control); }
  return e;
}
const shade = (id, colours, across = false) => `<linearGradient id="${id}" ${across ? '' : 'x2="0" y2="1"'}>${colours.map(([at, colour]) => `<stop offset="${at}" stop-color="${colour}"/>`).join('')}</linearGradient>`;
const CHROME = [[0, '#50555b'], [.18, '#f4f7f9'], [.34, '#8b9299'], [.55, '#e6eaed'], [.75, '#6a7178'], [1, '#2f3338']];
// Under the case: legs that fade into the room, and the pedal in its box
function under(kind, legs, name) {
  const e = drawn('under ' + kind, 1600, 112, `<defs>${shade(kind + '-leg', CHROME, true)}${shade(kind + '-box', [[0, '#3a3b40'], [.3, '#1c1d20'], [1, '#0b0b0d']])}${vinyl(kind + '-grain')}<linearGradient id="${kind}-dark" x2="0" y2="1"><stop stop-color="#000" stop-opacity=".6"/><stop offset="1" stop-color="#000" stop-opacity="0"/></linearGradient><linearGradient id="${kind}-fade" x2="0" y2="1"><stop offset=".45" stop-color="#fff"/><stop offset="1" stop-color="#000"/></linearGradient><mask id="${kind}-mask"><rect width="1600" height="112" fill="url(#${kind}-fade)"/></mask></defs>
    <g mask="url(#${kind}-mask)">${legs.map(([x, lean, w]) => `<path d="M${x - w} 0H${x + w}L${x + w * .8 + lean} 112H${x - w * .8 + lean}z" fill="url(#${kind}-leg)"/>`).join('')}</g>
    <path d="M0 0H1600V30H0z" fill="url(#${kind}-dark)"/><path d="M797 0h6v26h-6z" fill="#16171a"/>
    <path d="M752 22Q754 12 766 12H834Q846 12 848 22L858 92Q858 104 846 104H754Q742 104 742 92z" fill="url(#${kind}-box)" stroke="#000"/><path d="M752 22Q754 12 766 12H834Q846 12 848 22L858 92Q858 104 846 104H754Q742 104 742 92z" fill="url(#${kind}-grain)"/>
    <path d="M768 40H832L838 98H762z" fill="#050506"/>`);
  e.classList.add('feet');
  e.append(foot(64, name));
  return e;
}
const word = (x, y, size, text, more = '') => `<text x="${x}" y="${y}" font-size="${size}" ${more}>${text}</text>`;
const screw = (x, y, r = 6) => `<circle cx="${x}" cy="${y}" r="${r}" fill="#7d8389" stroke="#1a1b1d"/><circle cx="${x - r * .25}" cy="${y - r * .3}" r="${r * .45}" fill="#e9edf0"/>`;

// The Rhodes Mark I Stage Piano of 1977, after its maker's photo: a rounded lid in a wider case, two knobs, no speakers.
const RHODES = piano(28, 100, {left: 5}, (map, keys) => [drawn('top', 1600, 250, `<defs>${vinyl('r-grain')}
  ${shade('r-lid', [[0, '#4a4650'], [.22, '#2f2c35'], [.7, '#1b191f'], [1, '#0d0c0f']])}${shade('r-rail', [[0, '#a9acae'], [.05, '#fbfbf9'], [.6, '#e9eae8'], [.93, '#c9cccc'], [1, '#8f9394']])}
  ${shade('r-cloth', [[0, '#3f4247'], [.12, '#74787d'], [1, '#5d6166']])}<pattern id="r-weave" width="5" height="5" patternUnits="userSpaceOnUse"><path d="M0 0h2v2H0zM2.5 2.5h2v2h-2z" fill="#0008"/><path d="M2.5 0h1.4v1.4H2.5zM0 2.5h1.4v1.4H0z" fill="#fff5"/></pattern></defs>
  <path d="M0 250V214Q0 200 12 192L92 128V250zM1600 250V214Q1600 200 1588 192L1508 128V250z" fill="#1a191d"/><path d="M0 250V214Q0 200 12 192L92 128V250zM1600 250V214Q1600 200 1588 192L1508 128V250z" fill="url(#r-grain)"/>
  <path d="M14 192L92 130M1586 192L1508 130" stroke="#8d8a96" stroke-width="2" opacity=".6"/>
  <path d="M82 70Q88 10 176 5Q800 -5 1424 5Q1512 10 1518 70z" fill="url(#r-lid)"/><path d="M82 70Q88 10 176 5Q800 -5 1424 5Q1512 10 1518 70z" fill="url(#r-grain)"/>
  <path d="M112 34Q130 13 180 10Q800 0 1420 10Q1470 13 1488 34" fill="none" stroke="#b9b4c8" stroke-width="3" opacity=".3"/>
  <path d="M82 68H1518L1522 128H78z" fill="url(#r-cloth)"/><path d="M82 68H1518L1522 128H78z" fill="url(#r-weave)"/><path d="M82 68H1518V74H82z" fill="#0b0a0c"/>
  <path d="M78 127H1522L1528 243H72z" fill="url(#r-rail)"/><path d="M78 127H1522" stroke="#3b3e41" stroke-width="2"/><path d="M72 243H1528V250H72z" fill="#0a0a0b"/>
  <g font-family="'Snell Roundhand', 'Segoe Script', 'Brush Script MT', cursive" font-weight="700"><g fill="#0009">${word(1212, 109, 35, 'Seventy Three', 'textLength="236"')}</g><g fill="#f6f8fa">${word(1210, 107, 35, 'Seventy Three', 'textLength="236"')}</g></g>
  <rect x="122" y="141" width="372" height="90" rx="4" fill="#eceeed" stroke="#33363a" stroke-width="2"/><rect x="126" y="145" width="364" height="82" rx="2" fill="none" stroke="#fff"/>
  <g font-family="'Arial Black', system-ui, sans-serif" font-weight="900" fill="#17181a">${word(142, 172, 22, 'Rhodes', 'textLength="88"')}</g>
  <circle cx="262" cy="190" r="12" fill="#c7cbcf" stroke="#5a5f64"/><circle cx="262" cy="190" r="8" fill="#8a9096"/><circle cx="262" cy="190" r="5" fill="#000"/>
  <g font-family="system-ui, sans-serif" font-weight="600" fill="#17181a" text-anchor="middle">${word(262, 219, 10, 'OUTPUT')}${word(344, 159, 12, 'VOLUME')}${word(434, 159, 12, 'BASS BOOST')}</g>
  <g transform="translate(726 158)"><rect width="148" height="50" rx="3" fill="#101113"/><rect x="3" y="3" width="142" height="44" rx="1.5" fill="none" stroke="#d9dde0" stroke-width="1.5"/><text x="74" y="35" text-anchor="middle" font-family="'Arial Black', system-ui, sans-serif" font-weight="900" font-size="28" fill="#f5f7f8" textLength="122">Rhodes</text></g>`,
  [[panelKnob('Volume', 0), 344, 194], [panelKnob('Bass Boost', 'cc40', 127), 434, 194]]), keys,
  drawn('apron', 1600, 52, `<defs>${vinyl('ra-grain')}${shade('ra-body', [[0, '#3b3842'], [.2, '#1f1d23'], [1, '#121115']])}<linearGradient id="ra-metal" x2="1" y2="1"><stop stop-color="#fdfdfb"/><stop offset=".5" stop-color="#a4aaaf"/><stop offset="1" stop-color="#e6e9eb"/></linearGradient></defs>
  <path d="M0 0H1600V34Q1600 52 1580 52H20Q0 52 0 34z" fill="url(#ra-body)"/><path d="M0 0H1600V34Q1600 52 1580 52H20Q0 52 0 34z" fill="url(#ra-grain)"/><path d="M0 1H1600" stroke="#77728a" stroke-width="2" opacity=".5"/>
  ${['', 'translate(1600) scale(-1 1)'].map(turn => `<g transform="${turn}"><path d="M0 4H34Q46 6 45 18L38 36Q34 52 22 52H18Q0 52 0 34z" fill="url(#ra-metal)" stroke="#4a4e53"/><circle cx="23" cy="24" r="5" fill="#7b8187" stroke="#3a3d41"/><path d="M19 24h8" stroke="#2a2c2f" stroke-width="1.5"/></g>`).join('')}`),
  under('rh', [[150, -34, 11], [372, 0, 9], [1450, 34, 11], [1228, 0, 9]], 'Sustain pedal')]);

// The Wurlitzer 200A, after two in the Museum of Making Music: a moulded lid with speakers, a music ledge and a plate.
const WURLI_LID = 'M0 320V290Q9 262 10 150Q12 118 24 92Q44 34 120 24Q800 -4 1480 24Q1556 34 1576 92Q1588 118 1590 150Q1591 262 1600 290V320z';
const WURLI = piano(33, 96, {left: 6}, (map, keys) => [drawn('top', 1600, 312, `<defs>${vinyl('w-grain')}${shade('w-lid', [[0, '#4b4d54'], [.1, '#2c2d32'], [.32, '#1d1e21'], [.36, '#34363b'], [.5, '#222327'], [1, '#141517']])}
  <linearGradient id="w-plate" x2="1" y2=".25"><stop stop-color="#cfd3d5"/><stop offset=".22" stop-color="#fdfdfc"/><stop offset=".48" stop-color="#d3d7d8"/><stop offset=".7" stop-color="#aeb4b6"/><stop offset="1" stop-color="#d8dcdd"/></linearGradient>
  <pattern id="w-brush" width="90" height="4" patternUnits="userSpaceOnUse"><path d="M0 .5H62M20 2H90M0 3.3H40" stroke="#fff" stroke-width=".7" opacity=".45"/><path d="M30 1.2H90M0 2.6H54" stroke="#565c60" stroke-width=".5" opacity=".28"/></pattern>
  <pattern id="w-mesh" width="8" height="8" patternUnits="userSpaceOnUse"><rect width="8" height="8" fill="#2b2c30"/><rect x="1.4" y="1.4" width="5" height="5" rx="1" fill="#020203"/><path d="M1 7.4H7.4V1" fill="none" stroke="#5c5f67" stroke-width=".8"/></pattern>
  ${shade('w-ledge', [[0, '#08080a'], [.35, '#1b1c1f'], [.8, '#33353a'], [1, '#5d6069']])}</defs>
  <path d="${WURLI_LID}" fill="url(#w-lid)"/><path d="${WURLI_LID}" fill="url(#w-grain)"/>
  <path d="M30 88Q56 36 124 32Q800 4 1476 32Q1544 36 1570 88" fill="none" stroke="#c9d0e4" stroke-width="4" opacity=".28"/>
  <path d="M24 106H408Q424 106 428 122M1576 106H1192Q1176 106 1172 122" fill="none" stroke="#aab0c2" stroke-width="3" opacity=".5"/>
  <path d="M414 62H1186L1172 112H428z" fill="url(#w-ledge)" stroke="#050506" stroke-width="2"/><path d="M414 62H1186L1172 112H428z" fill="url(#w-grain)"/><path d="M416 60H1184" stroke="#9aa0b2" stroke-width="2.5" opacity=".6"/>
  <path d="M426 112H1174V258Q1174 280 1152 280H448Q426 280 426 258z" fill="#1c1d20" stroke="#050506" stroke-width="3"/><path d="M426 112H1174V258Q1174 280 1152 280H448Q426 280 426 258z" fill="url(#w-grain)"/><path d="M432 116H1168" stroke="#a5abbc" stroke-width="3" opacity=".55"/>
  ${[[620, 38], [980, 38]].map(([x, y]) => `<ellipse cx="${x}" cy="${y + 7}" rx="15" ry="5" fill="#0009"/><circle cx="${x}" cy="${y}" r="10" fill="#8b9197" stroke="#26282b"/><circle cx="${x - 2}" cy="${y - 3}" r="5" fill="#fbfcfd"/>`).join('')}
  ${[86, 1218].map(x => `<rect x="${x - 12}" y="122" width="320" height="156" rx="9" fill="#17181b" stroke="#33353a"/><rect x="${x}" y="132" width="296" height="136" fill="url(#w-mesh)"/>${[[x - 1, 131], [x + 297, 131], [x - 1, 269], [x + 297, 269]].map(([a, b]) => screw(a, b)).join('')}`).join('')}
  <rect x="444" y="128" width="712" height="134" rx="4" fill="url(#w-plate)"/><rect x="444" y="128" width="712" height="134" rx="4" fill="url(#w-brush)"/><rect x="444.500" y="128.500" width="711" height="133" rx="4" fill="none" stroke="#fff" opacity=".8"/>
  <g stroke="#17181a" fill="none"><path d="M456 139H1146V251H456" stroke-width="2.500"/><path d="M474 195H1128M914 146L882 246" stroke-width="2"/></g>
  <circle cx="586" cy="195" r="6" fill="#ff8d2a" stroke="#8a3c05"/><circle cx="586" cy="195" r="13" fill="#ff9a3c" opacity=".25"/>
  <g transform="translate(858 167) scale(.8)"><path d="M0 -17Q11 -10 21 -15Q25 0 12 10Q6 13 0 20Q-6 13 -12 10Q-25 0 -21 -15Q-11 -10 0 -17z" fill="#a89a78" stroke="#5b5138"/><path d="M0 -10Q8 -4 7 5Q4 11 0 14Q-4 11 -7 5Q-8 -4 0 -10z" fill="#d9532a"/><path d="M-3 -10Q0 -20 3 -10" fill="#3c3526"/></g>
  <g fill="#17181a"><text x="930" y="183" font-family="Georgia, 'Times New Roman', serif" font-size="21" letter-spacing="6.500"><tspan font-size="29">W</tspan>URLI<tspan font-size="29">T</tspan>ZER</text>
  ${word(918, 230, 27, 'electronic piano', `textLength="206" font-family="'Snell Roundhand', 'Segoe Script', 'Brush Script MT', cursive" font-style="italic"`)}
  <g font-family="system-ui, sans-serif" font-weight="600" text-anchor="middle">${word(524, 155, 11, 'VOLUME')}${word(648, 155, 11, 'VIBRATO')}</g></g>
  <path d="M94 290H1506V312H94z" fill="#060607"/><path d="M96 296H1504M96 305H1504" stroke="#f1f2ef" stroke-width="3.500"/>`,
  [[panelKnob('Volume', 0), 524, 195], [panelKnob('Vibrato', 'vibrato'), 648, 195]]), keys,
  drawn('apron', 1600, 70, `<defs>${vinyl('wa-grain')}${shade('wa-body', [[0, '#101113'], [.1, '#44464d'], [.28, '#17181a'], [1, '#0d0d0f']])}</defs>
  <path d="M0 0H1600V26H0z" fill="url(#wa-body)"/><path d="M0 0H1600V22H0z" fill="url(#wa-grain)"/><path d="M0 22H1600V38H0z" fill="#08080a"/><path d="M0 24H1600M0 36H1600" stroke="#f4f5f2" stroke-width="4"/><path d="M0 26H1600M0 38H1600" stroke="#8d9194" stroke-width="1"/>
  <path d="M4 39H1596V58Q1596 70 1582 70H18Q4 70 4 58z" fill="#121215"/><path d="M4 39H1596V58Q1596 70 1582 70H18Q4 70 4 58z" fill="url(#wa-grain)" opacity=".6"/>`),
  under('wu', [[118, -8, 15], [1482, 8, 15]], 'Sustain pedal')]);
const CLAV = piano(29, 88, {left: 14, right: 3}, (map, keys) => { keys.firstChild.append($('clavinet')); return [div('hood', name('Clavinet-Style'), knob('Volume', 0)), keys, div('slip')]; });
// The Yamaha CP-80 of 1978, after the photos in its operating manual. The jacks are only drawn.
const CP_KNOBS = [['Volume', 0, 272], ['Bass', 'cc40', 344], ['Middle', 'cc41', 416], ['Treble', 'cc42', 488], ['Depth', 'cc45', 768], ['Speed', 'cc46', 838]], CP_LID = 'M34 156L116 70H200L402 4H904L1308 70H1484L1566 156V292H34z';
const CP80 = piano(21, 108, {left: 6}, (map, keys) => [drawn('top', 1600, 330, `<defs>${vinyl('c-grain')}${shade('c-lid', [[0, '#5a5c63'], [.3, '#3b3c42'], [1, '#26272b']])}${shade('c-front', [[0, '#101114'], [.06, '#303136'], [1, '#1d1e21']])}
  ${shade('c-strip', [[0, '#6f757b'], [.12, '#fafbfc'], [.5, '#d5d9dd'], [.85, '#a2a8ae'], [1, '#54595e']])}${shade('c-panel', [[0, '#0c0d0f'], [.1, '#1c1d20'], [1, '#17181b']])}</defs>
  <path d="${CP_LID}" fill="url(#c-lid)"/><path d="${CP_LID}" fill="url(#c-grain)"/>
  <path d="M116 71H200L402 5H904L1308 71H1484" fill="none" stroke="#cdd2e0" stroke-width="2.500" opacity=".45"/><path d="M34 156H1566" stroke="#08090a" stroke-width="3"/>
  <path d="M34 157H1566V292H34z" fill="url(#c-front)"/><path d="M34 157H1566V292H34z" fill="url(#c-grain)" opacity=".8"/><path d="M36 160H1564" stroke="#8f95a6" stroke-width="1.500" opacity=".5"/>
  <path d="M60 158V292M1540 158V292" stroke="#000" stroke-width="2.500"/><path d="M62.500 158V292M1542.500 158V292" stroke="#73788a" opacity=".45"/>
  ${[232, 1334].map(x => `<path d="M${x} 150h46v9h-46z" fill="#0d0e10" stroke="#5d626b" stroke-width=".8"/>`).join('')}
  <rect x="84" y="170" width="804" height="112" rx="14" fill="#2d2e33" stroke="#81868e" stroke-width="1.500"/><rect x="92" y="177" width="788" height="98" rx="9" fill="url(#c-panel)" stroke="#060607" stroke-width="2"/>
  <g font-family="'Arial Narrow', 'Roboto Condensed', system-ui, sans-serif" font-weight="600" fill="#eef1f3" text-anchor="middle">
  ${word(154, 197, 11, 'PATCH')}<path d="M112 201H196" stroke="#eef1f3" stroke-width=".8"/>${word(130, 213, 10, 'OUT')}${word(178, 213, 10, 'IN')}
  ${[130, 178].map(x => `<circle cx="${x}" cy="236" r="13" fill="#aeb4ba" stroke="#40444a"/><circle cx="${x}" cy="236" r="9.500" fill="#585d63"/><circle cx="${x}" cy="236" r="6.500" fill="#000"/><path d="M${x - 9} 229A11 11 0 0 1 ${x + 4} 226" stroke="#fff" fill="none" stroke-width="1.500"/>`).join('')}
  ${CP_KNOBS.map(([label, , x]) => word(x, 193, 11, label.toUpperCase()) + `<circle cx="${x}" cy="238" r="21" fill="#0006"/>` + Array.from({length: 11}, (_, i) => { const turn = (i * 27 - 135) * Math.PI / 180; return word((x + 26 * Math.sin(turn)).toFixed(1), (238.500 - 26 * Math.cos(turn) + 2.500).toFixed(1), 7.500, i); }).join('')).join('')}
  ${word(594, 193, 11, 'BRILLIANCE LEVEL')}${word(594, 206, 9.500, 'HIGH')}${word(594, 270, 9.500, 'LOW')}${word(552, 238, 9.500, 'MEDIUM')}${word(700, 193, 11, 'TREMOLO')}${word(700, 206, 9.500, 'ON')}${word(700, 270, 9.500, 'OFF')}</g>
  <text x="1034" y="262" text-anchor="middle" font-family="'Arial Black', Arial, sans-serif" font-weight="900" font-size="27" fill="#f3f5f6" textLength="196">YAMAHA</text>
  <path d="M34 292H1566V315H34z" fill="url(#c-strip)"/><path d="M34 315H1566L1586 330H14z" fill="#0b0c0e"/>`,
  [...CP_KNOBS.map(([label, index, x]) => [panelKnob(label, index), x, 238]), [lever('Brilliance level', 'cc43', ['Low', 'Medium', 'High'], 1), 594, 234], [lever('Tremolo', 'cc44', ['Off', 'On'], 0), 700, 234]]),
  drawn('fallboard', 1600, 30, `<defs>${vinyl('cf-grain')}</defs><path d="M14 0H1586L1600 30H0z" fill="#232428"/><path d="M14 0H1586L1600 30H0z" fill="url(#cf-grain)"/><path d="M92 17H1508" stroke="#b9bfc9" stroke-width="2" opacity=".7"/><path d="M92 19H1508V30H92z" fill="#0a0a0c"/>`), keys,
  drawn('apron', 1600, 46, `<defs>${vinyl('ca-grain')}${shade('ca-body', [[0, '#0e0f11'], [.08, '#4a4c53'], [.25, '#27282c'], [1, '#141518']])}</defs><path d="M0 0H1600V26Q1600 46 1576 46H24Q0 46 0 26z" fill="url(#ca-body)"/><path d="M0 0H1600V26Q1600 46 1576 46H24Q0 46 0 26z" fill="url(#ca-grain)"/>`),
  under('cp', [[292, -70, 11], [586, -200, 5], [1006, 200, 5], [1300, 70, 11]], 'Damper pedal')]);
// The family's home keyboards. psr.js draws the panel and plays the accompaniment.
const psr = (model, last, sides) => piano(36, last, {...sides, ratio: 6.1}, (map, keys) => {
  panel = psrPanel(model, map);
  Object.assign(panel.strip.querySelector('.marks').style, {left: sides.left + '%', right: sides.right + '%'});
  return [panel.deck, panel.strip, keys, div('slip')];
});
const PSR36 = psr(36, 96, {left: 5.5, right: 5}), PSR16 = psr(16, 84, {left: 17.5, right: 4.2});

// --- Bars and tubes, laid out like a keyboard with the sharps behind
// `long` and `short` are the lengths of the end bars, `narrow` the width of the last against the first.
function bars(first, last, {long, short, narrow, wide, widest}, build = () => []) {
  return {first, last, wide, widest, build(stage, map) {
    const place = div('bars'), edges = [0];
    const size = key => 1 - (1 - narrow) * (key - first) / (last - first);
    for (let key = first; key <= last; key++) if (!isBlack(key)) edges.push(edges.at(-1) + size(key));
    const scale = 98 / edges.at(-1);
    let white = 0;
    for (let key = first; key <= last; key++) {
      const black = isBlack(key), t = (key - first) / (last - first), length = long * (short / long) ** t;  // as the pitch asks
      const width = .86 * size(key) * scale, x = 1 + edges[white] * scale + (black ? -width / 2 : .07 * size(key) * scale);
      const tube = at(div('tube' + (black ? ' back' : '')), x + width * .14, black ? 47 - length * .6 : 50 + length * .4, width * .72, black ? length * .6 + 6 : length * .6 + 4 + 5 * (1 - t));
      const bar = at(sounding(map, key, black ? 'bar sharp' : 'bar'), x, black ? 47 - length : 48.5, width, length);
      bar.twin = tube;
      if (!black) white++;
      place.append(tube, bar);
    }
    place.addEventListener('pointerdown', press);
    stage.append(div('beams'), place, ...build());
  }};
}
const MARIMBA = bars(36, 96, {long: 42, short: 15, narrow: .62, wide: 36, widest: 1240}, () => [name('Marimba')]);
const VIBES = bars(53, 89, {long: 40, short: 21, narrow: .7, wide: 24, widest: 1000}, () => [name('Vibraphone'), div('rail', knob('Motor', 'vibrato')), div('feet wide', foot(64, 'Damper pedal'))]);
const XYLO = bars(65, 108, {long: 42, short: 16, narrow: 1, wide: 27, widest: 1020}, () => [name('Xylophone')]);
const GLOCK = bars(79, 108, {long: 42, short: 22, narrow: 1, wide: 18, widest: 740}, () => [name('Glockenspiel')]);
// Eight steel bars in the colours of the rainbow, pegged to two wooden rails that come together, and two mallets.
const KIDS_XYLO = {first: 84, last: 96, wide: 12, widest: 820, build(stage, map) {
  const place = div('bars'), colours = ['#e5262b', '#f57c1f', '#ffd21e', '#41b63c', '#17a8a0', '#2468d8', '#8a3fc0', '#ee4f9a'];
  [84, 86, 88, 89, 91, 93, 95, 96].forEach((key, i) => {
    const height = 74 - i * 4.6, e = at(sounding(map, key, 'kid-bar'), 5 + i * 11.35, 42 - height / 2, 9.7, height);
    e.style.setProperty('--c', colours[i]);
    e.append(make('small', {textContent: 'C D EF G A B'[key % 12]}));
    place.append(e);
  });
  place.addEventListener('pointerdown', press);
  const mallet = (x, y, turn, colour) => `<g transform="translate(${x} ${y}) rotate(${turn})"><rect x="0" y="-4" width="330" height="8" rx="4" fill="#e9c58c" stroke="#a87a3c"/><circle r="17" fill="${colour}"/><circle cx="-5" cy="-6" r="5" fill="#fff9"/></g>`;
  stage.append(art(`<svg viewBox="0 0 1000 560" preserveAspectRatio="none"><defs><linearGradient id="kid-wood" x2="0" y2="1"><stop stop-color="#f3cf94"/><stop offset="1" stop-color="#c78f4c"/></linearGradient></defs>
  <g fill="url(#kid-wood)" stroke="#8d5e2a" stroke-width="3" stroke-linejoin="round"><path d="M14 92 L986 158 V198 L14 132 Z"/><path d="M14 338 L986 272 V312 L14 378 Z"/><path d="M8 78 H40 V392 H8 Z"/><path d="M960 146 H992 V324 H960 Z"/></g></svg>`), place,
    art(`<svg viewBox="0 0 1000 560">${mallet(150, 500, -3, '#e5262b')}${mallet(860, 486, 177, '#2468d8')}</svg>`, 'art mallets'));
}};
const CHIMES = {first: 60, last: 77, wide: 12, widest: 540, build(stage, map) {
  const place = div('bars');
  let white = 0;
  for (let key = 60; key <= 77; key++) {
    const black = isBlack(key), length = 78 * 2 ** (-(key - 60) / 24);  // a tube an octave higher is shorter by the root of two
    place.append(at(sounding(map, key, black ? 'pipe sharp' : 'pipe'), 3 + (black ? white - .22 : white + .28) * 94 / 11, black ? 5 : 8.5, 42 / 11, length));
    if (!black) white++;
  }
  place.addEventListener('pointerdown', press);
  stage.append(div('rack'), place, div('rack low'), div('feet', foot(64, 'Damper pedal')));
}};
const KALIMBA = {first: 60, last: 88, wide: 10, widest: 470, build(stage, map) {
  const tines = [86, 83, 79, 76, 72, 69, 65, 62, 60, 64, 67, 71, 74, 77, 81, 84, 88], place = div('bars');
  tines.forEach((key, i) => {
    const e = at(sounding(map, key, 'tine'), 6 + i * 88 / 17, 5, 76 / 17, 57 - Math.abs(i - 8) * 3);
    e.append(make('small', {textContent: 'C D EF G A B'[key % 12]}));
    place.append(e);
  });
  place.addEventListener('pointerdown', press);
  stage.append(div('hole'), place, div('bridge'));
}};

// --- Strings under the fingers
// A concert grand in a space 124 wide and 100 high. The strings are spread wider than real ones, for fingers.
const HARP = {first: 24, last: 103, wide: 40, widest: 900, build(stage, map) {
  const naturals = [], place = div('bars'), x = i => 18.5 + i * 90 / 46, board = x => 86.5 - (x - 13) * .455;  // the soundboard
  // The harmonic curve: down from the column, along, and up again to the shoulder.
  const CURVE = [[13, 15.5], [22, 15.8], [32, 18.5], [44, 24.5], [57, 31], [70, 34.7], [83, 35], [95, 32.5], [105, 29.5], [112, 28.8]];
  const top = v => { const i = Math.max(1, Math.min(CURVE.length - 3, CURVE.findIndex(([a]) => a > v) - 1)), [p, q, r, s] = [CURVE[i - 1], CURVE[i], CURVE[i + 1], CURVE[i + 2]], u = (v - q[0]) / (r[0] - q[0]);
    return .5 * (2 * q[1] + (r[1] - p[1]) * u + (2 * p[1] - 5 * q[1] + 4 * r[1] - s[1]) * u * u + (3 * q[1] - p[1] - 3 * r[1] + s[1]) * u ** 3); };
  for (let key = 24; key <= 103; key++) if (!isBlack(key)) naturals.push(key);
  const bend = {0: 0, 2: 0, 4: 0, 5: 0, 7: 0, 9: 0, 11: 0};
  const strings = naturals.map((key, i) => {
    const t = i / 46, note = key % 12, from = top(x(i)) - 4, to = board(x(i)) + .9;
    // Red Cs and black Fs. The lowest twelve are wound with metal.
    const e = at(sounding(map, key, 'string' + (note === 0 ? ' red' : note === 5 ? ' dark' : '') + (i < 12 ? ' wound' : '')), (x(i) - .97) / 1.24, from, 1.94 / 1.24, to - from);
    e.style.setProperty('--thick', 3.6 - 2.5 * t + 'px');
    place.append(e);
    return [key, e];
  });
  const range = (from, to, f) => Array.from({length: to - from + 1}, (_, i) => f(from + i)).join(''), line = (from, to, f) => 'L' + Array.from({length: 40}, (_, i) => from + i * (to - from) / 39).map(v => `${v.toFixed(2)} ${f(v).toFixed(2)}`).join('L');
  // Over every string its tuning pin, and under the neck the two discs that shorten it for natural and sharp.
  const pins = naturals.map((key, i) => { const v = x(i), y = top(v), r = .62 - .16 * i / 46; return `<circle cx="${v}" cy="${y - 5.3}" r="${r + .12}" fill="#4a3008"/><circle cx="${v - .1}" cy="${y - 5.4}" r="${r}" fill="url(#pin)"/><circle cx="${v}" cy="${y - 4}" r=".33" fill="#e9edf0" stroke="#4a3008" stroke-width=".12"/>`; }).join('');
  const discs = naturals.map((key, i) => { const v = x(i), y = top(v), size = .72 - .2 * i / 46; return [1, 2].map(n => `<g class="disc" data-note="${key % 12}" data-at="${n}" transform="translate(${v} ${y - 4.1 + n * (1.55 - .25 * i / 46)})"><circle r="${size}" fill="url(#pin)" stroke="#5b3c0c" stroke-width=".12"/><path d="M${-size * .7} 0H${size * .7}" stroke="#5b3c0c" stroke-width=".3"/></g>`).join(''); }).join('');
  const eyes = naturals.map((key, i) => `<circle cx="${x(i)}" cy="${board(x(i)) + 1.1}" r=".42" fill="#f7efe0" stroke="#5e3a12" stroke-width=".16"/>`).join('');
  const leaf = (cx, cy, turn, size = 1) => `<path transform="translate(${cx} ${cy}) rotate(${turn}) scale(${size})" d="M0 0Q1.7-1.4 0-4Q-1.7-1.4 0 0M0-.3V-3.2" fill="url(#gold)" stroke="#7a5212" stroke-width=".14"/>`;
  const svg = `<svg viewBox="0 0 124 100"><defs>
    <linearGradient id="gold" x2="0" y2="1"><stop stop-color="#fff0b8"/><stop offset=".4" stop-color="#e3b44e"/><stop offset="1" stop-color="#90631a"/></linearGradient>
    <linearGradient id="round"><stop stop-color="#6d4710"/><stop offset=".22" stop-color="#d9a740"/><stop offset=".4" stop-color="#fff2c0"/><stop offset=".62" stop-color="#d09b35"/><stop offset="1" stop-color="#5f3c0c"/></linearGradient>
    <linearGradient id="spruce" gradientUnits="userSpaceOnUse" x1="55" y1="60" x2="63" y2="78"><stop stop-color="#f0cf92"/><stop offset=".45" stop-color="#dcae66"/><stop offset=".5" stop-color="#8a5423"/><stop offset="1" stop-color="#4f2a10"/></linearGradient>
    <radialGradient id="pin" cx=".35" cy=".3"><stop stop-color="#fffbe6"/><stop offset=".5" stop-color="#e0b75c"/><stop offset="1" stop-color="#86601c"/></radialGradient></defs>
    <path d="M12 ${board(12)}L112 ${board(112)}Q117.5 39 118 45L117 51L30 95H13z" fill="url(#spruce)" stroke="#4a2a0e" stroke-width=".35"/>
    ${range(1, 6, n => `<path d="M14 ${board(14) + n * .75}L113 ${board(113) + n * .75}" stroke="#a8712f" stroke-width=".09" opacity=".6"/>`)}
    <path d="M13 ${board(13) + 1.1}L112 ${board(112) + 1.1}" stroke="#6f4015" stroke-width="1.1"/><path d="M13 ${board(13) + 5.6}L113.5 ${board(113.5) + 5.6}" stroke="url(#gold)" stroke-width=".55"/>
    ${range(0, 4, n => { const v = 42 + n * 14; return `<ellipse cx="${v}" cy="${board(v) + 9.3}" rx="${3.6 - n * .35}" ry="${1.5 - n * .15}" transform="rotate(-24.5 ${v} ${board(v) + 9.3})" fill="#1d0e05" stroke="#b98a3a" stroke-width=".3"/>`; })}
    ${eyes}
    <path d="M12 ${top(14) + 1}${line(14, 111, v => top(v) + .6)}Q113.5 33 113 39.5L118 45Q121.5 37 119 30C117 23.5 111 21.2 104 22.4${line(104, 16, v => top(v) - 7.4 - (v < 40 ? (40 - v) * .04 : 0)).replace('L', 'L')}L12 7z" fill="url(#gold)" stroke="#5f3f0e" stroke-width=".35"/>
    <path d="M14 ${top(14) - 6.9}${line(15, 104, v => top(v) - 6.7)}C111 22.4 115.5 24.5 117.7 31" fill="none" stroke="#fff3c4" stroke-width=".35" opacity=".8"/><path d="M14 ${top(14) - .5}${line(15, 110, v => top(v) - .5)}" fill="none" stroke="#8a611c" stroke-width=".22"/>
    ${pins}${discs}
    <path d="M118.2 31a2 2 0 1 0 .6 3.3M117.7 32.5a.7.7 0 1 0 .2 1" fill="none" stroke="#7a5212" stroke-width=".4"/>
    <path d="M7 11H13L12.7 86H7.3z" fill="url(#round)" stroke="#5f3c0c" stroke-width=".3"/>${range(0, 4, n => `<path d="M${8 + n} 17V80" stroke="#5f3c0c" stroke-width=".22" opacity=".75"/><path d="M${8.25 + n} 17V80" stroke="#fff6d2" stroke-width=".14" opacity=".7"/>`)}
    ${[[15.3, 7.7], [16.5, 7], [80.3, 7], [81.7, 7.9]].map(([y, w]) => `<rect x="${10 - w / 2}" y="${y}" width="${w}" height="1.1" rx=".5" fill="url(#round)" stroke="#5f3c0c" stroke-width=".18"/>`).join('')}
    <path d="M6.8 15.3Q7 9.5 4.6 6.2H15.4Q13 9.5 13.2 15.3z" fill="url(#round)" stroke="#5f3c0c" stroke-width=".25"/>${[[7.2, -16], [8.6, -7], [10, 0], [11.4, 7], [12.8, 16]].map(([v, turn]) => leaf(v, 15, turn, 1.25)).join('')}${[5.9, 7.9, 10, 12.1, 14.1].map((v, i) => leaf(v, 9.6, (i - 2) * 14, .95)).join('')}
    <rect x="3.8" y="4.7" width="12.4" height="1.7" rx=".8" fill="url(#round)" stroke="#5f3c0c" stroke-width=".25"/><path d="M5 4.7Q5.5 2.2 10 1.6Q14.5 2.2 15 4.7z" fill="url(#round)" stroke="#5f3c0c" stroke-width=".25"/><circle cx="10" cy="1.5" r="1" fill="url(#pin)" stroke="#5f3c0c" stroke-width=".2"/>
    <path d="M5.5 83.5H15Q17 88 32 89.5L34 95H3Q3.2 88 5.5 83.5z" fill="url(#gold)" stroke="#5f3c0c" stroke-width=".35"/><path d="M4.3 90H32" stroke="#8a611c" stroke-width=".3"/><path d="M1.5 95H37Q38.5 95 38.5 96.3V97.5H.5V96.3Q.5 95 1.5 95z" fill="url(#gold)" stroke="#5f3c0c" stroke-width=".3"/>
    ${[6, 10, 14].map((v, i) => leaf(v, 90, (i - 1) * 22, 1.3)).join('')}${[-1, 0, 1].map(n => leaf(24, 94, n * 32, .95)).join('')}<path d="M2 97.5h5l-.8 2H2.8zM31 97.5h5l-.8 2h-3.4z" fill="url(#round)" stroke="#5f3c0c" stroke-width=".25"/></svg>`;
  const picture = art(svg);
  // As on the real one, each pedal moves every string of its name by a semitone, and turns its discs.
  // Letters between strings light the one below.
  const tune = () => {
    for (const key in map) delete map[key];
    for (const [key, e] of strings) { e.dataset.key = key + bend[key % 12]; map[e.dataset.key] ??= e; }
    for (const [key, e] of strings) map[key + 1] ??= e;
    for (const disc of picture.querySelectorAll('.disc')) disc.classList.toggle('turned', bend[disc.dataset.note] >= disc.dataset.at - 1);
    octave(0);
  };
  const pedals = [['D', 2], ['C', 0], ['B', 11], ['E', 4], ['F', 5], ['G', 7], ['A', 9]].map(([letter, note]) => {
    const e = make('button', {className: 'harp-pedal'}, make('i'), make('span'));
    const show = () => { e.dataset.bend = bend[note]; e.lastChild.textContent = letter + '♭♮♯'[bend[note] + 1]; e.title = `${letter} pedal: ${['flat', 'natural', 'sharp'][bend[note] + 1]}`; e.setAttribute('aria-label', e.title); };
    e.onclick = () => { bend[note] = bend[note] === 1 ? -1 : bend[note] + 1; show(); tune(); };
    show();
    return e;
  });
  for (const disc of picture.querySelectorAll('.disc')) disc.classList.toggle('turned', disc.dataset.at === '1');
  place.addEventListener('pointerdown', press);
  stage.append(picture, place, div('harp-pedals', make('small', {textContent: 'Tuning pedals: up is flat, middle natural, down sharp'}), div('left-foot', ...pedals.slice(0, 3)), div('right-foot', ...pedals.slice(3))));
}};

// Necks. Strings from the highest on the page to the lowest, as in tablature.
const CHORDS = {
  guitar: {C: 'x32010', G: '320003', Am: 'x02210', F: '133211', Dm: 'xx0231', Em: '022000', D: 'xx0232', A: 'x02220', E: '022100'},
  ukulele: {C: '0003', G: '0232', Am: '2000', F: '2010', Dm: '2210', Em: '0432', D: '2220', A: '2100', G7: '0212'},
  banjo: {G: '00000', C: '02012', D7: '00210', Em: '02002', Am: '02212'},
};
function neck({tuning, frets, className, body, chords, dots = [], nut = 14, bridge = 80, end, tall = 22, plain = false, title}) {
  const all = tuning.flatMap(open => [open, open + frets]);
  return {first: Math.min(...all), last: Math.max(...all), wide: 26, widest: 1240, build(stage, map) {
    const place = div('bars'), high = tuning.length, rim = 50 - tall / 2;
    const x = fret => nut + (bridge - nut) * (1 - 2 ** (-fret / 12)), to = end ?? x(frets) + .4;  // frets where the scale length puts them
    const board = at(div('board-neck'), nut, rim, to - nut, tall);
    const cells = [];
    if (!plain) for (let fret = 1; fret <= frets; fret++) place.append(at(div('fret'), x(fret), rim, .25, tall));
    for (const fret of dots) for (const y of fret === 12 ? [50 - tall / 4, 50 + tall / 4] : [50]) place.append(at(div('dot'), (x(fret) + x(fret - 1)) / 2, y, 0, 0));
    const plucks = [], nearest = {};
    tuning.forEach((open, i) => {  // from the lowest string, as chords are written
      const height = tall / high, y = 50 + tall / 2 - (i + 1) * height, begins = className === 'banjo' && i === 0 ? 5 : 0;
      const wire = at(div('line'), begins ? x(5) : 3, y + height / 2, bridge - (begins ? x(5) : 3), 0);
      wire.style.setProperty('--thick', (className === 'banjo' && i === 0 ? 1 : 3.2 - 2 * i / high) + 'px');
      cells[i] = [];
      for (let fret = begins + 1; fret <= frets; fret++) {
        const pitch = open + fret - begins;
        const cell = cells[i][fret] = at(sounding({}, pitch, 'cell', {string: i}), x(fret - 1), y, x(fret) - x(fret - 1), height);
        // Of the places with this pitch, light the one nearest the nut.
        if (!(nearest[pitch] <= fret)) { nearest[pitch] = fret; map[pitch] = cell; }
        place.append(cell);
      }
      const pluck = at(sounding({}, open, 'cell pluck', {string: i}), to, y, bridge - to, height);
      nearest[open] = 0;
      map[open] = pluck;  // open strings and strumming belong over the sound hole
      pluck.wire = wire;
      cells[i].forEach(cell => cell.wire = wire);
      plucks.push(pluck);
      place.append(wire, pluck);
    });
    place.addEventListener('pointerdown', press);
    const buttons = Object.entries({Open: '0'.repeat(high), ...chords}).map(([text, shape]) => make('button', {textContent: text, onclick() {
      buttons.forEach(b => b.setAttribute('aria-pressed', b === this));
      place.querySelectorAll('.held').forEach(e => e.classList.remove('held'));
      plucks.forEach((e, i) => {
        const fret = shape[i];
        e.classList.toggle('mute', fret === 'x');
        e.classList.toggle('key', fret !== 'x');
        e.dataset.key = tuning[i] + (+fret || 0);
        if (+fret) cells[i][+fret]?.classList.add('held');
      });
      if (!strumming) return;
      plucks.filter((e, i) => shape[i] !== 'x').forEach((e, i) => setTimeout(() => stage.contains(e) && pluckString(e, 84), i * 28));
    }}));
    let strumming = false;
    stage.append(art(body), board, place, name(title));
    if (chords) { stage.append(div('chords', make('small', {textContent: 'Chords. Drag across the strings to strum'}), ...buttons)); buttons[0].onclick(); }
    strumming = true;
  }};
}
const svg = inner => `<svg viewBox="0 0 1000 387" preserveAspectRatio="none"><defs>
  <linearGradient id="spruce" x2="0" y2="1"><stop stop-color="#f0c98a"/><stop offset="1" stop-color="#c98d45"/></linearGradient>
  <linearGradient id="cedar" x2="0" y2="1"><stop stop-color="#d9924e"/><stop offset="1" stop-color="#a65f28"/></linearGradient>
  <linearGradient id="koa" x2="0" y2="1"><stop stop-color="#b8672c"/><stop offset=".5" stop-color="#8e451b"/><stop offset="1" stop-color="#6d3012"/></linearGradient>
  <linearGradient id="varnish" x2="0" y2="1"><stop stop-color="#b8541d"/><stop offset=".5" stop-color="#8a3510"/><stop offset="1" stop-color="#5a1f09"/></linearGradient></defs>${inner}</svg>`;
const pegs = (from, gap, count, rows, fill = '#e8e0c8') => rows.flatMap(y => Array.from({length: count}, (_, i) => `<rect x="${from + i * gap}" y="${y}" width="9" height="19" rx="4" fill="${fill}"/>`)).join('');
// Half of an outline, mirrored about the strings. Heights are half widths.
const M = 193.5;
const mirror = (from, parts, style) => {
  const side = way => parts.map(p => p.map((v, i) => i % 2 ? M + way * v : v));
  const there = side(-1), back = side(1), points = [[from, M], ...back.flatMap(p => [[p[0], p[1]], [p[2], p[3]], [p[4], p[5]]])].reverse();
  let d = `M${from} ${M}` + there.map(p => 'C' + p.join(' ')).join('');
  for (let i = 1; i < points.length; i += 3) d += `C${points[i].join(' ')} ${points[i + 1].join(' ')} ${points[i + 2].join(' ')}`;
  return `<path d="${d}z" ${style}/>`;
};
// A guitar's body: where it starts, its length, and half widths of the upper bout, waist and lower bout.
const guitarBody = (s, l, up, waist, low, fill) => mirror(s, [
  [s, up * .62, s + l * .05, up, s + l * .2, up], [s + l * .31, up, s + l * .33, waist, s + l * .43, waist],
  [s + l * .54, waist, s + l * .57, low, s + l * .75, low], [s + l * .93, low, s + l, low * .62, s + l, 0]], `fill="${fill}" stroke="#3b1d0a" stroke-width="6"`);
// A violin's: the waist has corners.
const violinBody = (s, l, up, waist, low) => mirror(s, [
  [s, up * .5, s + l * .05, up, s + l * .2, up], [s + l * .3, up, s + l * .33, up * .92, s + l * .37, up * .98],
  [s + l * .4, waist * .92, s + l * .52, waist * .9, s + l * .59, low * .88], [s + l * .63, low * .9, s + l * .66, low, s + l * .78, low],
  [s + l * .94, low, s + l, low * .6, s + l, 0]], 'fill="url(#varnish)" stroke="#2c0f04" stroke-width="6"');
const hole = (x, r, ring) => `<circle cx="${x}" cy="${M}" r="${r + 9}" fill="none" stroke="${ring}" stroke-width="10" stroke-dasharray="6 3"/><circle cx="${x}" cy="${M}" r="${r}" fill="#1b0f08"/>`;
const headstock = (fill, half, nut = 140) => `<path d="M12 ${M - half}Q0 ${M} 12 ${M + half}L${nut - 22} ${M + half * .92}L${nut} ${M + 40}V${M - 40}L${nut - 22} ${M - half * .92}z" fill="${fill}" stroke="#160a04" stroke-width="3"/>`;
const scroll = fill => `<path d="M120 ${M - 34}L58 ${M - 24}C48 ${M - 46} 8 ${M - 44} 8 ${M}C8 ${M + 44} 48 ${M + 46} 58 ${M + 24}L120 ${M + 34}z" fill="${fill}" stroke="#2c0f04" stroke-width="4"/><circle cx="32" cy="${M}" r="15" fill="none" stroke="#2c0f04" stroke-width="5"/>`;
const fholes = (x, out) => [-1, 1].map(way => `<g transform="translate(${x} ${M + way * out}) scale(1 ${-way})"><path d="M-62 14C-40 -10 -14 10 0 2C16 -6 40 -14 62 -14C44 4 16 6 0 10C-18 16 -40 8 -62 14z" fill="#160905"/><circle cx="-60" cy="12" r="8" fill="#160905"/><circle cx="60" cy="-12" r="8" fill="#160905"/></g>`).join('');
const saddle = (x, half, fill) => `<rect x="${x - 12}" y="${M - half}" width="24" height="${2 * half}" rx="4" fill="${fill}"/><rect x="${x - 3}" y="${M - 46}" width="5" height="92" fill="#f3ead2"/>`;
// Lengths from real ones: a classical guitar has a 650 mm scale and a body of 490 by 370 mm that starts at the 12th fret,
// a dreadnought 505 by 400 from the 14th, a concert ukulele 345 and 240 by 175, a banjo 670 and a 280 mm head,
// a violin 328 and 355 by 208, a double bass 1050 and 1110 by 670. The necks are wider than real, for fingers.
const NYLON = neck({tuning: [40, 45, 50, 55, 59, 64], frets: 19, className: 'nylon', title: 'Nylon Guitar', chords: CHORDS.guitar,
  body: svg(guitarBody(470, 498, 142, 119, 187, 'url(#cedar)') + hole(642, 43, '#7a2f1a') + saddle(800, 95, '#3a1c0c') + headstock('#6b3515', 50) + pegs(32, 28, 3, [122, 246]))});
const STEEL = neck({tuning: [40, 45, 50, 55, 59, 64], frets: 20, className: 'steel', title: 'Steel-String Guitar', chords: CHORDS.guitar, dots: [3, 5, 7, 9, 12, 15, 17],
  body: svg(guitarBody(506, 484, 150, 138, 190, 'url(#spruce)') + '<path d="M640 238C690 262 716 246 724 222C764 250 756 306 706 304C664 302 640 276 640 238z" fill="#2b1208"/>' + hole(662, 49, '#2a2a2a') + saddle(800, 80, '#24130a') + headstock('#23120a', 50) + pegs(32, 28, 3, [122, 246], '#d7dbe0'))});
const UKE = neck({tuning: [67, 60, 64, 69], frets: 15, className: 'uke', title: 'Ukulele', chords: CHORDS.ukulele, dots: [5, 7, 10, 12],
  body: svg(guitarBody(470, 459, 125, 102, 167, 'url(#koa)') + hole(634, 52, '#e8d3a0') + saddle(800, 66, '#2c1408') + headstock('#7a3a18', 52) + pegs(40, 42, 2, [120, 248]))});
const BANJO = neck({tuning: [67, 50, 55, 59, 62], frets: 22, className: 'banjo', title: 'Banjo', chords: CHORDS.banjo, dots: [3, 5, 7, 10, 12, 15, 17],
  body: svg(`<circle cx="776" cy="${M}" r="184" fill="#7c4a22" stroke="#3b1d0a" stroke-width="5"/><circle cx="776" cy="${M}" r="164" fill="#c9cdd2"/><circle cx="776" cy="${M}" r="148" fill="#f6f1e4" stroke="#8b9096" stroke-width="4"/>`
    + Array.from({length: 24}, (_, i) => `<circle cx="${776 + 157 * Math.cos(i * Math.PI / 12)}" cy="${M + 157 * Math.sin(i * Math.PI / 12)}" r="5.5" fill="#eef1f4" stroke="#6d7278" stroke-width="2"/>`).join('')
    + `<path d="M930 ${M - 16}L868 ${M - 34}V${M + 34}L930 ${M + 16}z" fill="#d9dde2" stroke="#6d7278" stroke-width="2"/><rect x="795" y="${M - 48}" width="10" height="96" fill="#b98247" stroke="#3a2210" stroke-width="2"/>` + headstock('#2a160c', 48) + pegs(40, 42, 2, [124, 244], '#d7dbe0'))});
const BASS = neck({tuning: [28, 33, 38, 43], frets: 16, className: 'bass', title: 'Upright Bass', plain: true, nut: 12, bridge: 72, end: 61, tall: 20,
  body: svg(violinBody(372, 620, 138, 116, 187) + fholes(716, 84) + `<path d="M758 ${M - 22}L950 ${M - 34}V${M + 34}L758 ${M + 22}z" fill="#120a07"/><rect x="714" y="${M - 58}" width="13" height="116" rx="3" fill="#e0b775" stroke="#6b4318" stroke-width="2"/>` + scroll('#5a1f09') + pegs(66, 28, 2, [134, 234], '#c9a25a'))});
const PIZZ = neck({tuning: [55, 62, 69, 76], frets: 20, className: 'violin', title: 'Pizzicato Strings', plain: true, nut: 12, bridge: 72, end: 61.4, tall: 21,
  body: svg(violinBody(363, 632, 152, 104, 187) + fholes(716, 86) + `<path d="M764 ${M - 22}L930 ${M - 36}V${M + 36}L764 ${M + 22}z" fill="#120a07"/><path d="M880 ${M - 168}C950 ${M - 160} 976 ${M - 96} 960 ${M - 52}C930 ${M - 44} 884 ${M - 60} 872 ${M - 100}z" fill="#160c08"/><rect x="714" y="${M - 60}" width="12" height="120" rx="3" fill="#ecc98b" stroke="#6b4318" stroke-width="2"/>` + scroll('#7a2f0e') + pegs(66, 28, 2, [134, 234], '#1c0f09'))});

const KOTO_FACE = {first: 55, last: 83, wide: 26, widest: 1240, build(stage, map) {
  // Hirajōshi on D, thirteen strings, the farthest first. Left of its bridge a string can be pressed, one or two semitones up.
  const tuning = [62, 55, 57, 58, 62, 63, 67, 69, 70, 74, 75, 79, 81], numbers = '一二三四五六七八九十斗為巾', place = div('bars');
  tuning.forEach((key, i) => {
    const height = 80 / 13, y = 10 + i * height, bridge = 22 + i * 4;
    const wire = at(div('line'), 3, y + height / 2, 94, 0);
    const pressed = [2, 1].map((up, n) => at(sounding({}, key + up, 'cell press', {}), 4 + n * (bridge - 4) / 2, y, (bridge - 4) / 2, height));
    const main = at(sounding(map, key, 'cell', {}), bridge, y, 96 - bridge, height);
    pressed.forEach(e => { map[e.dataset.key] ??= e; });
    main.wire = wire;
    pressed.forEach(e => e.wire = wire);
    place.append(wire, ...pressed, main, at(div('ji'), bridge, y - 1, 0, height + 2), at(make('small', {textContent: numbers[i]}), 97.2, y, 2, height));
  });
  for (const key of tuning) map[key] = [...place.querySelectorAll('.key:not(.press)')].find(e => +e.dataset.key === key);
  place.addEventListener('pointerdown', press);
  stage.append(place, div('note-line', 'Pluck to the right of the bridges. To the left, press the string to raise it: one or two semitones'));
}};
const DULCIMER = {first: 55, last: 81, wide: 24, widest: 1080, build(stage, map) {
  const place = div('bars'), treble = [56, 57, 59, 61, 62, 64, 66, 67, 69, 71, 72, 74], bass = [55, 57, 59, 60, 62, 64, 65, 67, 69, 70, 72];
  const side = y => 3 + 17.5 * (1 - (y - 9) / 83);  // the case narrows towards the top
  const course = (key, y, left, right, from, to) => {
    const e = at(sounding(map, key, 'cell course'), left, y - 3.1, right - left, 6.2);
    e.wire = at(div('pair'), from, y, to - from, 0);
    place.append(e.wire, e);
  };
  // The treble bridge parts its strings two to three, which makes the left side a fifth higher.
  // Bass strings pass through it, and are struck to the left of their own bridge.
  bass.forEach((key, i) => { const y = 84.6 - i * 6.7; course(key, y, 60, 77, side(y), 77); });
  treble.forEach((key, i) => { const y = 88 - i * 6.7; course(key + 7, y, side(y), 40.5, side(y), 40.5); course(key, y, 41.5, 60, 41.5, 100 - side(y)); });
  place.append(at(div('dulcimer-bridge'), 40.5, 9, 1, 83), at(div('dulcimer-bridge'), 77, 9, 1, 83));
  place.addEventListener('pointerdown', press);
  stage.append(art('<svg viewBox="0 0 100 100" preserveAspectRatio="none"><path d="M18.5 3H81.5L100 97H0z" fill="#6b3616"/><path d="M21 8H79L96.5 92H3.5z" fill="#d9a865"/><g fill="#2a140a" stroke="#8a5a28" stroke-width=".6"><ellipse cx="26" cy="50" rx="3.2" ry="7.5"/><ellipse cx="86.5" cy="68" rx="3.2" ry="7.5"/></g></svg>'), place);
}};


// --- The purple toy guitar, traced from a photograph. Its keys are marked Sol La Ti Do Re Mi Fa and so on, without sharps. Its three buttons play a beat and a tune through the engine.
const TOY_BEATS = [null, ['x...x...x...x...', '....x.......x...', 'x.x.x.x.x.x.x.x.'], ['x..x..x.x..x..x.', '....x.......x..x', 'xxxxxxxxxxxxxxxx'],
  ['x.....x.x.....x.', '....x..x....x...', 'x.xxx.xxx.xxx.xx'], ['x.x.x.x.x.x.x.x.', '..x...x...x...xx', '.x.x.x.x.x.x.x.x']];
// "Yankee Doodle", which is traditional, in eighths: key and length. The real one's tune is not known.
const TOY_TUNE = [[60, 1], [60, 1], [62, 1], [64, 1], [60, 1], [64, 1], [62, 1], [55, 1], [60, 1], [60, 1], [62, 1], [64, 1], [60, 2], [59, 2], [60, 1], [60, 1], [62, 1], [64, 1], [65, 1], [64, 1], [62, 1], [60, 1], [59, 1], [55, 1], [57, 1], [59, 1], [60, 2], [60, 2]];
let toyTimer;
const TOY_KEYS = [55, 57, 59, 60, 62, 64, 65, 67, 69, 71, 72, 74, 76];
const TOY_GUITAR = {first: 55, last: 76, wide: 26, widest: 1240, build(stage, map) {
  const place = div('bars'), px = X => (X - 45) * .05868 + .5, py = Y => (Y - 68) * .1516 + 2;  // from the photograph's pixels to %
  TOY_KEYS.forEach((key, i) => {
    const e = at(sounding(map, key, 'toy-key ' + ['green', 'red', 'yellow', 'blue'][i % 4]), px(396.5 + i * 53.1), py(327 + i * 2.9), 3.11, 17);
    e.append(make('small', {textContent: ['Do', 'Re', 'Mi', 'Fa', 'Sol', 'La', 'Ti'][(i + 4) % 7]}));
    place.append(e);
  });
  place.addEventListener('pointerdown', press);
  let beat = 0, speed = 1, step = 0, tune = -1, wait = 0, held = [];  // `tune` is the place in the demo, -1 when it is off
  const hush = () => { for (const key of held) note(key, 0, 'toy'); held = []; };
  // shortcut: a page timer keeps the beat, so it can wobble on a busy computer. Move it into the engine if that shows.
  const tick = () => {
    if (!stage.contains(place) || (!beat && tune < 0) || !node) return hush();
    held = held.filter(key => key >= 55 || note(key, 0, 'toy'));
    TOY_BEATS[beat || 1].forEach((line, i) => { if (line[step] === 'x') { const key = [36, 38, 42][i]; note(key, 100, 'toy'); held.push(key); } });
    if (tune >= 0 && step % 2 === 0 && --wait <= 0) {
      hush();
      if (tune === 2 * TOY_TUNE.length) { tune = -1; show(); }
      else { const [key, length] = TOY_TUNE[tune++ % TOY_TUNE.length]; note(key, 100, 'toy'); held.push(key); wait = length; }
    }
    step = (step + 1) % 16;
    toyTimer = setTimeout(tick, 15000 / [95, 130, 175][speed]);
  };
  const go = () => { clearTimeout(toyTimer); hush(); step = wait = 0; Promise.resolve(start()).then(() => { clearTimeout(toyTimer); tick(); }); };
  const button = (className, shape, x, y, act) => {
    const e = at(make('button', {className: 'toy-button ' + className, innerHTML: `<svg viewBox="0 0 40 40"><path d="${shape}"/></svg>`, onclick: () => { act(); show(); }}), px(x) - 3.4, py(y) - 8.8, 6.8, 17.6);
    stage.append(e);
    return e;
  };
  stage.append(art(TOY_BODY), place);
  const rhythm = button('green', 'M20 3a17 17 0 0 1 0 34a8.5 8.5 0 0 1 0-17a8.5 8.5 0 0 0 0-17z', 1124, 548, () => { beat = (beat + 1) % TOY_BEATS.length; if (tune < 0) go(); });
  const fast = button('blue', 'M20 8L33 31H7z', 1299, 470, () => { speed = (speed + 1) % 3; });
  const demo = button('red', 'M20 6l4 10 11 1-8 7 2 11-9-6-9 6 2-11-8-7 11-1z', 1472, 572, () => { tune = tune < 0 ? 0 : -1; go(); });
  const show = () => {
    rhythm.setAttribute('aria-pressed', beat > 0);
    rhythm.setAttribute('aria-label', `Rhythm: ${beat || 'off'}`);
    fast.setAttribute('aria-label', `Rhythm Speed: ${['slow', 'medium', 'fast'][speed]}`);
    demo.setAttribute('aria-pressed', tune >= 0);
    demo.setAttribute('aria-label', 'Demo');
  };
  show();
  stage.append(at(dial('lever', 'Volume', 0), px(1196) - 3.5, py(257) - 9, 7, 18));
}};
// A closed curve through the middles of a rough outline's edges.
const blob = points => points.map(([x, y], i) => { const [a, b] = points[(i + 1) % points.length]; return `${i ? '' : `M${(points.at(-1)[0] + x) / 2} ${(points.at(-1)[1] + y) / 2}`}Q${x} ${y} ${(x + a) / 2} ${(y + b) / 2}`; }).join('') + 'z';
// In the pixels of the photograph. The maker's logo is left out.
const TOY_BODY = `<svg viewBox="0 0 1000 387" preserveAspectRatio="none"><defs><linearGradient id="plum" x2="0" y2="1"><stop stop-color="#7a3fbe"/><stop offset=".3" stop-color="#5c2a9d"/><stop offset="1" stop-color="#431a80"/></linearGradient>
  <clipPath id="toy-grille"><path d="${blob([[1326, 270], [1440, 220], [1540, 170], [1600, 196], [1636, 320], [1634, 440], [1590, 506], [1510, 500], [1430, 420], [1350, 330]])}"/></clipPath><path id="toy-arc1" d="M1158 498Q1210 518 1192 590"/><path id="toy-arc2" d="M1290 398Q1410 404 1380 540"/><path id="toy-arc3" d="M1524 536Q1560 560 1540 600"/><path id="toy-arc4" d="M1112 226Q1138 172 1204 160"/></defs>
  <g transform="translate(5 8) scale(.5868) translate(-45 -68)"><g stroke="#2f1062" stroke-width="6" fill="url(#plum)">
  <path d="${blob([[46, 180], [110, 178], [185, 190], [250, 250], [330, 296], [400, 306], [400, 432], [352, 448], [318, 466], [270, 440], [200, 370], [120, 316], [58, 270], [36, 226]])}"/>
  <path d="${blob([[1070, 340], [1080, 250], [1054, 160], [1090, 70], [1180, 66], [1230, 136], [1320, 156], [1400, 136], [1470, 78], [1580, 58], [1670, 100], [1728, 200], [1740, 360], [1712, 560], [1660, 680], [1520, 706], [1400, 670], [1290, 612], [1160, 636], [1010, 678], [900, 668], [846, 606], [880, 546], [970, 480], [1060, 440]])}"/></g>
  <path d="${blob([[1092, 330], [1108, 240], [1082, 160], [1110, 98], [1168, 96], [1216, 160], [1320, 184], [1420, 160], [1490, 106], [1580, 88], [1652, 122], [1702, 210], [1712, 360], [1686, 550], [1640, 654], [1520, 678], [1410, 644], [1290, 586], [1150, 610], [1010, 650], [916, 642], [880, 606], [904, 562], [990, 498], [1080, 452]])}" fill="none" stroke="#8d5bd0" stroke-width="4" opacity=".7"/>
  <path d="M1384 146C1470 126 1500 76 1590 80C1690 90 1732 200 1730 300C1730 360 1728 400 1722 438L1660 426C1668 360 1668 290 1650 236C1630 178 1580 148 1530 152C1470 160 1450 206 1388 214C1374 196 1368 168 1384 146z" fill="#ffd21a" stroke="#a87f00" stroke-width="3"/>
  <path d="${blob([[1326, 270], [1440, 220], [1540, 170], [1600, 196], [1636, 320], [1634, 440], [1590, 506], [1510, 500], [1430, 420], [1350, 330]])}" fill="#e92a26" stroke="#8f1512" stroke-width="4"/>
  <g clip-path="url(#toy-grille)" stroke="#b81815" stroke-width="7" stroke-linecap="round">${Array.from({length: 11}, (_, i) => { const t = i / 10, x = 1366 + 200 * t, y = 292 + 188 * t, l = 60 + 170 * Math.sin(Math.PI * (.12 + .68 * t)); return `<path d="M${x} ${y}L${Math.min(1618, x + l * .72)} ${y - l * .72}"/>`; }).join('')}</g>
  <path d="M372 316L1100 336Q1172 350 1172 414Q1168 484 1090 484L380 424Q360 370 372 316z" fill="#5f2ca3" stroke="#2f1062" stroke-width="5"/><path d="M384 326L1096 347Q1158 358 1158 414Q1154 470 1090 471L392 414" fill="none" stroke="#8d5bd0" stroke-width="3" opacity=".7"/>
  ${[[105, 278], [152, 306], [196, 342], [240, 372], [286, 406]].map(([x, y]) => `<g transform="rotate(28 ${x} ${y})"><circle cx="${x}" cy="${y}" r="21" fill="#4b1f8c"/><rect x="${x - 11}" y="${y - 12}" width="22" height="36" rx="9" fill="#7a45c4" stroke="#371272" stroke-width="3"/></g>`).join('')}
  <circle cx="1196" cy="257" r="60" fill="#51239a" stroke="#3a1478" stroke-width="4"/><ellipse cx="1196" cy="259" rx="29" ry="21" fill="#2a0c5c"/>
  <g fill="#ffe98a" font-family="Trebuchet MS, sans-serif" font-weight="700" font-size="24"><text><textPath href="#toy-arc1">RHYTHM</textPath></text><text><textPath href="#toy-arc2">RHYTHM SPEED</textPath></text><text><textPath href="#toy-arc3">DEMO</textPath></text><text><textPath href="#toy-arc4">VOLUME</textPath></text></g>
  <g font-size="38" font-family="Segoe UI Symbol, sans-serif" fill="#ffe98a">${[[1298, 240, '♪'], [1346, 236, '♫', '#4d9df0'], [1314, 282, '♪'], [1352, 398, '♫'], [1212, 426, '♫'], [1208, 486, '♪'], [1226, 530, '♫', '#4d9df0'], [1404, 486, '♪'], [1450, 490, '♫', '#4d9df0'], [1598, 532, '♫'], [1636, 520, '♪'], [1232, 596, '♫'], [1372, 578, '♪', '#3fae74'], [1300, 590, '♫', '#d8433c'], [1396, 640, '♫', '#4d9df0'], [1516, 654, '♪', '#3fae74'], [1550, 646, '♫', '#d8433c'], [920, 640, '♫']].map(([x, y, sign, fill]) => `<text x="${x}" y="${y}"${fill ? ` fill="${fill}"` : ''}>${sign}</text>`).join('')}</g></g></svg>`;

// By the Instrument control's value: [face, class, room colour, panel, accent]
const FACES = {
  0: [GRAND, 'grand', '#17120e', '#241c16', '#e3b25c'], 8: [UPRIGHT, 'upright', '#241a14', '#3a281c', '#d9a35f'], 9: [HONKY, 'honky', '#2b120e', '#431d15', '#f0b04a'],
  12: [FORTE, 'forte', '#1d2620', '#2d3a31', '#dcb878'], 30: [HARPSICHORD, 'harpsi', '#10211f', '#1b3532', '#e6bf62'], 31: [CLAVICHORD, 'clavi', '#211d18', '#352d24', '#d6ae76'],
  17: [TOY, 'toy', '#123a5a', '#1b4d75', '#ffd23f'], 34: [CELESTA, 'celesta', '#1a2233', '#28344c', '#d8c08c'],
  10: [RHODES, 'rhodes', '#1b1420', '#2a2031', '#d8dce2'], 11: [WURLI, 'wurli', '#2a1c12', '#3f2b1c', '#e88b3a'], 40: [CLAV, 'clavinet', '#2a1a10', '#40291a', '#f0a63c'], 41: [CP80, 'cp80', '#14161b', '#23262e', '#d8dce2'],
  13: [HARP, 'harp', '#1f1822', '#322738', '#e9c46a'], 14: [NYLON, 'nylon', '#2a150f', '#412318', '#e6a15a'], 26: [STEEL, 'steel', '#17232b', '#253742', '#e9bf7c'], 29: [UKE, 'uke', '#0d3438', '#174b50', '#f2b266'],
  27: [BANJO, 'banjo', '#2a2415', '#403821', '#e8c777'], 28: [KOTO_FACE, 'koto', '#2a1216', '#431f25', '#e9c79a'], 32: [BASS, 'bass', '#141318', '#25232c', '#d98b4e'], 33: [PIZZ, 'violin', '#231016', '#3a1c25', '#e59a5b'],
  45: [KIDS_XYLO, 'kids', '#0e4a5e', '#17637c', '#ffd21e'], 44: [TOY_GUITAR, 'purple', '#1f1433', '#35225a', '#ffd21f'],
  15: [DULCIMER, 'dulcimer', '#1c2618', '#2e3d28', '#e0b06c'], 16: [MARIMBA, 'marimba', '#21150f', '#38251a', '#e6b45e'], 35: [VIBES, 'vibes', '#161a26', '#262c3f', '#e8c86a'], 36: [XYLO, 'xylo', '#1f1a14', '#352c22', '#e29a5a'],
  37: [GLOCK, 'glock', '#18202b', '#293546', '#cfd9e4'], 38: [KALIMBA, 'kalimba', '#2a1c0e', '#423019', '#f0b761'], 39: [CHIMES, 'chimes', '#1c1712', '#30281f', '#e8c15a'],
  2: [PSR16, 'psr sixteen', '#1c1d1f', '#2a2c2f', '#2bb58f'],
};
for (const value of [1, 4, 5, 6, 7, 18, 19, 20, 21, 22, 23, 24, 25]) FACES[value] = [PSR36, 'psr', '#1c1d1f', '#2a2c2f', '#2bb5a5'];

let face = null;
function showFace(value, map) {
  const paint = (background, panel, accent) => {
    for (const [name, colour] of [['--bg', background], ['--panel', panel], ['--gold', accent], ['--line', `color-mix(in srgb, ${accent} 30%, ${panel})`]])
      document.documentElement.style.setProperty(name, colour);
  };
  $('playing').append($('clavinet'));  // out of the old case before it is cleared
  for (const key in map) delete map[key];
  dials = {};
  clearTimeout(toyTimer);
  panel = null;
  $('stage').replaceChildren();
  if (isConn(value)) { face = null; return paint('#0d0f12', '#1a1e24', '#e3b25c'); }
  const [shape, className, ...colours] = FACES[value];
  face = shape;
  $('stage').className = className;
  $('stage').style.setProperty('--wide', shape.wide);
  $('stage').style.setProperty('--widest', shape.widest + 'px');
  shape.build($('stage'), map);
  $('pedal').hidden = !!$('stage').querySelector('.foot[data-cc="64"]');
  paint(...colours);
}
