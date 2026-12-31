// Scoreboard page. The display here is not a mock-up: assets/scoreboard.wasm is the firmware's own
// rules core (firmware/scoreboard/src/core), built for the browser. This file gives it buttons and a
// clock, plays the short demonstrations beside the text, and hands its picture to the 3D view (stage.js).

const W = 64, H = 32;
const $ = (s, r = document) => r.querySelector(s);
const $$ = (s, r = document) => [...r.querySelectorAll(s)];
const root = document.documentElement;
const reduced = matchMedia('(prefers-reduced-motion: reduce)').matches;
const G = { PTS_L: 0, PTS_R: 1 };
const KEY = 'scoreboard.game.v3', KEPT = 'scoreboard.kept.v3';

let x = null, framePtr = 0, scratch = 0, stage = null;
const t0 = performance.now();
const now = () => Math.floor(performance.now() - t0) + 1000;
const cstr = (p) => { const m = new Uint8Array(x.memory.buffer); let s = ''; while (m[p]) s += String.fromCharCode(m[p++]); return s; };
const sportIndex = (name) => { for (let i = 0; i < x.sb_sport_count(); i++) if (cstr(x.sb_sport_name(i)) === name) return i; return 0; };

// ---------------------------------------------------------------- the picture, for the flat displays and the 3D one
const leds = $$('canvas.led').map((c) => ({ c, off: null, w: 0 }));
const lastFrame = new Uint8Array(W * H * 3);
let version = 0;

function fit(l) {
  if (!l.c.clientWidth) return false;
  const dpr = Math.min(window.devicePixelRatio || 1, 3);
  const w = Math.max(64, Math.round(l.c.clientWidth * dpr));
  if (w === l.w) return false;
  l.w = w; l.c.width = w; l.c.height = Math.round(w / 2);
  const cell = w / W, r = cell * 0.37;
  l.off = document.createElement('canvas'); l.off.width = l.c.width; l.off.height = l.c.height;
  const g = l.off.getContext('2d');
  g.fillStyle = '#0e0e0d'; g.fillRect(0, 0, l.off.width, l.off.height);
  g.fillStyle = '#1c1c1a';
  for (let j = 0; j < H; j++) for (let i = 0; i < W; i++) { g.beginPath(); g.arc((i + .5) * cell, (j + .5) * cell, r, 0, 6.2832); g.fill(); }
  return true;
}
function paint(l, f) {
  if (!l.off) return;
  const g = l.c.getContext('2d'), cell = l.w / W, r = cell * 0.37;
  g.drawImage(l.off, 0, 0);
  let last = '';
  for (let j = 0, k = 0; j < H; j++) for (let i = 0; i < W; i++, k += 3) {
    if (!(f[k] | f[k + 1] | f[k + 2])) continue;
    const col = `rgb(${f[k]},${f[k + 1]},${f[k + 2]})`;
    if (col !== last) { g.fillStyle = col; last = col; }
    g.beginPath(); g.arc((i + .5) * cell, (j + .5) * cell, r, 0, 6.2832); g.fill();
  }
}
const frame = () => new Uint8Array(x.memory.buffer, framePtr, W * H * 3);
function draw(force) {
  const f = frame();
  let changed = force || version === 0;
  if (!changed) for (let i = 0; i < f.length; i++) if (f[i] !== lastFrame[i]) { changed = true; break; }
  if (changed) { lastFrame.set(f); version++; }
  for (const l of leds) if (fit(l) || changed) paint(l, f);
}

// ---------------------------------------------------------------- sound
let audio = null, soundOn = false;
const TONES = { 1: [[880, .07]], 2: [[330, .12]], 3: [[660, .1], [880, .16]], 4: [[660, .1], [880, .1], [1320, .3]], 5: [[220, .7]], 6: [[520, .03]] };
function beep(code) {
  if (!soundOn || !TONES[code]) return;
  audio = audio || new (window.AudioContext || window.webkitAudioContext)();
  let t = audio.currentTime;
  for (const [hz, dur] of TONES[code]) {
    const o = audio.createOscillator(), g = audio.createGain();
    o.type = code === 5 ? 'sawtooth' : 'square'; o.frequency.value = hz;
    g.gain.setValueAtTime(.05, t); g.gain.setValueAtTime(.05, t + dur - .01); g.gain.linearRampToValueAtTime(0, t + dur);
    o.connect(g).connect(audio.destination); o.start(t); o.stop(t + dur); t += dur;
  }
}

// ---------------------------------------------------------------- buttons, real and played
const pressed = [0, 0, 0];
const releases = [];                                  // presses made by a demonstration, to let go of later
function push(id, ms) { const t = now(); x.sb_button(id, 1, t); pressed[id] = 1; releases.push({ id, at: t + ms }); }
function letGo() { const t = now(); for (let i = releases.length - 1; i >= 0; i--) if (t >= releases[i].at) { x.sb_button(releases[i].id, 0, t); pressed[releases[i].id] = 0; releases.splice(i, 1); } }
function dropAll() { const t = now(); for (const r of releases) { x.sb_button(r.id, 0, t); pressed[r.id] = 0; } releases.length = 0; }

