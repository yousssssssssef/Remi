// The electrical side of the bench: which holes are joined, what voltage each one carries, and what every part
// does as a result. No rendering here, so it also runs in Node (test/circuit.test.mjs).
//
// An endpoint is 'A:a21' (breadboard, column a, row 21), 'A:L+20' (left rail, red, hole 20) or 'enc:CLK' (a pin).

export const NET = {  // wire colours by job: the only strong colours in the interface
  '5V': '#ff4b3e', '3V3': '#ff9d2e', GND: '#59636b', SCK: '#ffd93b', SDA: '#3fd07f', CS: '#4aa3ff', A0: '#b07bff', RESET: '#9fb4c0',
  CLK: '#f1f4f2', DT: '#a9b3b6', SW: '#c79273', BCLK: '#ff6fae', LRC: '#35d6e8', DIN: '#b5e550', MICSD: '#23c4a7', SPKP: '#9a5a3c', SPKN: '#eceee9',
};

// ---------------------------------------------------------------- where every pin sits
const S3_LEFT = ['3V3', '3V3b', 'RST', '4', '5', '6', '7', '15', '16', '17', '18', '8', '3', '46', '9', '10', '11', '12', '13', '14', '5V', 'GND'];
const S3_RIGHT = ['GND2', 'TX', 'RX', '1', '2', '42', '41', '40', '39', '38', '37', '36', '35', '0', '45', '48', '47', '21', '20', '19', 'GND3', 'GND4'];
export const SEATS = {
  s3: Object.fromEntries([...S3_LEFT.map((n, i) => [n, `A:b${i + 1}`]), ...S3_RIGHT.map((n, i) => [n, `A:j${i + 1}`])]),
};
const GPIO = [...S3_LEFT, ...S3_RIGHT].filter((n) => /^(\d+|TX|RX)$/.test(n));

// ---------------------------------------------------------------- the finished build, in the order you wire it
const W = (id, a, b, net, group, what) => ({ id, a, b, net, group, what });
export const BUILD = [  // S3 end first. The same table as docs/s3-build.md; the test compares it with the firmware's config.h
  W('p1', 'A:a1', 'A:L+0', '3V3', 'power', 'The S3 makes 3.3 V for the red rail.'),
  W('p2', 'A:a22', 'A:L-19', 'GND', 'power', 'Ground for every part, on the blue rail.'),
  W('s1', 'A:L+14', 'tft:VCC', '3V3', 'screen', 'Power for the screen.'),
  W('s2', 'A:L-14', 'tft:GND', 'GND', 'screen', 'Ground for the screen.'),
  W('s3', 'A:a15', 'tft:CS', 'CS', 'screen', 'CS tells the screen the data is for it.'),
  W('s4', 'A:a16', 'tft:RESET', 'RESET', 'screen', 'RESET restarts the screen at power-on.'),
  W('s5', 'A:a17', 'tft:A0', 'A0', 'screen', 'A0 separates commands from pixels.'),
  W('s6', 'A:a18', 'tft:SDA', 'SDA', 'screen', 'SDA carries every pixel.'),
  W('s7', 'A:a19', 'tft:SCK', 'SCK', 'screen', 'SCK is the beat the pixels move to.'),
  W('s8', 'A:L+16', 'tft:LED', '3V3', 'screen', 'LED powers the light behind the picture.'),
  W('k1', 'A:L-22', 'enc:GND', 'GND', 'knob', 'Ground for the knob.'),
  W('k2', 'A:L+22', 'enc:+', '3V3', 'knob', '3.3 V only. 5 V here would reach the S3 pins.'),
  W('k3', 'A:a12', 'enc:SW', 'SW', 'knob', 'SW goes low when you press.'),
  W('k4', 'A:a11', 'enc:DT', 'DT', 'knob', 'DT and CLK together say which way you turned.'),
  W('k5', 'A:a10', 'enc:CLK', 'CLK', 'knob', 'CLK changes on every click.'),
  W('a1', 'A:a21', 'amp:Vin', '5V', 'sound', 'The only 5 V wire. It goes straight from the S3 to the amplifier.'),
  W('a2', 'A:L-8', 'amp:GND', 'GND', 'sound', 'Ground for the amplifier.'),
  W('a3', 'A:a9', 'amp:DIN', 'DIN', 'sound', 'DIN carries the sound as numbers.'),
  W('a4', 'A:a8', 'amp:BCLK', 'BCLK', 'sound', 'BCLK ticks once per bit.'),
  W('a5', 'A:a7', 'amp:LRC', 'LRC', 'sound', 'LRC marks the left and right channel.'),
  W('a6', 'amp:SPK+', 'spk:+', 'SPKP', 'sound', 'The brown speaker lead goes in the + screw terminal.'),
  W('a7', 'amp:SPK-', 'spk:-', 'SPKN', 'sound', 'The white lead goes in −. Never connect it to ground.'),
  W('m1', 'A:L+4', 'mic:VDD', '3V3', 'mic', 'The microphone takes 3.3 V only.'),
  W('m2', 'A:L-4', 'mic:GND', 'GND', 'mic', 'Ground for the microphone.'),
  W('m3', 'A:L-2', 'mic:L/R', 'GND', 'mic', 'L/R to ground picks the left channel, which Remi listens to.'),
  W('m4', 'A:a5', 'mic:WS', 'LRC', 'mic', 'WS marks the start of each sample.'),
  W('m5', 'A:a4', 'mic:SCK', 'BCLK', 'mic', 'SCK is the microphone\'s clock.'),
  W('m6', 'A:a6', 'mic:SD', 'MICSD', 'mic', 'SD brings your voice into the S3.'),
];
export const PINS = {  // the S3 pin each signal needs
  tft: { CS: '9', RESET: '10', A0: '11', SDA: '12', SCK: '13' }, enc: { CLK: '17', DT: '18', SW: '8' }, amp: { LRC: '7', BCLK: '15', DIN: '16' }, mic: { SCK: '4', WS: '5', SD: '6' },
};
export const GROUPS = [
  { id: 'power', name: 'Power', part: 's3', done: 'The red rail carries 3.3 V and the blue one is ground.' },
  { id: 'screen', name: 'Screen', part: 'tft', done: 'Remi appears on the screen.' },
  { id: 'knob', name: 'Knob', part: 'enc', done: 'Drag the knob to turn it. Click to press.' },
  { id: 'sound', name: 'Sound', part: 'amp', done: 'Remi has a voice. Turn sound on to hear him.' },
  { id: 'mic', name: 'Microphone', part: 'mic', done: 'Remi can hear you. Open Ask Remi and press the knob.' },
];

