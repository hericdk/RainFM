#!/usr/bin/env node
/* SPDX-License-Identifier: GPL-3.0-only
 * RainFM 0.5: teclas e arpejo. node tests/retorno05_teclas_arpejo.mjs [firmware.wasm] [so=167,169]   (no firmware anterior, falha) */
import path from 'node:path'; import { fileURLToPath } from 'node:url'; import { Roda } from '../emulador/foto.mjs';
const AQUI = path.dirname(fileURLToPath(import.meta.url)), W = process.argv.slice(2).find(a => a.endsWith('.wasm') && !a.startsWith('base=')) || AQUI + '/../build/chuvafm.wasm', SO = (process.argv.find(a => a.startsWith('so=')) || '').slice(3).split(',').filter(Boolean);
const BASE = (process.argv.find(a => a.startsWith('base=')) || '').slice(5) || W; let ruim = 0, item = ''; const diz = (c, m) => { if (!c) ruim++; console.log(c ? 'ok   ' : 'RUIM ', item, m); };
const pede = async (n, f) => { if (SO.length && !SO.includes(n)) return; item = n; try { await f(); } catch (e) { diz(false, 'erro: ' + e.message); } };
const novo = (...a) => { const r = new Roda(W); r.faz('home'); r.ms(60); for (const x of a) { r.faz(x); r.ms(40); } return r; };
const faixa = (r, t) => Array.from({ length: 64 }, (_, i) => [0, 1, 2, 3, 4, 5, 6, 7].map(q => r.m.passo(t, i, q))).join('|');

await pede('167', () => {
  // dois aparelhos iguais, a mesma música; num deles a pessoa toca
  const cria = f => { const r = new Roda(W); for (const x of ['home', 'home', '200ms', 'faixa:' + f, 'k1-999', '700ms', 'play', '200ms', 'play', '700ms']) r.faz(x); return r; };
  for (const [f, nome] of [[0, 'BAIXO'], [1, 'ACORDE'], [2, 'SOLO'], [3, 'BATERIA']]) {
    const a = cria(f), b = cria(f); if (faixa(a, 0) !== faixa(b, 0)) return diz(false, 'as duas não começam iguais'); let fora = 0, dela = 0, tom = 0;
    for (let i = 0; i < 260; i++) {
      if (i === 6 || i === 30 || i === 47) b.m.aperta(['w3', 'w8', 'w5'][i % 3], true); if (i === 9 || i === 33 || i === 50) b.m.aperta(['w3', 'w8', 'w5'][(i - 3) % 3], false);
      a.ms(100); b.ms(100); for (let t = 0; t < 4; t++) if (t !== f && faixa(a, t) !== faixa(b, t)) fora++; if (faixa(a, f) !== faixa(b, f)) dela++;
      if (['P_ROOT', 'P_SCALE'].some(p => a.m.val(p, 0) !== b.m.val(p, 0))) tom++;
    }
    diz(!fora && !tom && dela > 150, `criador, ${nome} escolhida: as notas tocadas entram nela (${dela} de 260 olhadas) e as outras três e o tom não mudam (${fora} e ${tom} diferenças)`);
  }
  { const r = cria(2), s0 = r.m.le('vozes'); r.m.aperta('w4', true); r.ms(12); const k = r.m.luzes(); diz(r.m.le('tecla') > 0 || r.m.le('vozes') > s0, 'a tecla soa na hora'); r.m.aperta('w4', false); }
  { const r = cria(2), p = faixa(r, 2); r.faz('sel'); r.faz('w4'); r.ms(900); diz(r.m.le('toca') && faixa(r, 2) === p, 'faixa travada: a tecla só soa'); }
  { const r = cria(2); r.faz('play'); r.ms(200); const p = faixa(r, 2); r.faz('w4'); r.ms(300); diz(faixa(r, 2) === p, 'parada: a tecla só soa'); }
  { const a = cria(2), b = cria(2); b.faz('w4'); b.ms(600); a.ms(b.t !== undefined ? 0 : 0); const com = faixa(b, 2); b.faz('edit_'); b.faz('oct-'); const m = b.m.aviso(); b.faz('-edit'); diz(com !== faixa(b, 2) && /NOTAS SA.+RAM/.test(m), 'EDIT + OCT-: as notas dela saem da faixa (' + m + ')'); }
});

