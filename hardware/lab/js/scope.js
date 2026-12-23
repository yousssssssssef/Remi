// The live signal strip. Screen, sound and knob traces are made from what the firmware is really producing;
// the microphone trace is a sample voice, and says so.
import { NET } from './circuit.js';
export const CHANNELS = {
  screen: { name: 'Screen', lines: [['SCK', 'SCK'], ['SDA', 'SDA']] }, sound: { name: 'Sound', lines: [['BCLK', 'BCLK'], ['LRC', 'LRC'], ['DIN', 'DIN']] },
  knob: { name: 'Knob', lines: [['CLK', 'CLK'], ['DT', 'DT'], ['SW', 'SW']] }, mic: { name: 'Microphone', lines: [['SCK', 'BCLK'], ['WS', 'LRC'], ['SD', 'MICSD']] },
};
export class Scope {
  sel = 'screen'; #edges = []; #q = 3; #hold = null; #at = 0;
  constructor(canvas, text) { this.c = canvas; this.g = canvas.getContext('2d'); this.t = text; }
  /** Records a knob event as the switch closures the KY-040 really makes. */
  knob(kind, now) {
    if (kind > 1) { this.#edges.push([now, 'SW', 0], [now + (kind === 3 ? 600 : 110), 'SW', 1]); return; }
    const [a, b] = kind ? ['CLK', 'DT'] : ['DT', 'CLK'];
    this.#edges.push([now, a, 0], [now + 14, b, 0], [now + 28, a, 1], [now + 42, b, 1]);
  }
  draw(now, dev, ok) {  // always a dark screen, like a real scope
    const ink = '#f3f5f3', soft = '#5d696f';
    const dpr = Math.min(devicePixelRatio, 2), w = this.c.clientWidth, h = this.c.clientHeight; if (!w) return;
    if (this.c.width !== Math.round(w * dpr)) { this.c.width = Math.round(w * dpr); this.c.height = Math.round(h * dpr); }
    const g = this.g; g.setTransform(dpr, 0, 0, dpr, 0, 0); g.clearRect(0, 0, w, h);
    const { lines } = CHANNELS[this.sel], left = 62, W = w - left - 14, H = h / lines.length; g.font = '600 13px "Mona Sans", sans-serif'; g.textBaseline = 'middle'; g.lineWidth = 2; g.lineJoin = 'round';
    if (!this.#hold || now - this.#at > 700) { this.#at = now; this.#hold = this.#sample(dev, now); }  // slow enough to read
    const s = this.#hold; let text;
    lines.forEach(([name, net], i) => {
      const hi = i * H + 6, lo = (i + 1) * H - 6; g.fillStyle = ink; g.fillText(name, 14, (hi + lo) / 2); g.strokeStyle = ok ? NET[net] : soft; g.beginPath();
      if (!ok) { g.moveTo(left, lo); g.lineTo(left + W, lo); g.stroke(); return; }
      if (this.sel === 'knob') {
        const span = 3000, x = (t) => left + W * (1 - (now - t) / span); let v = 1; for (const [t, n, val] of this.#edges) if (n === name && t < now - span) v = val; g.moveTo(left, v ? hi : lo);
        for (const [t, n, val] of this.#edges) if (n === name && t >= now - span && t <= now) { g.lineTo(x(t), v ? hi : lo); g.lineTo(x(t), val ? hi : lo); v = val; } g.lineTo(left + W, v ? hi : lo);
      } else {
        const bw = W / 16; g.moveTo(left, lo);
        for (let b = 0; b < 16; b++) {
          const x = left + b * bw, bit = s.bits[b];
          if (i === 0) { g.lineTo(x, lo); g.lineTo(x + bw / 2, lo); g.lineTo(x + bw / 2, hi); g.lineTo(x + bw, hi); g.lineTo(x + bw, lo); }
          else if (name === 'LRC' || name === 'WS') { g.lineTo(x, lo); g.lineTo(x + bw, lo); if (b === 15) g.lineTo(x + bw, hi); }
          else { g.lineTo(x, bit ? hi : lo); g.lineTo(x + bw, bit ? hi : lo); }
        }
      }
      g.stroke();
    });
    if (!ok) text = 'No signal here. A wire is missing or in the wrong place.';
    else if (this.sel === 'screen') text = `One pixel of the picture showing now: ${s.word}, which is this colour.`;
    else if (this.sel === 'sound') text = dev.level > .01 ? `One moment of the sound playing now: ${s.value}` : 'Silence is sent as zeros. Turn the knob to hear a click.';
    else if (this.sel === 'mic') text = dev.voice === 3 ? 'You talk, and each moment arrives as a number. This is a sample voice.' : 'Remi only listens between two presses of the knob on Ask Remi.';
    else text = 'Turn the knob. The line that drops first tells Remi which way you turned.';
    if (text !== this.last) { this.t.textContent = this.last = text; if (this.sel === 'screen' && ok) this.t.append(Object.assign(document.createElement('i'), { style: `display:inline-block;width:14px;height:14px;border-radius:4px;margin-left:8px;vertical-align:-2px;background:${s.css}` })); }
    while (this.#edges.length > 80) this.#edges.shift();
  }
  #sample(dev, now) {
    let v = 0, css = '';
    if (this.sel === 'screen') { v = dev.frame[Math.floor(now / 700) * 2741 % dev.frame.length]; css = `rgb(${(v >> 11) * 255 / 31},${((v >> 5) & 63) * 255 / 63},${(v & 31) * 255 / 31})`; }
    else if (this.sel === 'sound') { v = dev.level > .01 ? dev.pcm.reduce((a, b) => Math.abs(b) > Math.abs(a) ? b : a, 0) : 0; }
    else if (this.sel === 'mic' && dev.voice === 3) v = Math.round(Math.sin(now / 90) * 9000 * Math.abs(Math.sin(now / 400)));
    const u = v & 0xffff, bits = Array.from({ length: 16 }, (_, i) => (u >> (15 - i)) & 1);
    return { bits, value: v, css, word: bits.join('').replace(/(.{4})(?=.)/g, '$1 ') };
  }
}
