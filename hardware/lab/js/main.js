import { Bench, PARTS, PIN_SPOTS } from './scene.js';
import { Board, Device, VOICE } from './device.js';
import { BUILD, GROUPS, MISTAKES, NET, SEATS, nameOf, seatedAt, solve, split, strip } from './circuit.js';
import { INFO, TRY } from './content.js';
import { CHANNELS, Scope } from './scope.js';

const $ = (s, r = document) => r.querySelector(s), root = document.documentElement, body = $('#body'), wait = (ms) => new Promise((r) => setTimeout(r, ms));
const esc = (s) => String(s).replace(/[&<>"]/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' })[c]);
const SAVE = 'hardware-lab.v2', saved = (() => { try { return JSON.parse(localStorage.getItem(SAVE)) ?? {}; } catch { return {}; } })();
const dev = new Device(), board = new Board(), bench = new Bench($('#stage'), dev.canvas), scope = new Scope($('#scope canvas'), $('#scopetext'));
const lab = { mode: 'home', mine: Array.isArray(saved.mine) ? saved.mine.filter((w) => w?.a && w?.b && w?.id) : [], start: null, sel: null, mistake: null, hunt: null, part: null, lights: saved.lights ?? false, state: solve(BUILD), told: 0, busy: false };
const save = () => { try { localStorage.setItem(SAVE, JSON.stringify({ mine: lab.mine, lights: lab.lights })); } catch { /* private window */ } };

// ---------------------------------------------------------------- wiring of the moment
const mistake = () => MISTAKES.find((m) => m.id === (lab.hunt?.id ?? lab.mistake));
const wires = () => (lab.mode === 'build' ? lab.mine : lab.mode === 'break' && mistake() ? mistake().make(BUILD) : lab.mode === 'parts' || lab.mode === 'home' ? [] : BUILD);
const key = (w) => [strip(w.a), strip(w.b)].sort().join('~');
const planned = (w) => BUILD.find((b) => key(b) === key(w));
const placed = (b) => lab.mine.some((w) => key(w) === key(b));
const next = () => BUILD.find((b) => !placed(b));
function rewire(opts) {
  const before = lab.state, on = lab.mode === 'home' ? BUILD : wires();
  lab.state = solve(on, { pad: lab.mode === 'break' ? mistake()?.pad ?? true : true });
  bench.setWires(wires(), opts); bench.setScreen(lab.state.screen); dev.setSpeaker(lab.state.sound); bench.smoke(lab.mode === 'break' || lab.mode === 'build' ? lab.state.hurt : []);
  if (lab.state.screen === 'ok' && before.screen !== 'ok' && lab.mode !== 'parts') dev.restart();
}

// ---------------------------------------------------------------- knob
function knob(kind) {
  const s = lab.state; bench.turn(kind); lab.moved = performance.now(); board.input(kind);
  if (!s.alive) return say(s.on ? 'The S3 is damaged, so nothing responds.' : 'The board has shut down.');
  if (kind < 2 ? !s.knob.turn : !s.knob.press) return say(lab.mode === 'build' ? 'The knob isn\'t wired up yet.' : 'The S3 doesn\'t see the knob.');
  const k = kind < 2 && s.knob.turn < 0 ? 1 - kind : kind; scope.knob(k, performance.now()); dev.input(k);
}
bench.onKnob = knob;
async function demo(t) {
  if (lab.busy) return; lab.busy = true; pick(t.scope);
  try { if (dev.intro) { knob(2); await wait(700); } for (let i = 0; i < 2; i++) { dev.input(3); await wait(260); } for (let i = 0; i < t.go; i++) { knob(1); await wait(330); } if (t.press) { await wait(250); knob(2); } if (t.id === 'talk') { await wait(3200); if (dev.voice === VOICE.LISTENING) knob(2); } } finally { lab.busy = false; }
}

// ---------------------------------------------------------------- panel
const dot = (net) => `<span class="dot" style="--net:${NET[net] ?? 'var(--line)'}"></span>`;
const tick = (on, bad) => `<span class="tick ${bad ? 'bad' : on ? 'on' : ''}"><svg viewBox="0 0 12 12" aria-hidden="true"><path d="m2.5 6.2 2.4 2.4 4.6-5"/></svg></span>`;
const issue = (i) => `<section class="issue ${i.level}"><h3>${esc(i.title)}</h3><p>${esc(i.detail)}</p><p class="fix">${esc(i.fix)}</p></section>`;
const end = (ep, done) => { const [p, n] = split(ep), m = nameOf(ep).split(/, | on /); return `<div class="end ${done ? 'done' : ''}"><b>${esc(/^[LR][+-]/.test(n) ? (n[1] === '+' ? 'Red' : 'Blue') + ' rail' : n)}</b><small>${esc(m[1] ?? 'left side')}</small></div>`; };
const lcd = (keys = true) => `<div class="screenbox"><div class="lcd"><canvas width="128" height="160" role="img" aria-label="Remi's screen"></canvas></div>${keys ? '<div class="keys"><button data-knob="0">Left</button><button data-knob="1">Right</button><button class="wide go" data-knob="2">Press</button><button class="wide" data-knob="3">Hold to go back</button></div>' : `<p class="state">${symptom()}</p>`}</div>`;
function symptom() {
  const s = lab.state, out = [];
  if (!s.alive) return s.on ? 'The S3 is damaged. Nothing runs.' : 'The board has shut down.';
  if (s.screen !== 'ok') out.push({ off: 'The screen is off.', dark: 'The screen looks dead.', white: 'The screen is plain white.' }[s.screen]);
  if (s.knob.turn < 0) out.push('The knob goes the wrong way.'); else if (!s.knob.turn) out.push('The knob does nothing.');
  if (s.sound !== 'ok') out.push(s.sound === 'quiet' ? 'The sound is faint.' : 'The speaker is silent.'); if (s.mic !== 'ok') out.push('Remi can\'t hear you.');
  return out.join(' ') || 'Everything works.';
}

const VIEWS = {
  play: () => `<div><h2>Remi is running</h2><p class="lead">Drag the knob on the bench, or use these. <span class="keysonly">Arrow keys, Space and Esc work too.</span></p></div>${lcd()}
    <div><h3>See the signals move</h3><ul class="list" style="margin-top:8px">${TRY.map((t) => `<li><button data-try="${t.id}">${dot({ talk: 'MICSD', cook: 'SDA', kitchen: 'CLK' }[t.id])}<span><b>${t.title}</b><small>${t.note}</small></span></button></li>`).join('')}</ul></div>
    <p class="soft">Point at any hole to measure it.</p>`,

  build: () => {
    const n = BUILD.filter(placed).length, b = next(), g = GROUPS.find((x) => x.id === b?.group), extra = lab.mine.filter((w) => !planned(w)), danger = lab.state.issues.filter((i) => i.level === 'danger'), sel = lab.mine.find((w) => w.id === lab.sel);
    return `<div><h2>${b ? (n ? g.name : 'Start with power') : 'It\'s finished'}</h2><p class="lead">${b ? `${n} of ${BUILD.length} wires in` : `All ${BUILD.length} wires are in and every part works. Now build the real one the same way.`}</p><div class="bar"><i style="width:100%;transform:scaleX(${n / BUILD.length})"></i></div></div>
      ${danger.map(issue).join('')}
      ${sel ? `<section class="now"><div class="ends" style="--net:${NET[sel.net]}">${end(sel.a)}<i></i>${end(sel.b)}</div><div class="row"><button class="primary" data-act="remove">Remove this wire</button><button class="second" data-act="unselect">Keep it</button></div></section>`
      : b ? `<section class="now"><div class="ends" style="--net:${NET[b.net]}">${end(b.a, lab.start && strip(lab.start) === strip(b.a))}<i></i>${end(b.b, lab.start && strip(lab.start) === strip(b.b))}</div><p>${esc(b.what)}</p><div class="row"><button class="primary" data-act="place">Place it for me</button><button class="second" data-act="group">Finish ${g.name.toLowerCase()}</button></div></section><p class="soft">${lab.start ? `Now click the other end. Esc cancels.` : 'Or click the two ringed holes yourself. Any free hole on the same rail works too.'}</p>`
      : lcd()}
      ${extra.length ? `<ul class="list">${extra.map((w) => `<li><button data-wire="${esc(w.id)}">${dot(w.net)}<span><b>Not in the plan</b><small>${esc(nameOf(w.a))} to ${esc(nameOf(w.b))}</small></span></button></li>`).join('')}</ul>` : ''}
      <ul class="list">${GROUPS.map((x) => { const all = BUILD.filter((w) => w.group === x.id), k = all.filter(placed).length; return `<li><button data-group="${x.id}" ${x.id === g?.id ? 'aria-current="true"' : ''}>${tick(k === all.length)}<span><b>${x.name}</b>${k === all.length ? `<small>${x.done}</small>` : ''}</span><small>${k}/${all.length}</small></button></li>`; }).join('')}</ul>
      <div class="links">${lab.mine.length ? '<button data-act="undo">Undo</button><button data-act="clear">Start over</button>' : ''}</div>`;
  },

  break: () => {
    const m = mistake();
    if (lab.hunt) return `<div><h2>${lab.hunt.found ? 'You found it' : 'Find the bad wire'}</h2><p class="lead">${lab.hunt.found ? esc(m.title) + '.' : 'One mistake is hidden on the bench. Point at holes to measure them, then click the wire you think is wrong.'}</p></div>${lcd(false)}
      ${lab.hunt.found ? lab.state.issues.slice(0, 1).map(issue).join('') + '<div class="row"><button class="primary" data-act="hunt">Hide another</button><button class="second" data-act="fix">Put it right</button></div>'
        : `${lab.hunt.tries ? `<p class="state">${lab.hunt.tries === 1 ? 'Not that one.' : `${lab.hunt.tries} guesses so far.`} ${lab.hunt.tries > 1 ? `Look closely at the ${GROUPS.find((g) => g.id === (BUILD.find((w) => w.id === m.wire)?.group ?? 'power')).name.toLowerCase()} wires.` : ''}</p>` : ''}<div class="links"><button data-act="reveal">Show me</button><button data-act="fix">Stop</button></div>`}`;
    return `<div><h2>${m ? esc(m.title) : 'Break it here, not on your desk'}</h2>${m ? '' : '<p class="lead">Pick a mistake people really make and watch what it does.</p>'}</div>
      ${m ? lcd(false) + lab.state.issues.slice(0, 2).map(issue).join('') + '<div class="row"><button class="primary" data-act="fix">Put it right</button></div>' : '<section class="now"><h3>Find the fault</h3><p>The lab hides one bad wire. You track it down with the meter.</p><button class="primary" data-act="hunt">Hide a fault</button></section>'}
      <ul class="list">${MISTAKES.map((x) => `<li><button data-mistake="${x.id}" ${x.id === m?.id ? 'aria-current="true"' : ''}>${dot(BUILD.find((w) => w.id === x.wire)?.net ?? '5V')}<span><b>${x.title}</b><small>${x.hint}</small></span></button></li>`).join('')}</ul>`;
  },

  parts: () => {
    const i = lab.part && INFO[lab.part];
    if (!i) return `<div><h2>Your parts</h2><p class="lead">Drawn at real size from your photo. The mat's squares are 1 cm.</p></div><ul class="list">${PARTS.map((p) => `<li><button data-part="${p}"><span class="dot ring"></span><span><b>${INFO[p].name}</b><small>${INFO[p].short}</small></span></button></li>`).join('')}</ul>`;
    return `<div class="links"><button data-act="allparts">All parts</button></div><div><h2>${i.name}</h2><p class="lead">${i.does}</p></div><p class="watch">${i.watch}</p>
      ${Object.keys(i.pins).length ? `<div><h3 style="margin-bottom:12px">Where each pin goes</h3><dl>${Object.entries(i.pins).sort((a, b) => /^\d/.test(a[0]) - /^\d/.test(b[0])).map(([p, [net, to]]) => `<dt>${dot(net)}${esc(p)}</dt><dd>${esc(to)}</dd>`).join('')}</dl></div>` : ''}
      <dl>${i.facts.map(([a, b]) => `<dt>${a}</dt><dd>${b}</dd>`).join('')}</dl>`;
  },
  home: () => '',
};
let shown = '', lcdCtx = null;
function paint() {
  const id = lab.mode + (lab.mode === 'parts' ? lab.part : lab.mode === 'break' ? (lab.hunt ? 'hunt' + lab.hunt.n : lab.mistake) : ''), active = document.activeElement?.dataset, had = body.contains(document.activeElement) ? { ...active } : null;
  body.classList.toggle('still', id === shown); body.innerHTML = VIEWS[lab.mode](); if (id !== shown) $('#panel').scrollTop = 0; shown = id;
  lcdCtx = $('.lcd canvas', body)?.getContext('2d') ?? null; const l = $('.lcd', body); if (l) l.dataset.state = lab.state.screen;
  if (had) { const [k, v] = Object.entries(had)[0] ?? []; const el = k && body.querySelector(`[data-${k}="${CSS.escape(v)}"]`); (el ?? body.querySelector('button'))?.focus({ preventScroll: true }); }
  marks();
}
function marks() {  // rings, end labels and names in the 3D view
  bench.target([], '#fff'); bench.tags([]); bench.hotWire(lab.mode === 'build' ? lab.sel : null); bench.focusWires(null);
  if (lab.mode === 'build') {
    const b = next(); if (b && !lab.sel) { const eps = lab.start ? [strip(lab.start) === strip(b.a) ? b.b : strip(lab.start) === strip(b.b) ? b.a : null, lab.start].filter(Boolean) : [b.a, b.b]; bench.target(eps, NET[b.net]); bench.tags(eps.filter((e) => e !== lab.start || eps.length === 1).map((e) => ({ at: e, text: nameOf(e), color: NET[b.net], kind: 'end3d' }))); bench.focusWires((w) => w.group === b.group); }
  } else if (lab.mode === 'break' && mistake() && (!lab.hunt || lab.hunt.found)) { const m = mistake(), bad = new Set([m.wire, ...(m.also ?? [])]); bench.hotWire(m.wire); if (m.wire) bench.focusWires((w) => bad.has(w.id) || w.id === 'x'); const gone = m.wire && !wires().some((w) => w.id === m.wire) && BUILD.find((w) => w.id === m.wire); if (gone) { bench.target([gone.a, gone.b], NET[gone.net]); bench.tags([{ at: gone.a, text: 'Wire missing here', color: NET[gone.net], kind: 'end3d' }]); } }
  else if (lab.mode === 'parts') {
    if (!lab.part) bench.tags(PARTS.map((p) => ({ part: p, at: { s3: v(0, 0, 40), tft: v(0, 0, 36), battery: v(0, 0, 32), boardA: v(0, 0, 50), enc: v(0, 0, 20), spk: v(0, 0, 27), cam: v(0, 0, 28) }[p] ?? v(0, 0, 17), text: INFO[p].name, kind: 'name', onClick: () => openPart(p) })));
    else { const info = INFO[lab.part].pins, seen = {}; bench.tags((PIN_SPOTS[lab.part] ?? []).filter(([n]) => info[n]).map(([n, at]) => ({ part: lab.part, at, text: lab.part === 's3' ? info[n][1] : n, color: NET[info[n][0]] ?? 'var(--line)', kind: 'pin ' + (at.x < 0 ? 'left' : '') })).filter((t) => lab.part !== 's3' || !(seen[t.text + (t.kind)] ??= 0) && ++seen[t.text + t.kind])); }
  }
}
const v = (x, y, z) => PIN_SPOTS.s3[0][1].clone().set(x, y, z);

// ---------------------------------------------------------------- actions
const uid = () => 'u' + Date.now().toString(36) + Math.random().toString(36).slice(2, 5);
function addWire(a, b) {
  const plan = BUILD.find((x) => key(x) === key({ a, b })), s = solve(lab.mine), pa = s.probe(a), pb = s.probe(b), guess = [pa, pb].find((p) => p.v !== null), was = groupsDone();
  if (plan && placed(plan)) return say('Those two are already joined.');
  const net = plan?.net ?? (guess ? (guess.v === 0 ? 'GND' : guess.v === 5 ? '5V' : '3V3') : 'RESET');
  lab.mine.push({ id: plan?.id ?? uid(), a, b, net, group: plan?.group ?? 'power' }); lab.start = null; done(was);
}
const groupsDone = () => new Set(GROUPS.filter((g) => BUILD.every((w) => w.group !== g.id || placed(w))).map((g) => g.id));
function done(was) {
  save(); rewire(); const fresh = GROUPS.find((g) => groupsDone().has(g.id) && !was.has(g.id)); paint();
  if (lab.state.issues[0]?.level === 'danger') return; if (fresh) { say(fresh.done); const n = next(); if (n) setTimeout(() => lab.mode === 'build' && focusGroup(n.group), 1500); else bench.view('bench'); }
}
function focusGroup(id) { bench.frame(BUILD.filter((w) => w.group === id).flatMap((w) => [w.a, w.b]), GROUPS.find((g) => g.id === id).part); }
function openPart(p) { lab.part = p; bench.show(p); paint(); }
function takeMistake(id) { lab.mistake = id; lab.hunt = null; rewire(); paint(); const m = mistake(), g = BUILD.find((w) => w.id === m?.wire)?.group; const bad = m && [...BUILD, ...wires()].filter((w) => w.id === m.wire || w.id === 'x' || m.also?.includes(w.id)); bad?.length ? bench.frame(bad.flatMap((w) => [w.a, w.b]), GROUPS.find((x) => x.id === g).part) : bench.view('bench'); if (m) pick(g && CHANNELS[g] ? g : 'screen'); }
const ACT = {
  place() { const b = next(), was = groupsDone(); lab.mine.push({ ...b }); lab.start = null; done(was); },
  group() { const g = next().group, was = groupsDone(); for (const b of BUILD) if (b.group === g && !placed(b)) lab.mine.push({ ...b }); lab.start = null; done(was); },
  undo() { lab.mine.pop(); lab.sel = lab.start = null; done(groupsDone()); },
  clear() { if (!lab.mine.length || !confirm('Take every wire off the bench?')) return; lab.mine = []; lab.sel = lab.start = null; done(new Set()); focusGroup('power'); },
  remove() { lab.mine = lab.mine.filter((w) => w.id !== lab.sel); lab.sel = null; done(groupsDone()); }, unselect() { lab.sel = null; paint(); },
  hunt() { const pool = MISTAKES.filter((m) => ['mic5', 'swapped', 'row', 'sound', 'spk', 'knob5', 'rails'].includes(m.id) && m.id !== lab.hunt?.id); lab.mistake = null; lab.hunt = { id: pool[Math.floor(Math.random() * pool.length)].id, tries: 0, found: false, n: (lab.hunt?.n ?? 0) + 1 }; rewire({ instant: true }); paint(); bench.view('bench'); },
  reveal() { lab.hunt.found = true; paint(); }, fix() { takeMistake(null); }, allparts() { lab.part = null; bench.arrange('knoll'); bench.view('knoll'); paint(); },
};
body.addEventListener('click', (e) => {
  const b = e.target.closest('button'); if (!b) return; const d = b.dataset;
  if (d.knob) knob(+d.knob); else if (d.act) ACT[d.act](); else if (d.try) demo(TRY.find((t) => t.id === d.try)); else if (d.group) focusGroup(d.group);
  else if (d.wire) { lab.sel = d.wire; paint(); } else if (d.mistake) takeMistake(d.mistake); else if (d.part) openPart(d.part);
});

bench.onPick = (f) => {
  if (!f) { if (lab.sel) { lab.sel = null; paint(); } return; }
  if (lab.mode === 'parts') { if (f.part && !lab.part) openPart(PARTS.includes(f.part) ? f.part : 'boardA'); return; }
  if (lab.mode === 'break' && lab.hunt && !lab.hunt.found && f.wire) { const m = mistake(); if ([m.wire, ...(m.also ?? []), 'x'].includes(f.wire.id)) { lab.hunt.found = true; say('That\'s the one.'); } else lab.hunt.tries++; return paint(); }
  if (lab.mode !== 'build') return;
  if (f.wire) { lab.sel = f.wire.id; lab.start = null; return paint(); }
  if (!f.hole) return;
  const used = [...Object.values(SEATS).flatMap((p) => Object.values(p)), ...lab.mine.flatMap((w) => [w.a, w.b])].includes(f.hole);
  if (used) return say(split(f.hole)[0].length === 1 ? 'That hole is taken.' : 'That pin already has a wire.');
  lab.sel = null; if (!lab.start) { lab.start = f.hole; return paint(); }
  if (lab.start === f.hole) { lab.start = null; return paint(); }
  if (strip(lab.start) === strip(f.hole)) return say('Those two holes are already joined inside the board.');
  addWire(lab.start, f.hole);
};

// The meter: point at a hole and read it.
const tip = $('#tip');
bench.onHover = (f, e) => {
  if (lab.mode === 'home' || !f || (f.part && !(lab.mode !== 'parts' && INFO[f.part]))) { tip.hidden = true; return; }
  let h = '';
  if (f.knob) h = '<b>Knob</b><small>Drag to turn, click to press</small>';
  else if (f.wire) h = `<b>${f.wire.what ? esc(jobOf(f.wire)) : 'Wire'}</b><small>${esc(nameOf(f.wire.a))} to ${esc(nameOf(f.wire.b))}</small>`;
  else if (f.hole) { const p = lab.state.probe(f.hole), at = seatedAt(f.hole); h = `<b>${p.v === null ? (p.signal ? 'Signal' : 'Nothing') : p.v.toFixed(p.v ? 2 : 0) + ' V'}</b><small>${esc(nameOf(f.hole))}${at ? ` · ${esc(at.pin)} on the S3` : p.signal ? ' · ' + esc(p.kind.slice(8)) : ''}</small>`; }
  else h = `<b>${INFO[f.part].name}</b><small>${INFO[f.part].short}</small>`;
  tip.innerHTML = h; tip.hidden = false; const w = tip.offsetWidth; tip.style.transform = `translate(${Math.min(e.clientX + 18, innerWidth - w - 12)}px,${Math.min(e.clientY + 18, innerHeight - 90)}px)`;
};
const jobOf = (w) => ({ '5V': '5 V', '3V3': '3.3 V', GND: 'Ground', SPKP: 'Speaker +', SPKN: 'Speaker −', MICSD: 'Mic SD' })[w.net] ?? w.net;

// ---------------------------------------------------------------- modes
let entering = 0;
async function go(mode) {
  if (!VIEWS[mode]) mode = 'home'; const from = lab.mode; if (mode === from && document.body.classList.contains('ready')) return; const turn = ++entering;
  Object.assign(lab, { mode, start: null, sel: null, part: null, hunt: null, mistake: null }); tip.hidden = true;
  document.body.classList.toggle('hero', mode === 'home'); document.body.classList.toggle('parts', mode === 'parts'); document.body.classList.add('ready');
  document.querySelectorAll('#modes a').forEach((a) => (a.hash === '#' + mode ? a.setAttribute('aria-current', 'page') : a.removeAttribute('aria-current')));
  inset(); const pose = mode === 'home' ? 'float' : mode === 'parts' ? 'knoll' : 'bench', move = bench.mode !== pose || bench.inspect;
  if (move && pose !== 'bench') { rewire({ instant: true }); bench.arrange(pose); }
  mode === 'build' && next() ? focusGroup(next().group) : bench.view(mode === 'home' ? 'hero' : mode === 'parts' ? 'knoll' : 'bench'); paint();
  if (move && pose === 'bench') { bench.setWires([]); const ms = bench.arrange('bench'); await wait(ms * .8); if (turn !== entering) return; }
  if (pose === 'bench') { const played = lab.state.screen === 'ok'; rewire(); if (move && played && lab.state.screen === 'ok') dev.restart(); paint(); }
}
const inset = () => { const phone = innerWidth <= 860, home = lab.mode === 'home'; bench.inset(phone ? 0 : home ? -innerWidth * .2 : 388, phone ? (home ? innerHeight * .36 : innerHeight * .5) : home ? innerHeight * .1 : lab.mode === 'parts' ? 0 : 190); };
addEventListener('resize', inset); addEventListener('hashchange', () => go(location.hash.slice(1)));
addEventListener('click', (e) => { if (e.target.closest('a[href="#home"]')) { e.preventDefault(); history.pushState(null, '', location.pathname); go('home'); } });
addEventListener('popstate', () => go(location.hash.slice(1)));

// ---------------------------------------------------------------- toolbar, keys
let toastTimer; function say(t) { const el = $('#toast'); el.textContent = t; el.classList.add('on'); clearTimeout(toastTimer); toastTimer = setTimeout(() => el.classList.remove('on'), 3600); }
function setLights(on, instant) { lab.lights = on; root.dataset.lights = on ? 'on' : 'off'; $('#lights').setAttribute('aria-pressed', on); $('meta[name=theme-color]').content = on ? '#cfd5d6' : '#11161a'; bench.setLights(on, instant); save(); }
$('#lights').onclick = () => setLights(!lab.lights);
$('#sound').onclick = async (e) => { const b = e.currentTarget; try { b.setAttribute('aria-pressed', await dev.sound(!dev.audible)); } catch { say('This browser blocked sound.'); } };
const tabs = $('.tabs'); tabs.innerHTML = Object.entries(CHANNELS).map(([k, c]) => `<button role="tab" data-ch="${k}">${c.name}</button>`).join('');
function pick(k) { scope.sel = k; scope.last = ''; for (const b of tabs.children) b.setAttribute('aria-selected', b.dataset.ch === k); } tabs.onclick = (e) => e.target.dataset.ch && pick(e.target.dataset.ch); pick('screen');
addEventListener('keydown', (e) => {
  if ((e.metaKey || e.ctrlKey) && e.key.toLowerCase() === 'k') { e.preventDefault(); return openPalette(); }
  if (document.querySelector('dialog[open]') || e.target.matches('input') || lab.mode === 'home') return;
  if ((e.metaKey || e.ctrlKey) && e.key === 'z' && lab.mode === 'build' && lab.mine.length) { e.preventDefault(); return ACT.undo(); } if (e.metaKey || e.ctrlKey || e.altKey) return;
  if (e.key === 'Escape' && (lab.start || lab.sel)) { lab.start = lab.sel = null; return paint(); } if (e.key === 'Escape' && lab.part) return ACT.allparts();
  if (lab.mode === 'parts' || (e.target.closest('button, a') && (e.key === ' ' || e.key === 'Enter')) || (e.target.getAttribute('role') === 'tab' && e.key.startsWith('Arrow'))) return;
  const k = { ArrowLeft: 0, ArrowRight: 1, ' ': 2, Enter: 2, Escape: 3 }[e.key]; if (k !== undefined) { e.preventDefault(); knob(k); }
});
tabs.addEventListener('keydown', (e) => { const d = { ArrowRight: 1, ArrowLeft: -1 }[e.key]; if (!d) return; const l = [...tabs.children], n = l[(l.indexOf(e.target) + d + l.length) % l.length]; n.focus(); pick(n.dataset.ch); });

// ---------------------------------------------------------------- find anything
const palette = $('#palette'), input = $('input', palette), results = $('#results'); let hits = [], cur = 0;
const to = (mode, then) => async () => { if (lab.mode !== mode) { location.hash = mode; await go(mode); } then?.(); };
const ITEMS = [...['play', 'build', 'break', 'parts'].map((m) => ({ t: { play: 'Play with Remi', build: 'Build it wire by wire', break: 'Break it on purpose', parts: 'Look at the parts' }[m], k: 'Mode', run: to(m) })), { t: 'Find a hidden fault', k: 'Challenge', run: to('break', ACT.hunt) },
  ...PARTS.map((p) => ({ t: INFO[p].name, k: 'Part', more: INFO[p].short, run: to('parts', () => openPart(p)) })), ...MISTAKES.map((m) => ({ t: m.title, k: 'Mistake', more: m.hint, run: to('break', () => takeMistake(m.id)) })),
  ...BUILD.map((w) => ({ t: `${nameOf(w.a)} to ${nameOf(w.b)}`, net: w.net, k: `${GROUPS.find((g) => g.id === w.group).name} wire`, more: w.net + ' ' + w.what, run: to('play', () => { focusGroup(w.group); bench.hotWire(w.id); setTimeout(() => bench.hotWire(null), 4000); }) })), { t: 'Turn the lights on or off', k: 'Action', run: () => $('#lights').click() }, { t: 'Connect your real board', k: 'Action', run: () => $('#board').click() }];
function openPalette() { if (!palette.open) palette.showModal(); input.value = ''; search(); }
function search() { const q = input.value.trim().toLowerCase().split(/\s+/); hits = ITEMS.filter((i) => q.every((w) => `${i.t} ${i.k} ${i.more ?? ''}`.toLowerCase().includes(w))).slice(0, 40); cur = 0; list(); }
function list() { results.innerHTML = hits.map((i, n) => `<li role="option" id="r${n}" data-n="${n}" aria-selected="${n === cur}">${i.net ? dot(i.net) : ''}<span>${esc(i.t)}</span><span>${esc(i.k)}</span></li>`).join('') || '<li>Nothing by that name</li>'; input.setAttribute('aria-activedescendant', 'r' + cur); results.children[cur]?.scrollIntoView({ block: 'nearest' }); }
const run = (n) => { palette.close(); hits[n]?.run(); };
input.oninput = search; input.onkeydown = (e) => { if (e.key === 'Enter') { e.preventDefault(); run(cur); } const d = { ArrowDown: 1, ArrowUp: -1 }[e.key]; if (d && hits.length) { e.preventDefault(); cur = (cur + d + hits.length) % hits.length; list(); } };
results.onclick = (e) => { const li = e.target.closest('[data-n]'); if (li) run(+li.dataset.n); }; palette.onclick = (e) => { if (e.target === palette) palette.close(); }; $('#find').onclick = openPalette;

// ---------------------------------------------------------------- the real board
const link = $('#link'), log = $('#log');
function linkUi(msg) { $('#linktext').textContent = msg ?? (!Board.supported ? 'This browser can\'t reach USB devices. Open the lab in Chrome or Edge on a computer.' : board.open ? 'Connected. The knob here now moves the menus on your real Remi too.' : 'Flash Remi onto the S3 first, then plug it in by USB. The knob here will also turn the one on your desk, so you can test the screen and sound before wiring a knob.'); $('#linkgo').hidden = !Board.supported; $('#linkgo').textContent = board.open ? 'Disconnect' : 'Choose the USB port'; $('#board').textContent = board.open ? 'Board connected' : 'Connect board'; }
$('#board').onclick = () => { linkUi(); link.showModal(); }; $('#linkclose').onclick = () => link.close();
$('#linkgo').onclick = async () => { if (board.open) return board.close(); try { await board.connect(); log.hidden = false; log.textContent = ''; linkUi(); } catch (e) { linkUi(e.name === 'NotFoundError' ? 'No port was chosen.' : 'That port couldn\'t be opened. Close the Arduino Serial Monitor if it\'s open, then try again.'); } };
board.onLine = (l) => { log.textContent = (log.textContent + l + '\n').slice(-6000); log.scrollTop = log.scrollHeight; }; board.onClose = () => { linkUi(); say('The board was disconnected.'); };

// ---------------------------------------------------------------- run
let heard = 0;
function frame(now) {
  requestAnimationFrame(frame); if (document.hidden) return;
  const s = lab.state; if (s.alive) dev.tick(now); bench.screenTex.needsUpdate = true; lcdCtx?.drawImage(dev.canvas, 0, 0);
  const speaking = dev.level > .02 && s.sound !== 'silent', listening = dev.voice === VOICE.LISTENING;
  if (listening && s.mic !== 'ok') { heard ||= now; if (now - heard > 1800) { heard = 0; dev.input(3); say('Remi heard nothing: no signal from the microphone.'); } } else heard = 0;
  bench.flow({ screen: s.screen === 'ok' ? .55 : 0, sound: speaking ? 1 : 0, mic: listening && s.mic === 'ok' ? 1 : 0, knob: now - (lab.moved ?? -1e9) < 500 && s.knob.turn ? 1 : 0 });
  if (listening && scope.sel !== 'mic' && lab.voice !== 3) pick('mic'); if (dev.voice === VOICE.SPEAKING && lab.voice !== VOICE.SPEAKING) pick('sound'); lab.voice = dev.voice;
  bench.render(now, speaking ? dev.level : 0); if (lab.mode !== 'home' && lab.mode !== 'parts' && innerWidth > 860) scope.draw(now, dev, scope.sel === 'screen' ? s.screen === 'ok' : scope.sel === 'sound' ? s.sound !== 'silent' : scope.sel === 'knob' ? s.knob.turn : s.mic === 'ok');
}
setLights(lab.lights, true); inset();
try {
  await Promise.all([bench.load('models/parts.glb'), dev.load('../sim/remi.wasm')]);
  bench.setScreen('ok'); document.body.classList.remove('loading'); requestAnimationFrame(frame); go(location.hash.slice(1));
} catch (e) { console.error(e); $('#load').textContent = 'The lab couldn\'t load. Check your connection and reload.'; }
window.lab = { bench, dev, lab, solve, go };  // for tests and the console