await pede('169', () => {
  const FX = ['P_DIST', 'P_CHOR', 'P_DLY', 'P_REV', 'P_SLCR', 'P_SLPAT', 'P_SLRATE', 'P_SLDEPTH', 'P_ITYPE', 'P_IA', 'P_IB', 'P_IC', 'P_IMIX'], ve = (r, l = FX) => l.map(p => r.m.val(p, 0)).join();
  const troca = (r, n) => { for (let i = 0; i < n; i++) { r.faz('presets+1'); r.ms(120); } };
  // limpo: quantos sons seguidos trazem os seus próprios efeitos, e quais são
  const dele = Array.from({ length: 9 }, (_, i) => { const r = novo('som:0:0', 'arp'); troca(r, i); return [r.m.somDe(0), ve(r)]; });
  { const r = novo('som:0:0', 'arp', 'k1+1', 'P_DIST=70'), q = []; for (let i = 0; i < 9; i++) { if (i) troca(r, 1); q.push(r.m.val('P_DIST', 0) === 70 && ve(r).split(',').slice(1).join() === dele[i][1].split(',').slice(1).join()); }
    diz(q.every(Boolean), `ARP ligado, DIST mexido: fica em ${q.filter(Boolean).length} de 9 sons; o que ninguém mexeu (SALA, ECO...) vem com cada som`); }
  { const r = novo('som:0:0', 'P_ITYPE=3', 'P_IA=99', 'P_SLCR=2', 'P_SLPAT=5'), a = ve(r, FX.slice(4)); r.faz('home'); r.faz('home'); troca(r, 3); diz(ve(r, FX.slice(4)) === a, 'PEDAL e FATIADOR vão inteiros, também fora do ARP (HOME 2)'); }
  { const r = novo('som:0:0', 'P_REV=5'); troca(r, 4); const x = r.m.val('P_REV', 0); r.faz('edit_'); r.faz('fx_'); r.ms(1300); r.faz('-fx'); r.faz('-edit'); r.ms(100); const y = ve(r); troca(r, 1); diz(x === 5 && y === dele[4][1] && ve(r) === dele[5][1], 'EDIT + FX limpa para os efeitos do som novo, e daí em diante eles são do som outra vez'); }
  { const r = novo('som:0:0', 'P_LRATE=99', 'P_ATK=77'); troca(r, 2); diz(r.m.val('P_LRATE', 0) !== 99 && r.m.val('P_ATK', 0) !== 77, 'LFO e ENV continuam sendo do som'); }
  { const r = novo('som:0:0', 'arp', 'k1+1', 'k2+2', 'k3+1'), a = ve(r, ['P_AMODE', 'P_ARATE', 'P_AOCT']); troca(r, 3); diz(ve(r, ['P_AMODE', 'P_ARATE', 'P_AOCT']) === a, 'os ajustes do ARP ficam, como antes'); }
});

