// SPDX-License-Identifier: GPL-3.0-only
// chuvaFM 0.4: os acréscimos da tarde de 2026-12-17: dois sons na mesma faixa, ARP, TOCAR, CUSTOM, FX, favoritos e
// HOME 3.   node tests/retorno04_pedidos.mjs [arquivo.wasm]   sai 1 se algo falhar
import fs from 'fs'; import path from 'path'; import { fileURLToPath } from 'url'; import { Roda } from '../emulador/foto.mjs';
const AQUI = path.dirname(fileURLToPath(import.meta.url)), W = process.argv[2] || AQUI + '/../build/chuvafm.wasm'; let ruim = 0;
const novo = (...a) => { const r = new Roda(W); r.ms(600); for (const x of a) r.faz(x); return r; }, diz = (ok, o) => { if (!ok) ruim++; console.log(ok ? 'ok   ' : 'FALHA', o); };
const segura = (r, ks, ms) => { ks.forEach(k => r.m.aperta(k, true)); r.ms(ms); }, solta = (r, ks) => ks.forEach(k => r.m.aperta(k, false));
const maos = r => { const v = r.m.le('maos'); return { on: v & 1, f: v >> 1 & 7, lado: v >> 4 & 1, t: v >> 8 & 255, som: v >>> 16 }; };
const vozes = (r, ks) => { segura(r, ks, 150); const v = r.m.le('vozesPor'); solta(r, ks); r.ms(300); return v; };
const aviso = r => r.m.txt(r.m.e.emu_aviso());
const LIGA = ['som:1:0', 'glo', 'glo', 'glo', 'k1+1'];      // (0.5, etapa 10c: DUAS MÃOS mudou de SEL 4 para GLO 3, a pedido)

// ligar na faixa 1: os dois lados tocam na mesma faixa, cada um com o seu som; nenhuma outra faixa é usada
{ const r = novo(...LIGA), m = maos(r), esq = r.m.somDe(0), som = m.som; r.faz('k3+2'); const m2 = maos(r);
  diz(r.m.titulo() === 'SPLIT' && m.on && m.f === 0 && m.t === 14, 'GLO, página 3 (era SEL 4 até a 9b): KNOB 1 liga a divisão na faixa escolhida');
  diz(m2.som !== som && r.m.somDe(0) === esq && m2.lado === 1, 'KNOB 3: troca só o som da direita (a esquerda continua ' + esq + ')');
  r.faz('k2+1'); const m3 = maos(r); diz(r.m.somDe(0) !== esq && m3.som === m2.som && m3.lado === 0, 'KNOB 2: troca só o som da esquerda');
  const a = vozes(r, ['w0']), b = vozes(r, ['w14']); diz(a === 1 && b === 1000 && !r.m.le('vozes'), `grave na esquerda (${a}), agudo no som da direita (${b}), e soltam`);
  r.faz('presets+1'); diz(aviso(r) === 'GIRE KNOB 2 OU KNOB 3', 'PRESETS nesta página: ' + aviso(r));
  r.faz('k4+3'); diz(maos(r).t === 17, 'KNOB 4: a tecla da divisão anda'); r.faz('k4-3');
  r.faz('k1-1'); const c = vozes(r, ['w14']); diz(!maos(r).on && c === 1, 'desligada: o teclado inteiro volta ao som da esquerda (' + c + ')'); }
// gravar com as duas mãos: as notas ficam na faixa 1, e tocando cada uma vai para o seu lado
{ const r = novo(...LIGA, 'k3+2', 'home', 'G_BPM=120'); r.m.poe('P_SLEN', 16, 0); r.faz('rec'); segura(r, ['w0', 'w14'], 200); solta(r, ['w0', 'w14']); r.ms(300); r.faz('rec'); r.faz('play');
  let viu = 0; for (let i = 0; i < 300; i++) { r.ms(10); const v = r.m.le('vozesPor'); if (v % 10 && Math.floor(v / 1000)) viu++; } r.faz('play');
  let n = 0; for (let i = 0; i < 64; i++) n += r.m.passo(0, i, 1); const outras = [1, 2].every(f => { let q = 0; for (let i = 0; i < 64; i++) q += r.m.passo(f, i, 1); return !q; });
  diz(n >= 2 && outras && viu > 5, `gravou ${n} notas só na faixa 1, e tocando soam os dois sons juntos (${viu})`);
  r.ms(400); diz(!r.m.le('vozes'), '  parado: nenhuma nota presa'); }
