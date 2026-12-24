// SPDX-License-Identifier: GPL-3.0-only
// RainFM, etapa 15: a cena do criador anda sozinha com a música parada, segue de onde está no PLAY e ao parar, e nada mais muda.
//   node tests/retorno05_criador_animado.mjs [arquivo.wasm]   sai 1 se algo falhar (a etapa 14 falha: lá a cena congela)
import fs from 'fs'; import path from 'path'; import { fileURLToPath } from 'url'; import { Roda } from '../emulador/foto.mjs';
const AQUI = path.dirname(fileURLToPath(import.meta.url)), W = process.argv[2] || AQUI + '/../build/chuvafm.wasm', V14 = AQUI + '/../_etapas/0.5-etapa14/chuvafm-0.5-etapa14.wasm';
let ruim = 0; const diz = (ok, o) => { if (!ok) ruim++; console.log(ok ? 'ok   ' : 'FALHA', o); }, Y0 = 26, Y1 = 128;
const abre = (e, w = W) => { const r = new Roda(w); r.ms(600); for (const x of ['home', 'home', '900ms', ...(e ? ['select+' + e, '700ms'] : [])]) r.faz(x); return r; };
const cena = (r, v = -1) => r.m.e.emu_cena ? r.m.e.emu_cena(v) : 0, toca = r => { r.faz('play'); r.ms(300); r.faz('play'); };
// os quadros de um trecho: quantos mudaram na cena, quantos pontos mudaram fora dela, e o maior intervalo sem mudar
const olha = (r, ms, y0 = Y0, y1 = Y1, x1 = 240, tudo = 0) => { let a = null, q = 0, mud = 0, fora = 0, seg = 0, pior = 0; r.aoQuadro = () => { const t = r.m.tela(); if (a) { let n = 0; for (let k = 0; k < 57600; k++) if (t[k] !== a[k]) { const y = k / 240 | 0; if (y >= y0 && y < y1 && k % 240 < x1) n++; else if (tudo || y < Y0 || y >= Y1) fora++; }
    q++; if (n) mud++, seg = 0; else pior = Math.max(pior, ++seg); } a = t.slice(); }; r.ms(ms); r.aoQuadro = null; return { q, mud, fora, pior }; };

// ---- 1. parada, a cena se mexe nos 45 estilos, e só ela
{ const r = abre(0), mal = [], fora = [], l = () => JSON.stringify(r.m.luzes()), ap = []; let min = 1;
  for (let e = 0; e < 45; e++) { r.ms(700); const a = l(), o = olha(r, 1500, Y0, Y1, 240, 1); if (l() !== a) ap.push(e + 1); if (o.pior > 3 || r.m.le('toca')) mal.push(e + 1); if (o.fora) fora.push(e + 1); min = Math.min(min, o.mud / o.q); r.faz('select+1'); }
  diz(!mal.length, `parada, a cena anda nos 45 estilos (o que menos muda: ${Math.round(min * 100)}% dos quadros)` + (mal.length ? ' · congela em ' + mal : ''));
  diz(!fora.length && !ap.length, 'e só ela: nome, número, rodapé, legenda, faixas e luzes ficam como estão' + (fora.length + ap.length ? ` · ${fora} luz ${ap}` : '')); }
// o paredão: as caixas pulsam, além dos pingos
{ const r = abre(21); let a = null, n = 0, q = 0; r.aoQuadro = () => { const t = r.m.tela(); let s = ''; for (let y = 96; y < 111; y++) for (let x = 38; x < 53; x++) s += t[y * 240 + x] === 0x21f ? 1 : 0; if (a !== null && s !== a) n++; a = s; q++; }; r.ms(3000); r.aoQuadro = null; diz(n > 6, `no paredão, os cones pulsam no tempo mesmo parados (${n} mudanças em ${q} quadros)`); }
// com a pergunta na tela, ao abrir, depois de parar
{ const r = abre(8); r.faz('play'); r.ms(200); const p = olha(r, 1200, 92), n = !r.m.le('toca'); r.faz('play'); r.ms(2500); const t = r.m.le('toca'); r.faz('play'); r.ms(1200); const d = olha(r, 1500); diz(n && p.mud > p.q * .8 && !p.fora && t && !r.m.le('toca') && d.mud > d.q * .8, `anda com a pergunta na tela (${p.mud} de ${p.q}) e depois de parar (${d.mud} de ${d.q}); ainda são dois PLAY`); }