// o recado: legível com EDIT ainda segurado, e o que EDIT + OCT- traz de volta
const topo = (r, y0 = 0, y1 = 22) => { const t = r.m.tela(); let n = 0; for (let i = y0 * 240; i < y1 * 240; i++) n += t[i] === 0xffff; return n; };
await pede('174', () => {
  const casos = [['SEL', ['sel'], 'sel', 'P_SCALE', 3], ['ENV', ['env'], 'env', 'P_ATK', 40], ['LFO', ['lfo'], 'lfo', 'P_LRATE', 90], ['VCO em FX', ['fx'], 'fx', 'P_E3', 3], ['VCF em FX', ['fx', 'fx'], 'fx', 'P_ED_FLT', 33],
    ['EFEITOS', ['fx', 'fx', 'fx', 'fx', 'fx', 'fx'], 'fx', 'P_DIST', 44], ['DLY', ['fx', 'fx', 'fx'], 'fx', 'G_DFDBK', 99]];
  for (const [nome, vai, bt, id, v] of casos) {
    const r = novo('som:1:0'), g = id[0] === 'G'; r.faz('home'); r.faz('home'); r.faz('home'); for (const b of vai) r.faz(b); r.ms(200); const a = r.m.val(id, 0); r.faz(id + '=' + v); const b = r.m.val(id, 0), n = [], volta = () => { r.faz('edit_'); r.faz('oct-'); const m = r.m.aviso(); r.faz('-edit'); r.ms(100); return m; };
    r.faz('edit_'); r.ms(100); r.faz(bt); for (let i = 0; i < 13; i++) { r.ms(100); n.push(/^EFEITO LIMPO/.test(r.m.aviso()) && topo(r) > 60); } r.faz('-edit'); r.ms(400); const c = r.m.val(id, 0), mv = volta(), d = r.m.val(id, 0);
    r.faz(id + '=' + a); r.ms(50); r.faz('edit_'); r.faz(bt); r.faz('-edit'); r.ms(700); r.faz('edit_'); r.faz(bt); const m2 = r.m.aviso(); r.faz('-edit');
    diz(a !== b && n.every(Boolean) && c === a && d === b && /DE VOLTA/.test(mv) && /ESTAVA LIMPO/.test(m2), `${nome}: EFEITO LIMPO por ${n.filter(Boolean).length / 10} s com EDIT segurado; ${b} -> ${c}; OCT- traz de volta (${d}); de novo, JÁ ESTAVA LIMPO` + (n.every(Boolean) ? '' : ' [' + r.m.aviso() + ' ' + m2 + ']'));
  }
  { const r = novo('som:1:0', 'P_DIST=40'); r.faz('edit_'); r.faz('fx_'); r.ms(1300); diz(/EFEITOS DA FAIXA LIMPOS/.test(r.m.aviso()) && r.m.val('P_DIST', 0) !== 40, 'EDIT + FX por 1 s: EFEITOS DA FAIXA LIMPOS'); }
  { const r = novo('som:1:0'); r.faz('fx'); while (r.m.titulo() !== 'ORBIT') r.faz('fx'); r.faz('k4+9'); const g = Array.from({ length: 60 }, (_, i) => r.m.e.emu_gp(i)) + ''; r.faz('edit_'); r.faz('fx'); r.faz('-edit'); r.ms(100); const t0 = r.m.tela().slice(); r.faz('k4+0'); diz(Array.from({ length: 60 }, (_, i) => r.m.e.emu_gp(i)) + '' === g && !(r.m.e.emu_mexida?.(9) ?? 1), 'ÓRBITA: a limpeza volta os quatro knobs dela (antes escrevia fora do lugar, na memória dos ajustes)'); }
});
const AZ = 0x21f, marcas = r => { const t = r.m.tela(), o = []; let i = 0; for (let x = 60; x < 200; x++) { const c = t[7 * 240 + x]; if (c !== i) { if (c) o.push([c === AZ, 0]); i = c; } if (c) o[o.length - 1][1]++; } return o; };
await pede('172', () => {
  for (const [nome, bt, n, giro] of [['SEL', 'sel', 0, 'k2+2'], ['SEL 2 (acorde)', 'sel', 2, 'k1+3'], ['ENV', 'env', 0, 'k1+9'], ['ENV 2', 'env', 1, 'k2+9'], ['LFO', 'lfo', 0, 'k1+9'], ['LFO 3', 'lfo', 2, 'k2+9'], ['EDIT 1', 'edit', 0, 'k4-3'], ['VOICE', 'edit', 2, 'k2+9'], ['VCO', 'fx', 0, 'k4-3']]) {
    const r = novo('som:1:0'); for (let i = 0; i <= n; i++) r.faz(bt); r.ms(1800); const a = marcas(r); r.faz(giro); r.ms(1800); const b = marcas(r), larga = b.findIndex(x => x[1] > 8); r.faz(bt); r.ms(1800); const c = marcas(r);
    const back = giro.includes('+') ? giro.replace('+', '-') : giro.replace('-', '+'); for (let i = 1; i < a.length; i++) r.faz(bt); r.faz(back); r.ms(1800); const d = marcas(r);
    diz(a.length > 1 && a.every(x => !x[0]) && b[larga]?.[0] && b.filter(x => x[0]).length === 1 && c.filter(x => x[0]).length >= 1 && c.find(x => x[0])[1] < 8 && d.every(x => !x[0]), `${nome}: ${a.length} páginas; mexer deixa azul só a dela, larga quando aberta e curta de outra página; voltar ao valor apaga`);
  }
  { const r = novo(); let mal = []; for (const f of [0, 1, 2, 3]) { r.faz('faixa:' + f); r.ms(60); for (let i = 0; ; i++) { const v = r.m.e.emu_mexida(i); if (v < 0) break; if (v && i !== 5) mal.push(f + ':' + i); } } diz(!mal.length, 'aparelho novo, sem mexer em nada: nenhuma página azul, nas quatro faixas ' + mal); }
  { const r = novo('som:1:0'); let mal = []; for (let i = 0; i < 160; i++) { r.faz('presets+1'); r.ms(30); for (let p = 0; ; p++) { const v = r.m.e.emu_mexida(p); if (v < 0) break; if (v && p !== 5) mal.push(r.m.somDe(0) + ':' + p + ':' + (v >> 8)); } } diz(!mal.length, '160 sons, um atrás do outro: nenhum chega com página azul ' + mal.slice(0, 6)); }
});
await pede('173', () => {
  for (const [nome, id, v] of [['VCF: ABRE', 'P_ED_FLT', 50], ['VCF: ONDA', 'P_LD_FLT', 50], ['PEDAL: valor com o TIPO em NÃO', 'P_IA', 99], ['FATIADOR: DESENHO com o MODO em NÃO', 'P_SLPAT', 4]]) { const r = novo('som:1:0'); const n = i => { let q = 0; for (let p = 0; ; p++) { const x = r.m.e.emu_mexida(p); if (x < 0) return q; q += (x & 15) * (p >= 7 && p <= 18); } }, a = n(); r.faz(id + '=' + v); r.ms(60); diz(n() === a + 1, nome + ': conta como mudado'); }
  { const r = novo('som:1:0'); r.faz('fx'); while (r.m.titulo() !== 'VCF') r.faz('fx'); r.faz('k2+3'); r.ms(1800); const v = marcas(r); while (r.m.titulo() !== 'ORBIT') r.faz('fx'); r.faz('k2+9'); r.ms(1800); const o = marcas(r); diz(v.filter(x => x[0]).length === 1 && o.filter(x => x[0]).length === 2, 'ASSOBIO (VCF) e PEDRAS (ÓRBITA) também deixam a página azul'); }
});
await pede('175', () => {
  const cup = (r, i, y0 = 66, y1 = 160) => { const t = r.m.tela(); let a = 0, b = 0; for (let y = y0; y < y1; y++) for (let x = i * 60 + 4; x < i * 60 + 56; x++) { a += t[y * 240 + x] === AZ; b += t[y * 240 + x] === 0xffff; } return [a, b]; };
  for (const seg of [0, 1]) { const r = novo('som:1:0', 'glo'); r.ms(1500); const o = []; for (let f = 0; f < 4; f++) { if (!seg) { if (f) r.faz('algorithm+1'); } else { r.faz('-glo'); r.faz('home'); r.faz('faixa:' + f); r.ms(1500); r.faz('glo_'); r.ms(900); } r.ms(60); const c = [0, 1, 2, 3].map(i => seg ? cup(r, i, 36, 62) : cup(r, i)); o.push(c.every((x, i) => i === f ? x[0] > 250 && x[1] > 40 : x[0] < 20)); }
    diz(o.every(Boolean), `${seg ? 'GLO segurado' : 'GLO 1'}: azul só o guarda-chuva da faixa escolhida, ${seg ? '' : 'muda na hora com ela; '} os gomos e a água brancos continuam ${o}`); }
  { const r = novo('som:1:0', 'glo'); r.ms(1500); const a = cup(r, 0); r.faz('P_MUTE=1'); r.ms(300); const b = cup(r, 0); diz(b[0] > 100 && b[0] < a[0] * .7, `calada e escolhida: azul reticulado e mais baixo (${a[0]} -> ${b[0]} pontos)`); }
});

