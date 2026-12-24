// FM-1 em 3D (three.js r128), reaproveitado do simulador dos nossos firmwares (nomanskyFM/projeto/site/sim/fm1-3d.js).
// Layout medido da foto do FM-1 visto de cima: 1 unidade = 100 px da foto, origem no centro do corpo.
// Aqui ele só mostra e avisa: quem decide o que acontece é o app.js. Sem WebGL, criarModelo devolve null e a página usa o painel 2D.
(function (G) {
'use strict';
const BLAB = ['OP1', 'OP2', 'OP3', 'OP4', 'OP5', 'OP6', 'PIT', 'GLO', 'MONO', 'POLY', ''];
G.criarModelo = function (host, tela, av) {
const THREE = G.THREE; if (!THREE) return null;
let renderer; try { renderer = new THREE.WebGLRenderer({ antialias: true, alpha: true, powerPreference: 'high-performance' }); } catch (e) { return null; }
if (!renderer.getContext()) return null;
// ---------------------------------------------------------------- measured layout (photo px)
const KPOS = { master: [147, 327], select: [237, 327], presets: [147, 415], algorithm: [237, 415], k1: [553, 327], k2: [647, 327], k3: [742, 327], k4: [838, 327] };
const KCOL = { k1: '#5a8ad0', k2: '#7ab04e', k3: '#f0c860', k4: '#e08a3a', master: '#e0a838' };
const KLAB = { master: 'MASTER', select: 'SELECT', presets: 'PRESETS', algorithm: 'ALGORITHM', k1: 'KNOB1', k2: 'KNOB2', k3: 'KNOB3', k4: 'KNOB4' };
const BPOS = { fx: [565, 420], sel: [618, 420], env: [670, 420], lfo: [723, 420], edit: [775, 420], glo: [829, 420], home: [565, 472], save: [618, 472], arp: [670, 472], seq: [723, 472], play: [775, 472], rec: [829, 472], 'oct-': [160, 483], 'oct+': [226, 483] };
const BTXT = { fx: 'FX', sel: 'SEL', env: 'ENV', lfo: 'LFO', edit: 'EDIT', glo: 'GLO', home: 'HOME', save: 'SAVE', arp: 'ARP', seq: 'SEQ', play: 'PLAY\nSTOP', rec: 'REC', 'oct-': 'OCT −', 'oct+': 'OCT +' };
const UPX = [167, 213, 262, 357, 405, 500, 548, 595, 690, 737, 835], UPY = 587, LOWY = 668, lowX = i => 145 + 47.53 * i;
const LCDC = [395, 392];                                        // LCD centre (photo px); the model's LCD is 15 % larger than the real one so the 240×240 art stays legible
const W = 8.4, H = 5.0, TOP = .3, BT = .05;
const P = (x, y) => [(x - 500) / 100, (500 - y) / 100];
const C = hex => new THREE.Color(hex).convertSRGBToLinear();   // r128 does not colour-manage hex strings: convert so dark stays dark
const colCache = {}, colOf = hex => colCache[hex] || (colCache[hex] = C(hex));
const clamp = (v, a, b) => Math.max(a, Math.min(b, v)), lerp = (a, b, t) => a + (b - a) * t;

// ---------------------------------------------------------------- palco: canvas, tela (DOM) presa no vidro, alvos para o teclado
const cv = renderer.domElement; cv.setAttribute('aria-hidden', 'true'); host.append(cv);
const scr = document.createElement('div'); scr.className = 'vidro'; scr.append(tela); host.append(scr);
const camada = document.createElement('div'); camada.className = 'alvos'; host.append(camada);

// ---------------------------------------------------------------- scene, light, environment
renderer.setPixelRatio(Math.min(devicePixelRatio || 1, 2)); renderer.outputEncoding = THREE.sRGBEncoding; renderer.toneMapping = THREE.ACESFilmicToneMapping; renderer.toneMappingExposure = 1.3; renderer.setClearColor(0x000000, 0);
const scene = new THREE.Scene(), camera = new THREE.PerspectiveCamera(24, 2, .5, 120);
scene.add(new THREE.HemisphereLight(0xc8d0ff, 0x1c1620, .5));
const key = new THREE.DirectionalLight(0xfff2e0, 1.15); key.position.set(-5, 7, 9); scene.add(key);
const rim = new THREE.DirectionalLight(0x7f94ff, .5); rim.position.set(7, -3, 4); scene.add(rim);
(function env() {
  const c = document.createElement('canvas'); c.width = 512; c.height = 256; const x = c.getContext('2d');
  const g = x.createLinearGradient(0, 0, 0, 256); g.addColorStop(0, '#6b6f96'); g.addColorStop(.42, '#1b1a25'); g.addColorStop(1, '#050408'); x.fillStyle = g; x.fillRect(0, 0, 512, 256);
  x.fillStyle = '#ffffff'; x.globalAlpha = .85; x.fillRect(60, 46, 190, 22); x.fillRect(300, 74, 150, 14); x.globalAlpha = .55; x.fillRect(120, 100, 260, 6); x.globalAlpha = .35; x.fillRect(200, 18, 110, 10); x.fillStyle = '#7f94ff'; x.globalAlpha = .4; x.fillRect(430, 40, 60, 90);
  const t = new THREE.CanvasTexture(c); t.mapping = THREE.EquirectangularReflectionMapping; t.encoding = THREE.sRGBEncoding;
  const pm = new THREE.PMREMGenerator(renderer); scene.environment = pm.fromEquirectangular(t).texture; pm.dispose();
})();

// ---------------------------------------------------------------- helpers
function rr(w, h, r) { const s = new THREE.Shape(), x = -w / 2, y = -h / 2; r = Math.min(r, w / 2, h / 2); s.moveTo(x + r, y); s.lineTo(x + w - r, y); s.absarc(x + w - r, y + r, r, -Math.PI / 2, 0, false); s.lineTo(x + w, y + h - r); s.absarc(x + w - r, y + h - r, r, 0, Math.PI / 2, false); s.lineTo(x + r, y + h); s.absarc(x + r, y + h - r, r, Math.PI / 2, Math.PI, false); s.lineTo(x, y + r); s.absarc(x + r, y + r, r, Math.PI, Math.PI * 1.5, false); return s; }
const ext = (shape, depth, b) => new THREE.ExtrudeGeometry(shape, { depth, bevelEnabled: true, bevelThickness: b, bevelSize: b, bevelOffset: -b, bevelSegments: 3, curveSegments: 20 });
const mkTex = c => { const t = new THREE.CanvasTexture(c); t.encoding = THREE.sRGBEncoding; t.anisotropy = renderer.capabilities.getMaxAnisotropy(); return t; };
const cvs = (w, h) => { const c = document.createElement('canvas'); c.width = w; c.height = h; return c; };
const dev = new THREE.Group(); dev.rotation.order = 'YXZ'; const root = new THREE.Group(); root.add(dev); scene.add(root);
const pick = [], needFont = [];

// light that leaks out of the gap around a key: the side walls glow at the base and fade out towards the (dark) top
function glowMat(color, rough, H) {
  const m = new THREE.MeshPhysicalMaterial({ color: C(color), roughness: rough * .8, metalness: 0, clearcoat: .45, clearcoatRoughness: .42, envMapIntensity: .75 });
  const u = { uLevel: { value: 0 }, uColor: { value: C('#ffc46a') }, uH: { value: H } }; m.userData.u = u;
  m.onBeforeCompile = sh => {
    Object.assign(sh.uniforms, u);
    sh.vertexShader = sh.vertexShader.replace('#include <common>', '#include <common>\nvarying float vZ;').replace('#include <begin_vertex>', '#include <begin_vertex>\nvZ = position.z;');
    sh.fragmentShader = sh.fragmentShader.replace('#include <common>', '#include <common>\nvarying float vZ; uniform float uLevel; uniform vec3 uColor; uniform float uH;')
      .replace('#include <emissivemap_fragment>', '#include <emissivemap_fragment>\n float gk = clamp(vZ / uH, 0., 1.); totalEmissiveRadiance += uColor * uLevel * pow(1. - gk, 2.1) * 2.2;');
  };
  return m;
}
const haloTex = (() => { const c = cvs(128, 256), x = c.getContext('2d'); x.filter = 'blur(16px)'; x.fillStyle = '#fff'; const w = 56, h = 168, r = 28, X = 36, Y = 44; x.beginPath(); x.moveTo(X + r, Y); x.arcTo(X + w, Y, X + w, Y + h, r); x.arcTo(X + w, Y + h, X, Y + h, r); x.arcTo(X, Y + h, X, Y, r); x.arcTo(X, Y, X + w, Y, r); x.fill(); const t = new THREE.CanvasTexture(c); return t; })();

// ---------------------------------------------------------------- body
const bodyMat = new THREE.MeshPhysicalMaterial({ color: C('#060608'), roughness: .2, metalness: .05, clearcoat: 1, clearcoatRoughness: .08, envMapIntensity: 1.25 });   // smoked black, glossy
const body = new THREE.Mesh(ext(rr(W, H, .42), .5, BT), bodyMat); body.position.z = -.25; dev.add(body);

// printed top plate (one texture: panels, labels, markers)
const TW = 2490, TH = 1470, K = 3, plateCv = cvs(TW, TH), plateTex = mkTex(plateCv);
function drawPlate() {
  const x = plateCv.getContext('2d'), T = (px, py) => [(px - 500) * K + TW / 2, (py - 500) * K + TH / 2];
  const g = x.createLinearGradient(0, 0, TW, TH); g.addColorStop(0, '#222226'); g.addColorStop(.5, '#19191c'); g.addColorStop(1, '#131316'); x.fillStyle = g; x.fillRect(0, 0, TW, TH);
  for (let i = 0; i < 26000; i++) { x.fillStyle = `rgba(255,255,255,${Math.random() * .05})`; x.fillRect(Math.random() * TW, Math.random() * TH, 2, 2); }
  const panel = (x0, y0, x1, y1, r) => { const [a, b] = T(x0, y0), [c, d] = T(x1, y1); x.save(); x.beginPath(); x.roundRect ? x.roundRect(a, b, c - a, d - b, r * K) : x.rect(a, b, c - a, d - b); x.fillStyle = '#060607'; x.fill(); x.lineWidth = 5; x.strokeStyle = 'rgba(255,255,255,.09)'; x.stroke(); x.clip(); const sg = x.createLinearGradient(0, b, 0, b + 60); sg.addColorStop(0, 'rgba(0,0,0,.8)'); sg.addColorStop(1, 'rgba(0,0,0,0)'); x.fillStyle = sg; x.fillRect(a, b, c - a, 60); x.restore(); };
  panel(528, 388, 865, 505, 20); panel(125, 463, 260, 502, 14); panel(108, 535, 892, 718, 30);
  x.fillStyle = '#b9b9c4'; x.textAlign = 'center'; x.textBaseline = 'middle'; x.font = `500 ${15 * K}px "Helvetica Neue", Helvetica, Arial, sans-serif`;
  Object.entries(KPOS).forEach(([id, [px, py]]) => { const [a, b] = T(px + (id === 'presets' ? 3 : id === 'algorithm' ? -1 : 0), id === 'master' || id === 'select' || id.startsWith('k') ? 289 : 377); x.font = `500 ${(id === 'algorithm' ? 12.5 : 15) * K}px "Helvetica Neue", Helvetica, Arial, sans-serif`; x.fillText(KLAB[id], a, b); });
  x.fillStyle = '#6a6a72'; [[695, 442], [310, 627], [452, 627], [640, 627], [785, 627]].forEach(([px, py]) => { const [a, b] = T(px, py); x.beginPath(); x.arc(a, b, 2.2 * K, 0, 7); x.fill(); });
  plateTex.needsUpdate = true;
}
drawPlate(); needFont.push(drawPlate);
{ const sh = rr(W - 2 * BT, H - 2 * BT, .37), geo = new THREE.ShapeGeometry(sh, 24), uv = geo.attributes.uv, pos = geo.attributes.position;
  for (let i = 0; i < uv.count; i++) uv.setXY(i, pos.getX(i) / (W - 2 * BT) + .5, pos.getY(i) / (H - 2 * BT) + .5);
  const plate = new THREE.Mesh(geo, new THREE.MeshPhysicalMaterial({ map: plateTex, roughness: .34, metalness: .1, clearcoat: .7, clearcoatRoughness: .22, envMapIntensity: .9 })); plate.position.z = TOP + .002; dev.add(plate); }

{ const pts = rr(W - 2 * BT, H - 2 * BT, .37).getPoints(64).map(p => new THREE.Vector3(p.x, p.y, TOP + .006)); dev.add(new THREE.LineLoop(new THREE.BufferGeometry().setFromPoints(pts), new THREE.LineBasicMaterial({ color: C('#7a7a8a'), transparent: true, opacity: .5 }))); }
// front edge: logo, headphone, jack, USB-C, switch, LED (from the side photo)
{ const c = cvs(2532, 180), x = c.getContext('2d'); x.fillStyle = '#0c0c0f'; x.fillRect(0, 0, 2532, 180); const X = px => (px - 78) * 3;
  x.fillStyle = '#f2f2f2'; x.textBaseline = 'middle'; x.font = '700 92px "Avenir Next", "Trebuchet MS", system-ui, sans-serif'; x.fillText('M-VAVE', X(160), 92);
  x.fillStyle = '#1b1b20'; x.beginPath(); x.roundRect ? x.roundRect(X(497), 40, 293 * 3, 100, 18) : x.rect(X(497), 40, 879, 100); x.fill(); x.strokeStyle = '#34343a'; x.lineWidth = 3; x.stroke();
  x.fillStyle = '#050506'; x.beginPath(); x.arc(X(532), 92, 30, 0, 7); x.fill(); x.strokeStyle = '#3b3b42'; x.lineWidth = 6; x.stroke(); x.beginPath(); x.arc(X(596), 92, 14, 0, 7); x.fill();
  x.strokeStyle = '#8a8a92'; x.lineWidth = 5; x.beginPath(); x.roundRect ? x.roundRect(X(646), 78, 60, 28, 14) : x.rect(X(646), 78, 60, 28); x.stroke(); x.fillStyle = '#111'; x.fill();
  x.fillStyle = '#26262b'; x.beginPath(); x.roundRect ? x.roundRect(X(718), 70, 56, 44, 22) : x.rect(X(718), 70, 56, 44); x.fill(); x.fillStyle = '#aaa'; x.beginPath(); x.arc(X(736), 92, 11, 0, 7); x.fill();
  x.fillStyle = '#1d1d22'; x.beginPath(); x.arc(X(772), 92, 5, 0, 7); x.fill();
  const t = mkTex(c), m = new THREE.Mesh(new THREE.PlaneGeometry(8.44, .6), new THREE.MeshStandardMaterial({ map: t, roughness: .4, metalness: .1 })); m.visible = false; m.rotation.x = Math.PI / 2; m.position.set(0, -H / 2 - .001, 0); dev.add(m);
  needFont.push(() => { x.fillStyle = '#0c0c0f'; x.fillRect(X(150), 30, 380, 120); x.fillStyle = '#f2f2f2'; x.font = '700 92px "Avenir Next", "Trebuchet MS", system-ui, sans-serif'; x.fillText('M-VAVE', X(160), 92); t.needsUpdate = true; }); }

// ---------------------------------------------------------------- LCD bezel + glass
const [lx, ly] = P(LCDC[0], LCDC[1]), GL = 1.9;
{ const bez = new THREE.Mesh(ext(rr(2.3, 2.3, .22), .05, .03), new THREE.MeshPhysicalMaterial({ color: C('#030304'), roughness: .12, metalness: .3, clearcoat: 1, clearcoatRoughness: .05, envMapIntensity: 1.3 })); bez.position.set(lx, ly, TOP - .01); dev.add(bez);
  const glass = new THREE.Mesh(new THREE.PlaneGeometry(GL + .02, GL + .02), new THREE.MeshPhysicalMaterial({ color: C('#040405'), roughness: .06, metalness: 0, clearcoat: 1, clearcoatRoughness: .04 })); glass.position.set(lx, ly, TOP + .066); dev.add(glass); }
{ const pts = rr(GL + .08, GL + .08, .1).getPoints(40).map(p => new THREE.Vector3(p.x + lx, p.y + ly, TOP + .069)); dev.add(new THREE.LineLoop(new THREE.BufferGeometry().setFromPoints(pts), new THREE.LineBasicMaterial({ color: C('#4a4a58'), transparent: true, opacity: .8 }))); }
const screenCorners = [[lx - GL / 2, ly + GL / 2], [lx + GL / 2, ly + GL / 2], [lx + GL / 2, ly - GL / 2], [lx - GL / 2, ly - GL / 2]].map(([x, y]) => new THREE.Vector3(x, y, TOP + .068));

// ---------------------------------------------------------------- knobs
const grip = (() => { const c = cvs(64, 8), x = c.getContext('2d'); x.fillStyle = '#9a9aa2'; x.fillRect(0, 0, 64, 8); x.fillStyle = '#2a2a2e'; x.fillRect(0, 0, 32, 8); const t = new THREE.CanvasTexture(c); t.wrapS = THREE.RepeatWrapping; t.repeat.set(24, 1); return t; })();
const knobs = {};
Object.entries(KPOS).forEach(([id, [px, py]]) => {
  const g = new THREE.Group(); const [x, y] = P(px, py); g.position.set(x, y, TOP);
  const skirt = new THREE.Mesh(new THREE.CylinderGeometry(.215, .23, .05, 40), new THREE.MeshStandardMaterial({ color: C('#060607'), roughness: .6 })); skirt.rotation.x = Math.PI / 2; skirt.position.z = .025; g.add(skirt);
  const body = new THREE.Mesh(new THREE.CylinderGeometry(.185, .195, .3, 48), new THREE.MeshPhysicalMaterial({ color: C('#0a0a0c'), roughness: .38, metalness: .25, bumpMap: grip, bumpScale: 2.2, clearcoat: .3, clearcoatRoughness: .4, envMapIntensity: .9 })); body.rotation.x = Math.PI / 2; body.position.z = .17; g.add(body);
  const top = new THREE.Mesh(new THREE.CircleGeometry(.175, 48), new THREE.MeshPhysicalMaterial({ color: C('#101013'), roughness: .25, metalness: .3, clearcoat: .8, clearcoatRoughness: .15, envMapIntensity: 1.1 })); top.position.z = .321; g.add(top);
  const pg = new THREE.Group(); pg.position.z = .327; const ind = new THREE.Mesh(new THREE.BoxGeometry(.034, .15, .012), new THREE.MeshBasicMaterial({ color: C(KCOL[id] || '#e8e8ee') })); ind.position.y = .085; pg.add(ind); g.add(pg);
  dev.add(g); body.userData.pick = { kind: 'knob', id }; pick.push(body, top);  top.userData.pick = body.userData.pick;
  knobs[id] = { g, pg, x, y };
});

// ---------------------------------------------------------------- buttons and keys (dark, matte; light leaks out of the gap around them)
const lit = [];                                                  // {kind, id/i, mat, halo, grp, lv, hv, z}
const ledCol = C('#ffc46a'), recCol = C('#ff4a38');
function litThing(shape, depth, color, rough, gapW, gapH, px, py, o) {
  const [x, y] = P(px, py), geo = ext(shape, depth, .025), mat = glowMat(color, rough, depth + .05);
  const grp = new THREE.Group(); grp.position.set(x, y, TOP); dev.add(grp);
  const gap = new THREE.Mesh(new THREE.ShapeGeometry(rr(gapW, gapH, Math.min(gapW, gapH) / 2 * (o.pill ? 1 : .35)), 16), new THREE.MeshBasicMaterial({ color: C('#000') })); gap.position.z = .004; grp.add(gap);
  const halo = new THREE.Mesh(new THREE.PlaneGeometry(gapW + .5, gapH + .5), new THREE.MeshBasicMaterial({ map: haloTex, color: C('#000'), transparent: true, blending: THREE.AdditiveBlending, depthWrite: false })); halo.position.z = .006; halo.scale.set((gapW + .5) / (gapW + .5), 1, 1); grp.add(halo);
  const keyG = new THREE.Group(); keyG.position.z = -.02; grp.add(keyG); const m = new THREE.Mesh(geo, mat); keyG.add(m);
  const rec = Object.assign({ mat, halo, keyG, lv: 0, hv: 0, mesh: m, top: depth + .05 - .02, x, y }, o); m.userData.pick = { kind: o.kind, id: o.id, i: o.i }; pick.push(m); lit.push(rec); return rec;
}
function labelPlane(w, h, draw, z, parent) { const c = cvs(256, Math.round(256 * h / w)), x = c.getContext('2d'); draw(x, c.width, c.height); const t = mkTex(c), m = new THREE.Mesh(new THREE.PlaneGeometry(w, h), new THREE.MeshBasicMaterial({ map: t, transparent: true, depthWrite: false })); m.position.z = z; parent.add(m); needFont.push(() => { x.clearRect(0, 0, c.width, c.height); draw(x, c.width, c.height); t.needsUpdate = true; }); return m; }
Object.entries(BPOS).forEach(([id, [px, py]]) => {
  const oct = id.startsWith('oct'), w = oct ? .5 : .44, h = oct ? .3 : .36;
  const r = litThing(rr(w, h, .07), .09, '#0c0c0f', .5, w + .09, h + .09, px, py, { kind: 'btn', id, small: true, col: id === 'rec' ? recCol : ledCol, pressedZ: .035 });
  labelPlane(w * .9, h * .8, (x, W2, H2) => { x.fillStyle = '#e4e4ea'; x.textAlign = 'center'; x.textBaseline = 'middle'; const L = BTXT[id].split('\n'); x.font = `600 ${L.length > 1 ? 54 : 70}px "Helvetica Neue", Helvetica, Arial, sans-serif`; L.forEach((s, i) => x.fillText(s, W2 / 2, H2 / 2 + (i - (L.length - 1) / 2) * 58)); if (L.length > 1) x.fillRect(W2 * .3, H2 / 2 - 2, W2 * .4, 3); }, .09 + .05 - .02 + .001, r.keyG);
});
const NOTAS = ['F3', 'G3', 'A3', 'B3', 'C4', 'D4', 'E4', 'F4', 'G4', 'A4', 'B4', 'C5', 'D5', 'E5', 'F5', 'G5'];
for (let i = 0; i < 16; i++) { const r = litThing(rr(.43, .76, .215), .2, '#0e0e11', .6, .5, .83, lowX(i), LOWY, { kind: 'wk', i, col: ledCol, pressedZ: .045, pill: true });
  labelPlane(.3, .3, (x, W2, H2) => { x.textAlign = 'center'; x.textBaseline = 'middle'; x.fillStyle = '#c4c4cc'; x.font = '600 118px "Helvetica Neue", Helvetica, Arial, sans-serif'; x.fillText(String(i + 1), W2 / 2, H2 * .36); x.fillStyle = '#85858f'; x.font = '500 74px "Helvetica Neue", Helvetica, Arial, sans-serif'; x.fillText(NOTAS[i], W2 / 2, H2 * .8); }, .2 + .05 - .02 + .001, r.keyG).position.y = .0; }

for (let j = 0; j < 11; j++) { const r = litThing(rr(.42, .77, .21), .28, '#070709', .62, .49, .84, UPX[j], UPY, { kind: 'bk', i: j, col: ledCol, pressedZ: .05, pill: true });
  if (BLAB[j]) labelPlane(.34, .17, (x, W2, H2) => { x.fillStyle = '#8c8c94'; x.textAlign = 'center'; x.textBaseline = 'middle'; x.font = `500 74px "Helvetica Neue", Helvetica, Arial, sans-serif`; x.fillText(BLAB[j], W2 / 2, H2 / 2); }, .28 + .05 - .02 + .001, r.keyG).position.y = -.25; }

// contact shadow on an imaginary floor
const shadowTex = (() => { const c = cvs(256, 128), x = c.getContext('2d'), g = x.createRadialGradient(128, 64, 4, 128, 64, 120); g.addColorStop(0, 'rgba(0,0,0,.75)'); g.addColorStop(1, 'rgba(0,0,0,0)'); x.fillStyle = g; x.save(); x.scale(1, .5); x.fillRect(0, 0, 256, 256); x.restore(); return new THREE.CanvasTexture(c); })();
const shadow = new THREE.Mesh(new THREE.PlaneGeometry(1, 1), new THREE.MeshBasicMaterial({ map: shadowTex, transparent: true, depthWrite: false })); shadow.rotation.x = -Math.PI / 2; shadow.position.y = -3.4; scene.add(shadow);

// ---------------------------------------------------------------- DOM LCD pinned to the glass (square → quad homography as a CSS matrix3d)
const tmp = new THREE.Vector3(); let sw = 1, sh = 1;
function homography(q) {
  const [[x0, y0], [x1, y1], [x2, y2], [x3, y3]] = q, dx1 = x1 - x2, dx2 = x3 - x2, dx3 = x0 - x1 + x2 - x3, dy1 = y1 - y2, dy2 = y3 - y2, dy3 = y0 - y1 + y2 - y3, den = dx1 * dy2 - dy1 * dx2;
  const g = (dx3 * dy2 - dy3 * dx2) / den, h = (dx1 * dy3 - dy1 * dx3) / den, a = x1 - x0 + g * x1, b = x3 - x0 + h * x3, d = y1 - y0 + g * y1, e = y3 - y0 + h * y3, s = 1 / 240;
  return `matrix3d(${a * s},${d * s},0,${g * s},${b * s},${e * s},0,${h * s},0,0,1,0,${x0},${y0},0,1)`;
}
const proj = v => { tmp.copy(v).applyMatrix4(dev.matrixWorld).project(camera); return [(tmp.x + 1) / 2 * sw, (1 - tmp.y) / 2 * sh]; };
// ---------------------------------------------------------------- anel de luz em volta dos knobs
const AZUL = C('#2b63ff');
Object.values(knobs).forEach(k => { const m = new THREE.Mesh(new THREE.RingGeometry(.235, .285, 56), new THREE.MeshBasicMaterial({ color: C('#000'), transparent: true, blending: THREE.AdditiveBlending, depthWrite: false })); m.position.z = .012; k.g.add(m); k.anel = m; k.lv = 0; k.ang = -130; });

// ---------------------------------------------------------------- nomes dos controles: fx, k1, master, w0..w15 (brancas), b0..b10 (pretas)
const idDe = p => p.kind === 'wk' ? 'w' + p.i : p.kind === 'bk' ? 'b' + p.i : p.id;
const caixa = {};                                              // canto a canto, em unidades do modelo
lit.forEach(r => { const id = idDe(r), w = r.small ? (r.id.startsWith('oct') ? .5 : .44) : .43, h = r.small ? (r.id.startsWith('oct') ? .3 : .36) : .77; r.ctl = id; caixa[id] = [r.x, r.y, w / 2, h / 2, TOP + r.top]; });
Object.entries(knobs).forEach(([id, k]) => { k.ctl = id; caixa[id] = [k.x, k.y, .21, .21, TOP + .3]; });
caixa.tela = [lx, ly, GL / 2, GL / 2, TOP + .07];
const luz = {};                                                // id -> { n: 0..1.3, c: cor }, posto pelo app
const apertado = new Set();

// ---------------------------------------------------------------- entrada
const ray = new THREE.Raycaster(), ndc = new THREE.Vector2(); let mouse = { x: 0, y: 0, dentro: false }, sob = null, giro = null;
function acerta(e) { const r = cv.getBoundingClientRect(); ndc.set(((e.clientX - r.left) / r.width) * 2 - 1, -((e.clientY - r.top) / r.height) * 2 + 1); ray.setFromCamera(ndc, camera); const h = ray.intersectObjects(pick, false)[0]; return h ? idDe(h.object.userData.pick) : null; }
// tocando o firmware de verdade, cada dedo é um dedo: segura, solta, arrasta de uma tecla para a outra, e vários ao mesmo tempo
const dedos = new Map(), vivo = () => !!(av.vivo && av.vivo()), seguro = id => vivo() || !!(av.segura && av.segura(id));   // seguro: este controle é de segurar, não de clicar
cv.addEventListener('pointerdown', e => { const id = acerta(e); if (!id || !seguro(id)) return; e.preventDefault(); cv.setPointerCapture(e.pointerId); dedos.set(e.pointerId, { id, y: e.clientY, acc: 0 }); if (!KPOS[id]) av.aperta(id, e); acorda(); });
cv.addEventListener('pointermove', e => { const d = dedos.get(e.pointerId); if (!d) return; if (KPOS[d.id]) { d.acc += d.y - e.clientY; d.y = e.clientY; while (Math.abs(d.acc) >= 5) { av.gira(d.id, Math.sign(d.acc)); d.acc -= Math.sign(d.acc) * 5; } } else if (/^[wb]\d/.test(d.id)) { const n = acerta(e); if (n && n !== d.id && /^[wb]\d/.test(n)) { av.solta(d.id); d.id = n; av.aperta(n, e); } } });
const larga = e => { const d = dedos.get(e.pointerId); if (!d) return; dedos.delete(e.pointerId); if (!KPOS[d.id]) av.solta(d.id); acorda(); };
cv.addEventListener('pointerup', larga); cv.addEventListener('pointercancel', larga);
host.addEventListener('pointermove', e => {
  const r = host.getBoundingClientRect(); mouse.x = ((e.clientX - r.left) / r.width) * 2 - 1; mouse.y = ((e.clientY - r.top) / r.height) * 2 - 1; mouse.dentro = e.pointerType === 'mouse'; acorda();
  if (giro) { giro.acc += giro.y0 - e.clientY; giro.y0 = e.clientY; while (Math.abs(giro.acc) >= 5) { giro.andou = true; av.gira(giro.id, giro.acc > 0 ? 1 : -1); giro.acc -= Math.sign(giro.acc) * 5; } return; }
  if (e.pointerType !== 'mouse') return;
  const n = scr.contains(e.target) ? 'tela' : acerta(e); if (n !== sob) { sob = n; cv.style.cursor = n ? 'pointer' : 'default'; av.passa(n); } });
host.addEventListener('pointerleave', () => { mouse.dentro = false; if (sob) { sob = null; av.passa(null); } acorda(); });
cv.addEventListener('pointerdown', e => { const id = acerta(e); if (!id || seguro(id)) return; if (KPOS[id]) { giro = { id, acc: 0, y0: e.clientY, andou: false }; cv.setPointerCapture(e.pointerId); } else { apertado.add(id); cv.setPointerCapture(e.pointerId); } acorda(); cv.dataset.id = id; });
const solta = () => { const id = cv.dataset.id; if (!id) return; delete cv.dataset.id; const andou = giro && giro.andou; giro = null; apertado.delete(id); acorda(); if (!andou) av.clica(id); };
cv.addEventListener('pointerup', solta); cv.addEventListener('pointercancel', () => { delete cv.dataset.id; giro = null; apertado.clear(); acorda(); });
cv.addEventListener('wheel', e => { const id = acerta(e); if (id && KPOS[id] && (vivo() || av.fixo() === id)) { e.preventDefault(); av.gira(id, e.deltaY < 0 ? 1 : -1); } }, { passive: false });
scr.addEventListener('click', () => av.clica('tela'));

// ---------------------------------------------------------------- tamanho, câmera e quadro (só desenha quando algo muda)
let D = 16, quente = 0, ultimo = performance.now(), rodando = false; const st = { cima: 0, alvoCima: 0, tx: 0, ty: 0, hv: 0 }, BASE = -.24, calmo = G.matchMedia && matchMedia('(prefers-reduced-motion: reduce)').matches;
function resize() { const w = Math.max(280, host.clientWidth), h = Math.round(w * .635); host.style.height = h + 'px'; sw = w; sh = h; renderer.setSize(w, h, true); camera.aspect = w / h; const vf = camera.fov * Math.PI / 180; D = .35 + Math.max((W * 1.045 / 2) / (Math.tan(vf / 2) * camera.aspect), (H * 1.09 / 2) / Math.tan(vf / 2)); camera.updateProjectionMatrix(); acorda(); }
function acorda() { quente = performance.now() + 700; if (!rodando) { rodando = true; ultimo = performance.now(); requestAnimationFrame(quadro); } }
shadow.visible = false;
scene.traverse(o => { const m = o.material; if (m && m.envMapIntensity !== undefined) m.envMapIntensity *= .34; }); key.intensity = .8;   // menos brilho: aqui as letras do painel precisam ser lidas
const vv = new THREE.Vector3();
function retangulo(id) { const [x, y, a, b, z] = caixa[id]; let x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9; [[-a, -b], [a, -b], [a, b], [-a, b]].forEach(([p, q]) => { const r = proj(vv.set(x + p, y + q, z).clone()); x0 = Math.min(x0, r[0]); x1 = Math.max(x1, r[0]); y0 = Math.min(y0, r[1]); y1 = Math.max(y1, r[1]); }); return [x0, y0, x1 - x0, y1 - y0]; }
function quadro(agora) {
  const dt = Math.min(.05, Math.max(0, (agora - ultimo) / 1000)); ultimo = agora; const k = v => calmo ? 1 : 1 - Math.exp(-dt * v);
  st.cima += (st.alvoCima - st.cima) * k(6); st.hv += ((mouse.dentro && !calmo ? 1 : 0) - st.hv) * k(5);
  st.tx += (-mouse.x * .07 * st.hv * (1 - st.cima) - st.tx) * k(7); st.ty += (mouse.y * .05 * st.hv * (1 - st.cima) - st.ty) * k(7);
  dev.rotation.x = lerp(BASE, 0, st.cima) - st.ty; dev.rotation.y = st.tx;
  camera.position.set(0, lerp(.35, 0, st.cima), D); camera.lookAt(0, lerp(-.06, 0, st.cima), 0); root.updateMatrixWorld(true); camera.updateMatrixWorld(true);
  lit.forEach(r => { const L = luz[r.ctl], alvo = (L ? L.n : 0) + (sob === r.ctl ? .3 : 0) + (apertado.has(r.ctl) ? .3 : 0); r.lv += (Math.min(1.35, alvo) - r.lv) * k(alvo > r.lv ? 18 : 9); if (L) r.cor = L.c ? colOf(L.c) : AZUL; else if (sob === r.ctl) r.cor = AZUL; const col = r.cor || AZUL;   // apagando, a luz mantém a cor que tinha
    r.mat.userData.u.uLevel.value = r.lv * (r.small ? .9 : 1.1); r.mat.userData.u.uColor.value.copy(col); r.halo.material.color.copy(col).multiplyScalar(r.lv * .8); r.keyG.position.z = lerp(r.keyG.position.z, -.02 - (apertado.has(r.ctl) || (L && L.baixo) ? r.pressedZ : 0), k(20)); });
  Object.values(knobs).forEach(o => { const L = luz[o.ctl], alvo = (L ? L.n : 0) + (sob === o.ctl ? .35 : 0); o.lv += (Math.min(1.2, alvo) - o.lv) * k(14); o.anel.material.color.copy(AZUL).multiplyScalar(o.lv * 1.5); o.giro = o.giro === undefined ? o.ang : o.giro + (o.ang - o.giro) * k(16); o.pg.rotation.z = -o.giro * Math.PI / 180; });
  renderer.render(scene, camera); scr.style.transform = homography(screenCorners.map(proj)); scr.style.visibility = 'visible'; av.posiciona(retangulo);
  if (agora < quente) requestAnimationFrame(quadro); else rodando = false;
}
new ResizeObserver(() => { if (Math.abs(host.clientWidth - sw) > 1) resize(); }).observe(host);
resize();
return { camada, controles: Object.keys(caixa), retangulo, acorda,
  acende(m) { Object.keys(luz).forEach(k => delete luz[k]); Object.assign(luz, m); acorda(); },
  knob(id, fr) { if (knobs[id]) { knobs[id].ang = -135 + 270 * fr; acorda(); } },
  vivo(v) { cv.style.touchAction = v ? 'none' : ''; apertado.clear(); giro = null; delete cv.dataset.id; acorda(); },
  cima(v) { st.alvoCima = v ? 1 : 0; acorda(); }, info: () => renderer.info.render };
};
})(window);