// ---- 2. PLAY e parar: a cena nunca volta para trás nem salta, e tocando fica presa à música
{ const mal = [], solta = []; let maior = 0; for (const [e, ms] of [[0, 2100], [16, 2700], [21, 3333], [30, 1234], [37, 2500], [40, 1777]]) {
    const r = abre(e); r.ms(ms); const v = []; r.aoQuadro = () => v.push(cena(r)); toca(r); r.ms(3000); r.faz('play'); r.ms(900); r.faz('play'); r.ms(200); r.faz('play'); r.ms(3500); r.aoQuadro = null;
    const d = v.slice(1).map((x, i) => x - v[i]); if (Math.min(...d) < 1) mal.push(e + 1); maior = Math.max(maior, ...d);
    const a = [0, 1].map(z => { const q = abre(e); q.ms(ms); toca(q); q.ms(5000); if (z) cena(q, 0); q.ms(500); return cena(q); }); if ((a[0] - a[1]) % 4096 || !a[0]) solta.push(e + 1); }       // (igual à de quem nunca andou parada)
  diz(!mal.length && maior < 400, `no PLAY, ao parar e no PLAY de novo, a cena só anda para a frente, no máximo ${maior} de 1024 por quadro` + (mal.length ? ' · parou ou voltou em ' + mal : ''));
  diz(!solta.length, 'tocando, ela fica presa à música, a compassos inteiros dela' + (solta.length ? ' · não em ' + solta : '')); }

// ---- 3. o andamento: a 60, um tempo por segundo; a 180, três; sem perder a sobra
{ const v = [60, 97, 180].map(b => { const r = abre(3); r.m.poe('G_BPM', b); r.ms(200); const a = cena(r); r.ms(10000); return (cena(r) - a) / (b / 6 * 1024); }); diz(v.every(x => Math.abs(x - 1) < .01), 'parada, ela anda no andamento: ' + v.map(x => (x * 100).toFixed(1) + '%').join(', ') + ' do esperado a 60, 97 e 180'); }

// ---- 4. o som é amostra por amostra o da etapa 14, parado e tocando
if (fs.existsSync(V14)) { const L = ['2000ms', 'select+4', 'play', '500ms', 'play', '2500ms', 'w3', 'play', '1500ms', 'select+17', 'play', '900ms', 'play', '1500ms', 'play', '800ms'], v = [W, V14].map(w => { const r = abre(3, w); r.som = []; for (const x of L) r.faz(x); return r.som.flatMap(a => [...a]); });
  let d = 0; for (let i = 0; i < v[0].length; i++) d += v[0][i] !== v[1][i]; diz(!d && v[0].length === v[1].length, `o som é o mesmo da etapa 14, parado e tocando (${v[0].length} amostras, ${d} diferentes)`); }

// ---- 5. a miniatura da AJUDA também anda, e os textos dela são os mesmos
{ const S = fs.readFileSync(AQUI + '/../firmware/src/tela_ajuda.c', 'utf8'), i0 = S.indexOf('AJ_PAG[] = {'), P = [...S.slice(i0, S.indexOf('};', i0)).matchAll(/AJ\(\w+, \w+, ([^)]+)\)/g)].map(m => m[1]), k0 = P.indexOf('AJ_CRIA');
  const aj = w => { const r = new Roda(w); r.ms(600); for (const x of ['som:1:0', 'home_', '900ms', '-home', 'k1+1', '300ms']) r.faz(x); return r; }, a = aj(W), b = fs.existsSync(V14) ? aj(V14) : null; let o = null; const novas = [], velhas = new Set(), chave = r => { const t = r.m.tela().slice(); for (let k = 0; k < 57600; k++) if (k >= 228 * 240 || (k % 240 < 128 && k >= 32 * 240 && k < 156 * 240)) t[k] = 0; return Buffer.from(t.buffer, t.byteOffset, t.byteLength).toString('latin1'); };
  for (let i = 0; i < P.length; i++) { if (b) { novas.push(chave(a)); velhas.add(chave(b)); }
    if (i === k0) { o = olha(a, 1500, 46, 98, 128); if (b) b.ms(1500); } a.faz('select+1'); if (b) b.faz('select+1'); }
  diz(o && o.mud > o.q * .5, `na AJUDA, a miniatura do criador também anda (${o.mud} de ${o.q} quadros)`);
  if (b) { const m = novas.map((x, i) => velhas.has(x) ? 0 : i + 1).filter(x => x); diz(m + '' === '39,41,42,73', `e os textos dela, com o dicionário, são ponto a ponto os da etapa 14 nas ${P.length} páginas, menos as da 1.0 (${m})`); } }
console.log(ruim ? `${ruim} FALHAS` : 'tudo certo'); process.exit(ruim ? 1 : 0);
