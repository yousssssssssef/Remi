// The YSF Lab file, the firmware and the guide must describe the same wiring. Run: node --test hardware/test/
import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
const read = (p) => readFileSync(new URL(p, import.meta.url), 'utf8');
const ROWS = ['3V3', '3V3', 'RST', '4', '5', '6', '7', '15', '16', '17', '18', '8', '3', '46', '9', '10', '11', '12', '13', '14', '5V', 'GND'];  // S3 left header, from the antenna
const { wires } = JSON.parse(read('../remi-2.0.ysflab')), from = (to) => wires.find((w) => w.to === to)?.from;

test('signals match config.h', () => {
  const cfg = read('../firmware/Remi_Device/config.h').split('REMI_BOARD == REMI_ESP32_S3')[1].split('#else')[0];
  const want = { 'tft:CS': 'TFT_CS', 'tft:RESET': 'TFT_RST', 'tft:A0': 'TFT_DC', 'tft:SDA': 'TFT_MOSI', 'tft:SCK': 'TFT_SCK', 'enc:CLK': 'ENC_A', 'enc:DT': 'ENC_B', 'enc:SW': 'ENC_SW', 'amp:LRC': 'I2S_LRC', 'amp:BCLK': 'I2S_BCLK', 'amp:DIN': 'I2S_DOUT', 'mic:SCK': 'MIC_SCK', 'mic:WS': 'MIC_WS', 'mic:SD': 'MIC_SD' };
  for (const [to, name] of Object.entries(want)) assert.equal(ROWS[from(to).slice(3) - 1], cfg.match(new RegExp(`PIN_${name} = (\\d+)`))[1], to);
});
test('rows match the guide', () => {
  const part = { Microphone: 'mic', Amplifier: 'amp', Knob: 'enc', Screen: 'tft' }, rows = [...read('../docs/s3-build.md').matchAll(/^\| (a\d+) \| \S+ \| (\w+) (\S+) \|$/gm)];
  assert.equal(rows.length, 16);
  for (const [, hole, what, pin] of rows) if (part[what]) assert.equal(from(`${part[what]}:${pin}`), 'A:' + hole);
});
test('every part is powered from the 3.3 V rail, and nothing uses the 5V pin', () => {
  for (const p of ['tft:VCC', 'tft:LED', 'enc:+', 'mic:VDD', 'amp:Vin']) assert.match(from(p), /^A:L\+/, p);
  assert.ok(!wires.some((w) => [w.from, w.to].includes('A:a21')));
});
