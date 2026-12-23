// Draws every board's printed top (solder mask, traces, vias, silkscreen) plus a height map, in millimetres.
// Output: PNGs in the folder given as argv[2], read by build_parts.py. Needs Google Chrome.
import { execFile } from 'node:child_process';
import { mkdirSync, writeFileSync } from 'node:fs';
import { promisify } from 'node:util';
const run = promisify(execFile);
const OUT = process.argv[2];
const CHROME = process.env.CHROME ?? '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome';
mkdirSync(OUT, { recursive: true });

function rng(seed) { return () => ((seed = Math.imul(seed ^ (seed >>> 15), 1 | seed) + 0x6d2b79f5 | 0), ((seed ^ (seed >>> 14)) >>> 0) / 4294967296); }
const FONT = `font-family="Helvetica Neue, Arial, sans-serif"`;
const text = (x, y, s, size = 1.3, o = {}) =>
  `<text x="${x}" y="${y}" ${FONT} font-size="${size}" font-weight="${o.w ?? 600}" text-anchor="${o.a ?? 'middle'}" dominant-baseline="central" fill="${o.f ?? '#eef0ee'}" ${o.r ? `transform="rotate(${o.r} ${x} ${y})"` : ''}>${s}</text>`;
const rect = (x, y, w, h, f, r = 0, extra = '') => `<rect x="${x}" y="${y}" width="${w}" height="${h}" rx="${r}" fill="${f}" ${extra}/>`;
const frame = (x, y, w, h, r = 0.2, c = '#eef0ee', sw = 0.16) => rect(x, y, w, h, 'none', r, `stroke="${c}" stroke-width="${sw}"`);
const ring = (x, y, r, hole, c = '#d9b45c') => `<circle cx="${x}" cy="${y}" r="${r}" fill="${c}"/><circle cx="${x}" cy="${y}" r="${hole}" fill="#0a0a0a"/>`;

// 45° routed traces from a list of points toward random ends, with vias: what a real two-layer board looks like.
function traces(w, h, from, seed, n) {
  const r = rng(seed); let d = '', vias = '';
  const paths = [...from];
  for (let i = 0; i < n; i++) paths.push([(r() - .5) * w * .85, (r() - .5) * h * .9]);
  for (const [x0, y0] of paths) {
    let x = x0, y = y0; d += `M${x} ${y}`;
    const inward = Math.sign(-x) || 1;
    for (let k = 0, segs = 2 + r() * 3; k < segs; k++) {
      const len = 1 + r() * 5, dir = k % 2 ? [r() > .5 ? 1 : -1, r() > .5 ? 1 : -1] : r() > .5 ? [inward, 0] : [0, r() > .5 ? 1 : -1];
      x = Math.max(-w / 2 + .8, Math.min(w / 2 - .8, x + dir[0] * len)); y = Math.max(-h / 2 + .8, Math.min(h / 2 - .8, y + dir[1] * len));
      d += `L${x.toFixed(2)} ${y.toFixed(2)}`;
    }
    vias += `<circle cx="${x.toFixed(2)}" cy="${y.toFixed(2)}" r=".32"/>`;
  }
  return { d, vias };
}

const S3L = ['3V3', '3V3', 'RST', '4', '5', '6', '7', '15', '16', '17', '18', '8', '3', '46', '9', '10', '11', '12', '13', '14', '5V', 'GND'];
const S3R = ['GND', 'TX', 'RX', '1', '2', '42', '41', '40', '39', '38', '37', '36', '35', '0', '45', '48', '47', '21', '20', '19', 'GND', 'GND'];
const rows = (n, x, y0, step = 2.54) => Array.from({ length: n }, (_, i) => [x, y0 + i * step]);
const cols = (n, x0, y, step = 2.54) => Array.from({ length: n }, (_, i) => [x0 + i * step, y]);
const pads = (list) => list.map(([x, y]) => ring(x, y, .92, .5)).join('');