// ---------------------------------------------------------------- joined holes
/** The metal strip an endpoint belongs to: five holes a–e or f–j, a whole rail, or a loose pin. */
export function strip(ep) {
  const [part, pin] = split(ep), hole = pin.match(/^([a-j])(\d+)$/), rail = pin.match(/^([LR][+-])\d+$/);
  if (part.length > 1) return ep;
  if (rail) return `${part}:${rail[1]}`;
  return hole ? `${part}:${hole[1] < 'f' ? 'a' : 'f'}${hole[2]}` : ep;
}
export function split(ep) { const i = ep.indexOf(':'); return [ep.slice(0, i), ep.slice(i + 1)]; }
export function pinAt(part, pin) { return SEATS[part]?.[pin] ?? `${part}:${pin}`; }

/** Plain name for an endpoint: 'a21 on the breadboard', 'red rail', 'CLK on the knob'. */
const PART_NAME = { enc: 'the knob', amp: 'the amplifier', spk: 'the speaker', tft: 'the screen', mic: 'the microphone' };
export function nameOf(ep) {
  const [part, pin] = split(ep), rail = pin.match(/^[LR]([+-])/);
  if (rail) return `${rail[1] === '+' ? 'red' : 'blue'} rail`;
  return part.length === 1 ? `${pin} on the breadboard` : `${pin} on ${PART_NAME[part]}`;
}
/** The part pin plugged into this endpoint's strip, if any. */
export function seatedAt(ep) {
  const s = strip(ep);
  for (const [part, pins] of Object.entries(SEATS)) for (const [pin, hole] of Object.entries(pins)) if (strip(hole) === s) return { part, pin: pin.replace(/^(3V3|GND)\w$/, '$1') };
  return null;
}