// ---------------------------------------------------------------- demonstrations
// A script: l r b press the left button, the right one, the bar; capitals hold; a dot waits a third of a second.
let mode = 'demo', prog = null, activeEl = null, cycle = null, cycleAt = 0;
function setProgram(spec) {
  dropAll();
  const [sport, script] = spec.split('|');
  prog = { sport: sportIndex(sport), script, pos: 0, at: now() + 1500 };
  x.sb_select(prog.sport); showSport();
}
function demoStep() {
  if (mode !== 'demo' || !prog || now() < prog.at) return;
  if (prog.pos >= prog.script.length) {
    if (cycle) { showRule((cycleAt + 1) % cycle.length); return; }           // a list of rules: on to the next one
    prog.pos = 0; prog.at = now() + 1500; dropAll(); x.sb_select(prog.sport); return;
  }
  const ch = prog.script[prog.pos++];
  const id = { l: 0, b: 1, r: 2 }[ch.toLowerCase()];
  if (id !== undefined) push(id, ch === ch.toLowerCase() ? 130 : 850);
  prog.at = now() + (ch === '.' ? 330 : ch === ch.toLowerCase() ? 330 : 1150);
}

let rowShot = null;                                   // a row can ask the 3D view for its own camera position
function showRule(i) {
  cycleAt = i;
  rowShot = cycle[i].dataset.rowShot !== undefined ? +cycle[i].dataset.rowShot : null;
  cycle.forEach((r, k) => { if (k === i) r.setAttribute('aria-current', 'true'); else r.removeAttribute('aria-current'); });
  setProgram(cycle[i].dataset.demo);
}

// the player's own game: kept while the page shows demonstrations, and in this browser between visits
// (kept is the one put aside with SAVE in the menu)
let mine = null, kept = null, keptSeen = 0;
const take = (n) => new Uint8Array(x.memory.buffer, scratch, n).slice();
const give = (d) => { new Uint8Array(x.memory.buffer).set(d, scratch); return d.length; };
function store(key, d) { try { localStorage.setItem(key, btoa(String.fromCharCode(...d))); } catch (e) { /* storage is off */ } }
function stored(key) { try { const s = localStorage.getItem(key); return s ? Uint8Array.from(atob(s), (c) => c.charCodeAt(0)) : null; } catch (e) { return null; } }
function keep() {
  let n = x.sb_save(scratch, 256);
  if (n) { mine = take(n); store(KEY, mine); }
  if (x.sb_kept_changes() === keptSeen) return;
  keptSeen = x.sb_kept_changes(); n = x.sb_kept(scratch, 256);
  if (n) { kept = take(n); store(KEPT, kept); }
}
function enterPlay() {
  if (mode === 'play') return;
  mode = 'play'; prog = null; dropAll();
  x.sb_init(); x.sb_tick(now()); keptSeen = 0;
  mine = mine || stored(KEY); kept = kept || stored(KEPT);
  if (mine) x.sb_load(scratch, give(mine));
  if (kept) x.sb_set_kept(scratch, give(kept));
  showSport();
}
function watch() {
  // the demonstration belongs to whichever marked block is at the reading line
  const line = innerHeight * (innerWidth >= 900 ? .5 : .7);
  let best = null, bestD = 1e9;
  for (const e of $$('[data-demo], [data-mode], [data-cycle]')) {
    if (e.matches('[data-cycle] [data-demo]')) continue;               // rows of a list belong to the list
    const r = e.getBoundingClientRect();
    if (!r.height) continue;
    const d = line < r.top ? r.top - line : line > r.bottom ? line - r.bottom : 0;
    if (d < bestD) { bestD = d; best = e; }
  }
  if (best === activeEl) return;
  activeEl = best;
  if (!best) return;
  cycle = null; rowShot = null;
  if (best.dataset.mode === 'play') { enterPlay(); return; }
  if (mode === 'play') keep();
  mode = 'demo';
  if (best.hasAttribute('data-cycle')) { cycle = $$('[data-demo]', best); showRule(0); } else setProgram(best.dataset.demo);
}

function press(id, down) {
  if (mode !== 'play') enterPlay();
  x.sb_button(id, down ? 1 : 0, now()); pressed[id] = down ? 1 : 0;
  for (const b of $$(`[data-btn="${id}"]`)) b.classList.toggle('is-down', down);
}
function wire(el) {
  const id = +el.dataset.btn;
  let held = false;
  const up = () => { if (held) { held = false; press(id, false); } };
  el.addEventListener('pointerdown', (e) => { e.preventDefault(); if (el.setPointerCapture) try { el.setPointerCapture(e.pointerId); } catch (_) { /* svg in old browsers */ } held = true; press(id, true); });
  el.addEventListener('pointerup', up); el.addEventListener('pointercancel', up); el.addEventListener('lostpointercapture', up);
  el.addEventListener('keydown', (e) => { if ((e.key === ' ' || e.key === 'Enter') && !e.repeat) { e.preventDefault(); held = true; press(id, true); } });
  el.addEventListener('keyup', (e) => { if (e.key === ' ' || e.key === 'Enter') { e.preventDefault(); up(); } });
  el.addEventListener('blur', up);
  el.addEventListener('contextmenu', (e) => e.preventDefault());
}
const KEYS = { ArrowLeft: 0, ArrowDown: 1, ArrowRight: 2 };
const keyDown = {};
const inPlay = () => { const a = document.activeElement; return a && a.closest && a.closest('[data-play]'); };
addEventListener('keydown', (e) => { if (!(e.key in KEYS) || !inPlay()) return; e.preventDefault(); if (e.repeat) return; keyDown[e.key] = true; press(KEYS[e.key], true); });
addEventListener('keyup', (e) => { if (keyDown[e.key]) { keyDown[e.key] = false; press(KEYS[e.key], false); } });