const boards = {
  s3: { w: 28, h: 63, px: 32, mask: '#0e1012', trace: '#191d20', seed: 7, n: 90, from: [...rows(22, -12.7, -28.17), ...rows(22, 12.7, -28.17)],
    silk: pads([...rows(22, -12.7, -28.17), ...rows(22, 12.7, -28.17)]) + S3L.map((s, i) => text(-10.9, -28.17 + i * 2.54, s, 1.15, { a: 'start' })).join('') + S3R.map((s, i) => text(10.9, -28.17 + i * 2.54, s, 1.15, { a: 'end' })).join('')
      + text(1.7, -4.3, 'RST', 1.3) + text(1.7, 1.2, 'BOOT', 1.3) + text(-5, 8.2, 'RGB', 1.1) + frame(-7.6, 9.3, 5.4, 5.4) + text(-6.2, 23.2, 'USB', 1.4) + text(4.8, 23.2, 'UART', 1.4) + frame(2.2, 6.8, 5.6, 5.6) },
  amp: { w: 17.8, h: 19.1, px: 56, mask: '#4b2c86', trace: '#5b3a9b', seed: 21, n: 34, from: cols(7, -7.62, 8),
    silk: pads(cols(7, -7.62, 8)) + ['LRC', 'BCLK', 'DIN', 'GAIN', 'SD', 'GND', 'Vin'].map((s, i) => text(-7.62 + i * 2.54, 5.9, s, 1.02, { r: -90, a: 'start' })).join('') + text(-6.4, -2.6, '+', 1.8) + text(6.4, -2.6, '−', 1.8) + text(0, -1.6, 'MAX98357 I2S', 1.05) + ring(-7.1, -7.7, 1.25, 1.0) + ring(7.1, -7.7, 1.25, 1.0) },
  ky040: { w: 19, h: 26.5, px: 44, mask: '#0f1113', trace: '#1a1e21', seed: 5, n: 22, from: rows(5, -8.2, -8.08),
    silk: pads(rows(5, -8.2, -8.08)) + ['GND', '+', 'SW', 'DT', 'CLK'].map((s, i) => text(-6.7, -8.08 + i * 2.54, s, 1.45, { a: 'start' })).join('') + frame(-6.6, -3.9, 13.2, 14) + ring(6.4, -10.4, 1.7, 1.45) + ring(6.4, 11, 1.4, 1.2) + text(1.5, 11.6, 'KY-040', 1.4) },
  tft: { w: 34, h: 56.4, px: 32, mask: '#b3171d', trace: '#c3262b', seed: 12, n: 40, from: cols(8, -8.89, 25.6),
    silk: pads(cols(8, -8.89, 25.6)) + frame(-10.4, 24.1, 20.8, 3) + ['VCC', 'GND', 'CS', 'RESET', 'A0', 'SDA', 'SCK', 'LED'].map((s, i) => text(-8.89 + i * 2.54, 22.9, s, .95)).join('')
      + pads(cols(4, -3.81, -25.7)) + frame(-5.4, -27.2, 10.8, 3) + [[-14.6, -25.6], [14.6, -25.6], [-14.6, 25.6], [14.6, 25.6]].map(([x, y]) => ring(x, y, 2, 1.5, '#c9ccd0')).join('') },
  cam: { w: 27, h: 40.5, px: 40, mask: '#0f1214', trace: '#1b2023', seed: 31, n: 46, from: [...rows(8, -11.43, -8.89), ...rows(8, 11.43, -8.89)],
    silk: pads([...rows(8, -11.43, -8.89), ...rows(8, 11.43, -8.89)]) + text(-8.4, 13, 'ESP32-CAM', 1.2, { r: -90 }) + text(9, 14.9, 'RST', .95) },
  mb: { w: 27, h: 40, px: 24, mask: '#0f1214', trace: '#1b2023', seed: 41, n: 34, from: [], silk: text(0, 13.4, 'ESP32-CAM-MB', 1.3) + text(-9.5, 17.8, 'IO0', 1.1) + text(9.5, 17.8, 'RST', 1.1) },
  charger: { w: 28, h: 17, px: 44, mask: '#12408f', trace: '#1c52aa', seed: 51, n: 32, from: [],
    silk: [['OUT+', -7], ['B+', -3.5], ['B−', 3.5], ['OUT−', 7]].map(([s, y]) => ring(-12, y, 1.25, .6, '#c9ccd0') + text(-10.2, y, s, 1.15, { a: 'start' })).join('') + ring(10.4, -7, 1.2, .6, '#c9ccd0') + ring(10.4, 7, 1.2, .6, '#c9ccd0') + text(8.4, -7, '+', 1.6) + text(8.4, 7, '−', 1.6) + text(-1, 7.1, 'TP4056', 1.1) },
  mic: { w: 14, h: 14, px: 72, mask: '#1b4fae', trace: '#2a61c4', seed: 61, n: 16, from: [],
    silk: pads([...cols(3, -2.54, -3.81), ...cols(3, -2.54, 3.81)]) + ['SCK', 'WS', 'L/R'].map((s, i) => text(-2.54 + i * 2.54, -5.35, s, .9)).join('') + ['GND', 'VDD', 'SD'].map((s, i) => text(-2.54 + i * 2.54, 5.4, s, .9)).join('') + text(-1.6, 0, 'INMP441', 1, { a: 'middle' }) + ring(3.4, 0, .75, .5) },
};

