// SPDX-License-Identifier: GPL-3.0-only
// RainFM: sem o PARTY (saiu na etapa 14, a pedido). GLO tem 3 páginas; o que a etapa 13 guardou com o PARTY ligado abre e toca todas as faixas; o
// som é o da etapa 13 com ele desligado, amostra por amostra. E o guarda-chuva que fecha com volume 0 em GLO 1, que ficou.
//   node tests/retorno05_sem_party.mjs [arquivo.wasm]   sai 1 se algo falhar
import fs from 'fs'; import path from 'path'; import { fileURLToPath } from 'url'; import { Roda } from '../emulador/foto.mjs';
const AQUI = path.dirname(fileURLToPath(import.meta.url)), W = process.argv[2] || AQUI + '/../build/chuvafm.wasm', V13 = AQUI + '/../_etapas/0.5-etapa13/chuvafm-0.5-etapa13.wasm';
let ruim = 0; const diz = (ok, o) => { if (!ok) ruim++; console.log(ok ? 'ok   ' : 'FALHA', o); };
const novo = (w, ...a) => { const r = new Roda(w); r.ms(600); for (const x of a) r.faz(x); return r; }, tela = r => r.m.tela().slice(), CAL = [0, 1, 2, 3], CZR = -1;
const toca = r => { for (let i = 0; i < 4 && !r.m.le('toca'); i++) r.faz('play'), r.ms(400); return r; }, criador = (w, est, ...a) => { const r = novo(w, 'home', 'home', '900ms', ...(est ? ['select+' + est, '700ms'] : [])); toca(r); for (const x of a) r.faz(x); return r; };
const poe = (r, l) => l.forEach((v, k) => r.m.e.emu_party(k, v)), grava = (r, ms) => { r.som = []; r.ms(ms); const s = Buffer.concat(r.som.map(a => Buffer.from(a.buffer))); r.som = null; return s; };
const pico = b => { let p = 0; for (let i = 0; i < b.length; i += 4) p = Math.max(p, Math.abs(b.readFloatLE(i))); return p; };

// ---- 1. as páginas e a AJUDA
{ const r = novo(W), v = []; for (let i = 0; i < 5; i++) { r.faz('glo'); v.push(r.m.titulo()); } diz(v.join() === 'MIXER,GLOBAL,SPLIT,MIXER,GLOBAL' && r.m.le('pagN') === 3, `GLO: ${v.join(' ')}; ${r.m.le('pagN')} páginas`);
  const b = fs.readFileSync(W); diz(!b.includes('PARTY') && !b.includes('REVEZA') && !b.includes('SE REVEZAM'), 'nenhum texto do PARTY ficou, nem na AJUDA'); diz(!r.m.e.emu_party, 'nem a porta dele no emulador'); }

