// Remi himself: the real firmware's screens and sounds (ui.cpp, gfx.cpp, synth.cpp) compiled to WebAssembly,
// plus the link to a real board over USB.
const RATE = 22050;
export const VOICE = { LISTENING: 3, THINKING: 4, SPEAKING: 5 };

export class Device {
  frame = new Uint16Array(128 * 160);
  level = 0;                         // loudness of the last chunk, 0..1
  pcm = new Int16Array(1024);        // the last chunk the synth made
  #x = null; #t0 = 0; #ctx = null; #gain = null; #next = 0; #made = 0; #speaker = true;
  canvas = Object.assign(document.createElement('canvas'), { width: 128, height: 160 });
  #c2d = this.canvas.getContext('2d');
  #img = this.#c2d.createImageData(128, 160);

  async load(url) {
    const stub = new Proxy({}, { get: () => () => 0 });
    const res = await fetch(url);
    if (!res.ok) throw new Error(`Couldn't load the firmware (${res.status})`);
    const { instance } = await WebAssembly.instantiate(await res.arrayBuffer(), { wasi_snapshot_preview1: stub });
    this.#x = instance.exports; this.#x._initialize(); this.restart();
  }
  restart() { this.#t0 = performance.now(); this.#x?.remi_init(0); this.#x?.remi_sound(1); }
  get intro() { return !!this.#x?.remi_in_intro(); }
  get voice() { return this.#x?.remi_voice() ?? 0; }
  input(kind) { this.#x?.remi_input(kind); }  // 0 left, 1 right, 2 press, 3 hold

  /** Runs the firmware for one frame and copies its picture out. */
  tick(now) {
    if (!this.#x) return;
    const local = (Date.now() - new Date().getTimezoneOffset() * 60000) / 1000;
    const ptr = this.#x.remi_frame(Math.round(now - this.#t0), local);
    this.frame.set(new Uint16Array(this.#x.memory.buffer, ptr, 128 * 160));
    const d = this.#img.data;
    for (let i = 0, j = 0; i < this.frame.length; i++, j += 4) {
      const c = this.frame[i];
      d[j] = (c >> 11) * 255 / 31; d[j + 1] = ((c >> 5) & 63) * 255 / 63; d[j + 2] = (c & 31) * 255 / 31; d[j + 3] = 255;
    }
    this.#c2d.putImageData(this.#img, 0, 0);
    this.#pump(now);
  }
  // The synth always runs, so the signal view and the speaker cone move even with the sound off.
  #pump(now) {
    const clock = this.#ctx ? this.#ctx.currentTime : now / 1000;
    if (this.#next < clock - 0.5 || this.#next > clock + 1) this.#next = clock + 0.03;
    for (let guard = 0; this.#next < clock + 0.12 && guard < 8; guard++) {
      const n = 1024, ptr = this.#x.remi_audio(n), pcm = new Int16Array(this.#x.memory.buffer, ptr, n);
      this.pcm.set(pcm);
      let sum = 0; for (let i = 0; i < n; i += 4) sum += Math.abs(pcm[i]);
      this.level = Math.min(1, sum / (n / 4) / 6000);
      if (this.#ctx && this.#speaker) {
        const buf = this.#ctx.createBuffer(1, n, RATE), ch = buf.getChannelData(0);
        for (let i = 0; i < n; i++) ch[i] = pcm[i] / 32768;
        const src = this.#ctx.createBufferSource(); src.buffer = buf; src.connect(this.#gain); src.start(Math.max(this.#next, this.#ctx.currentTime));
      }
      this.#next += n / RATE;
    }
  }
  /** What the wiring allows: 'ok', 'quiet' or 'silent'. */
  setSpeaker(state) { this.#speaker = state !== 'silent'; if (this.#gain) this.#gain.gain.value = state === 'quiet' ? 0.3 : 1; this.#state = state; }
  #state = 'ok';
  get audible() { return !!this.#ctx; }
  async sound(on) {
    if (on && !this.#ctx) { const c = new AudioContext(); await c.resume(); this.#gain = c.createGain(); this.#gain.connect(c.destination); this.#ctx = c; this.setSpeaker(this.#state); }
    else if (!on && this.#ctx) { const c = this.#ctx; this.#ctx = null; await c.close(); }
    return this.audible;
  }
}

/** A real board on USB. Remi_Device.ino reads a, d, s and b as left, right, press and hold. */
export class Board {
  static supported = 'serial' in navigator;
  onLine = () => {}; onClose = () => {};
  #port = null; #writer = null; #reader = null;
  get open() { return !!this.#writer; }
  async connect() {
    const port = await navigator.serial.requestPort();
    await port.open({ baudRate: 115200 });
    this.#port = port; this.#writer = port.writable.getWriter(); this.#read();
  }
  async #read() {
    const dec = new TextDecoder(); let text = '';
    try {
      this.#reader = this.#port.readable.getReader();
      for (;;) {
        const { value, done } = await this.#reader.read(); if (done) break;
        text += dec.decode(value, { stream: true });
        const lines = text.split(/\r?\n/); text = lines.pop().slice(-400);
        for (const l of lines) if (l.trim()) this.onLine(l);
      }
    } catch { /* unplugged */ }
    await this.close();
  }
  input(kind) { this.#writer?.write(new TextEncoder().encode('adsb'[kind])).catch(() => this.close()); }
  async close() {
    if (!this.#port) return;
    const p = this.#port, r = this.#reader; this.#port = null;
    try { await r?.cancel(); r?.releaseLock(); this.#writer?.releaseLock(); await p.close(); } catch { /* already gone */ }
    this.#writer = this.#reader = null; this.onClose();
  }
}
