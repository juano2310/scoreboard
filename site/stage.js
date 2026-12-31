// The 3D scoreboard behind the page. The meshes are the CAD parts (hardware/case/web_meshes.py),
// the display is lit by the firmware's own picture, and the camera follows the scroll.
// page.js starts this only where WebGL 2 works and motion is welcome; otherwise the page shows drawings.
import * as T from './vendor/three.js';

// the case in millimetres, as in hardware/case/scoreboard_case.py
const W = 264.8, D = 46, H = 147.8, DB = 43, BTN_Y = 23, RB_X = 104;
const PANEL = { w: 256, h: 128, y0: 1.2, y1: 15.2, z0: 9.9 };

// One shot per moment of the page. az turns around the board (0 = front, 180 = back), el looks down on it,
// dist is the camera distance in mm, sx shifts the board to the right on a wide screen.
const SHOTS = [
  { az: -26, el: 10, dist: 800, sx: .20 },                         // 0 opening
  { az: 0, el: 2, dist: 700, sx: .19 },                            // 1 the display, straight on
  { az: 8, el: 54, dist: 800, sx: .18 },                           // 2 the buttons, from above
  { az: -10, el: 6, dist: 800, sx: .24 },                          // 3 play
  { az: 154, el: 8, dist: 800, sx: .20 },                          // 4 the back
  { az: 198, el: 6, dist: 800, sx: .20, flip: 1 },                 // 5 the back plate turned
  { az: 160, el: -40, dist: 780, sx: .20, flip: 1 },               // 6 from underneath
  { az: 304, el: 18, dist: 1120, sx: .19, flip: 1, explode: 1 },   // 7 taken apart
];
const BODY = { bone: [0xe9e6dc, .62], black: [0x18181a, .42] };

const lerp = (a, b, t) => a + (b - a) * t;
const smooth = (t) => t * t * (3 - 2 * t);

