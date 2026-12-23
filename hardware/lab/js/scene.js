// The bench in 3D. Units are millimetres; the models come from Blender (tools/build_parts.py).
import * as THREE from 'three';
import { OrbitControls } from 'three/addons/controls/OrbitControls.js';
import { GLTFLoader } from 'three/addons/loaders/GLTFLoader.js';
import { MeshoptDecoder } from 'three/addons/libs/meshopt_decoder.module.js';
import { EffectComposer } from 'three/addons/postprocessing/EffectComposer.js';
import { RenderPass } from 'three/addons/postprocessing/RenderPass.js';
import { GTAOPass } from 'three/addons/postprocessing/GTAOPass.js';
import { UnrealBloomPass } from 'three/addons/postprocessing/UnrealBloomPass.js';
import { OutputPass } from 'three/addons/postprocessing/OutputPass.js';
import { NET, split } from './circuit.js';

const P = 2.54, TOP = 9.5, V = (x, y, z) => new THREE.Vector3(x, y, z);
const reduce = matchMedia('(prefers-reduced-motion: reduce)');

// Three arrangements of the same parts: [x, y, z, turn, tiltX, tiltZ]
const POSES = {
  bench: {  // one breadboard; the loose parts lean back on their own plugs, so you see their faces and the wires stay behind
    boardA: [62, 0, 0], s3: [63.27, TOP + 2.5, -10.16], tft: [-32, 29, 34, 0, 62], enc: [16, 0, 66, -90], mic: [-2, 10.5, -44, 0, 58], amp: [-52, 14, -44, 0, 60], spk: [-112, 0, -28],
  },
  float: {
    boardA: [104, 14, 56, -24, 10, 4],
    s3: [30, 62, 0, -18, 34, -7], amp: [-40, 66, -4, 30, 36, 10], mic: [-14, 96, 0, 18, 48, -12], tft: [92, 72, -14, -14, 50, 5],
    enc: [146, 52, 20, -30, 24, 10], spk: [-84, 62, 4, 0, 46, 18], cam: [-78, 112, -46, 22, 46, 6], charger: [38, 118, -46, 16, 50, -10], battery: [150, 98, -50, -18, 46, -12],
  },
  knoll: {
    boardA: [-108, 0, -20], s3: [-48, 8, -24], tft: [2, 8, -26], amp: [46, 8, -48], mic: [46, 8, -6], enc: [88, 0, -26], battery: [128, 0, -26],
    spk: [-108, 0, 66], cam: [-48, 0, 62], charger: [2, 0, 62],
  },
};
export const PARTS = ['s3', 'tft', 'enc', 'amp', 'spk', 'mic', 'cam', 'battery', 'charger', 'boardA'];
const MODEL = { boardA: 'board', enc: 'ky040', spk: 'speaker' };
const S3L = ['3V3', '3V3', 'RST', '4', '5', '6', '7', '15', '16', '17', '18', '8', '3', '46', '9', '10', '11', '12', '13', '14', '5V', 'GND'];
const S3R = ['GND', 'TX', 'RX', '1', '2', '42', '41', '40', '39', '38', '37', '36', '35', '0', '45', '48', '47', '21', '20', '19', 'GND', 'GND'];
const row = (names, x, y, z, dx, dz) => names.map((n, i) => [n, V(x + i * dx, y, z + i * dz)]);
export const PIN_SPOTS = {  // where the pins are on each part, for the labels
  s3: [...row(S3L, -12.7, 2.4, -26.67, 0, P), ...row(S3R, 12.7, 2.4, -26.67, 0, P)],
  amp: [...row(['LRC', 'BCLK', 'DIN', 'GAIN', 'SD', 'GND', 'Vin'], -7.62, 2.4, 8, P, 0), ['SPK+', V(-1.75, 10, -5.4)], ['SPK-', V(1.75, 10, -5.4)]],
  mic: [...row(['SCK', 'WS', 'L/R'], -P, 2, -3.81, P, 0), ...row(['GND', 'VDD', 'SD'], -P, 2, 3.81, P, 0)],
  tft: row(['VCC', 'GND', 'CS', 'RESET', 'A0', 'SDA', 'SCK', 'LED'], -8.89, 2.4, 25.6, P, 0),
  enc: row(['GND', '+', 'SW', 'DT', 'CLK'], -17.6, 2.9, -8.08, 0, P),
  charger: [['OUT+', V(-12, 1.7, -7)], ['B+', V(-12, 1.7, -3.5)], ['B−', V(-12, 1.7, 3.5)], ['OUT−', V(-12, 1.7, 7)]],
};

/** Local position of a hole on the breadboard. */
function holeAt(pin) {
  let m = pin.match(/^([a-j])(\d+)$/);
  if (m) { const i = m[1].charCodeAt(0) - 97; return V(i < 5 ? -3.81 - (4 - i) * P : 3.81 + (i - 5) * P, TOP, (m[2] - 15.5) * P); }
  m = pin.match(/^([LR])([+-])(\d+)$/); const r = +m[3];
  return V((m[1] === 'L' ? -22.4 : 22.4) + (m[2] === '+' ? -1.27 : 1.27), TOP, (r - 12) * P + Math.floor(r / 5) * 1.6 - 3.2);
}