// guardar na parte e abrir de novo; o 0.3 abre a mesma memória
{ const q = novo(...LIGA, 'k3+4', 'home'), antes = maos(q); q.faz('save_'); q.faz('w4'); q.faz('-save'); q.ms(2500); const f = q.m.flash(), n = new Roda(W); n.m.nasce(f); n.m.comeca(); n.ms(900); n.faz('save'); n.faz('k3+2'); n.ms(500); n.faz('k3+1'); n.ms(800);
  const d = maos(n); diz(d.on && d.f === 0 && d.som === antes.som, 'guardado e aberto: a divisão e o som da direita voltam ' + JSON.stringify([antes.som, d.som]));
  const b = vozes(n, ['w14']); diz(b === 1000, '  e o agudo toca o som da direita (' + b + ')');
  const ant = AQUI + '/../_etapas/0.3/chuvafm-0.3.wasm'; if (fs.existsSync(ant)) { const o = new Roda(ant); o.m.nasce(f); o.m.comeca(); o.ms(900); diz(o.m.somDe(0).length > 0 && o.m.le('toca') === 0, '  o 0.3 abre a mesma memória'); } }
// ALGORITHM na HOME 2: esquerda, direita, e a faixa seguinte; PRESETS muda só o lado azul
{ const r = novo(...LIGA, 'home', 'home'), s0 = r.m.somDe(0), d0 = maos(r).som; r.faz('algorithm-1'); r.faz('algorithm+1'); const l1 = maos(r).lado; r.faz('presets+1'); const m = maos(r);
  diz(l1 === 1 && m.som !== d0 && r.m.somDe(0) === s0, 'HOME 2: ALGORITHM vai para a direita, e PRESETS muda só ela');
  r.faz('algorithm-1'); r.faz('presets+1'); diz(maos(r).lado === 0 && r.m.somDe(0) !== s0 && maos(r).som === m.som, '  para a esquerda: PRESETS muda só a esquerda');
  r.faz('algorithm+1'); r.faz('algorithm+1'); diz(r.m.le('faixa') === 1, '  da direita, ALGORITHM segue para a faixa 2'); }
// arpejo na faixa dividida: as duas mãos arpejam juntas, cada nota no seu som
{ const r = novo(...LIGA, 'arp', 'k1+1', 'home'); segura(r, ['w0', 'w14'], 50); let e = 0, d = 0; for (let i = 0; i < 150; i++) { r.ms(10); const v = r.m.le('vozesPor'); e |= v % 10 > 0; d |= Math.floor(v / 1000) > 0; } solta(r, ['w0', 'w14']); r.ms(600);
  diz(e && d && !r.m.le('vozes'), 'ARP: os dois lados arpejam, e acabam ao soltar'); }
const AZ = 0x21f, conta = (r, x0, y0, x1, y1, c) => { const t = r.m.tela(); let n = 0; for (let y = y0; y < y1; y++) for (let x = x0; x < x1; x++) n += t[y * 240 + x] === c; return n; };
const musica = r => { for (let i = 0; i < 16; i += 2) { r.m.e.emu_nota_set(0, i, 40 + i % 5, 1); r.m.e.emu_nota_set(1, i + 1, 60 + i, 1); r.m.e.emu_tambor_set(i, 0, 1); } };
// ARP: o número do centro não pisca entre as notas
{ const r = novo('som:1:0', 'arp', 'k1+1', 'P_AGATE=20'); segura(r, ['w0', 'w2', 'w4'], 100); let pisca = 0; for (let i = 0; i < 60; i++) { r.ms(17); pisca += conta(r, 106, 78, 136, 100, 0xffff) < 10; } solta(r, ['w0', 'w2', 'w4']); diz(pisca === 0, 'ARP: o número do centro fica, sem piscar (' + pisca + ' quadros sem ele)'); }
// FX: as marquinhas do topo ficam azuis nas páginas com efeito; a HOME 1 diz quantos ("2 FX")
{ const r = novo('som:1:0', 'fx', 'select+1', 'k1-20', 'select+4', 'k1+20', '1600ms'); const az = conta(r, 0, 4, 240, 11, AZ); r.faz('home'); r.ms(300); const tira = conta(r, 190, 29, 240, 39, 0xffff);
  const q = novo('som:1:0', 'fx', '1600ms'), az0 = conta(q, 0, 4, 240, 11, AZ); q.faz('home'); q.ms(300); const tira0 = conta(q, 190, 29, 240, 39, 0xffff);
  diz(az >= 32 && !az0 && tira > 60 && !tira0, `FX (0.4, VCF e EFEITOS): marquinhas azuis (${az0} -> ${az}) e "2 FX" branco na HOME 1 (${tira0} -> ${tira})`);
  const t = novo('som:1:0', 'fx', 'select+1'), r0 = t.m.val('P_REV', 0); diz(t.m.titulo() === 'VCF', 'FX 2 (0.4): o VCF'); t.faz('k4+20'); diz(t.m.val('P_LD_FLT', 0) > 0 && t.m.val('P_REV', 0) === r0 && !t.m.val('G_FILT'), '  KNOB 4 é a ONDA no filtro: não mexe na sala nem no filtro da música toda'); }