export async function start(api) {
  const canvas = document.getElementById('stage');
  const renderer = new T.WebGLRenderer({ canvas, antialias: true, powerPreference: 'high-performance' });
  // The tone curve crushes near-black, so the ground is cleared a little lighter and lands on the page's #0a0a09.
  const GROUND = new T.Color().setRGB(0.001642, 0.001642, 0.001618, T.LinearSRGBColorSpace);
  renderer.setClearColor(GROUND, 1);
  renderer.toneMapping = T.NeutralToneMapping;
  renderer.toneMappingExposure = 1.0;

  const scene = new T.Scene();
  const pmrem = new T.PMREMGenerator(renderer);
  scene.environment = pmrem.fromScene(new T.RoomEnvironment(), 0.03).texture;
  scene.environmentIntensity = 0.42;
  const key = new T.DirectionalLight(0xffffff, 1.15); key.position.set(300, 500, 700); scene.add(key);
  const rim = new T.DirectionalLight(0xfff1e0, 1.25); rim.position.set(-500, 300, -600); scene.add(rim);

  const camera = new T.PerspectiveCamera(26, 1, 50, 6000);

  // case coordinates (x across, y front to back, z up) inside a group that stands them upright and centres them
  const root = new T.Group(); root.rotation.x = -Math.PI / 2; scene.add(root);
  const box = new T.Group(); box.position.set(0, -D / 2, -H / 2); root.add(box);

  const mat = (color, roughness, metalness = 0) => new T.MeshStandardMaterial({ color, roughness, metalness });
  const bodyMat = mat(...BODY.bone), capMat = mat(0xff6a3d, .5), barMat = mat(0x1c1c1b, .38);
  const loader = new T.STLLoader();
  const load = async (name) => {
    const g = await loader.loadAsync(`models/${name}.stl`);
    return T.toCreasedNormals(g, 0.6);
  };
  const [gBody, gCover, gRound, gBar] = await Promise.all(['body', 'cover', 'round_cap', 'bar_cap'].map(load));

  const body = new T.Mesh(gBody, bodyMat); box.add(body);
  // the back plate turns about the middle of the back
  const coverPivot = new T.Group(); coverPivot.position.set(0, 0, H / 2); box.add(coverPivot);
  const cover = new T.Mesh(gCover, bodyMat); cover.position.set(0, 0, -H / 2); coverPivot.add(cover);
  // the socket's dark mouth at the floor of the groove
  const socket = new T.Mesh(new T.BoxGeometry(12.5, 13, 6.8), mat(0x101010, .3, .6)); socket.position.set(0, 36.5 - 6.4, 25 - H / 2); coverPivot.add(socket);

  const caps = [-RB_X, 0, RB_X].map((x, i) => {
    const m = new T.Mesh(i === 1 ? gBar : gRound, i === 1 ? barMat : capMat);
    m.position.set(x, BTN_Y, H); box.add(m); return m;
  });

  const panel = new T.Mesh(new T.BoxGeometry(PANEL.w, PANEL.y1 - PANEL.y0, PANEL.h), mat(0x060606, .35));
  panel.position.set(0, (PANEL.y0 + PANEL.y1) / 2, PANEL.z0 + PANEL.h / 2); box.add(panel);
  const pcb = new T.Mesh(new T.BoxGeometry(243, 13.6, 1), mat(0x0c0c0c, .3, .2));
  pcb.position.set(0, BTN_Y, H - 5.8 - .5); box.add(pcb);
  const tab = new T.Mesh(new T.BoxGeometry(13.6, 7.6, 1), pcb.material); tab.position.set(80, 6.8 + 3.8, 0); pcb.add(tab);   // carries the two headers

  // the display: one round dot per LED, lit from the firmware's 64 x 32 picture
  const data = new Uint8Array(64 * 32 * 4);
  const tex = new T.DataTexture(data, 64, 32, T.RGBAFormat); tex.magFilter = tex.minFilter = T.NearestFilter; tex.needsUpdate = true;
  const ledMat = new T.ShaderMaterial({
    uniforms: { tex: { value: tex }, gain: { value: 1.5 } },
    vertexShader: 'varying vec2 vUv; void main(){ vUv = uv; gl_Position = projectionMatrix * modelViewMatrix * vec4(position, 1.0); }',
    fragmentShader: `
      uniform sampler2D tex; uniform float gain; varying vec2 vUv;
      void main() {
        vec2 g = vec2(vUv.x * 64.0, (1.0 - vUv.y) * 32.0);
        vec2 cell = floor(g), f = fract(g) - 0.5;
        vec3 c = texture2D(tex, (cell + 0.5) / vec2(64.0, 32.0)).rgb;
        float w = max(fwidth(g.x), fwidth(g.y));               // LEDs per screen pixel
        float disc = 1.0 - smoothstep(0.36 - w, 0.36 + w, length(f));
        float far = clamp((w - 0.3) / 0.4, 0.0, 1.0);          // too small for dots: show the average
        float m = mix(disc, 0.4, far);
        vec3 lit = c * c * gain * m;                            // c * c: screen colour to light
        vec3 dark = vec3(0.016) * disc * (1.0 - far);
        gl_FragColor = vec4(lit + dark + vec3(0.003), 1.0);
      }`,
  });
  const led = new T.Mesh(new T.PlaneGeometry(PANEL.w, PANEL.h), ledMat);
  led.rotation.x = Math.PI / 2; led.position.set(0, PANEL.y0 - .15, PANEL.z0 + PANEL.h / 2); box.add(led);

  // The glow comes from the LEDs alone: a second picture is drawn with everything else black,
  // blurred, and added to the first.
  const solids = [body, cover, socket, panel, pcb, ...caps];
  const black = new T.MeshBasicMaterial({ color: 0x000000 });
  const glow = new T.EffectComposer(renderer); glow.renderToScreen = false;
  glow.addPass(new T.RenderPass(scene, camera, null, new T.Color(0x000000), 1));
  const bloom = new T.UnrealBloomPass(new T.Vector2(256, 256), .5, 0, 0);
  bloom.compositeMaterial.uniforms.bloomFactors.value = [1, .9, .45, .12, 0];   // a tight halo, no haze across the screen
  glow.addPass(bloom);
  const composer = new T.EffectComposer(renderer);
  composer.addPass(new T.RenderPass(scene, camera, null, GROUND, 1));
  composer.addPass(new T.ShaderPass(new T.ShaderMaterial({
    uniforms: { tDiffuse: { value: null }, tGlow: { value: glow.renderTarget2.texture }, k: { value: +(new URLSearchParams(location.search).get('glow') ?? 1) } },
    vertexShader: 'varying vec2 vUv; void main(){ vUv = uv; gl_Position = projectionMatrix * modelViewMatrix * vec4(position, 1.0); }',
    fragmentShader: 'uniform sampler2D tDiffuse, tGlow; uniform float k; varying vec2 vUv; void main(){ gl_FragColor = texture2D(tDiffuse, vUv) + k * texture2D(tGlow, vUv); }',
  }), 'tDiffuse'));
  composer.addPass(new T.OutputPass());
  function render() {
    const keep = solids.map((m) => m.material);
    for (const m of solids) m.material = black;
    glow.render();
    solids.forEach((m, i) => { m.material = keep[i]; });
    composer.render();
  }

  // ---------------------------------------------------------------- size
  let vw = 0, vh = 0, wide = false;
  function resize() {
    const r = canvas.parentElement.getBoundingClientRect();
    const w = Math.round(r.width), h = Math.round(r.height);
    if (w === vw && h === vh) return;
    vw = w; vh = h; wide = innerWidth >= 900;
    const dpr = Math.min(devicePixelRatio || 1, wide ? 1.75 : 2);
    renderer.setPixelRatio(dpr); renderer.setSize(w, h, false);
    composer.setPixelRatio(dpr); composer.setSize(w, h); glow.setPixelRatio(dpr); glow.setSize(w, h);
    camera.aspect = w / h; camera.updateProjectionMatrix();
  }

  // ---------------------------------------------------------------- which shot the scroll is at
  let marks = [];
  const measure = () => { marks = [...document.querySelectorAll('[data-shot]')].map((e) => { const r = e.getBoundingClientRect(); return { y: r.top + scrollY + Math.min(r.height, innerHeight) / 2, s: SHOTS[+e.dataset.shot] }; }).sort((a, b) => a.y - b.y); };
  const KEYS = ['az', 'el', 'dist', 'sx', 'flip', 'explode'];
  function wanted() {
    const row = api.shot();                             // the row being shown has its own view of the board
    if (row != null) { const o = {}; for (const k of KEYS) o[k] = SHOTS[row][k] || 0; return o; }
    const y = scrollY + innerHeight * (wide ? .5 : .62);
    let a = marks[0], b = marks[0];
    for (let i = 0; i < marks.length; i++) { if (marks[i].y <= y) { a = marks[i]; b = marks[Math.min(i + 1, marks.length - 1)]; } }
    if (y < marks[0].y) a = b = marks[0];
    const span = b.y - a.y;
    // hold each shot around its own mark and move in the middle of the gap
    const t = span > 0 ? smooth(Math.min(1, Math.max(0, ((y - a.y) / span - .2) / .6))) : 0;
    const o = {};
    for (const k of KEYS) o[k] = lerp(a.s[k] || 0, b.s[k] || 0, t);
    return o;
  }
  const cur = { ...SHOTS[0], flip: 0, explode: 0 };

  // ---------------------------------------------------------------- one picture
  const press = [0, 0, 0];
  let last = performance.now(), seen = -1, running = true, idle = 0;
  function frame(now) {
    requestAnimationFrame(frame);
    if (!running) return;
    resize();
    const dt = Math.min(.1, (now - last) / 1000); last = now;
    const want = wanted(), k = 1 - Math.exp(-dt * 4);
    for (const key of KEYS) cur[key] = lerp(cur[key], want[key], k);

    const v = api.version();
    if (v !== seen) { seen = v; const f = api.frame(); for (let i = 0, j = 0; i < 2048; i++, j += 3) { data[i * 4] = f[j]; data[i * 4 + 1] = f[j + 1]; data[i * 4 + 2] = f[j + 2]; data[i * 4 + 3] = 255; } tex.needsUpdate = true; }

    const e = smooth(Math.min(1, Math.max(0, cur.explode))), fl = Math.min(1, Math.max(0, cur.flip));
    for (let i = 0; i < 3; i++) { press[i] = lerp(press[i], api.pressed[i] ? 1 : 0, 1 - Math.exp(-dt * 30)); caps[i].position.z = H - press[i] * 1.1 + e * 34; }
    led.position.y = PANEL.y0 - .15 - e * 120;                       // the picture itself comes forward
    panel.position.y = (PANEL.y0 + PANEL.y1) / 2 + e * 62;
    pcb.position.y = BTN_Y + e * 62; pcb.position.z = H - 6.3 + e * 30;
    coverPivot.position.y = e * 150 + Math.sin(fl * Math.PI) * 26;   // the plate lifts off a little while it turns
    coverPivot.rotation.y = smooth(fl) * Math.PI;

    idle += dt;
    const sway = scrollY < innerHeight * .5 ? Math.sin(idle * .45) * 5 : 0;
    const az = (cur.az + sway) * Math.PI / 180, el = cur.el * Math.PI / 180;
    // far enough back that the whole board fits a narrow screen
    const half = (150 + e * 120) / (wide ? 1.5 : 1);
    const fit = half / (Math.tan(camera.fov * Math.PI / 360) * camera.aspect) * 1.12;
    const dist = Math.max(cur.dist, fit);
    const cy = e * -40;
    camera.position.set(Math.sin(az) * Math.cos(el) * dist, Math.sin(el) * dist, Math.cos(az) * Math.cos(el) * dist + cy);
    camera.lookAt(0, 0, cy);
    if (wide) camera.setViewOffset(vw, vh, -cur.sx * vw, 0, vw, vh); else camera.clearViewOffset();
    render();
  }

  addEventListener('resize', () => { resize(); measure(); });
  new ResizeObserver(measure).observe(document.body);
  resize(); measure();
  render();
  requestAnimationFrame(frame);

  return {
    setBody(name) { const b = BODY[name] || BODY.bone; bodyMat.color.setHex(b[0]); bodyMat.roughness = b[1]; },
    setRunning(on) { running = on; last = performance.now(); },
  };
}
