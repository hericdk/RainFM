#!/usr/bin/env node
/* SPDX-License-Identifier: GPL-3.0-only
 * RainFM 1.22, pedidos 252 a 255: o favorito fica ao desligar; o limite de 20; em JUNTO, azul só onde a faixa mudou;
 * no SMK-37, nada dos USR na lista. node tests/retorno09_favoritos.mjs [wasm] [smk37] */
import path from 'path'; import { fileURLToPath } from 'url'; import { Roda } from '../emulador/foto.mjs';
const AQUI = path.dirname(fileURLToPath(import.meta.url)), W = process.argv[2] || AQUI + '/../build/chuvafm.wasm', SMK = process.argv[3] === 'smk37';
let ruim = 0; const diz = (c, t) => { console.log((c ? 'ok    ' : 'FALHA ') + t); if (!c) ruim++; };
// tirar da tomada: a flash como está, sem emu_guarda (que grava o que só está na RAM)
const crua = m => new Uint8Array(m.e.memory.buffer, m.e.emu_flash_ptr(), m.e.emu_flash_size()).slice();
const liga = f => { const n = new Roda(W); n.m.nasce(f); n.m.comeca(); n.ms(3500); return n; };
const favs = r => { r.faz('home'); r.ms(300); const n = r.m.le('favoritos'); r.faz('presets-400'); const L = []; for (let i = 0; i < n; i++) { L.push(r.m.somDe(0)); r.faz('presets+1'); } return L; };
const marca = (r, n) => { const L = []; r.faz('home'); r.ms(300); for (let i = 0; i < n; i++) { r.faz('presets+3'); r.faz('k3+1'); r.ms(120); L.push(r.m.somDe(0)); } return L; };
if (!SMK) {
  { const r = new Roda(W); r.ms(6000); const a = marca(r, 3); r.ms(7000); const b = favs(liga(crua(r.m))); diz(b.length === 3 && a.join() === b.join(), `três favoritos, sem mexer em mais nada, e desligar: ${b}`);
    const q = liga(crua(r.m)); q.faz('home'); q.ms(300); q.faz('presets-400'); q.faz('k3-1'); q.ms(7000); const c = favs(liga(crua(q.m))); diz(c.join() === a.slice(1).join(), `tirar um e desligar: ${c}`); }
  { const r = new Roda(W); r.ms(6000); r.faz('play'); r.ms(1500); const a = marca(r, 2); r.ms(3000); r.faz('play'); r.ms(9000); const b = favs(liga(crua(r.m))); diz(b.join() === a.join(), `marcados com a música tocando: ficam depois que ela para: ${b}`); }
  { const r = new Roda(W); r.ms(6000); const m = r.m; r.faz('home'); r.ms(300); let cheio = 0; for (let i = 0; i < 21; i++) { r.faz('presets+3'); r.faz('k3+1'); r.ms(60); const t = Buffer.from(m.aviso(), 'latin1').toString(); if (/20 FAV/.test(t)) cheio = cheio || i + 1; } diz(m.le('favoritos') === 20 && cheio === 21, `o aviso de cheio só no 21º (${cheio}); ficam ${m.le('favoritos')}`);
    r.ms(7000); const b = favs(liga(crua(m))); diz(b.length === 20, `os 20 ficam ao desligar: ${b.length}`); }
}
// atualizar por cima da 1.21 (ANTES=o wasm dela) com 16 marcados: ficam os 16, na ordem, e cabem mais 4; e voltar a ela mostra os 16 primeiros
if (!SMK && process.env.ANTES) { const v = new Roda(process.env.ANTES); v.ms(6000); const a = marca(v, 16), n = liga(v.m.flash()), b = favs(n); diz(b.length === 16 && a.join() === b.join(), `16 marcados na 1.21: a nova abre os ${b.length}, na ordem`);
  n.faz('presets-400'); n.faz('presets+' + (16 + 60)); for (let i = 0; i < 4; i++) { n.faz('presets+3'); n.faz('k3+1'); n.ms(120); } n.ms(7000); const f = crua(n.m), c = favs(liga(f)); const w = new Roda(process.env.ANTES); w.m.nasce(f); w.m.comeca(); w.ms(3500); const d = favs(w);
  diz(c.length === 20 && c.slice(0, 16).join() === a.join() && d.join() === a.join(), `mais 4: ficam ${c.length}; de volta à 1.21, os ${d.length} primeiros`); }
const abre = (est, varia, faixa) => { const r = new Roda(W), m = r.m; m.e.emu_acel(0); r.faz('home'); r.faz('home'); r.ms(500); r.faz('select-60'); r.faz('select+' + est); r.faz('k3-6'); r.faz('k3+' + varia); for (let i = 0; i < 6 && !m.le('toca'); i++) { r.faz('play'); r.ms(120); } r.faz('faixa:' + faixa); r.ms(100);
  r.ate = x => { let g = 0; while (m.e.emu_cri_passo() !== x && g++ < 9000) r.ms(4); }; return r; };
const passo = (m, t, i) => { const v = [m.passo(t, i, 2)]; for (let k = 0; k < m.passo(t, i, 1); k++) v.push(m.passo(t, i, 10 + k)); return v; };
if (!SMK) for (const [n, k] of [['HOUSE', 6], ['SAMBA', 15], ['SYNTHWAVE', 44]]) { let certo = 0, amais = 0, falta = 0, quieto = 0;
  for (const f of [0, 1, 2]) { const r = abre(k, 5, f), m = r.m; r.ate(17); const a = [0, 1, 2].map(t => [...Array(64).keys()].map(i => passo(m, t, i).join())); m.midi(0x90 + f, 62, 100); r.ms(90); m.midi(0x80 + f, 62, 0); r.ate(40);
    for (const t of [0, 1, 2]) if (t !== f) { const az1 = [...Array(64).keys()].find(i => passo(m, t, i).slice(1).some(x => m.e.emu_cri_azul(t, i, x))) >> 4; for (let i = 0; i < 64; i++) { const p = passo(m, t, i), mudou = p.join() !== a[t][i], az = p.length > 1 && p.slice(1).some(x => m.e.emu_cri_azul(t, i, x)); if (p[0] === 0 && mudou && az) certo++; else if (az) amais++; else if (p[0] === 0 && mudou && i >> 4 === az1) falta++; else if (p[0] === 0 && !mudou) quieto++; } } }
  diz(certo > 0 && !amais && !falta, `${n}, JUNTO: azul em ${certo} notas que mudaram; ${amais} a mais, ${falta} a menos; ${quieto} notas iguais ficam sem azul (os compassos seguintes se ajustam ao acorde, sem azul)`); }
{ const r = new Roda(W), m = r.m; r.ms(500); m.e.emu_acel(0); r.faz('home'); r.faz('presets-400'); const L = [], K = []; let ant = ''; for (let i = 0; i < 260; i++) { const n = m.somDe(0); if (n === ant) break; L.push(n); ant = n; r.faz('presets+1'); }
  r.faz('faixa:3'); r.faz('presets-100'); ant = ''; for (let i = 0; i < 60; i++) { const n = m.somDe(3); if (n === ant) break; K.push(n); ant = n; r.faz('presets+1'); }
  const u = [...L, ...K].filter(x => /USR/.test(x)); diz(SMK ? !u.length : u.length >= 9, `${L.length} sons e ${K.length} kits na lista; dos USR: ${u.join() || 'nenhum'}`); }
console.log(ruim ? ruim + ' FALHAS' : 'tudo certo'); process.exit(ruim ? 1 : 0);
