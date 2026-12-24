// SPDX-License-Identifier: GPL-3.0-only
// RainFM: cada nota de um acorde chove no seu lugar (etapa 14). Até a etapa 13 um acorde caía num lugar só: 4 pontos por meio tom, com os
// pingos de cada nota espalhados em 26. Conta os lugares na tela: as colunas que mudam com as teclas, separadas por um vão.
//   node tests/retorno05_chuva_notas.mjs [arquivo.wasm]   sai 1 se algo falhar
import fs from 'fs'; import path from 'path'; import { fileURLToPath } from 'url'; import { Roda } from '../emulador/foto.mjs';
const AQUI = path.dirname(fileURLToPath(import.meta.url)), W = process.argv[2] || AQUI + '/../build/chuvafm.wasm', V13 = AQUI + '/../_etapas/0.5-etapa13/chuvafm-0.5-etapa13.wasm';
let ruim = 0; const diz = (ok, o) => { if (!ok) ruim++; console.log(ok ? 'ok   ' : 'FALHA', o); };
const novo = (w, ...a) => { const r = new Roda(w); r.ms(600); for (const x of a) r.faz(x); return r; }, DES = ['som:1:0', 'home_', 'select+2', '-home'];
// tela, o que fazer, linhas olhadas, o vão que separa dois lugares, a cor (nos DESENHOS chove sempre: só o pingo azul da nota)
const TELAS = [['RAIN na HOME 2', ['som:11:1', 'home'], 84, 140, 8], ['TEMPESTADE na HOME 2', ['som:11:11', 'home'], 84, 140, 8], ['RAIN na página VCO', ['som:11:1', 'fx'], 84, 140, 8], ['CHUVA 3D na HOME 2 (KALIMBA)', ['som:1:9', 'home'], 34, 120, 6],
  ['CHUVA 3D nos DESENHOS', DES, 0, 238, 6, 0x21f], ['LO-FI no criador', ['home', 'home', '900ms', 'select+40', '700ms', 'faixa:1', 'som:1:0'], 72, 100, 6]];
const ACORDES = [['2 teclas', ['w4', 'w6']], ['3, fechado', ['w4', 'w6', 'w8']], ['3, aberto', ['w1', 'w6', 'w12']], ['4, fechado', ['w3', 'w5', 'w7', 'w9']], ['4, aberto', ['w0', 'w4', 'w9', 'w15']]];
export const lugares = (w, [, prep, y0, y1, vao, cor], teclas, passo = 0, antes = []) => {
  const r = novo(w, ...prep, ...antes, '1500ms'), f = r.m.foto(), col = new Uint8Array(240), n = Math.round(600 / 20), anda = com => { r.m.volta(f); const q = []; for (let i = 0; i < n; i++) { if (com) teclas.forEach((t, k) => { if (i === k * passo) r.m.aperta(t, true); }); r.ms(20); q.push(r.m.tela().slice(y0 * 240, y1 * 240)); } teclas.forEach(t => r.m.aperta(t, false)); return q; };
  const a = anda(0), b = anda(1); for (let i = 0; i < n; i++) for (let p = 0; p < a[i].length; p++) if (a[i][p] !== b[i][p] && (cor ? b[i][p] === cor : b[i][p])) col[p % 240] = 1;
  const v = []; let ult = -99; for (let x = 0; x < 240; x++) if (col[x]) { if (x - ult >= vao) v.push([x, x]); v[v.length - 1][1] = ult = x; } return v; };
const txt = v => v.map(([a, b]) => a === b ? a : a + '-' + b).join(' ');
for (const T of TELAS) { for (const [n, t] of ACORDES) for (const p of t.length > 2 ? [0, 4] : [0]) { const v = lugares(W, T, t, p), u = fs.existsSync(V13) ? lugares(V13, T, t, p) : null; diz(v.length === t.length, `${T[0]}, ${n}${p ? ', uma por uma' : ''}: ${v.length} lugares (${txt(v)})` + (u ? ` · etapa 13: ${u.length} (${txt(u)})` : '')); }
  { const v = lugares(W, T, ['w2', 'w3', 'w4', 'w5', 'w6', 'w7', 'w8', 'w9']) || []; diz(v.length && v.at(-1)[1] - v[0][0] > 70, `${T[0]}, 8 brancas vizinhas: de ${v[0][0]} a ${v.at(-1)[1]}`); } }
// OCT não muda o lugar da tecla; e nada cai na lua nem fora das nuvens
for (const T of [TELAS[0], TELAS[3]]) { const t = ['w3', 'w5', 'w7', 'w9'], v = ['oct-', 'oct+'].map(o => lugares(W, T, t, 0, [o])), c = lugares(W, T, t), x = l => l.map(a => a[0]); diz(v.every(l => l.length === 4 && (T !== TELAS[0] || x(l).join() === x(c).join())), `${T[0]} com OCT-1 e OCT+1: ${v.map(l => l.length)} lugares`); }
// um som que toca oitavas abaixo ou acima, SUBIR e o acorde de uma tecla só: também separados
for (const [n, t, a, q] of [['SUBIR -24', ['w4', 'w6', 'w8'], ['P_TRANS=-24'], 3], ['SUBIR +24', ['w4', 'w6', 'w8'], ['P_TRANS=24'], 3], ['ACORDE, uma tecla no meio', ['w4'], ['P_CHORD=2'], 0], ['ACORDE, a última tecla', ['w15'], ['P_CHORD=2'], 0]]) for (const T of [TELAS[0], TELAS[3]]) { const v = lugares(W, T, t, 0, a); diz(q ? v.length === q : v.length > 2, `${T[0]}, ${n}: ${v.length} lugares (${txt(v)})`); }
{ const v = lugares(W, TELAS[0], ['w0', 'w15']); diz(v[0][0] >= 4 && v.at(-1)[1] < 190, `RAIN: da primeira à última tecla, de ${v[0][0]} a ${v.at(-1)[1]}: embaixo das nuvens e longe da lua`); }
// a tela não ficou mais pesada: ms por quadro no cabo, com um acorde de 4 batendo sem parar (a conta é a de retorno05_fluidez.mjs)
for (const [n, prep, max] of [['RAIN na HOME 2', TELAS[0][1], 4], ['CHUVA 3D na HOME 2', TELAS[3][1], 5], ['CHUVA 3D nos DESENHOS', DES, 8]]) { const r = novo(W, ...prep, '1500ms'), e = r.m.e, BL = 128 / 44.1; let s = 0, q = 0, t = 0, deve = 0; while (t < 5000) { if (q % 40 % 28 === 0) ACORDES[3][1].forEach(k => r.m.aperta(k, q % 40 === 0)); const a = e.emu_px(), b = e.emu_jan(); e.emu_frame(); const ms = ((e.emu_px() - a) * 16 + (e.emu_jan() - b) * 88) / 12000; s += ms; q++; deve += Math.max(15, ms); while (deve > 0) e.emu_render(128), deve -= BL, t += BL; } diz(s / q < max, `${n}, 4 teclas batendo: ${(s / q).toFixed(1)} ms por quadro no cabo da tela`); }
console.log(ruim ? `${ruim} FALHAS` : 'tudo certo'); process.exit(ruim ? 1 : 0);
