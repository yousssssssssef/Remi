// node --test hardware/lab/test/
import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { BUILD, GROUPS, MISTAKES, NET, PINS, SEATS, solve, strip } from '../js/circuit.js';
const ids = (r) => r.issues.map((i) => i.id);

test('the finished build works and has nothing to report', () => {
  const r = solve(BUILD);
  assert.deepEqual(ids(r), []);
  assert.deepEqual([r.screen, r.knob, r.sound, r.mic, r.alive], ['ok', { turn: 1, press: true }, 'ok', 'ok', true]);
});
test('an empty bench is safe: nothing works, nothing is in danger', () => {
  const r = solve([]);
  assert.ok(r.alive); assert.equal(r.screen, 'off'); assert.ok(r.issues.every((i) => i.level === 'fault'));
});
test('each group works as soon as its last wire is in', () => {
  const want = { power: () => true, screen: (r) => r.screen === 'ok', knob: (r) => r.knob.turn === 1 && r.knob.press, sound: (r) => r.sound === 'ok', mic: (r) => r.mic === 'ok' };
  const seen = [];
  for (const g of GROUPS) { seen.push(...BUILD.filter((w) => w.group === g.id)); assert.ok(want[g.id](solve(seen)), g.id); assert.ok(!solve(seen).issues.some((i) => i.level === 'danger')); }
});
test('removing any single wire is noticed, except the knob\'s spare + wire', () => {
  for (const w of BUILD) { const r = solve(BUILD.filter((x) => x !== w)); assert.equal(r.issues.length > 0, w.id !== 'k2', w.id); }
});
test('every mistake shows up, and dangerous ones are called dangerous', () => {
  const danger = { mic5: 1, spk: 1, knob5: 1, rails: 1 };
  for (const m of MISTAKES) {
    const r = solve(m.make(BUILD), { pad: m.pad ?? true });
    assert.ok(r.issues.length, m.id); assert.equal(r.issues[0].level === 'danger', !!danger[m.id], m.id);
  }
  const of = (id) => { const m = MISTAKES.find((x) => x.id === id); return solve(m.make(BUILD), { pad: m.pad ?? true }); };
  assert.equal(of('swapped').knob.turn, -1); assert.equal(of('sound').sound, 'silent'); assert.equal(of('led').screen, 'dark');
  assert.equal(of('row').screen, 'white'); assert.equal(of('pad').sound, 'silent'); assert.equal(of('channel').mic, 'deaf');
  assert.equal(of('rails').alive, false); assert.equal(of('knob5').alive, false); assert.ok(of('mic5').hurt.has('mic'));
});
test('a short to ground stops the board', () => {
  const r = solve([...BUILD, { a: 'A:L+1', b: 'A:L-1' }]);
  assert.equal(r.issues[0].id, 'short'); assert.equal(r.alive, false); assert.equal(r.probe('A:L+1').v, 0);
});
test('reversed power is caught', () => {
  const r = solve(BUILD.map((w) => (w.id === 's1' ? { ...w, a: 'A:L-13' } : w.id === 's2' ? { ...w, a: 'A:L+13' } : w)));
  assert.equal(r.issues[0].id, 'tftrev');
});
test('the meter reads rails, signals and loose holes', () => {
  const r = solve(BUILD);
  assert.equal(r.probe('A:a21').v, 5); assert.equal(r.probe('A:L+9').v, 3.3); assert.equal(r.probe('A:L-9').v, 0);
  assert.match(r.probe('tft:SCK').kind, /pin 13/); assert.equal(r.probe('A:R+2').kind, 'Not connected');
});
test('no two wire ends share a hole, and no wire sits under a part pin', () => {
  const used = new Set(Object.values(SEATS).flatMap((p) => Object.values(p)));
  for (const set of [BUILD, ...MISTAKES.map((m) => m.make(BUILD))]) {
    const seen = new Set(used);
    for (const w of set) for (const e of [w.a, w.b]) { assert.ok(!seen.has(e) || /^(amp|spk)/.test(e), `${w.id} ${e}`); seen.add(e); }
  }
  for (const w of BUILD) assert.ok(NET[w.net]);
  assert.equal(strip('A:c5'), strip('A:e5')); assert.notEqual(strip('A:e5'), strip('A:f5'));
});
test('the lab uses the same S3 pins and holes as the firmware and the build guide', () => {
  const read = (p) => readFileSync(new URL(p, import.meta.url), 'utf8'), cfg = read('../../firmware/Remi_Device/config.h').split('REMI_BOARD == REMI_ESP32_S3')[1].split('#else')[0];
  const pin = (n) => cfg.match(new RegExp(`PIN_${n} = (\\d+)`))[1];
  assert.deepEqual(PINS, { tft: { CS: pin('TFT_CS'), RESET: pin('TFT_RST'), A0: pin('TFT_DC'), SDA: pin('TFT_MOSI'), SCK: pin('TFT_SCK') }, enc: { CLK: pin('ENC_A'), DT: pin('ENC_B'), SW: pin('ENC_SW') }, amp: { LRC: pin('I2S_LRC'), BCLK: pin('I2S_BCLK'), DIN: pin('I2S_DOUT') }, mic: { SCK: pin('MIC_SCK'), WS: pin('MIC_WS'), SD: pin('MIC_SD') } });
  const names = { Microphone: 'mic', Amplifier: 'amp', Knob: 'enc', Screen: 'tft' }, rows = [...read('../../docs/s3-build.md').matchAll(/^\| (a\d+) \| \S+ \| (\w+) (\S+) \|$/gm)];
  assert.equal(rows.length, 17);
  for (const [, hole, what, p] of rows) assert.ok(BUILD.some((w) => w.a === 'A:' + hole && (names[what] ? w.b === `${names[what]}:${p}` : strip(w.b) === (what === 'Red' ? 'A:L+' : 'A:L-'))), hole);
});