function shield(title, lines) {  // laser-etched module lid
  let qr = ''; const r = rng(99);
  for (let i = 0; i < 17; i++) for (let j = 0; j < 17; j++) if (r() > .5) qr += `<rect x="${1.7 + i * .29}" y="${.8 + j * .29}" width=".3" height=".3"/>`;
  return `<rect x="-7.9" y="-8.8" width="15.8" height="17.6" fill="#b9bdc0"/><g fill="#33373a">${qr}</g>` + text(-6.6, -5.9, title, 1.55, { a: 'start', f: '#2c3033', w: 700 }) + text(-6.6, -2.7, 'CE', 1.9, { a: 'start', f: '#2c3033', w: 500 })
    + lines.map((s, i) => text(-6.6, .9 + i * 1, s, .72, { a: 'start', f: '#4a4f53', w: 500 })).join('');
}
function breadboard(rail) {
  let s = '', h = ''; const hole = (x, y) => { s += `<rect x="${x - .56}" y="${y - .56}" width="1.12" height="1.12" rx=".14" fill="#c4c7c4"/><rect x="${x - .44}" y="${y - .44}" width=".88" height=".88" rx=".08" fill="url(#hole)"/>`; h += `<rect x="${x - .56}" y="${y - .56}" width="1.12" height="1.12" rx=".2" fill="#000"/>`; };
  if (rail) {
    for (const [dx, c, sign] of [[-1.27, '#d8302f', '+'], [1.27, '#2b62d6', '−']]) {
      s += rect(dx * 2.75 - .28, -37.5, .56, 75, c, .2) + text(dx * 2.75, -39.4, sign, 2.6, { f: c }) + text(dx * 2.75, 39.4, sign, 2.6, { f: c });
      for (let r = 0; r < 25; r++) hole(dx, (r - 12) * 2.54 + Math.floor(r / 5) * 1.6 - 3.2);
    }
    return [`<rect x="-4.7" y="-41.25" width="9.4" height="82.5" fill="#eceeeb"/>` + s, `<rect x="-4.7" y="-41.25" width="9.4" height="82.5" fill="#fff"/>` + h];
  }
  const xs = [...'abcdefghij'].map((c, i) => [c, i < 5 ? -3.81 - (4 - i) * 2.54 : 3.81 + (i - 5) * 2.54]);
  s += rect(-1.5, -41.25, 3, 82.5, '#cfd2ce'); h += rect(-1.5, -41.25, 3, 82.5, '#555');
  for (const [c, x] of xs) { s += text(x, -39.2, c, 1.7, { f: '#7c8280', w: 500 }) + text(x, 39.2, c, 1.7, { f: '#7c8280', w: 500 }); for (let r = 1; r <= 30; r++) hole(x, (r - 15.5) * 2.54); }
  for (let r = 1; r <= 30; r++) for (const x of [-16.1, 16.1]) s += text(x, (r - 15.5) * 2.54, r, 1.25, { f: '#7c8280', w: 500 });
  return [`<rect x="-17.5" y="-41.25" width="35" height="82.5" fill="#eceeeb"/>` + s, `<rect x="-17.5" y="-41.25" width="35" height="82.5" fill="#fff"/>` + h];
}

