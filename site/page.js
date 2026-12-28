// Scoreboard page. The display here is not a mock-up: assets/scoreboard.wasm is the firmware's own
// rules core (firmware/scoreboard/src/core), built for the browser. This file only gives it buttons,
// a clock and somewhere to draw.

const W = 64, H = 32;
const $ = (s, r = document) => r.querySelector(s);
const $$ = (s, r = document) => [...r.querySelectorAll(s)];
const reduced = matchMedia('(prefers-reduced-motion: reduce)').matches;
const G = { PTS_L: 0, PTS_R: 1, OVER: 8, CLOCK: 12, MENU: 22 };
const KEY = 'scoreboard.game.v3';

let x = null, mem = null, framePtr = 0;
const t0 = performance.now();
const now = () => Math.floor(performance.now() - t0) + 1000;
const cstr = (p) => { const m = new Uint8Array(x.memory.buffer); let s = ''; while (m[p]) s += String.fromCharCode(m[p++]); return s; };

// ---------------------------------------------------------------- the LED picture
const leds = $$('canvas.led').map((c) => ({ c, off: null, w: 0 }));
let lastFrame = new Uint8Array(W * H * 3), haveFrame = false;

function fit(l) {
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

function draw(force) {
  const f = new Uint8Array(x.memory.buffer, framePtr, W * H * 3);
  let changed = force || !haveFrame;
  if (!changed) for (let i = 0; i < f.length; i++) if (f[i] !== lastFrame[i]) { changed = true; break; }
  for (const l of leds) if (fit(l) || changed) paint(l, f);
  if (changed) { lastFrame.set(f); haveFrame = true; }
  return changed;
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

// ---------------------------------------------------------------- the demo that plays until someone presses
// Each entry: a sport and the presses to show, l r b = left, right, bar; a dot waits.
const DEMO = [
  ['Table tennis', 'l.r.l.l.r.l.r.r.l.l.l......'],
  ['Soccer', 'b...l......r....l..........'],
  ['Tennis', 'l.l.r.l.r.r.l.r.r..........'],
  ['Basketball', 'b.l...rr...l...ll...r......'],
  ['Chess clock', 'r....l.....r....l..........'],
  ['Baseball', 'l.b.r.b.l.b.b.r.b.l........'],
];
let demo = !reduced, demoAt = 0, demoIdx = -1, demoPos = 0;
const sportIndex = (name) => { for (let i = 0; i < x.sb_sport_count(); i++) if (cstr(x.sb_sport_name(i)) === name) return i; return 0; };
function tapNow(id) { const t = now(); x.sb_button(id, 1, t); x.sb_tick(t + 60); x.sb_button(id, 0, t + 60); }
function demoStep() {
  if (!demo || now() < demoAt) return;
  if (demoIdx < 0 || demoPos >= DEMO[demoIdx][1].length) {
    demoIdx = (demoIdx + 1) % DEMO.length; demoPos = 0;
    x.sb_select(sportIndex(DEMO[demoIdx][0])); showSport(); demoAt = now() + 1700; return;
  }
  const ch = DEMO[demoIdx][1][demoPos++];
  if (ch !== '.') tapNow({ l: 0, b: 1, r: 2 }[ch]);
  demoAt = now() + 330;
}
function takeOver() {
  if (!demo) return;
  demo = false;
  x.sb_init(); x.sb_tick(now());
  try { const s = localStorage.getItem(KEY); if (s) { const b = Uint8Array.from(atob(s), (c) => c.charCodeAt(0)); load(b); } } catch (e) { /* no saved game */ }
  showSport();
}

// ---------------------------------------------------------------- saving the game in this browser
let scratch = 0, savedChanges = 0;
function load(bytes) { new Uint8Array(x.memory.buffer).set(bytes, scratch); return x.sb_load(scratch, bytes.length); }
function save() {
  const c = x.sb_changes();
  if (demo || c === savedChanges) return;
  savedChanges = c;
  const n = x.sb_save(scratch, 256);
  if (!n) return;
  try { localStorage.setItem(KEY, btoa(String.fromCharCode(...new Uint8Array(x.memory.buffer, scratch, n)))); } catch (e) { /* storage is off: nothing to do */ }
}

// ---------------------------------------------------------------- buttons
function press(id, down) {
  takeOver();
  x.sb_button(id, down ? 1 : 0, now());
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
function inPlay() { const a = document.activeElement; return a && a.closest && a.closest('[data-play]'); }
addEventListener('keydown', (e) => { if (!(e.key in KEYS) || !inPlay() || e.repeat) { if (e.key in KEYS && inPlay()) e.preventDefault(); return; } e.preventDefault(); keyDown[e.key] = true; press(KEYS[e.key], true); });
addEventListener('keyup', (e) => { if (keyDown[e.key]) { keyDown[e.key] = false; press(KEYS[e.key], false); } });

// ---------------------------------------------------------------- the sport list
let shown = -1;
function showSport() {
  const i = x.sb_sport();
  if (i === shown) return;
  shown = i;
  for (const r of $$('[data-sport]')) { if (+r.dataset.sport === i) r.setAttribute('aria-current', 'true'); else r.removeAttribute('aria-current'); }
  for (const n of $$('[data-now-name]')) n.textContent = cstr(x.sb_sport_name(i));
  for (const n of $$('[data-now-note]')) n.textContent = cstr(x.sb_sport_note(i));
}
function choose(i) {
  takeOver();
  x.sb_select(i); showSport();
  const board = $('#board');
  if (board && board.getBoundingClientRect().bottom < 60) board.scrollIntoView({ behavior: reduced ? 'auto' : 'smooth', block: 'start' });
}

// what a screen reader hears: the sport and the score, when the score changes
let said = '';
function say() {
  const el = $('#score-text'); if (!el || demo) return;
  const s = `${cstr(x.sb_sport_name(x.sb_sport()))}. ${x.sb_get(G.PTS_L)} to ${x.sb_get(G.PTS_R)}.`;
  if (s !== said) { said = s; el.textContent = s; }
}

// ---------------------------------------------------------------- start
async function start() {
  let bytes;
  try { bytes = await (await fetch('assets/scoreboard.wasm')).arrayBuffer(); } catch (e) { return; }
  const { instance } = await WebAssembly.instantiate(bytes, {});
  x = instance.exports;
  scratch = x.__heap_base.value;
  if (x.memory.buffer.byteLength < scratch + 4096) x.memory.grow(1);
  x.sb_init(); framePtr = x.sb_frame();
  document.documentElement.classList.add('live');
  $$('[data-btn]').forEach(wire);
  $$('[data-sport]').forEach((r) => r.addEventListener('click', () => choose(+r.dataset.sport)));
  const snd = $('#sound');
  if (snd) snd.addEventListener('click', () => { soundOn = !soundOn; snd.setAttribute('aria-pressed', String(soundOn)); snd.textContent = soundOn ? 'Sound on' : 'Sound off'; if (soundOn) beep(1); });
  if (reduced) takeOver(); else { x.sb_select(sportIndex(DEMO[0][0])); demoAt = now() + 1700; demoIdx = 0; }
  showSport();
  let lastSave = 0;
  const loop = () => {
    const t = now();
    demoStep();
    x.sb_tick(t);
    for (let s = x.sb_sound(); s; s = x.sb_sound()) if (!demo) beep(s);
    draw(false); showSport(); say();
    if (t - lastSave > 1500) { lastSave = t; save(); }
    requestAnimationFrame(loop);
  };
  new ResizeObserver(() => { if (x) draw(true); }).observe(document.body);
  requestAnimationFrame(loop);
}
if ('WebAssembly' in window) start();