// as 27 teclas da esquerda para a direita, e as luzes: forte (2) e fraca (1)
const TEC = []; [0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26].forEach((n, i) => { TEC[n] = 'w' + i; }); [1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25].forEach((n, i) => { TEC[n] = 'b' + i; });
const luz = (r, v = 2) => { const l = r.m.luzes(); return TEC.map((k, i) => l[k] === v ? i : -1).filter(i => i >= 0); };
await pede('168', () => {
  { // a mesma escala de notas, uma por tempo, com a música tocando sozinha: a tecla certa, e só ela, e apaga
    const r = novo('som:1:0'), notas = [53, 60, 62, 65, 71, 79, 40, 30, 90]; notas.forEach((n, i) => r.m.e.emu_nota_set(0, i * 4, n, 2)); r.m.val && r.faz('P_SLEN=48'); r.faz('P_SLEN=64'); r.faz('play'); const viu = {}, demais = []; let apagou = 0;
    for (let q = 0; q < 700; q++) { r.ms(17); const l = luz(r); if (l.length > 1) demais.push(l); if (!l.length) apagou++; if (l.length === 1) { const i = r.m.le('passoFaixa0') ?? 0; viu[l[0]] = (viu[l[0]] || 0) + 1; } }
    const espera = notas.map(n => { while (n < 53) n += 12; while (n > 79) n -= 12; return n - 53; }), ok = [...new Set(espera)].every(k => viu[k] >= 4) && Object.keys(viu).every(k => espera.includes(+k));
    diz(ok && !demais.length && apagou > 50, `PLAY: cada nota acende só a sua tecla (${Object.keys(viu)}); fora do teclado, a mesma nota na oitava mais perto; entre as notas, apagada (${apagou} quadros)`); }
  { const r = novo('som:1:0'); r.faz('faixa:0'); r.m.e.emu_nota_set(1, 0, 60, 8); r.faz('play'); r.ms(300); const a = luz(r); r.faz('faixa:1'); r.ms(1500); let b = 0; for (let i = 0; i < 100; i++) { r.ms(30); b += luz(r).join() === '7'; } diz(!a.length && b > 15, 'só as notas da faixa escolhida'); }
  { const r = novo('som:1:0', 'P_AMODE=1', 'P_ARATE=2'); for (const k of ['w0', 'w4', 'w8']) r.m.aperta(k, true); r.ms(300); const s = [], fr = new Set(); let mais = 0; for (let i = 0; i < 160; i++) { r.ms(17); const l = luz(r); if (l.length > 1) mais++; if (l.length && s[s.length - 1] !== l[0]) s.push(l[0]); fr.add(luz(r, 1).join()); } const t = [0, 7, 14];
    diz(!mais && s.length > 6 && s.every((k, i) => t.includes(k) && (!i || t.indexOf(k) === (t.indexOf(s[i - 1]) + 1) % 3)) && [...fr].some(x => x.split(',').length >= 2), `arpejo: uma tecla forte por passo, na ordem (${s.slice(0, 8)}...), e as seguras ficam fracas`); for (const k of ['w0', 'w4', 'w8']) r.m.aperta(k, false); r.ms(500); diz(!luz(r).length && !luz(r, 1).length, 'soltar o acorde apaga tudo'); }
  { const r = novo('som:1:0', 'P_QUANT=1', 'P_SCALE=1'); r.m.e.emu_nota_set(0, 0, 60, 2); r.m.e.emu_nota_set(0, 8, 61, 2); r.faz('play'); let dois = 0; const v = new Set(); for (let i = 0; i < 200; i++) { r.ms(17); const l = luz(r); if (l.length > 1) dois++; l.forEach(x => v.add(x)); } diz(!dois && v.size === 2, `GUIA: uma tecla por nota (${[...v]}), também a que está fora da escala`); }
  { const r = novo('som:1:0'); r.faz('oct+'); r.ms(50); r.m.e.emu_nota_set(0, 0, 72, 4); r.faz('play'); r.ms(200); diz(luz(r).join() === '7', 'OCT +1: o dó 5 é a tecla do dó de baixo'); }
  { const r = novo('som:1:0', 'glo', 'glo', 'glo', 'k1+1', 'home'), m = r.m.le('maos'); r.ms(200); r.m.e.emu_nota_set(0, 0, 57, 2); r.m.e.emu_nota_set(0, 8, 76, 2); r.faz('play'); const v = new Set(); let dois = 0; for (let i = 0; i < 200; i++) { r.ms(17); const l = luz(r); dois += l.length > 1; l.forEach(x => v.add(x)); } diz(m && !dois && [...v].sort((a, b) => a - b).join() === '4,23', `DUAS MÃOS: a nota de cada lado acende a sua tecla (${[...v]})`); }
  { const r = novo('home_', '900ms', '-home', 'select+3', 'k1+3', '700ms', 'k2-3', 'k3-3', 'k4-9', 'home', '300ms', 'som:1:0', 'k4+5'), s = r.m.le('subir'); r.m.e.emu_nota_set(0, 0, 67, 4); r.faz('play'); r.ms(200); diz(s === 5 && luz(r).join() === '9', `SUBIR +${s}: o sol acende a tecla que toca o sol agora (${luz(r)})`); }
  { const r = new Roda(W); for (const x of ['home', 'home', '200ms', 'faixa:0', 'play', '200ms', 'play']) r.faz(x); let n = 0, m = 0; for (let i = 0; i < 300; i++) { r.ms(17); const l = luz(r); n += l.length > 0; m = Math.max(m, l.length); } diz(n > 80 && m <= 2, `criador, BAIXO escolhido (abaixo do teclado): as teclas acendem (${n} de 300 quadros)`); }
  { const r = novo('som:1:0'); r.m.e.emu_nota_set(0, 0, 60, 16); r.faz('play'); const v = []; for (const b of ['fx_', 'seq_', 'sel_', 'glo_', 'save_']) { r.ms(300); r.faz(b); r.ms(700); v.push(luz(r).join()); r.faz('-' + b.slice(0, -1)); } const q = new Roda(BASE); if (BASE) { q.faz('home'); q.ms(60); q.faz('som:1:0'); q.ms(40); q.m.e.emu_nota_set(0, 0, 60, 16); q.faz('play'); const w = []; for (const b of ['fx_', 'seq_', 'sel_', 'glo_', 'save_']) { q.ms(300); q.faz(b); q.ms(700); w.push(luz(q).join()); q.faz('-' + b.slice(0, -1)); } diz(v[0] === w[0] && v[1] === w[1] && v[4] === w[4], `botões segurados: as teclas mostram o mesmo de antes (FX, SEQ, SAVE)`); } }
});