// CUSTOM: os knobs guardados pelo 0.3 voltam ao padrão novo uma vez; o que ele escolher depois fica
{ const ant = AQUI + '/../_etapas/0.3/chuvafm-0.3.wasm'; if (fs.existsSync(ant)) { const o = new Roda(ant); o.ms(600); for (const x of ['home_', '900ms', '-home', 'select+3', 'k1+3', '700ms', 'k3+5', 'home']) o.faz(x); o.ms(4000);
  const n = new Roda(W); n.m.nasce(o.m.flash()); n.m.comeca(); n.ms(900); const a = [n.m.le('conjunto'), n.m.le('meu2')]; for (const x of ['home_', '900ms', '-home', 'select+3', 'k1+2', '700ms', 'home']) n.faz(x); n.ms(4000);
  const q = new Roda(W); q.m.nasce(n.m.flash()); q.m.comeca(); q.ms(900); diz(o.m.le('conjunto') === 3 && a[0] === 0 && a[1] !== 2 && q.m.le('conjunto') === 2, `0.3 com CUSTOM e REPETIR -> 0.4 liga no TOCAR (${a}); escolhido de novo, fica (${q.m.le('conjunto')})`); } }
// favoritos: PRESETS no criador (HOME 3) passa pela mesma lista, com os favoritos no começo
{ const r = novo('home', 'presets+9', '300ms', 'k3+1', '300ms'), fav = r.m.somDe(0);      /* (0.5, etapa 2a: FAVORITO é o KNOB 3 da HOME 2) */ r.faz('presets+5'); r.faz('home'); r.ms(300); r.faz('presets-40'); diz(r.m.le('homeN') === 2 && r.m.somDe(0) === fav, 'HOME 3: PRESETS chega ao favorito no começo da lista (' + fav + ')'); }
// HOME 3: o primeiro PLAY sempre pede o segundo; com as faixas vazias, sem a linha de baixo
{ const r = novo('home', 'home', '300ms'); r.faz('play'); r.ms(200); const t1 = conta(r, 0, 44, 240, 90, 0xffff), lin2 = conta(r, 0, 66, 240, 84, 0xffff), toca1 = r.m.le('toca'); r.faz('play'); r.ms(300);
  diz(!toca1 && t1 > 100 && !lin2 && r.m.le('toca') === 1, `faixas vazias: o primeiro PLAY pede o segundo, uma linha só (${t1}, ${lin2}); o segundo toca`);
  const q = novo(); musica(q); q.faz('home'); q.faz('home'); q.ms(300); q.faz('play'); q.ms(200); const l2 = conta(q, 0, 66, 240, 84, 0xffff); q.faz('play'); q.ms(300); diz(l2 > 50 && q.m.le('toca') === 1, `com música: "ISSO LIMPARÁ SUAS FAIXAS" (${l2}), e o segundo PLAY começa`); }
// FX NOVO (0.4, noite): uma fila de 11 (até a 9b parava na última; na 10c, apertar de novo volta à primeira); o selo FAIXA / TUDO; os nomes em siglas
{ const r = novo('som:1:0', 'fx'), v = [r.m.titulo()]; for (let i = 0; i < 11; i++) { r.faz('fx'); v.push(r.m.titulo()); }
  diz(v.join() === 'VCO,VCF,DLY,ORBIT,MASTER,FX,REV/CHO,INSERT,INSERT 2,TEXTURE,SLICER,VCO', 'FX NOVO: VCO VCF DLY ÓRBITA ECLIPSE EFEITOS SALA E CORO PEDAL MISTURA TEXTURA FATIADOR, e volta à primeira (10c) (' + v.length + ')');
  const a = novo('som:1:0', 'fx', '200ms'), b = novo('som:1:0', 'fx', 'fx', 'fx', '200ms'), cz = q => conta(q, 0, 0, 42, 13, 0x8410) + conta(q, 0, 0, 42, 13, 0x7bef) + conta(q, 0, 0, 42, 13, 0x4208);
  const sa = a.m.tela().slice(0, 13 * 240), sb = b.m.tela().slice(0, 13 * 240); let d = 0; for (let y = 0; y < 13; y++) for (let x = 0; x < 42; x++) d += sa[y * 240 + x] !== sb[y * 240 + x];
  diz(d > 10, `o selo em cima muda entre FAIXA (VCO) e TUDO (DLY) (${d} pontos)`); }
