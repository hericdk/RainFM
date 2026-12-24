#!/usr/bin/env node
/* SPDX-License-Identifier: GPL-3.0-only
 * CANTAR (1.2): a última criação da lista. Só ela canta; a base, o andamento e o jeito são os do estilo sorteado, que é o da etiqueta;
 * com e sem coro; os quatro knobs como nas outras; sair dela devolve o solo do outro estilo. node tests/retorno07_cantar.mjs [wasm] */
import path from 'path'; import fs from 'fs'; import { fileURLToPath } from 'url'; import { Roda } from '../emulador/foto.mjs'; import { listaDe } from '../tools/gen_estilos.mjs';
const AQUI = path.dirname(fileURLToPath(import.meta.url)), W = process.argv[2] || AQUI + '/../build/chuvafm.wasm', H = AQUI + '/../firmware/src/criador_dados.h', L = listaDe(H), T = fs.readFileSync(H, 'utf8');
let ruim = 0; const diz = (c, t) => { console.log((c ? 'ok    ' : 'FALHA ') + t); if (!c) ruim++; };
const F = [...T.split('CRI_F[')[1].split('};')[0].matchAll(/^ {4}\{\d+, \{(\d+), (\d+)\}/gm)].map(x => [+x[1], +x[2]]);
const r = new Roda(W), m = r.m; m.e.emu_acel(0); r.faz('home'); r.faz('home'); r.ms(600);
const canta = () => m.val('P_E0', 2) === -1 && m.val('P_E1', 2) >= 72, toca = () => { for (let k = 0; k < 6 && !m.le('toca'); k++) { r.faz('play'); r.ms(400); } }, rod = k => Buffer.from(m.txt(m.e.emu_rod(4 + k)), 'latin1').toString('utf8');
r.faz('k1-998'); toca(); let mal = [];
for (let i = 0; i < 45; i++) { r.ms(700); if (m.e.emu_cri_base() !== i && !(L[i] === 'anime' && m.e.emu_cri_base() === 45)) mal.push(L[i] + ' base ' + m.e.emu_cri_base()); if (canta()) mal.push(L[i] + ' canta'); r.faz('select+1'); }
diz(!mal.length, 'os outros 45 estilos tocam a sua base e não cantam ' + mal.join(', '));
const bases = new Map(), coro = [0, 0], jt = [0]; mal = [];
for (let n = 1; n <= 70; n++) {
  r.ms(600); const b = m.e.emu_cri_base(), j = m.val('P_E1', 2) - 72 >> 3, q = m.e.emu_cri_jeito(), v = m.val('G_BPM');
  if (!canta()) mal.push(n + ' não canta'); if (j !== (q & 15) && j !== q >> 4) mal.push(n + ' jeito ' + j); if (v < F[b][0] || v >= F[b][0] + F[b][1]) mal.push(n + ' andamento ' + v + ' em ' + L[b]);
  bases.set(L[b], (bases.get(L[b]) || new Set()).add(j)); coro[+!!m.val('P_FTYPE', 2)]++; r.faz('k1+1');
}
diz(!mal.length, '70 números: todos cantam, no andamento e num dos dois jeitos do estilo sorteado ' + mal.slice(0, 4).join(', '));
diz(bases.size === 12, 'os 12 estilos aparecem: ' + [...bases].map(([k, v]) => k + ' ' + [...v].join('/')).join(', '));
diz(coro[0] > 15 && coro[1] > 15, `sozinha ${coro[0]}, com coro ${coro[1]}`);
{ const t0 = rod(1), v0 = rod(2), b0 = m.val('G_BPM'), n0 = rod(0); r.faz('k2' + (t0.startsWith('SI') ? '-1' : '+1')); r.ms(200); r.faz('k3+1'); r.ms(200); r.faz('k4+3'); r.ms(200); diz(rod(1) !== t0 && rod(2) !== v0 && m.val('G_BPM') > b0 && rod(0) === n0, `K1 a K4: ${n0}, ${t0} > ${rod(1)}, ${v0} > ${rod(2)}, ${b0} > ${m.val('G_BPM')}`); }
{ r.faz('k3+4'); r.faz('k3-1'); const b = m.e.emu_cri_base(), q = m.e.emu_cri_jeito(), l = new Set(); let bom = 1; for (let i = 0; i < 40; i++) { r.ms(1000); const e = m.val('P_E1', 2); l.add(e); bom &= canta() && m.e.emu_cri_base() === b && [q & 15, q >> 4].includes(e - 72 >> 3); } diz(bom && l.size > 1, 'VARIA em TUDO, 40 s: a letra muda (' + l.size + ') e o estilo fica'); }
r.faz('select-1'); r.ms(900); diz(!canta() && m.e.emu_cri_base() === 44, 'voltando ao SYNTHWAVE, o solo dele');
console.log(ruim ? ruim + ' FALHAS' : 'tudo certo'); process.exit(ruim ? 1 : 0);