await pede('170', () => {
  // as notas que o arpejo toca, uma por passo (a voz que começa), e a roda desenhada em cada volta
  const toca = (teclas, oit, passos, ...a) => { const r = novo('som:1:0', 'arp', 'P_AMODE=4', 'P_ARATE=2', 'P_AGATE=40', 'P_AOCT=' + oit, ...a); for (const k of teclas) r.m.aperta(k, true); const s = [], roda = []; let soa = 0;
    for (let i = 0; s.length < passos && i < 6000; i++) { r.ms(6); const n = r.m.le('vozes') ? r.m.le('nota') : 0; if (n && !soa) { s.push(n); roda.push(r.m.tela().slice(30 * 240, 155 * 240)); } soa = n; } return [s, roda, r]; };
  for (const [teclas, oit] of [[['w0', 'w2', 'w4', 'w6'], 1], [['w0', 'w2', 'w4'], 1], [['w0', 'w4'], 1], [['w0', 'w2', 'w4'], 2]]) {
    const len = teclas.length * oit, [s, roda] = toca(teclas, oit, len * 16), v = []; for (let i = 0; i + len <= s.length; i += len) v.push(s.slice(i, i + len));
    const todas = v.every(x => new Set(x).size === len), muda = v.every((x, i) => !i || x.join() !== v[i - 1].join()), emenda = len < 3 || v.every((x, i) => !i || x[0] !== v[i - 1][len - 1]), dif = new Set(v.map(x => x.join())).size, notas = new Set(s).size === len;
    // o desenho sem a nota acesa: os pontos brancos do primeiro passo de cada volta
    const des = new Set(v.map((_, i) => { const t = roda[i * len]; let h = 0; for (let p = 0; p < t.length; p++) if (t[p]) h = (h * 31 + p) >>> 0; return h; })).size;
    diz(s.length === len * 16 && todas && muda && emenda && notas && dif >= (len > 3 ? 10 : 2) && des >= Math.min(dif, 10) * .8, `SORTE, ${teclas.length} teclas x ${oit} oitava(s): 16 voltas, cada uma com todas as notas apertadas uma vez; nunca a mesma ordem em seguida (${dif} ordens, ${des} desenhos)`);
  }
  { const [, , r] = toca(['w0', 'w2', 'w4'], 1, 4), t = (r.ms(20), r.m.tela()), azul = (x0, y0, x1, y1) => { let n = 0; for (let y = y0; y < y1; y++) for (let x = x0; x < x1; x++) n += t[y * 240 + x] === AZ; return n; }; diz(azul(60, 14, 180, 172) > 120, 'na roda, a nota que soa em azul, com o nome dela'); }
  { const r = novo('som:1:0', 'arp', 'k1+1', 'k2+4'); diz(r.m.val('P_AMODE', 0) === 4, 'SORTE continua sendo o 4 (o que o projeto guarda)'); }
});
console.log(ruim ? ruim + ' com problema' : 'tudo certo'); process.exit(ruim ? 1 : 0);