// ÓRBITA: os grãos soam (KNOB 4 tira do zero) e a poeira do planeta responde aos knobs
{ const som = (...a) => { const r = novo('som:1:0', 'fx', 'fx', 'fx', 'fx', ...a); r.m.aperta('w7', true); r.ms(500); r.som = []; r.ms(800); r.m.aperta('w7', false); r.ms(400); const x = r.som.flatMap(b => [...b]); r.m.aperta('w7', false); return x; };
  const s0 = som(), s1 = som('k4+60', 'k2+30'); let d = 0, e = 0; for (let i = 0; i < Math.min(s0.length, s1.length); i++) d += (s0[i] - s1[i]) ** 2, e += s0[i] ** 2;
  diz(d > 0.05 * e, `ÓRBITA: com KNOB 4 os grãos entram no som (diferença ${(10 * Math.log10(d / e)).toFixed(1)} dB)`);
  const k = [];
  for (const g of ['', 'k1+1', 'k2+40', 'k3+4', 'k4+60']) { const r = novo('fx', 'fx', 'fx', 'fx', ...(g ? [g] : []), '1600ms'); k.push(r.m.tela().slice(14 * 240, 170 * 240).join()); }
  diz(new Set(k).size === 5, 'ÓRBITA: cada knob muda a poeira do planeta'); }
// TEXTURA: DESLIGADA, CHUVA, VENTO, ONDAS, VINIL, FITA, RÁDIO (0.5: o QUARTO saiu); sem USR; para no RÁDIO
{ const r = novo(...Array(10).fill('fx')), v = []; for (let i = 0; i < 9; i++) { v.push(r.m.val('G_TXSRC')); r.faz('k1+1'); }
  diz(r.m.titulo() === 'TEXTURE' && v.join() === '0,1,2,3,4,5,6,6,6', 'TEXTURA: a lista nova, sem USR nem QUARTO, para no RÁDIO (' + v + ')');
  const d = []; for (const g of ['k2+30', 'k3+30', 'k4+60']) { const q = novo(...Array(10).fill('fx'), 'k1+3', '300ms'), a0 = q.m.tela().slice(16 * 240, 170 * 240).join(); q.faz(g); q.ms(300); d.push(q.m.tela().slice(16 * 240, 170 * 240).join() !== a0); }
  diz(d.every(Boolean), 'ONDAS: VOLUME, COR e MOVIMENTO mudam o desenho'); }
// TOCAR > VOLUME 0: a tecla não toca
{ const r = novo('home_', '900ms', '-home', 'select+3', 'k1+3', '700ms', 'k4+10', 'home', 'som:1:0', 'k4-120'); const v = vozes(r, ['w5']);   /* (0.5, etapa 2b: o VOLUME do toque ficou só no CUSTOM) */ diz(r.m.le('volume') === 0 && v === 0, `VOLUME 0 do toque: nada soa (${v} vozes)`); }
// ARP por lado (0.4, "Sim, um lado"): ARP 2, KNOB 1 = LADO com a divisão ligada; o lado sem arpejo toca normal; com REC, os dois gravam
for (const lado of [0, 1, 2]) { const r = novo(...LIGA, 'home', 'arp', 'k1+1', 'arp', ...(lado ? ['k1+' + lado] : []), 'home', 'rec', 'play', '200ms'), e = [], d = [];
  r.m.aperta('w2', true); r.m.aperta('w12', true); for (let i = 0; i < 40; i++) { r.ms(25); const v = r.m.le('vozesPor'); e.push(v % 10); d.push(Math.floor(v / 1000) % 10); } r.m.aperta('w2', false); r.m.aperta('w12', false); r.ms(300);
  r.faz('play'); r.ms(300); r.faz('play'); const p = []; for (let i = 0; i < 80; i++) { r.ms(25); p.push(r.m.le('vozesPor')); }
  const muda = a => a.filter((x, i) => i && x !== a[i - 1]).length, sempre = a => a.every(x => x > 0), nome = ['OS DOIS', 'ESQ', 'DIR'][lado];
  const ok = (lado === 1 ? muda(e) > 4 && sempre(d) : lado === 2 ? muda(d) > 4 && sempre(e) : muda(e) > 2 && muda(d) > 2) && p.some(x => x % 10) && p.some(x => Math.floor(x / 1000) % 10);
  diz(ok, `ARP LADO ${nome}: ${lado === 1 ? 'a esquerda arpeja, a direita segura' : lado === 2 ? 'a direita arpeja, a esquerda segura' : 'as duas arpejam'}; gravado com REC, os dois lados tocam de volta`); }
console.log(ruim ? ruim + ' FALHAS' : 'pedidos da tarde do 0.4: tudo certo'); process.exit(ruim ? 1 : 0);
