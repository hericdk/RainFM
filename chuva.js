// SPDX-License-Identifier: GPL-3.0-only
// the rain behind the FM-1: whole pixels, white lines, as on the device's opening screen
const c = document.getElementById('chuva'), x = c.getContext('2d'), P = 2, calmo = matchMedia('(prefers-reduced-motion: reduce)'); let W = 0, H = 0, g = [], ant = 0, ve = true;
const nova = y => ({ x: Math.random() * W | 0, y, n: 3 + Math.random() * 7 | 0, v: 90 + Math.random() * 90, a: Math.random() < .3 ? 1 : .35 });
function mede() { const r = c.getBoundingClientRect(); W = c.width = Math.max(1, Math.round(r.width / P)); H = c.height = Math.max(1, Math.round(r.height / P)); g = Array.from({ length: Math.round(W * H / 900) }, () => nova(Math.random() * H)); pinta(); }
function pinta() { x.clearRect(0, 0, W, H); x.fillStyle = '#fff'; for (const p of g) { x.globalAlpha = p.a; for (let i = 0; i < p.n; i++) x.fillRect(p.x + (i / 4 | 0), (p.y | 0) + i, 1, 1); } }
function anda(t) { if (!ve || calmo.matches || document.hidden) { ant = 0; return; } const d = ant ? Math.min(.05, (t - ant) / 1000) : 0; ant = t; g.forEach((p, i) => { p.y += p.v * d; if (p.y > H) g[i] = nova(-10); }); pinta(); requestAnimationFrame(anda); }
const vai = () => { if (!ant) requestAnimationFrame(anda); };
new ResizeObserver(mede).observe(c); new IntersectionObserver(e => { ve = e[0].isIntersecting; vai(); }).observe(c); document.addEventListener('visibilitychange', vai); calmo.addEventListener('change', vai);
// the voice says "chuva": the sound and its picture start together
const o = document.getElementById('ouvir'), im = o.parentNode.querySelector('img'), som = new Audio(); som.preload = 'none'; som.src = 'media/chuva.m4a';
o.onclick = () => { som.currentTime = 0; som.play().then(() => { const u = 'media/voz.gif'; im.src = ''; im.src = u; }).catch(() => {}); };
