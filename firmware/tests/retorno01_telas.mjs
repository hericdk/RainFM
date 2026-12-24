// SPDX-License-Identifier: GPL-3.0-only
// chuvaFM: o retorno de 17/12 sobre as telas (ENV, pedal, baixos, SEQ, kits, menu, ajuda). Só pelos botões, olhando a tela.
//   node tests/retorno01_telas.mjs [wasm]
import path from 'path'; import { fileURLToPath } from 'url'; import { Roda } from '../emulador/foto.mjs';
const W = process.argv[2] || path.dirname(fileURLToPath(import.meta.url)) + '/../build/chuvafm.wasm', AZUL = 0x21f, CINZA = 0x73ae;
let ruim = 0; const ok = (n, c, v = '') => { console.log(c ? 'ok  ' : 'RUIM', n, v); if (!c) ruim++; };
const nova = (...a) => { const r = new Roda(W); a.forEach(x => r.faz(x)); return r; }, foto = r => r.m.tela().slice();
const conta = (t, x0, y0, x1, y1, f) => { let n = 0; for (let y = y0; y < y1; y++) for (let x = x0; x < x1; x++) if (f(t[y * 240 + x], y * 240 + x)) n++; return n; };
const muda = (a, b, x0 = 0, y0 = 14, x1 = 240, y1 = 172) => conta(a, x0, y0, x1, y1, (c, i) => c !== b[i]);
{ // defeito 3: RITMO muda o desenho, nas duas páginas do ENV
  const r = nova('env', 'P_SUS=80', '1600ms'), a = foto(r); r.faz('P_ESYNC=1'); r.faz('100ms'); ok('RITMO muda a curva na página 1', muda(a, foto(r)) > 1500, muda(a, foto(r)));
  r.faz('P_ESYNC=0'); r.faz('select+1'); r.faz('k4-1'); r.faz('1600ms'); const b = foto(r); r.faz('k4+1'); r.faz('1600ms'); ok('girar RITMO muda a tela', muda(b, foto(r)) > 1500, muda(b, foto(r))); }
{ // defeito 4: SECO e MOLHADO sempre, iguais com ou sem pedal
  const lab = t => [conta(t, 10, 134, 112, 152, c => c === 0xffff), conta(t, 130, 134, 236, 152, c => c === 0xffff)], r = nova('fx'); let n = 0;
  while (r.m.titulo() !== 'INSERT 2' && n++ < 20) r.faz('select+1');
  r.faz('1600ms'); const a = lab(foto(r)); for (const [t, m] of [[0, 0], [0, 127], [3, 0], [5, 64], [7, 127]]) { r.faz('P_ITYPE=' + t); r.faz('P_IMIX=' + m); r.faz('300ms'); const l = lab(foto(r)); ok(`SECO e MOLHADO com tipo ${t}, mistura ${m}`, l[0] > 40 && l[1] > 60 && l[0] === a[0] && l[1] === a[1], l.join()); } }
{ // ENV: o ponto corre com a tecla apertada e depois de solta
  const r = nova('env', 'P_ATK=60', 'P_SUS=90', 'P_REL=90', '1600ms'), p = foto(r); r.faz('w3_'); r.faz('80ms'); const a = foto(r); r.faz('500ms'); const b = foto(r); r.faz('-w3'); r.faz('100ms'); const c = foto(r);
  const az = t => conta(t, 0, 18, 240, 170, v => v === AZUL); ok('rastro da nota cresce e continua depois de solta', az(p) === 0 && az(a) > 40 && az(b) > az(a) && az(c) > az(b), [az(p), az(a), az(b), az(c)].join()); }
{ // trocar de som não põe tira em cima
  const r = nova('1600ms'); let tira = 0; for (let i = 0; i < 60; i++) { r.faz('presets+1'); if (conta(foto(r), 0, 22, 240, 23, c => c === CINZA) > 200) tira++; } ok('trocar de som sem tira em cima', !tira, tira); }
{ // SEQ: a segunda página mostra mais colunas, nas notas e na bateria
  const r = nova(); [[0, 48], [4, 52], [8, 55], [12, 60]].forEach(([i, n]) => r.m.e.emu_nota_set(0, i, n, 1)); r.faz('seq'); r.faz('1600ms'); const a = foto(r); r.faz('select+1'); r.faz('1600ms'); ok('NOTAS 2 é outra tela', muda(a, foto(r)) > 200);
  for (const x of ['home', 'faixa:3', 'seq', 'seq_', 'w0', 'w4', 'w8', '-seq', '1600ms']) r.faz(x); const b = foto(r); r.faz('select+1'); r.faz('1600ms'); ok('GRADE 2 é outra tela', muda(b, foto(r)) > 800); }
{ // HOME 2: um desenho por grupo, e os kits são diferentes
  const r = nova('home', '1600ms'), g = []; for (let i = 0; i < 8; i++) { g.push(foto(r)); r.faz('select+1'); r.faz('200ms'); } let p = 1e9; for (let i = 1; i < 8; i++) p = Math.min(p, muda(g[i - 1], g[i], 0, 30)); ok('HOME 2 muda com o grupo', p > 1500, p);
  r.faz('faixa:3'); r.faz('1600ms'); const k = []; r.faz('presets-99'); for (let i = 0; i < 30; i++) { k.push(foto(r)); r.faz('presets+1'); r.faz('60ms'); } let q = 1e9; for (let i = 1; i < 30; i++) q = Math.min(q, muda(k[i - 1], k[i], 0, 26)); ok('kits vizinhos com desenho diferente', q > 20, q); }
{ // AJUDA: pelo menu; cada botão abre o seu capítulo; HOME sai
  const r = nova('1600ms'), casa = foto(r); r.faz('home_'); r.faz('900ms'); r.faz('-home'); r.faz('presets-9'); r.faz('oct+'); r.faz('200ms'); const cab = t => conta(t, 4, 3, 160, 27, c => c === AZUL), v = new Set(), aberta = t => [32 * 240 + 4, 100 * 240 + 4, 100 * 240 + 127, 155 * 240 + 127].every(i => t[i] === 0xffff);   /* (0.5, etapa 2b: a cabeça azul virou a grade de botões; a moldura da miniatura continua) */ ok('AJUDA abre pelo menu', aberta(foto(r)));
  for (const b of ['play', 'rec', 'save', 'seq', 'arp', 'fx', 'sel', 'env', 'lfo', 'edit', 'glo', 'k1+1', 'algorithm+1', 'presets+1']) { r.faz(b); r.faz('150ms'); const t = foto(r); if (!aberta(t)) ok('capítulo de ' + b, false); v.add(String(t.slice(0, 45 * 240))); }
  ok('14 toques, 14 telas com cabeça diferente (etapa 14: OCT- volta ao menu e OCT+ não faz nada: retorno05_ajuda)', v.size === 14, v.size); ok('nada tocou nem gravou', !r.m.le('toca') && !r.m.le('rec') && r.m.le('faixa') === 0);
  for (let i = 0; i < 80; i++) { r.faz('select+1'); if (!aberta(foto(r))) { ok('página ' + i, false); break; } } r.faz('home'); r.faz('1800ms'); ok('HOME sai da ajuda', !aberta(foto(r))); }
process.exit(ruim ? 1 : 0);