export class Bench {
  parts = {}; wires = new Map(); lights = 0; #want = 0;
  onHover = () => {}; onPick = () => {}; onKnob = () => {};
  mode = 'float'; knobAngle = 0; #press = 0; #pulse = {}; #fly = null; #offset = [0, 0]; #offsetWant = [0, 0];
  #tags = []; #targets = []; #quality = 2; #slow = 0; #last = 0; inspect = null;

  constructor(host, screenCanvas) {
    this.host = host;
    const r = this.renderer = new THREE.WebGLRenderer({ antialias: false, powerPreference: 'high-performance' });
    r.toneMapping = THREE.NeutralToneMapping; r.shadowMap.enabled = true; r.shadowMap.type = THREE.PCFShadowMap;
    host.append(r.domElement); r.domElement.setAttribute('aria-hidden', 'true');
    this.scene = new THREE.Scene(); this.scene.fog = new THREE.Fog(0, 600, 1500);
    this.camera = new THREE.PerspectiveCamera(30, 1, 8, 2400); this.camera.position.set(40, 190, 430);
    const c = this.controls = new OrbitControls(this.camera, r.domElement);
    Object.assign(c, { enableDamping: true, dampingFactor: .08, maxPolarAngle: 1.5, minDistance: 60, maxDistance: 760, zoomToCursor: true }); c.target.set(20, 30, 10);
    c.addEventListener('start', () => { this.#fly = null; });
    this.#light(); this.#floor(); this.#screen(screenCanvas);
    this.tagLayer = Object.assign(document.createElement('div'), { className: 'tags' }); host.append(this.tagLayer);
    this.composer = new EffectComposer(r, new THREE.WebGLRenderTarget(4, 4, { type: THREE.HalfFloatType, samples: 4 }));
    this.composer.addPass(new RenderPass(this.scene, this.camera));
    this.ao = new GTAOPass(this.scene, this.camera, 4, 4); this.ao.updateGtaoMaterial({ radius: 7, distanceExponent: 1.4, thickness: 6, scale: 1.1, samples: 10 }); this.ao.updatePdMaterial({ radius: 5, samples: 8 }); this.composer.addPass(this.ao);
    // The shading pass redraws everything as solid, so smoke and hole markers have to sit it out.
    const shade = this.ao.render.bind(this.ao); this.ao.render = (...a) => { const hide = [...(this.puffs ?? []), ...this.#targets]; hide.forEach((o) => (o.visible = false)); shade(...a); hide.forEach((o) => (o.visible = true)); };
    this.bloom = new UnrealBloomPass(new THREE.Vector2(4, 4), .55, .5, 2.1); this.composer.addPass(this.bloom);
    this.composer.addPass(new OutputPass());
    new ResizeObserver(() => this.resize()).observe(host); this.resize(); this.#pointer();
  }

  // ------------------------------------------------------------ light, floor, screen
  #light() {
    // A photographer's light tent: long soft boxes in a dark room, so metal and glossy boards get clean highlights.
    const room = new THREE.Scene(); room.background = new THREE.Color('#3b4348');
    const soft = (w, h, x, y, z, k, tint = '#ffffff') => { const m = new THREE.Mesh(new THREE.PlaneGeometry(w, h), new THREE.MeshBasicMaterial({ color: new THREE.Color(tint).multiplyScalar(k), side: THREE.DoubleSide })); m.position.set(x, y, z); m.lookAt(0, 0, 0); room.add(m); };
    soft(9, 5, -3, 9, 2, 5); soft(2.2, 10, -10, 3, -4, 6, '#e8f3ff'); soft(2, 9, 10, 4, 0, 4, '#fff1df'); soft(12, 1.4, 0, 4, -11, 7); soft(8, 2, 0, 3, 12, 1.6);
    const gen = new THREE.PMREMGenerator(this.renderer); this.scene.environment = gen.fromScene(room, .02).texture; gen.dispose();
    const key = this.key = new THREE.DirectionalLight('#fff6ea', 1); key.position.set(-130, 260, 120); key.castShadow = true; key.shadow.mapSize.set(2048, 2048);
    Object.assign(key.shadow.camera, { left: -230, right: 230, top: 190, bottom: -190, near: 40, far: 620 }); key.shadow.bias = -.0006; key.shadow.normalBias = .4; key.shadow.radius = 5; this.scene.add(key, key.target);
    this.rim = new THREE.DirectionalLight('#cfe4ff', 1); this.rim.position.set(160, 90, -220); this.scene.add(this.rim);
    this.glow = new THREE.PointLight('#f2c230', 0, 140, 1.6); this.scene.add(this.glow);
  }
  #floor() {  // a cutting mat: 10 mm squares, so sizes read true
    const c = Object.assign(document.createElement('canvas'), { width: 1024, height: 1024 }), g = c.getContext('2d');
    g.fillStyle = '#fff'; g.fillRect(0, 0, 1024, 1024);
    for (let i = 0; i <= 10; i++) { g.fillStyle = i % 5 ? 'rgba(0,0,0,.10)' : 'rgba(0,0,0,.24)'; const p = Math.round(i * 102.4), w = i % 5 ? 2 : 3; g.fillRect(p - w / 2, 0, w, 1024); g.fillRect(0, p - w / 2, 1024, w); }
    const t = new THREE.CanvasTexture(c); t.wrapS = t.wrapT = THREE.RepeatWrapping; t.repeat.set(24, 24); t.anisotropy = 8; t.colorSpace = THREE.SRGBColorSpace;
    this.floor = new THREE.Mesh(new THREE.PlaneGeometry(2400, 2400), new THREE.MeshStandardMaterial({ map: t, roughness: .82 })); this.floor.rotation.x = -Math.PI / 2; this.floor.position.y = -.05; this.floor.receiveShadow = true; this.scene.add(this.floor);
  }
  #screen(canvas) {
    const t = this.screenTex = new THREE.CanvasTexture(canvas); t.flipY = false; t.colorSpace = THREE.SRGBColorSpace; t.magFilter = THREE.NearestFilter; t.minFilter = THREE.LinearFilter; t.generateMipmaps = false;
    this.screenMat = new THREE.MeshBasicMaterial({ map: t }); this.blank = new THREE.MeshBasicMaterial({ color: '#e9f2f6' });
  }

  // ------------------------------------------------------------ parts
  async load(url) {
    const { scene } = await new GLTFLoader().setMeshoptDecoder(MeshoptDecoder).loadAsync(url);
    for (const id of Object.keys(POSES.knoll)) {
      const src = scene.getObjectByName(MODEL[id] ?? id); if (!src) throw new Error(`No model for ${id}`);
      const g = src.clone(true); g.position.set(0, 0, 0);
      const holder = new THREE.Group(); holder.add(g); holder.name = id;
      if (id === 'cam') { const mb = scene.getObjectByName('mb').clone(true); holder.add(mb); g.position.y = 9.6; }
      if (id === 'boardA') for (const x of [-22.4, 22.4]) { const r = scene.getObjectByName('rail').clone(true); r.position.set(x, 0, 0); holder.add(r); }
      holder.traverse((o) => { if (o.isMesh) { o.castShadow = o.receiveShadow = true; o.userData.part = id; if (/^(bb_top|rail_top|white_plastic)$/.test(o.material.name)) o.material.color.setScalar(.72); for (const k of ['map', 'normalMap']) if (o.material[k]) o.material[k].anisotropy = 8; } });
      this.scene.add(holder);
      this.parts[id] = { group: holder, pos: V(0, 0, 0), quat: new THREE.Quaternion(), from: null, t: 1, delay: 0 };
    }
    // The knob and cone move on their own, around their own axes.
    const enc = this.parts.enc.group, k = enc.getObjectByName('ky_knob'); this.knob = new THREE.Group(); this.knob.position.set(0, 0, 3); k.parent.add(this.knob); enc.updateWorldMatrix(true, true); this.knob.attach(k);
    this.knob.traverse((o) => { if (o.isMesh) o.userData.knob = true; });
    this.cone = this.parts.spk.group.getObjectByName('spk_cone'); this.coneY = this.cone.position.y;
    this.screenMesh = this.parts.tft.group.getObjectByName('tft_screen'); this.screenMesh.material = this.screenMat; this.screenMesh.castShadow = false;
    this.arrange('float', true);
  }
  #pose(id, name) {
    const [x, y, z, ry = 0, rx = 0, rz = 0] = POSES[name][id], d = Math.PI / 180;
    return { p: V(x, y, z), q: new THREE.Quaternion().setFromEuler(new THREE.Euler(rx * d, ry * d, rz * d, 'YXZ')) };
  }
  /** Moves every part to an arrangement: 'float' (intro), 'bench' (wired up) or 'knoll' (laid out). */
  arrange(name, instant = reduce.matches) {
    this.mode = name; this.inspect = null; const order = Object.keys(POSES[name]);
    for (const [id, p] of Object.entries(this.parts)) if (!POSES[name][id]) p.group.visible = false;
    order.forEach((id, i) => { const p = this.parts[id], to = this.#pose(id, name); p.group.visible = true; p.from = { p: p.group.position.clone(), q: p.group.quaternion.clone() }; p.to = to; p.t = instant ? 1 : 0; p.delay = instant ? 0 : name === 'bench' ? i * .055 : i * .02; p.time = name === 'bench' ? .85 : .7; if (instant) { p.group.position.copy(to.p); p.group.quaternion.copy(to.q); } });
    return instant ? 0 : order.length * 55 + 900;
  }
  /** Lifts one part off the table and puts everything else away. */
  show(id) {
    this.inspect = id;
    for (const [k, p] of Object.entries(this.parts)) {
      if (k !== id) { p.group.visible = false; continue; }
      p.group.visible = true; p.from = { p: p.group.position.clone(), q: p.group.quaternion.clone() }; p.to = { p: V(0, 34, 0), q: new THREE.Quaternion().setFromEuler(new THREE.Euler(.42, id === 'boardA' ? .5 : -.35, 0, 'YXZ')) }; p.t = reduce.matches ? 1 : 0; p.delay = 0; p.time = .8;
      if (reduce.matches) { p.group.position.copy(p.to.p); p.group.quaternion.copy(p.to.q); }
    }
    const s = new THREE.Box3().setFromObject(this.parts[id].group).getSize(V(0, 0, 0)).length();
    this.fly(V(0, 34, 0), V(0, .42, 1), Math.max(105, s * 2.1));
  }

  // ------------------------------------------------------------ wires
  /** World position and outgoing direction of an endpoint. */
  spot(ep) {
    const [part, pin] = split(ep);
    if (part.length === 1) { const { p, q } = this.#pose('board' + part, 'bench'); return { at: holeAt(pin).applyQuaternion(q).add(p), dir: V(0, 1, 0), hole: true }; }
    const local = { 'amp:SPK+': [-1.75, 4, -10.4], 'amp:SPK-': [1.75, 4, -10.4], 'spk:+': [22.4, 1.6, -.8], 'spk:-': [22.4, 1.6, .8] }[ep], { p, q } = this.#pose(part, 'bench');
    if (local) return { at: V(...local).applyQuaternion(q).add(p), dir: (part === 'amp' ? V(0, .1, -1) : V(1, .15, 0)).normalize().applyQuaternion(q), bare: true };
    const top = PIN_SPOTS[part].find(([n]) => n === pin)[1], mark = top.clone().applyQuaternion(q).add(p);
    if (part === 'enc') return { at: mark, mark, dir: V(-1, 0, 0).applyQuaternion(q) };
    return { at: V(top.x, -8.6, top.z).applyQuaternion(q).add(p), mark, dir: V(0, -1, 0).applyQuaternion(q) };  // the header is underneath
  }
  mark(ep) { const s = this.spot(ep); return s.mark ?? s.at; }  // where to point at it
  static #shell = new THREE.MeshStandardMaterial({ color: '#191c1f', roughness: .5 });
  static #plug = new THREE.BoxGeometry(2.3, 11, 2.3).translate(0, 5.5, 0);
  static #sleeve = new THREE.CylinderGeometry(.85, .85, 5, 10).translate(0, 2.5, 0);
  /** Shows exactly these wires, growing new ones in and dropping removed ones. */
  setWires(list, { instant = reduce.matches, stagger = 35 } = {}) {
    const key = (w) => `${w.id}|${w.a}|${w.b}`, keep = new Set(list.map(key)); let i = 0;
    for (const [k, w] of this.wires) if (!keep.has(k)) { this.wires.delete(k); this.scene.remove(w.group); w.tube.geometry.dispose(); w.tube.material.dispose(); }
    list.forEach((w, n) => { const k = key(w); if (!this.wires.has(k)) { const o = this.#wire(w, n); o.grow = instant ? 1 : -(i++ * stagger) / 620; this.wires.set(k, o); this.scene.add(o.group); } });
  }
  #wire(w, n) {
    const A = this.spot(w.a), B = this.spot(w.b), group = new THREE.Group(), ends = [];
    for (const s of [A, B]) {
      const m = new THREE.Mesh(s.bare ? Bench.#sleeve : Bench.#plug, Bench.#shell); m.position.copy(s.at); if (!s.hole && !s.bare) m.position.addScaledVector(s.dir, -8.6);
      m.quaternion.setFromUnitVectors(V(0, 1, 0), s.dir); m.castShadow = true; m.userData.wire = w; group.add(m); ends.push(m.position.clone().addScaledVector(s.dir, s.bare ? 4.6 : 10.8));
    }
    const d = ends[0].distanceTo(ends[1]), lift = 9 + d * .36 + (n * 7 % 5) * 2.2;
    const [da, db] = [A.dir, B.dir].map((d) => d.clone().setY(Math.max(d.y, .3)).normalize());  // never down through the table
    const curve = new THREE.CubicBezierCurve3(ends[0], ends[0].clone().addScaledVector(da, lift), ends[1].clone().addScaledVector(db, lift), ends[1]);
    const color = new THREE.Color(NET[w.net]), u = { uT: { value: 0 }, uOn: { value: 0 }, uDir: { value: 1 }, uN: { value: Math.max(1.5, d / 34) }, uHot: { value: 0 }, uCol: { value: color } };
    const mat = new THREE.MeshPhysicalMaterial({ color, roughness: .42, clearcoat: .3, clearcoatRoughness: .4 });
    mat.onBeforeCompile = (s) => {
      Object.assign(s.uniforms, u);
      s.vertexShader = s.vertexShader.replace('#include <common>', '#include <common>\nvarying float vAlong;').replace('#include <begin_vertex>', '#include <begin_vertex>\nvAlong = uv.x;');
      s.fragmentShader = s.fragmentShader.replace('#include <common>', '#include <common>\nvarying float vAlong; uniform float uT,uOn,uDir,uN,uHot; uniform vec3 uCol;')
        .replace('#include <emissivemap_fragment>', '#include <emissivemap_fragment>\nfloat f = fract(vAlong * uN - uT * uDir); f = uDir > 0. ? f : 1. - f; float pulse = smoothstep(.35, 1., f) * smoothstep(1., .97, f);\ntotalEmissiveRadiance += mix(uCol, vec3(1.), .25) * (pulse * uOn * 3.2 + uHot);');
    };
    const tube = new THREE.Mesh(new THREE.TubeGeometry(curve, 56, .68, 9), mat); tube.castShadow = true; tube.userData.wire = w; group.add(tube);
    const hit = new THREE.Mesh(new THREE.TubeGeometry(curve, 20, 2, 5), new THREE.MeshBasicMaterial()); hit.layers.set(1); hit.userData.wire = w; hit.userData.hit = true; group.add(hit);
    return { w, group, tube, u, curve, grow: 1, dim: 1, count: tube.geometry.index.count };
  }
  /** Which groups carry something now: { screen: 1, mic: 0.4 } */
  flow(p) { this.#pulse = p; }
  /** Bring some wires forward and fade the rest. null shows all. */
  focusWires(test) { this.focusTest = test; }
  hotWire(id) { this.hot = id; }

  // ------------------------------------------------------------ markers and labels in the scene
  tags(list) {  // [{ at: Vector3 | endpoint, text, color, part, kind }]
    this.tagLayer.replaceChildren(); this.#tags = list.map((t) => { const el = document.createElement(t.onClick ? 'button' : 'span'); el.className = 'tag ' + (t.kind ?? ''); el.textContent = t.text; if (t.color) el.style.setProperty('--net', t.color); if (t.onClick) el.onclick = t.onClick; this.tagLayer.append(el); return { ...t, el, at: typeof t.at === 'string' ? this.mark(t.at) : t.at }; });
  }
  target(eps, color) {  // rings on the holes to use next
    for (const m of this.#targets) this.scene.remove(m);
    this.#targets = eps.map((ep) => { const s = this.spot(ep), m = new THREE.Mesh(new THREE.TorusGeometry(2.3, .3, 8, 40), new THREE.MeshBasicMaterial({ color: new THREE.Color(color).multiplyScalar(1.7), depthTest: false, transparent: true })); m.position.copy(s.mark ?? s.at); m.quaternion.setFromUnitVectors(V(0, 0, 1), s.dir); m.renderOrder = 5; this.scene.add(m); return m; });
  }

  // ------------------------------------------------------------ camera
  fly(target, dir, dist, ms = 1100) {
    const t = target instanceof THREE.Vector3 ? target : V(...target), d = (dir instanceof THREE.Vector3 ? dir.clone() : V(...dir)).normalize(), narrow = Math.max(1, 1.5 / Math.max(.45, this.#freeAspect()));
    const to = t.clone().addScaledVector(d, dist * narrow);
    if (reduce.matches) { this.camera.position.copy(to); this.controls.target.copy(t); return; }
    this.#fly = { p0: this.camera.position.clone(), t0: this.controls.target.clone(), p1: to, t1: t, s: performance.now(), ms };
  }
  #freeAspect() { const r = this.host.getBoundingClientRect(); return (r.width - this.#offsetWant[0] * 2) / Math.max(1, r.height - this.#offsetWant[1] * 2); }
  /** Pixels covered by panels on the right and bottom, so the subject stays centred in what's left. */
  inset(right, bottom) { this.#offsetWant = [right / 2, bottom / 2]; }
  view(name) {
    const v = { hero: [[40, 50, 8], [-.1, .3, 1], 430], bench: [[-9, 8, 2], [-.04, .8, 1], 400], knoll: [[4, 0, 14], [0, 1.5, .62], 470] }[name];
    if (name !== 'hero' && this.#freeAspect() < 1.1) v[2] *= name === 'knoll' ? 1.75 : 1.36;  // phones: fit the whole bench
    this.fly(...v);
  }

  /** Frames a set of endpoints together with the part they belong to. */
  frame(eps, part) {
    const b = new THREE.Box3().setFromPoints(eps.map((e) => this.spot(e).at)); if (part) { const { p } = this.#pose(part, 'bench'); b.expandByPoint(p.clone().add(V(-14, 0, -14))); b.expandByPoint(p.clone().add(V(14, 8, 14))); }
    const s = b.getBoundingSphere(new THREE.Sphere()); this.fly(s.center, [-.04, 1.15, .85], Math.max(170, s.radius * 4.1));
  }

  // ------------------------------------------------------------ pointer
  #pointer() {
    const el = this.renderer.domElement, ray = new THREE.Raycaster(), n = new THREE.Vector2(); ray.layers.enable(1); let turn = null, down = null, moveQueued = null;
    const aim = (e) => { const r = el.getBoundingClientRect(); n.set((e.clientX - r.left) / r.width * 2 - 1, 1 - (e.clientY - r.top) / r.height * 2); ray.setFromCamera(n, this.camera); };
    const find = (e) => {
      aim(e); if (!this.knob) return null;
      const hits = ray.intersectObjects([...Object.values(this.parts).filter((p) => p.group.visible).map((p) => p.group), ...[...this.wires.values()].map((w) => w.group)], true);
      const h = hits[0]; if (!h) return null;
      const solid = hits.find((x) => !x.object.userData.hit), u = h.object.userData;
      if (u.knob || solid?.object.userData.knob) return { knob: true };
      if (u.wire) return { wire: u.wire };
      if (this.mode === 'bench') { const ep = this.#holeUnder(h.point); if (ep && u.part === 'boardA') return { hole: ep, at: h.point }; }
      if (this.mode === 'bench' && /^(enc|amp|mic|tft)$/.test(u.part)) { const p = PIN_SPOTS[u.part].filter(([k]) => !k.startsWith('SPK')).map(([k]) => [k, this.mark(`${u.part}:${k}`).distanceTo(h.point)]).sort((a, b) => a[1] - b[1])[0]; if (p[1] < (u.part === 'enc' ? 6 : 2.6)) return { hole: `${u.part}:${p[0]}` }; }
      if (u.part === 'amp' && this.mode === 'bench') for (const k of ['SPK+', 'SPK-']) if (this.spot('amp:' + k).at.distanceTo(h.point) < 3.4) return { hole: 'amp:' + k };
      if (u.part === 'spk' && this.mode === 'bench') { const a = this.spot('spk:+').at; if (a.distanceTo(h.point) < 6) return { hole: h.point.z < a.z + .8 ? 'spk:+' : 'spk:-' }; }
      return { part: u.part };
    };
    this.find = find;
    el.addEventListener('pointerdown', (e) => {
      const f = find(e); down = { x: e.clientX, y: e.clientY };
      if (!f?.knob || this.mode !== 'bench') return;
      this.controls.enabled = false; const c = V(0, 18, 3).applyMatrix4(this.parts.enc.group.matrixWorld).project(this.camera), r = el.getBoundingClientRect();
      const cx = (c.x + 1) / 2 * r.width + r.left, cy = (1 - c.y) / 2 * r.height + r.top;
      turn = { cx, cy, last: Math.atan2(e.clientY - cy, e.clientX - cx), acc: 0, moved: 0, held: false }; turn.timer = setTimeout(() => { if (turn && turn.moved < .25) { turn.held = true; this.onKnob(3); } }, 600);
      try { el.setPointerCapture(e.pointerId); } catch { /* synthetic pointer */ }
    });
    el.addEventListener('pointermove', (e) => {
      if (turn) {
        const a = Math.atan2(e.clientY - turn.cy, e.clientX - turn.cx); let d = a - turn.last; if (d > Math.PI) d -= 2 * Math.PI; if (d < -Math.PI) d += 2 * Math.PI;
        turn.last = a; turn.acc += d; turn.moved += Math.abs(d); const step = Math.PI / 10;
        while (Math.abs(turn.acc) > step) { const s = Math.sign(turn.acc); turn.acc -= s * step; this.onKnob(s > 0 ? 1 : 0); }
        return;
      }
      if (e.buttons) { this.onHover(null); return; }
      if (moveQueued) { moveQueued = e; return; }
      moveQueued = e; requestAnimationFrame(() => { const q = moveQueued; moveQueued = null; const f = find(q); el.style.cursor = f?.knob ? 'grab' : f && (f.hole || f.wire || this.mode === 'knoll') ? 'pointer' : ''; this.onHover(f, q); });
    });
    el.addEventListener('pointerleave', () => this.onHover(null));
    const up = (e) => {
      if (turn) { clearTimeout(turn.timer); if (e.type === 'pointerup' && !turn.held && turn.moved < .25) this.onKnob(2); turn = null; this.controls.enabled = true; return; }
      if (e.type === 'pointerup' && down && Math.hypot(e.clientX - down.x, e.clientY - down.y) < 6) this.onPick(find(e), e); down = null;
    };
    el.addEventListener('pointerup', up); el.addEventListener('pointercancel', up);
  }
  #holeUnder(point) {
    for (const b of ['A']) {
      const { p, q } = this.#pose('board' + b, 'bench'), l = point.clone().sub(p).applyQuaternion(q.clone().invert());
      if (Math.abs(l.z) > 41 || Math.abs(l.x) > 28 || l.y < 6) continue;
      if (Math.abs(l.x) < 15.5) {
        const i = Math.round(l.x < 0 ? (l.x + 3.81) / P + 4 : (l.x - 3.81) / P + 5), r = Math.round(l.z / P + 15.5);
        if (i < 0 || i > 9 || r < 1 || r > 30) return null; const pin = String.fromCharCode(97 + i) + r; return holeAt(pin).distanceTo(l) < 1.7 ? `${b}:${pin}` : null;
      }
      const side = l.x < 0 ? 'L' : 'R';
      let best = [1.9, null]; for (const s of '+-') for (let r = 0; r < 25; r++) { const pin = side + s + r, d = holeAt(pin).distanceTo(l); if (d < best[0]) best = [d, `${b}:${pin}`]; }
      if (best[1]) return best[1];
    }
    return null;
  }

  // ------------------------------------------------------------ device state
  turn(kind) { if (kind < 2) this.knobAngle -= (kind ? 1 : -1) * Math.PI / 10; else this.#press = 1; }
  setScreen(state) {
    if (!this.screenMesh) return; this.screenState = state;
    this.screenMesh.material = state === 'white' ? this.blank : this.screenMat; this.screenMat.color.setScalar(state === 'ok' ? 1.05 : state === 'dark' ? .045 : 0);
  }
  smoke(ids) {
    const want = [...ids].sort().join(); if (want === this.smoking) return; this.smoking = want;
    this.puffs?.forEach((p) => this.scene.remove(p)); this.puffs = [];
    if (!want) return;
    if (!this.puffTex) { const c = Object.assign(document.createElement('canvas'), { width: 64, height: 64 }), g = c.getContext('2d'), r = g.createRadialGradient(32, 32, 2, 32, 32, 31); r.addColorStop(0, 'rgba(255,255,255,.8)'); r.addColorStop(1, 'rgba(255,255,255,0)'); g.fillStyle = r; g.fillRect(0, 0, 64, 64); this.puffTex = new THREE.CanvasTexture(c); }
    for (const id of ids) for (let i = 0; i < 16; i++) { const s = new THREE.Sprite(new THREE.SpriteMaterial({ map: this.puffTex, color: '#aab2b6', transparent: true, depthWrite: false, opacity: 0 })); s.userData = { id, off: i / 16, x: Math.sin(i * 7.1) * 4, z: Math.cos(i * 4.3) * 4 }; this.puffs.push(s); this.scene.add(s); }
  }
  setLights(on, instant) { this.#want = on ? 1 : 0; if (instant) this.lights = this.#want; }

  // ------------------------------------------------------------ every frame
  resize() {
    const w = this.host.clientWidth || 1, h = this.host.clientHeight || 1, dpr = Math.min(devicePixelRatio, [1, 1.5, 2][this.#quality]);
    this.renderer.setPixelRatio(dpr); this.renderer.setSize(w, h); this.composer.setPixelRatio(dpr); this.composer.setSize(w, h); this.camera.aspect = w / h; this.camera.updateProjectionMatrix();
  }
  get quality() { return this.#quality; }
  #adapt(dt) {  // step down when the computer can't keep up, instead of stuttering
    if (document.hidden || dt > 400) return; this.#slow = this.#slow * .97 + (dt > 27 ? 1 : 0) * .03;
    if (this.#slow > .75 && this.#quality) { this.#quality--; this.#slow = 0; this.ao.enabled = false; this.bloom.enabled = this.#quality > 0; this.resize(); }
  }
  render(now, level = 0) {
    const dt = Math.min(60, now - this.#last || 16); this.#adapt(now - this.#last); this.#last = now; const s = dt / 1000, calm = reduce.matches;
    // light level
    this.lights += (this.#want - this.lights) * (calm ? 1 : 1 - Math.exp(-s * 5)); const L = this.lights, bg = new THREE.Color('#11161a').lerp(new THREE.Color('#cfd5d6'), L);
    this.scene.background = bg; this.scene.fog.color.copy(bg); this.floor.material.color.set('#2b3338').lerp(new THREE.Color('#e3e8e8'), L); this.scene.environmentIntensity = .46 + L * .2; this.key.intensity = 1.15 + L * .75; this.rim.intensity = 1.1 - L * .7; this.bloom.strength = .6 - L * .42;
    // parts
    for (const [id, p] of Object.entries(this.parts)) {
      if (p.t < 1) {
        p.delay -= s; if (p.delay <= 0) { p.t = Math.min(1, p.t + s / p.time); const e = 1 - Math.pow(1 - p.t, 4); p.group.position.lerpVectors(p.from.p, p.to.p, e); if (this.mode === 'bench') p.group.position.y += Math.sin(p.t * Math.PI) * 14 * (1 - p.t); p.group.quaternion.slerpQuaternions(p.from.q, p.to.q, e); }
      } else if (this.mode === 'float' && !calm) { const k = id.length * 1.7 + id.charCodeAt(0); p.group.position.y = p.to.p.y + Math.sin(now / 1500 + k) * 2.4; p.group.quaternion.copy(p.to.q).multiply(new THREE.Quaternion().setFromEuler(new THREE.Euler(Math.sin(now / 2100 + k) * .05, Math.sin(now / 2700 + k) * .09, 0))); }
      else if (this.inspect === id && !calm) p.group.rotation.y += s * .22;
    }
    if (this.knob) { this.knob.rotation.y += (this.knobAngle - this.knob.rotation.y) * (calm ? 1 : 1 - Math.exp(-s * 22)); this.#press *= Math.exp(-s * 11); this.knob.position.y = -this.#press * 1.3; this.cone.position.y = this.coneY + Math.sin(now / 9) * level * .9; }
    // wires
    for (const w of this.wires.values()) {
      if (w.grow < 1) w.grow = Math.min(1, w.grow + dt / 620); const g = Math.max(0, w.grow), e = 1 - Math.pow(1 - g, 3); w.group.visible = g > 0; w.tube.geometry.setDrawRange(0, Math.floor(w.count * e / 54) * 54); w.group.children[1].visible = e > .97;
      const lit = !this.focusTest || this.focusTest(w.w), dim = lit ? 1 : .16; w.dim += (dim - w.dim) * Math.min(1, s * 9); const m = w.tube.material, see = w.dim < .985; if (m.transparent !== see) { m.transparent = see; m.needsUpdate = true; } m.opacity = w.dim; w.group.children[0].visible = w.dim > .5 && g > 0; w.group.children[1].visible &&= w.dim > .5; w.tube.castShadow = w.dim > .5;
      const on = POWER.has(w.w.net) ? 0 : (this.#pulse[w.w.group] ?? 0); w.u.uOn.value += ((lit ? on : 0) - w.u.uOn.value) * Math.min(1, s * 8); w.u.uDir.value = FORWARD.has(w.w.id) ? 1 : -1; w.u.uT.value = calm ? .3 : now / 900; w.u.uHot.value = this.hot === w.w.id ? .55 : 0;
    }
    this.#targets.forEach((m) => { const k = calm ? 1 : 1 + Math.sin(now / 220) * .16; m.scale.setScalar(k); });
    for (const p of this.puffs ?? []) { const { id, off, x, z } = p.userData, t = calm ? off : (now / 2600 + off) % 1, c = this.parts[id].group.position; p.position.set(c.x + x * (1 + t) + Math.sin(t * 5 + off * 9) * 4, c.y + 5 + t * 52, c.z + z * (1 + t)); p.scale.setScalar(6 + t * 24); p.material.opacity = Math.sin(Math.PI * t) * .5; }
    // screen glow on the bench around it
    if (this.screenMesh) { const c = this.screenMesh.getWorldPosition(V(0, 0, 0)); this.glow.position.copy(this.parts.tft.group.position).add(V(0, 14, 46)); this.glow.intensity = (this.screenState === 'ok' ? 170 : this.screenState === 'white' ? 240 : 0) * (1 - L * .85) * (this.parts.tft.group.visible ? 1 : 0); this.glow.color.set(this.screenState === 'white' ? '#dfeaf0' : '#f2c230'); }
    // camera
    if (this.#fly) { const f = this.#fly, k = Math.min(1, (now - f.s) / f.ms), e = k < .5 ? 4 * k ** 3 : 1 - (-2 * k + 2) ** 3 / 2; this.camera.position.lerpVectors(f.p0, f.p1, Math.max(0, e)); this.controls.target.lerpVectors(f.t0, f.t1, Math.max(0, e)); if (k >= 1) this.#fly = null; }
    for (const i of [0, 1]) this.#offset[i] += (this.#offsetWant[i] - this.#offset[i]) * (calm ? 1 : 1 - Math.exp(-s * 6));
    const W = this.host.clientWidth, H = this.host.clientHeight; this.camera.setViewOffset(W, H, this.#offset[0], this.#offset[1], W, H);
    this.controls.update(); if (this.camera.position.y < 8) this.camera.position.y = 8;
    this.composer.render(dt / 1000); this.#place(W, H);
  }
  #place(W, H) {
    const v = V(0, 0, 0);
    for (const t of this.#tags) { v.copy(t.at); if (t.part) { this.parts[t.part].group.updateWorldMatrix(true, false); v.applyMatrix4(this.parts[t.part].group.matrixWorld); } v.project(this.camera); const x = (v.x + 1) / 2 * W, y = (1 - v.y) / 2 * H; t.el.style.transform = `translate(${x.toFixed(1)}px,${y.toFixed(1)}px)`; t.el.hidden = v.z > 1; }
  }
}
const POWER = new Set(['5V', '3V3', 'GND']);
const FORWARD = new Set(['s3', 's4', 's5', 's6', 's7', 'a3', 'a4', 'a5', 'a6', 'a7', 'm4', 'm5']);  // signals that run from a wire's first end to its second