// ---- 2. o mesmo som da etapa 13 com ele desligado
if (fs.existsSync(V13)) { for (const est of [0, 6, 15, 22, 36, 42]) { const s = [W, V13].map(w => grava(criador(w, est), 12000)); diz(s[0].equals(s[1]) && pico(s[0]) > .05, `estilo ${est}: 12 s do criador iguais aos da etapa 13 com TODAS (pico ${pico(s[0]).toFixed(2)})`); }
  { const f = w => { const r = criador(w, 6); r.som = []; r.faz('faixa:1'); for (const x of ['300ms', 'glo_', 'w5', '900ms', 'w5', 'w0', '900ms', 'w0', '-glo', 'faixa:3', 'w0', 'w2', 'play', '500ms', 'play', '2000ms']) r.faz(x); return Buffer.concat(r.som.map(a => Buffer.from(a.buffer))); }; const [a, b] = [W, V13].map(f); diz(a.equals(b), 'SOLO, CALAR, tambores, PARAR e TOCAR por cima do criador: iguais também (a tecla nas outras faixas mudou na 1.21: retorno08_junto)'); }

  // ---- 3. o que a etapa 13 guardou com o PARTY ligado
  for (const l of [[0, 0, 0, 0], [0, 3, 1, 0], [1, 2, 4, 1], [2, 1, 3, 0], [3, 0, 2, 0]]) for (const tocando of [0, 1]) { const g = criador(V13, 6), f0 = [3, 0, 2, 0]; poe(g, l); g.ms(2500); const desc = g.m.e.emu_party(4, -1); if (!tocando) { g.faz('play'); g.ms(3000); } const f = g.m.flash(); poe(g, f0); const fT = g.m.flash();
    const abre = (w, fl, tudo) => { const z = new Roda(w); z.m.nasce(fl); z.m.comeca(); z.ms(900); if (tudo) poe(z, f0); toca(z); return z; }, a = abre(W, f), b = abre(V13, f, 1), sa = grava(a, 9000), sb = grava(b, 9000);
    const por = CAL.map(t => { const z = abre(W, f); CAL.forEach(i => i !== t && z.m.poe('P_MUTE', 1, i)); z.ms(1500); return pico(grava(z, 6000)); });
    diz(sa.equals(sb) && a.m.le('solo') === 0 && CAL.every(t => !a.m.val('P_MUTE', t)) && por.every(p => p > .005), `guardado ${tocando ? 'tocando' : 'parado'} com PARTY ${l} (descansavam ${desc.toString(2)}): abre e toca as quatro (${por.map(p => p.toFixed(2))}), igual à etapa 13 em TODAS`); }
  { const g = criador(V13, 6); poe(g, [0, 1, 0, 0]); for (const x of ['save_', 'w4', '500ms', '-save']) g.faz(x); g.faz('play'); g.ms(3000); const z = new Roda(W); z.m.nasce(g.m.flash()); z.m.comeca(); z.ms(900); const partes = z.m.le('prontas'); for (const x of ['save_', 'w0', '-save']) z.faz(x); toca(z); const p = CAL.map(t => { CAL.forEach(i => z.m.poe('P_MUTE', i !== t ? 1 : 0, i)); z.ms(1500); return pico(grava(z, 4000)); }); diz(partes === g.m.le('prontas') && p.every(x => x > .005), `uma PARTE guardada com PARTY toca as quatro (${p.map(x => x.toFixed(2))})`);
    if (z.m.le('toca')) z.faz('play'); for (let i = 0; i < 14 && z.m.titulo() !== 'TOOLS'; i++) z.faz('save'); z.faz('k4+1'); z.faz('k4+1'); diz(/NOVO \(/.test(z.m.aviso()), `e PROJETO NOVO funciona depois dele (${z.m.aviso()})`); }
  // o caminho de volta: a etapa 13 abre o que esta guarda, em TODAS
  { const g = criador(W, 6); g.faz('play'); g.ms(3000); const z = new Roda(V13); z.m.nasce(g.m.flash()); z.m.comeca(); z.ms(900); diz(CAL.map(k => z.m.e.emu_party(k, -1)).join() === '3,0,2,0', 'a etapa 13 abre o que esta guarda, em TODAS'); } }

// ---- 4. GLO 1 e GLO segurado: o guarda-chuva
{ // volume 0 fecha o guarda-chuva em GLO 1 e com GLO segurado; calada é pontilhado; as duas juntas, fechado e pontilhado
  const larg = (t, x, yb) => { let m = 0; for (let y = yb - 50; y < yb - 8; y++) { let a = 99, b = -99; for (let d = -29; d < 30; d++) if (t[y * 240 + x + d] && t[y * 240 + x + d] !== CZR) a = Math.min(a, d), b = Math.max(b, d); m = Math.max(m, b - a); } return m; };
  for (const [nome, abre, yb] of [['GLO 1', ['glo'], 160], ['GLO segurado', ['glo_'], 108]]) for (const f of CAL) { const r = criador(W, 0, ...abre), x = 30 + f * 60, p = v => f === 3 ? r.m.poe('G_DRLVL', v) : r.m.poe('P_LEVEL', v, f), cor = () => { const n = {}; for (let y = yb - 60; y < yb - 8; y++) for (let d = -28; d < 29; d++) { const c = tela(r)[y * 240 + x + d]; n[c] = (n[c] || 0) + 1; } return n; }; r.faz('play'); r.faz('-glo'); r.faz('faixa:' + (f + 1) % 4); if (nome === 'GLO 1') { while (r.m.titulo() !== 'MIXER') r.faz('glo'); } else r.faz('glo_'); r.ms(1700);
    p(90); r.ms(900); const a = larg(tela(r), x, yb - 50); p(0); const l = []; for (let i = 0; i < 24; i++) r.ms(20), l.push(larg(tela(r), x, yb)); r.ms(900); const c0 = cor(), z = larg(tela(r), x, yb), s1 = tela(r); r.ms(400); const s2 = tela(r); let mexe = 0; for (let y = 24; y < yb; y++) for (let d = -28; d < 29; d++) mexe += s1[y * 240 + x + d] !== s2[y * 240 + x + d]; p(90); const v = []; for (let i = 0; i < 12; i++) r.ms(20), v.push(larg(tela(r), x, yb - 50)); r.ms(900);
    r.m.poe('P_MUTE', 1, f); r.ms(900); const cm = cor(); p(0); r.ms(900); const cz = cor(); r.faz('-glo'); r.faz('faixa:' + f); if (yb < 160) r.faz('glo_'); r.ms(2600); const az = cor()[0x21f] || 0; const so = n => Object.keys(n).filter(c => +c && +c !== 0xffff && +c !== 0x21f).reduce((q, c) => q + n[c], 0);
    diz(z <= 14 && l.some(q => q > 14 && q < 48) && !mexe && (c0[0xffff] || 0) > 80 && so(cm) > 100 && !(cm[0xffff] > 20) && so(cz) > 20 && so(cz) < so(cm) / 2 && !(cz[0xffff] > 20) && az > 20, `${nome}, ${['FAIXA 1', 'FAIXA 2', 'FAIXA 3', 'BATERIA'][f]}: em 0 fecha macio (${l.slice(0, 8)} .. ${z}), branco e sem um pingo (${mexe}); calada ${so(cm)} pontos cinza, calada em 0 ${so(cz)}, escolhida ${az} azuis`); } }
{ const r = criador(W, 0, 'glo', '1700ms');
  const az = (t, x0) => { let n = 0; for (let y = 20; y < 158; y++) for (let x = x0; x < x0 + 60; x++) n += t[y * 240 + x] === 0x21f; return n; }; const b = []; for (const f of CAL) { r.faz('faixa:' + f); r.ms(2600); const t = tela(r); b.push(CAL.findIndex(i => az(t, i * 60) > 20) === f && CAL.filter(i => az(t, i * 60)).length === 1); } diz(b.every(Boolean), 'só a faixa escolhida é azul'); }
console.log(ruim ? `${ruim} FALHAS` : 'tudo certo'); process.exit(ruim ? 1 : 0);