// ---------------------------------------------------------------- the sport that is on
let shown = -1;
function showSport() {
  const i = x.sb_sport();
  if (i === shown) return;
  shown = i;
  for (const r of $$('[data-sport]')) { if (+r.dataset.sport === i) r.setAttribute('aria-current', 'true'); else r.removeAttribute('aria-current'); }
  for (const n of $$('[data-now-name]')) n.textContent = cstr(x.sb_sport_name(i));
  for (const n of $$('[data-now-note]')) n.textContent = cstr(x.sb_sport_note(i));
}
function choose(i) { enterPlay(); x.sb_select(i); showSport(); }

let said = '';
function say() {
  const el = $('#score-text'); if (!el || mode !== 'play') return;
  const s = `${cstr(x.sb_sport_name(x.sb_sport()))}. ${x.sb_get(G.PTS_L)} to ${x.sb_get(G.PTS_R)}.`;
  if (s !== said) { said = s; el.textContent = s; }
}

// ---------------------------------------------------------------- start
function webgl2() { try { return !!document.createElement('canvas').getContext('webgl2'); } catch (e) { return false; } }

async function start() {
  let bytes;
  try { bytes = await (await fetch('assets/scoreboard.wasm')).arrayBuffer(); } catch (e) { return; }
  const { instance } = await WebAssembly.instantiate(bytes, {});
  x = instance.exports;
  scratch = x.__heap_base.value;
  if (x.memory.buffer.byteLength < scratch + 4096) x.memory.grow(1);
  x.sb_init(); framePtr = x.sb_frame();
  root.classList.add('live');
  $$('[data-btn]').forEach(wire);
  $$('[data-sport]').forEach((r) => r.addEventListener('click', () => choose(+r.dataset.sport)));
  $$('[data-cycle] [data-demo]').forEach((r) => r.addEventListener('click', () => { const list = $$('[data-demo]', r.closest('[data-cycle]')); if (mode === 'play') keep(); mode = 'demo'; cycle = list; activeEl = r.closest('[data-cycle]'); showRule(list.indexOf(r)); }));
  const snd = $('#sound');
  if (snd) snd.addEventListener('click', () => { soundOn = !soundOn; snd.setAttribute('aria-pressed', String(soundOn)); snd.textContent = soundOn ? 'Sound on' : 'Sound off'; if (soundOn) beep(1); });

  if (!reduced && !new URLSearchParams(location.search).has('flat') && webgl2()) {
    try {
      const m = await import('./stage.js');
      stage = await m.start({ frame: () => lastFrame, version: () => version, pressed, shot: () => rowShot });
      root.classList.add('stage-on');
      for (const b of $$('[data-body]')) b.addEventListener('click', () => { stage.setBody(b.dataset.body); for (const o of $$('[data-body]')) o.setAttribute('aria-pressed', String(o === b)); });
    } catch (e) { stage = null; }
  }

  let lastWatch = 0, lastKeep = 0;
  const film = $('.film');
  const loop = () => {
    const t = now();
    if (reduced) { if (mode !== 'play') enterPlay(); }
    else if (t - lastWatch > 150) {
      lastWatch = t; watch();
      if (stage && film) { const off = film.getBoundingClientRect().bottom < innerHeight * .35; root.classList.toggle('stage-off', off); stage.setRunning(!off); }
    }
    demoStep(); letGo();
    x.sb_tick(t);
    for (let s = x.sb_sound(); s; s = x.sb_sound()) if (mode === 'play') beep(s);
    draw(false); showSport(); say();
    if (mode === 'play' && t - lastKeep > 2000) { lastKeep = t; keep(); }
    requestAnimationFrame(loop);
  };
  new ResizeObserver(() => { if (x) draw(true); }).observe(document.body);
  requestAnimationFrame(loop);
}
// the installer shows once a release has put its firmware beside the page (see .github/workflows/pages.yml)
fetch('firmware/manifest.json', { cache: 'no-cache' }).then((r) => (r.ok ? r.json() : null)).then((m) => {
  if (!m || !m.version) return;
  for (const e of $$('[data-fw-version]')) e.textContent = m.version;
  for (const id of ['installer', 'fw-line']) { const e = document.getElementById(id); if (e) e.hidden = false; }
  const none = document.getElementById('no-release'); if (none) none.hidden = true;
}).catch(() => { /* no release yet */ });

if ('WebAssembly' in window) start();