/** Works out the whole bench. usb: is the board powered; pad: is the S3's 5V pin fed from USB. */
export function solve(wires, { usb = true, pad = true } = {}) {
  const up = new Map();
  const find = (x) => { let r = x; while (up.has(r)) r = up.get(r); if (r !== x) up.set(x, r); return r; };
  const join = (a, b) => { a = find(strip(a)); b = find(strip(b)); if (a !== b) up.set(a, b); };
  for (const w of wires) join(w.a, w.b);
  const s3 = SEATS.s3;
  join(s3['3V3'], s3['3V3b']); for (const g of ['GND2', 'GND3', 'GND4']) join(s3.GND, s3[g]);
  const net = (ep) => find(strip(ep)), pin = (part, p) => net(pinAt(part, p)), same = (a, b) => a === b;
  const g = net(s3.GND), v3 = net(s3['3V3']), v5 = net(s3['5V']);

  const issues = [], add = (level, id, title, detail, fix, part, groups) => issues.push({ level, id, title, detail, fix, part, groups });
  const short5 = pad && same(v5, g), short3 = same(v3, g), mixed = pad && same(v5, v3);
  if (short5 || short3) add('danger', 'short', `${short5 ? '5 V' : '3.3 V'} is connected straight to ground`, 'A short circuit. The board shuts down, and thin wires can get hot enough to burn you.', 'Unplug USB first. Then remove the wire that joins a red rail to a blue one.', 's3');
  if (mixed) add('danger', 'mixed', '5 V is joined to 3.3 V', 'The S3, the screen and the microphone all take 3.3 V. This can destroy all of them at once.', 'Remove the wire joining the S3\'s 5V pin to the red rail.', 's3');
  const on = usb && !short5 && !short3 && !mixed;
  const volt = (n) => (!on ? 0 : same(n, g) ? 0 : same(n, v3) ? 3.3 : same(n, v5) ? (pad ? 5 : 0) : null);
  const is5 = (n) => pad && same(n, v5) && !mixed && !short5;

  const hurt = new Set();
  for (const p of GPIO) if (is5(net(s3[p]))) { hurt.add('s3'); add('danger', 'gpio' + p, `5 V is reaching S3 pin ${p}`, 'S3 pins accept 3.3 V at most. 5 V can kill the pin or the whole chip.', `Remove the 5 V wire from pin ${p}.`, 's3'); }

  if (is5(net('A:L+0'))) { hurt.add('s3'); add('danger', 'rail5', 'The red rail is on 5 V', 'The screen, knob and microphone all hang on this rail. The knob passes 5 V into the S3, and the microphone dies.', 'The red rail starts at a1, the 3V3 pin. Only the amplifier goes to a21.', 's3'); }

  /** Power for one part: 'ok', 'off', or 'reversed' (which usually kills it). */
  const supply = (part, plus, name, group) => {
    const p = pin(part, plus), m = pin(part, 'GND');
    if (same(m, v3) || same(m, v5)) { if (same(p, g)) { hurt.add(part); add('danger', part + 'rev', `Power to ${name} is backwards`, 'Plus and ground are swapped. Most chips die within a second of this.', `Swap the two power wires on ${name}.`, part, [group]); return 'reversed'; } }
    if (!same(m, g)) { add('fault', part + 'gnd', `${cap(name)} has no ground`, 'Current needs a way back. Without ground, nothing in the part works, even with every other wire in place.', `Connect GND on ${name} to the blue rail.`, part, [group]); return 'off'; }
    if (!same(p, v3) && !same(p, v5)) { add('fault', part + 'pwr', `${cap(name)} has no power`, `Nothing is connected to its ${plus} pin.`, `Connect ${plus} to ${part === 'amp' ? 'the S3\'s 5V pin, a21' : 'the red rail'}.`, part, [group]); return 'off'; }
    return 'ok';
  };
  const signal = (part, p, gpio) => same(pin(part, p), net(s3[gpio]));
  const missing = (part, map) => Object.entries(map).filter(([p, io]) => !signal(part, p, io));
  const list = (m) => m.map(([p, io]) => `${p} to pin ${io}`).join(', ');

  // Screen
  let screen = 'off';
  if (supply('tft', 'VCC', 'the screen', 'screen') === 'ok') {
    const lit = same(pin('tft', 'LED'), v3) || same(pin('tft', 'LED'), v5), lost = missing('tft', PINS.tft);
    screen = !lit ? 'dark' : lost.length ? 'white' : 'ok';
    if (!lit) add('fault', 'tftled', 'The screen has no backlight', 'The picture is there but too dark to see. Tilt it under a lamp and you can just make it out.', 'Connect LED to 3.3 V.', 'tft', ['screen']);
    if (lost.length) add('fault', 'tftsig', 'The screen isn\'t getting its data', 'A lit white screen means it has power but never received a picture.', `Connect ${list(lost)}.`, 'tft', ['screen']);
  }
  // Knob: the firmware turns on the S3's own pull-ups, so a missing + wire does no harm.
  const eplus = pin('enc', '+'), eg = same(pin('enc', 'GND'), g), knob = { turn: 0, press: false };
  if (is5(eplus)) { hurt.add('s3'); add('danger', 'enc5', 'The knob is on 5 V', 'It passes that 5 V straight to S3 pins 17 and 18, which accept 3.3 V at most.', 'Move the + wire to the 3.3 V rail.', 'enc', ['knob']); }
  if (!eg) add('fault', 'encgnd', 'The knob has no ground', 'Turning and pressing connect pins to ground, so without it nothing happens.', 'Connect GND on the knob to the blue rail.', 'enc', ['knob']);
  else {
    if (signal('enc', 'CLK', '17') && signal('enc', 'DT', '18')) knob.turn = 1;
    else if (signal('enc', 'CLK', '18') && signal('enc', 'DT', '17')) { knob.turn = -1; add('fault', 'encswap', 'The knob turns the wrong way', 'CLK and DT are swapped, so right becomes left. Nothing is harmed.', 'Swap the CLK and DT wires.', 'enc', ['knob']); }
    else add('fault', 'encsig', 'Turning the knob does nothing', 'The S3 needs both CLK and DT to tell a turn from noise.', `Connect ${list(missing('enc', { CLK: '17', DT: '18' }))}.`, 'enc', ['knob']);
    knob.press = signal('enc', 'SW', '8');
    if (!knob.press) add('fault', 'encsw', 'Pressing the knob does nothing', 'SW isn\'t reaching the S3.', 'Connect SW to pin 8.', 'enc', ['knob']);
  }
  // Sound
  let sound = 'silent';
  const sp = net('amp:SPK+'), sm = net('amp:SPK-');
  const ends = [net('spk:+'), net('spk:-')];
  if ([sp, sm].some((n) => same(n, g) || same(n, v3) || same(n, v5))) add('danger', 'spkgnd', 'A speaker lead is touching power or ground', 'Both speaker leads are driven by the amplifier. Grounding one shorts its output and can burn it out.', 'Connect the speaker only to the two screw terminals.', 'amp', ['sound']);
  else if (supply('amp', 'Vin', 'the amplifier', 'sound') === 'ok') {
    const lost = missing('amp', PINS.amp), spk = ends.includes(sp) && ends.includes(sm) && sp !== sm;
    if (same(pin('amp', 'Vin'), v5) && !pad) add('fault', 'pad', 'The S3\'s 5V pin is dead', 'Many of these boards leave it unconnected when USB powers them, so a21 reads 0 V.', 'Solder the IN-OUT pads on the back of the board, or run the amplifier from 3.3 V.', 's3', ['power', 'sound']);
    else if (lost.length) add('fault', 'ampsig', 'The amplifier isn\'t getting sound data', 'It stays silent unless all three wires arrive.', `Connect ${list(lost)}.`, 'amp', ['sound']);
    else if (!spk) add('fault', 'spk', 'The speaker isn\'t connected', 'The amplifier has nothing to move.', 'Put the two speaker leads in the screw terminals.', 'spk', ['sound']);
    else { sound = same(pin('amp', 'Vin'), v5) ? 'ok' : 'quiet'; if (sound === 'quiet') add('note', 'amp3', 'The amplifier is running from 3.3 V', 'It works, but quietly.', 'Move Vin to a21, the S3\'s 5V pin, for full volume.', 'amp', ['sound']); }
  }
  // Microphone
  let mic = 'deaf';
  if (is5(pin('mic', 'VDD'))) { hurt.add('mic'); add('danger', 'mic5', 'The microphone is on 5 V', 'It is rated for 3.3 V. At 5 V it usually dies for good, without a sound or a smell.', 'Move VDD to 3.3 V, and expect to replace the microphone.', 'mic', ['mic']); }
  else if (supply('mic', 'VDD', 'the microphone', 'mic') === 'ok') {
    const lost = missing('mic', PINS.mic);
    if (lost.length) add('fault', 'micsig', 'The microphone isn\'t reaching the S3', 'Remi hears complete silence.', `Connect ${list(lost)}.`, 'mic', ['mic']);
    else if (!same(pin('mic', 'L/R'), g)) add('fault', 'miclr', 'The microphone is on the wrong channel', 'L/R decides whether it talks on the left or right channel. Remi listens on the left, so L/R must be at ground.', 'Connect L/R to the blue rail.', 'mic', ['mic']);
    else mic = 'ok';
  }
  const alive = on && !hurt.has('s3');
  const rank = { danger: 0, fault: 1, note: 2 };
  issues.sort((a, b) => rank[a.level] - rank[b.level]);
  return {
    issues, hurt, alive, on,
    screen: alive ? screen : 'off', knob: alive ? knob : { turn: 0, press: false }, sound: alive ? sound : 'silent', mic: alive ? mic : 'deaf',
    net, joined: (a, b) => net(a) === net(b),
    /** What a multimeter shows with its black probe on ground. */
    probe(ep) {
      const n = net(ep), v = volt(n), io = GPIO.filter((p) => net(s3[p]) === n);
      if (v !== null) return { v, kind: same(n, g) ? 'Ground' : same(n, v3) ? '3.3 V power' : '5 V power' };
      if (io.length) return { v: null, kind: `Signal, S3 pin ${io.join(' and ')}`, signal: true };
      return { v: null, kind: 'Not connected' };
    },
  };
}
const cap = (s) => s[0].toUpperCase() + s.slice(1);

