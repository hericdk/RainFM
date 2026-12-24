// SPDX-License-Identifier: GPL-3.0-only
// RainFM in the browser: the real firmware (rainfm-pt.wasm, rainfm-en.wasm) behind a 3D FM-1. Nothing loads or sounds before a click.
import { T, L, aoTrocar, ga } from '../texto.js';
const $ = s => document.querySelector(s), host = $('#modelo'), tela = document.createElement('div'), cv = document.createElement('canvas'), liga = $('#liga');
cv.width = cv.height = 240; tela.className = 'tela'; tela.append(cv); const x = cv.getContext('2d'), img = x.createImageData(240, 240);
const capa = new Image(); capa.onload = () => { if (!no) { x.imageSmoothingEnabled = false; x.drawImage(capa, 0, 0, 240, 240); M && M.acorda && M.acorda(); } }; capa.src = 'media/abertura.png';
const KN = ['master', 'select', 'presets', 'algorithm', 'k1', 'k2', 'k3', 'k4'], NOMES = { 'oct-': 'OCT −', 'oct+': 'OCT +', play: 'PLAY / STOP', tela: 'LCD', k1: 'KNOB 1', k2: 'KNOB 2', k3: 'KNOB 3', k4: 'KNOB 4' };
const nome = id => NOMES[id] || (/^[wb]\d/.test(id) ? T('tecla') + ' ' + (+id.slice(1) + 1) + (id[0] === 'b' ? ' ♯' : '') : id.toUpperCase());
let ctx = null, no = null, ligando = null, M = null, fala = null; const presos = new Set();
const manda = d => { if (no) no.port.postMessage(d); };
const aperta = id => { if (id === 'tela' || presos.has(id)) return; if (!no) return liga_(); presos.add(id); manda({ t: 'aperta', id, on: 1 }); };
const solta = id => { if (presos.delete(id)) manda({ t: 'aperta', id, on: 0 }); };
const toque = id => { if (KN.includes(id)) return; aperta(id); setTimeout(() => solta(id), 130); };
const gira = (id, n) => { if (!no) return liga_(); manda({ t: 'gira', id, n }); };
const pinta = f => { const d = img.data; for (let i = 0; i < 57600; i++) { const c = f[i], o = i * 4; d[o] = (c >> 11) * 255 / 31; d[o + 1] = (c >> 5 & 63) * 255 / 63; d[o + 2] = (c & 31) * 255 / 31; d[o + 3] = 255; } x.putImageData(img, 0, 0); };
function chegou(d) {
  if (d.tela) pinta(d.tela); const m = {}; for (const k in d.luz) m[k] = { n: d.luz[k] === 2 ? 1 : .3, c: k === 'rec' ? '#ff4a38' : '#ffc46a' };
  for (const k of d.dedos) m[k] = { n: 1.1, c: '#2b63ff', baixo: 1 }; const s = JSON.stringify([m, d.giro, d.mestre]); if (s === chegou.s) return; chegou.s = s; if (!M.acende) return;
  M.acende(m); for (const k of KN) M.knob(k, k === 'master' ? d.mestre / 1023 : .5 + (d.giro[k] || 0) / 24);
}
// another language is another firmware: the device switches off and waits for a new click
function desliga() { if (no) { no.port.onmessage = null; no.disconnect(); } if (ctx) ctx.close(); ctx = no = ligando = null; presos.clear(); chegou.s = ''; if (M.vivo) M.vivo(false); document.body.classList.remove('ligado'); x.imageSmoothingEnabled = false; x.drawImage(capa, 0, 0, 240, 240); if (M.acende) M.acende({}); if (M.acorda) M.acorda(); liga.hidden = false; liga.disabled = false; liga.textContent = T('liga'); }
function liga_() {
  if (ligando) return ligando; const l = fala = L(), arq = `rainfm-${l}.wasm`; liga.disabled = true; liga.textContent = T('ligando');
  return ligando = (async () => {
    const C = window.AudioContext || window.webkitAudioContext; if (!C || !window.AudioWorkletNode || !window.WebAssembly) throw new Error(T('semsom'));
    ctx = new C({ sampleRate: 44100, latencyHint: 'interactive' }); const volta = ctx.resume();
    const [bytes] = await Promise.all([fetch('sim/' + arq).then(r => { if (!r.ok) throw new Error(arq + ': HTTP ' + r.status); return r.arrayBuffer(); }), (async () => { for (const a of ['motor.js', 'worklet.js']) await ctx.audioWorklet.addModule('sim/' + a); })()]);
    no = new AudioWorkletNode(ctx, 'rainfm', { numberOfInputs: 0, outputChannelCount: [2], processorOptions: { bytes, seed: Math.random() * 2 ** 32 } });
    no.onprocessorerror = () => { liga.hidden = false; liga.disabled = true; liga.textContent = T('parou'); }; no.port.onmessage = e => chegou(e.data); no.connect(ctx.destination); await volta; if (l !== L()) return desliga();
    liga.hidden = true; if (M.vivo) M.vivo(true); ga('sim_power_on'); document.body.classList.add('ligado');
  })().catch(e => { ligando = null; no = null; liga.disabled = false; liga.hidden = false; liga.textContent = String(e.message || e); });
}
// ---- the controls as real buttons over the drawing (keyboard and screen readers); without WebGL they are the panel itself
const alvos = {};
const av = { vivo: () => true, segura: () => true, fixo: () => null, aperta, solta, gira, clica: id => { if (id === 'tela' && !no) liga_(); }, passa: () => {}, posiciona: f => { for (const id in alvos) { const [a, b, w, h] = f(id), s = alvos[id].style; s.transform = `translate(${a}px,${b}px)`; s.width = w + 'px'; s.height = h + 'px'; } } };
M = window.criarModelo && window.criarModelo(host, tela, av);
const ids = M ? M.controles.filter(i => i !== 'tela') : [...KN, 'oct-', 'oct+', 'fx', 'sel', 'env', 'lfo', 'edit', 'glo', 'home', 'save', 'arp', 'seq', 'play', 'rec', ...Array.from({ length: 16 }, (_, i) => 'w' + i), ...Array.from({ length: 11 }, (_, i) => 'b' + i)];
if (!M) { host.classList.add('plano'); const c = document.createElement('div'); c.className = 'chaves'; host.append(tela, c); M = { camada: c }; }
for (const id of ids) {
  const b = document.createElement('button'), k = KN.includes(id); b.type = 'button'; b.className = 'alvo'; b.dataset.id = id; b.tabIndex = id === 'k1' ? 0 : -1; alvos[id] = b; if (k) { b.setAttribute('role', 'slider'); b.setAttribute('aria-valuetext', '–'); }
  b.onkeydown = e => { if (k && (e.key === 'ArrowUp' || e.key === 'ArrowDown')) { e.preventDefault(); gira(id, e.key === 'ArrowUp' ? 1 : -1); } else if (!k && (e.key === 'Enter' || e.key === ' ')) { e.preventDefault(); e.stopPropagation(); if (!e.repeat) aperta(id); } else if (e.key === 'ArrowRight' || e.key === 'ArrowLeft') { e.preventDefault(); const i = ids.indexOf(id), p = alvos[ids[(i + (e.key === 'ArrowRight' ? 1 : -1) + ids.length) % ids.length]]; b.tabIndex = -1; p.tabIndex = 0; p.focus(); } };
  b.onkeyup = e => { if (e.key === 'Enter' || e.key === ' ') solta(id); }; b.onblur = () => solta(id);
  if (host.classList.contains('plano')) { if (k) b.onclick = () => gira(id, 1); else { b.onpointerdown = () => aperta(id); b.onpointerup = b.onpointercancel = b.onpointerleave = () => solta(id); } }
  M.camada.append(b);
}
aoTrocar(() => { for (const id of ids) { alvos[id].setAttribute('aria-label', nome(id)); if (host.classList.contains('plano')) alvos[id].textContent = nome(id); } if (!ligando) liga.textContent = T('liga'); else if (no && fala !== L() && document.body.classList.contains('ligado')) desliga(); });
if (M.acorda) M.acorda(); liga.onclick = liga_;
// ---- the computer keyboard: two rows of piano keys, by position (any layout)
const TEC = {}; 'KeyZ w0 KeyS b0 KeyX w1 KeyD b1 KeyC w2 KeyF b2 KeyV w3 KeyB w4 KeyH b3 KeyN w5 KeyJ b4 KeyM w6 KeyQ w7 Digit2 b5 KeyW w8 Digit3 b6 KeyE w9 Digit4 b7 KeyR w10 KeyT w11 Digit6 b8 KeyY w12 Digit7 b9 KeyU w13 KeyI w14 Digit9 b10 KeyO w15 Space play'.split(' ').forEach((v, i, a) => { if (i % 2) TEC[a[i - 1]] = v; });
addEventListener('keydown', e => { const id = TEC[e.code]; if (!id || !no || e.repeat || e.metaKey || e.ctrlKey || e.altKey || /^(BUTTON|A|SUMMARY|INPUT)$/.test(e.target.tagName) && e.code === 'Space') return; if (e.code === 'Space') e.preventDefault(); aperta(id); });
addEventListener('keyup', e => { const id = TEC[e.code]; if (id) solta(id); });
const tudo = () => { [...presos].forEach(solta); }; addEventListener('blur', tudo); document.addEventListener('visibilitychange', () => { if (document.hidden) tudo(); });
window.__rain = { manda, get ligado() { return !!no; }, cv };
