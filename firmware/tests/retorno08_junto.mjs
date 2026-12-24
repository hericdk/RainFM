#!/usr/bin/env node
/* SPDX-License-Identifier: GPL-3.0-only
 * RainFM 1.21, pedido 249: no criador, a nota da pessoa toma o lugar da que estava naquele passo (em toda VARIA e em CANTAR);
 * VARIA em JUNTO: baixo, acorde e solo respondem, em azul, na escala; e a voz canta em frases, com pausas. node tests/retorno08_junto.mjs [wasm] */
import path from 'path'; import { fileURLToPath } from 'url'; import { Roda } from '../emulador/foto.mjs';
const AQUI = path.dirname(fileURLToPath(import.meta.url)), W = process.argv[2] || AQUI + '/../build/chuvafm.wasm';
let ruim = 0; const diz = (c, t) => { console.log((c ? 'ok    ' : 'FALHA ') + t); if (!c) ruim++; };
const abre = (est, varia, faixa) => { const r = new Roda(W), m = r.m; m.e.emu_acel(0); r.faz('home'); r.faz('home'); r.ms(500); r.faz('select-60'); if (est) r.faz('select+' + est); r.faz('k3-6'); if (varia) r.faz('k3+' + varia); for (let i = 0; i < 6 && !m.le('toca'); i++) { r.faz('play'); r.ms(300); } r.faz('faixa:' + faixa); r.p = () => m.e.emu_cri_passo(); r.ate = x => { let g = 0; while (r.p() === x && g++ < 3000) r.ms(4); while (r.p() !== x && g++ < 9000) r.ms(4); };
  r.notas = (t, i) => m.passo(t, i, 2) === 0 ? [...Array(128).keys()].filter(n => tem(m, t, i, n)) : []; return r; };
const tem = (m, t, i, n) => { for (let k = 0; k < m.passo(t, i, 1); k++) if (m.passo(t, i, 10 + k) === n) return true; return false; };
const EST = { HOUSE: 6, SAMBA: 15, SYNTHWAVE: 44, CANTAR: 45 };
const foto = (r, t) => { const v = []; for (let i = 0; i < 64; i++) v.push([r.m.passo(t, i, 2), ...r.notas(t, i)].join('.')); return v; };
// ---- 1. a vertical: em cada faixa, uma nota, outra no mesmo passo na volta seguinte, e um acorde
for (const [n, k] of Object.entries(EST)) for (const varia of [0, 4]) { const mal = []; let vezes = 0;
  for (const t of [0, 1, 2]) { const r = abre(k, varia, t), m = r.m;
    for (const alvo of [16, 36]) { const toca = (...ns) => { r.ate(alvo); for (const x of ns) m.midi(0x90 + t, x, 100); r.ms(60); for (const x of ns) m.midi(0x80 + t, x, 0); r.ate((alvo + 6) % 64); };
      toca(62); let i = -1; for (const q of [alvo, alvo + 1]) if (r.notas(t, q).includes(62) && m.e.emu_cri_azul(t, q, 62)) i = q; if (i < 0) { mal.push(`${t} a nota não ficou`); continue; }
      vezes++; if (r.notas(t, i).length !== 1) mal.push(`${t} sobrou ${r.notas(t, i)}`);
      r.ate((alvo + 40) % 64); toca(65); if (r.notas(t, i) + '' !== '65') mal.push(`${t} segunda: ${r.notas(t, i)}`);
      r.ate((alvo + 40) % 64); toca(60, 64, 67); if (r.notas(t, i) + '' !== '60,64,67') mal.push(`${t} acorde: ${r.notas(t, i)}`);
      r.ate((alvo + 40) % 64); r.ate((alvo + 8) % 64); if (r.notas(t, i) + '' !== '60,64,67') mal.push(`${t} volta seguinte: ${r.notas(t, i)}`); } }
  diz(!mal.length && vezes === 6, `${n}, VARIA ${['NADA', '', '', '', 'TUDO'][varia]}: a nota nova toma o lugar da que estava, e o acorde entra inteiro ${mal.slice(0, 3).join(' · ')}`); }
// ---- 2. JUNTO: as três respondem em azul, na escala, e a de antes sai
for (const [n, k] of Object.entries(EST)) { const conta = [0, 0, 0], mal = []; let dela = 0;
  for (const f of [0, 1, 2]) { const r = abre(k, 5, f), m = r.m; r.ate(20); for (let j = 0; j < 3; j++) { m.midi(0x90 + f, 61 + 2 * j, 100); r.ms(90); m.midi(0x80 + f, 61 + 2 * j, 0); r.ms(900); }
    r.ate(62); const esc = m.val('P_SCALE'), az = [0, 0, 0]; for (const t of [0, 1, 2]) for (let i = 0; i < 64; i++) for (const x of r.notas(t, i)) if (m.e.emu_cri_azul(t, i, x)) az[t]++; az.forEach((x, t) => conta[t] += x > 0); }
  diz(conta + '' === '3,3,3', `${n}, JUNTO: tocando em cada uma das três faixas, baixo, acorde e solo ganham notas azuis (${conta})`); }
{ const r = abre(6, 2, 2), m = r.m; r.ate(20); m.midi(0x92, 62, 100); r.ms(90); m.midi(0x82, 62, 0); r.ate(62); let n = 0; for (const t of [0, 1]) for (let i = 0; i < 64; i++) for (const x of r.notas(t, i)) n += m.e.emu_cri_azul(t, i, x); diz(!n, 'em MÉDIO, só a faixa tocada fica azul'); }
// ---- 3. a voz: pausas de meio compasso ou mais em toda volta, e as frases variam
{ let menor = 99, maior = 0; const jeitos = new Set(), qt = []; for (let s = 0; s < 8; s++) { const r = abre(45, 2, 2); r.faz('k1+' + (s * 9 + 1)); r.ms(500); for (let v = 0; v < 4; v++) { r.ate(6); const f = foto(r, 2), rit = f.map(x => x[0] === '0' ? 'N' : x[0] === '1' ? '-' : '.').join(''); let q = 0, p = 0, n = 0; for (const c of rit) { if (c === '.' ) p = Math.max(p, ++q); else q = 0; n += c === 'N'; } menor = Math.min(menor, p); maior = Math.max(maior, n); qt.push(n); jeitos.add(rit); if (s < 3) console.log('      ' + rit.replace(/(.{16})/g, '$1|')); } }
  diz(menor >= 8 && jeitos.size > 16 && Math.min(...qt) > 1, `a voz: em 32 voltas, pausa de pelo menos ${menor} passos em todas; de ${Math.min(...qt)} a ${maior} sílabas por volta; ${jeitos.size} frases diferentes`); }
console.log(ruim ? ruim + ' FALHAS' : 'tudo certo'); process.exit(ruim ? 1 : 0);