// ---------------------------------------------------------------- mistakes people really make
const swap = (wires, id, change) => wires.map((w) => (w.id === id ? { ...w, ...change } : w));
/** Swaps the S3 ends of two wires. */
const cross = (wires, x, y) => { const at = (id) => BUILD.find((w) => w.id === id).a; return swap(swap(wires, x, { a: at(y) }), y, { a: at(x) }); };
export const MISTAKES = [
  { id: 'mic5', title: 'Microphone on 5 V', hint: 'Remi can\'t hear anything.', wire: 'm1', also: ['a1'], make: (w) => cross(w, 'm1', 'a1') },
  { id: 'swapped', title: 'Knob wires swapped', hint: 'Menus move the wrong way.', wire: 'k5', also: ['k4'], make: (w) => cross(w, 'k4', 'k5') },
  { id: 'row', title: 'One row off', hint: 'The screen is lit but white.', wire: 's7', make: (w) => swap(w, 's7', { a: 'A:a20' }) },
  { id: 'sound', title: 'Sound wires swapped', hint: 'Everything runs, but there is no sound.', wire: 'a3', also: ['a4'], make: (w) => cross(w, 'a3', 'a4') },
  { id: 'led', title: 'Backlight wire missing', hint: 'The screen looks dead.', wire: 's8', make: (w) => w.filter((x) => x.id !== 's8') },
  { id: 'ground', title: 'Forgotten ground', hint: 'The speaker is silent.', wire: 'a2', make: (w) => w.filter((x) => x.id !== 'a2') },
  { id: 'spk', title: 'Speaker lead to ground', hint: 'No sound, and the amplifier gets warm.', wire: 'a7', make: (w) => swap(w, 'a7', { a: 'A:L-10' }).concat({ id: 'x', a: 'A:L-11', b: 'amp:SPK-', net: 'SPKN', group: 'sound', what: '' }) },
  { id: 'knob5', title: 'Knob on 5 V', hint: 'The whole board stopped.', wire: 'k2', also: ['a1'], make: (w) => cross(w, 'k2', 'a1') },
  { id: 'rails', title: '5 V on the red rail', hint: 'The whole board stopped.', wire: 'p1', also: ['a1'], make: (w) => cross(w, 'p1', 'a1') },
  { id: 'channel', title: 'L/R left empty', hint: 'Remi can\'t hear anything.', wire: 'm3', make: (w) => w.filter((x) => x.id !== 'm3') },
  { id: 'pad', title: 'Dead 5V pin', hint: 'The speaker is silent, and every wire is right.', wire: null, pad: false, make: (w) => w },
];