const jobs = [];
const add = (name, w, h, px, body) => jobs.push({ name, w, h, px, body });
for (const [name, b] of Object.entries(boards)) {
  const t = traces(b.w, b.h, b.from, b.seed, b.n);
  const bg = rect(-b.w / 2, -b.h / 2, b.w, b.h, b.mask);
  add(name, b.w, b.h, b.px, bg + `<path d="${t.d}" fill="none" stroke="${b.trace}" stroke-width=".34" stroke-linejoin="round"/><g fill="${b.trace}" stroke="${b.mask}" stroke-width=".12">${t.vias}</g>` + b.silk);
  add(name + '_h', b.w, b.h, b.px / 2, rect(-b.w / 2, -b.h / 2, b.w, b.h, '#777') + `<path d="${t.d}" fill="none" stroke="#aaa" stroke-width=".34" stroke-linejoin="round"/><g fill="#aaa">${t.vias}</g>` + b.silk.replaceAll(/#(eef0ee|d9b45c|c9ccd0)/g, '#bbb'));
}
add('shield_s3', 15.8, 17.6, 64, shield('ESP32-S3-N16R8', ['DUAL CORE LX7', '2.4 GHz WI-FI + BLE 5', '16 MB FLASH', '8 MB PSRAM', '3.3 V LOGIC']));
add('shield_cam', 15.8, 17.6, 40, shield('ESP32-S', ['2.4 GHz WI-FI + BT', '4 MB FLASH', '3.3 V LOGIC']));
const bb = breadboard(false), rl = breadboard(true);
add('bb', 35, 82.5, 32, bb[0]); add('bb_h', 35, 82.5, 20, bb[1]); add('rail', 9.4, 82.5, 32, rl[0]); add('rail_h', 9.4, 82.5, 20, rl[1]);
add('battery', 30, 43, 28, rect(-15, -21.5, 30, 43, '#c3c7ca') + [['GOLD 603048', -4], ['3.7 V 1000 mAh', 0], ['Li-Po', 4]].map(([s, x]) => text(x, 0, s, 2.5, { r: -90, f: '#33383b', w: 500 })).join('') + text(-11, -18, '−', 3, { f: '#33383b' }) + text(11, -18, '+', 3, { f: '#33383b' }));

const DEFS = `<defs><linearGradient id="hole" x1="0" y1="0" x2=".6" y2="1"><stop offset="0" stop-color="#060707"/><stop offset="1" stop-color="#3a3d3c"/></linearGradient></defs>`;
async function shot(j) {
  const W = Math.round(j.w * j.px), H = Math.round(j.h * j.px), file = `${OUT}/${j.name}.html`;
  writeFileSync(file, `<!doctype html><style>html,body{margin:0;overflow:hidden}svg{display:block}</style><svg width="${W}" height="${H}" viewBox="${-j.w / 2} ${-j.h / 2} ${j.w} ${j.h}" xmlns="http://www.w3.org/2000/svg">${DEFS}${j.body}</svg>`);
  await run(CHROME, ['--headless=new', '--disable-gpu', '--hide-scrollbars', '--force-device-scale-factor=1', `--user-data-dir=${OUT}/profile-${j.name}`, `--window-size=${W},${Math.max(H, 200)}`, `--screenshot=${OUT}/${j.name}.png`, `file://${file}`], { timeout: 60000 });
  return `${j.name} ${W}x${H}`;
}
const queue = [...jobs];
await Promise.all(Array.from({ length: 5 }, async () => { while (queue.length) console.log(await shot(queue.shift())); }));
