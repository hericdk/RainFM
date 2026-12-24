// SPDX-License-Identifier: GPL-3.0-only
// RainFM 1.0, pedido 228 (24/12/2026): o criador. REC curto e segurado, sair e voltar, as notas na faixa limpa, KNOB 3 com JUNTO (SEGUE até a 1.2); e o O da FALA.
//   node tests/retorno06_criador.mjs [arquivo.wasm]            FM-1
//   node tests/retorno06_criador.mjs --smk37 [arquivo.wasm]    SMK-37 PRO
import path from 'path'; import { fileURLToPath } from 'url'; import { Roda } from '../emulador/foto.mjs';
const AQUI = path.dirname(fileURLToPath(import.meta.url)), ar = process.argv.slice(2).filter(a => a[0] !== '-'), SMK = process.argv.includes('--smk37'), W = ar[0] || AQUI + (SMK ? '/../build/smk37/rainfm-smk37.wasm' : '/../build/chuvafm.wasm');
let ruim = 0; const diz = (ok, o) => { if (!ok) ruim++; console.log(ok ? 'ok   ' : 'FALHA', o); };
const { Mao } = SMK ? await import('../emulador/smk37_mao.mjs') : {};
const DE = { home: 'patch', edit: 'para', sel: 'scale', glo: 'globe', save: 'bt' }, KN = { k1: 1, k2: 2, k3: 3, k4: 4, select: 5, presets: 6, algorithm: 7 };
class H {      // a mesma mão nos dois aparelhos
  constructor() { this.h = SMK ? new Mao(W) : new Roda(W); this.r = SMK ? this.h.r : this.h; this.m = this.h.m; this.ms(300); }
  ms(n) { this.h.ms(n); }
  seg(b) { SMK ? this.h.seg(DE[b] || b) : (this.m.aperta(b, true), this.ms(60)); } sol(b) { SMK ? this.h.sol(DE[b] || b) : (this.m.aperta(b, false), this.ms(90)); }
  bt(b, ms = 80) { this.seg(b); this.ms(ms); this.sol(b); this.ms(60); }
  gira(k, n) { if (SMK) this.h.knob(KN[k], n); else for (let i = 0; i < Math.abs(n); i++) { this.m.gira(k, Math.sign(n)); this.ms(40); } this.ms(60); }
  nota(k, ms = 250) { SMK ? this.h.tecla(k, 3, ms) : (this.m.aperta('w' + k, true), this.ms(ms), this.m.aperta('w' + k, false), this.ms(80)); }
  aviso() { return Buffer.from(this.m.txt(this.m.e.emu_aviso()), 'latin1').toString('utf8'); }
  rod(k) { return Buffer.from(this.m.txt(this.m.e.emu_rod(4 + k)), 'latin1').toString('utf8'); }
  passos(t) { let s = ''; for (let i = 0; i < 64; i++) s += [0, 1, 2].map(q => this.m.passo(t, i, q)) + ';'; return s; }
  notas(t) { let n = 0; for (let i = 0; i < 64; i++) n += t === 3 ? [...this.m.passo(3, i, 0).toString(2)].filter(x => x === '1').length : this.m.passo(t, i, 2) === 0 ? this.m.passo(t, i, 1) : 0; return n; }
  todas() { return [0, 1, 2, 3].map(t => this.passos(t)); }
  aqui() { return this.m.le('homeN') === 2 || this.m.e.emu_le(LEN) === 2; }
  faixa(n) { while (this.m.le('faixa') !== n) this.gira('algorithm', n > this.m.le('faixa') ? 1 : -1); }
}
const LEN = 41; const abre = (toca = 1, varia = null) => { const h = new H(); h.bt('home'); h.bt('home'); h.ms(700); if (varia !== null) h.gira('k3', varia); if (toca) { h.bt('play'); h.ms(200); h.bt('play'); h.ms(2500); } return h; };

// ---- 1. REC curto: outra música, ao soltar
{ const h = abre(), n = h.rod(0), a = h.todas() + ''; h.seg('rec'); h.ms(300); const durante = h.rod(0); h.sol('rec'); h.ms(900); diz(durante === n && h.rod(0) !== n && h.todas() + '' !== a && h.m.le('toca'), `REC curto: nada ao apertar (${n}), outra música ao soltar (${h.rod(0)})`); }
// ---- 2. REC segurado: limpa só a faixa escolhida; o criador não a escreve mais; não sorteia
{ const h = abre(); h.faixa(1); const n = h.rod(0), b0 = h.notas(0); h.seg('rec'); h.ms(2300); const av = h.aviso(); h.ms(1700); h.sol('rec'); h.ms(200); const v0 = h.notas(1); h.ms(26000);
  diz(b0 > 0 && v0 === 0 && h.notas(1) === 0 && h.rod(0) === n && h.notas(0) > 0 && h.notas(3) > 0, `REC segurado: a faixa 2 limpa, e continua vazia três voltas depois (${h.notas(1)} notas); as outras tocam, a música é a ${n}`); diz(/FAIXA 2 LIMPA/.test(av), `com o aviso das outras telas: ${av}`);
  h.nota(4); h.nota(6); h.ms(1500); const c = h.notas(1); diz(c >= 2, `tocar na faixa limpa soma notas nela (${c})`); h.ms(20000); diz(h.notas(1) === c, 'e elas ficam nas voltas seguintes');
  h.seg('edit'); h.bt('oct-'); h.sol('edit'); h.ms(200); const d1 = h.notas(1); for (let i = 0; i < 4 && h.notas(1) <= c; i++) { h.seg('edit'); h.bt('oct-'); h.sol('edit'); h.ms(200); } diz(d1 < c && h.notas(1) > c && h.m.le('toca'), `EDIT + OCT- tira as notas (${d1}) e depois traz a faixa de volta (${h.notas(1)}), sem parar a música`);
  const e = h.passos(1); h.gira('k3', 2); h.ms(30000); diz(h.passos(1) !== e, 'e o criador volta a cuidar dela'); }
// ---- 3. REC solto antes do fim, e REC com outro botão ou tela: nada
{ const h = abre(1, -2); const n = h.rod(0), a = h.todas() + ''; h.seg('rec'); h.ms(1100); h.sol('rec'); h.ms(900); const b = h.rod(0) === n && h.todas() + '' === a; h.seg('rec'); h.seg('oct+'); h.sol('oct+'); h.sol('rec'); h.ms(900); const c = h.rod(0) === n;
  h.seg('rec'); h.bt('home'); h.sol('rec'); h.ms(600); diz(b, 'REC solto no meio do anel: nem limpa nem sorteia'); diz(c && !h.m.le('rec') && !h.m.le('armado') && !h.m.le('livre'), 'REC com outro botão, ou trocando de tela: nem sorteia nem grava'); }
// ---- 4. sair e voltar: a mesma música, e as teclas somam
const SAIR = { 'HOME e HOME de novo': h => { h.bt('home'); h.ms(1500); for (let i = 0; i < 5 && !h.aqui(); i++) h.bt('home'); }, 'FX': h => { h.bt('fx'); h.ms(1500); for (let i = 0; i < 5 && !h.aqui(); i++) h.bt('home'); }, 'EDIT': h => { h.bt('edit'); h.ms(1500); for (let i = 0; i < 5 && !h.aqui(); i++) h.bt('home'); },
  'SEQ': h => { h.bt('seq'); h.ms(1500); for (let i = 0; i < 5 && !h.aqui(); i++) h.bt('home'); }, 'o menu': h => { h.bt('home', 900); h.ms(500); h.bt('oct-'); h.ms(300); for (let i = 0; i < 5 && !h.aqui(); i++) h.bt('home'); }, ...(SMK ? { '> e <': h => { h.bt('>'); h.ms(1500); h.bt('<'); } , '< e >': h => { h.bt('<'); h.ms(1500); h.bt('>'); } } : {}) };
for (const [nome, vai] of Object.entries(SAIR)) for (const toca of [1, 0]) { const h = abre(); h.faixa(2); h.nota(3); h.ms(900); if (!toca) { h.bt('play'); h.ms(600); } const n = h.rod(0), o = h.notas(2), a = h.todas(); vai(h); h.ms(400); const veio = h.aqui() && h.rod(0) === n, igual = toca || h.todas() + '' === a + '';
  if (!toca) { h.bt('play'); h.ms(700); } const tocou = h.m.le('toca'), d = h.notas(2), antes = h.passos(2); h.gira('k3', -2); h.nota(1); h.nota(5); h.ms(1200); diz(veio && igual && tocou && h.passos(2) !== antes, `${nome}, ${toca ? 'tocando' : 'parada'}: volta para a mesma música (${n}), sem perguntar, e as teclas somam (${d} -> ${h.notas(2)})`); }
// ---- 5. voltar muito depois não corre atrás; o que mudou fora fica
{ const h = abre(); h.faixa(0); h.bt('home'); h.ms(60000); h.m.e.emu_nota_set(0, 5, 40, 2); const p = h.passos(0); for (let i = 0; i < 5 && !h.aqui(); i++) h.bt('home'); h.ms(12000); diz(h.aqui() && h.passos(0) === p, 'um passo mudado fora do criador fica, voltas depois'); h.nota(2); h.ms(1200); diz(h.passos(0) !== p, 'e a faixa ainda recebe notas'); }
{ const h = abre(); h.bt('home'); for (let t = 0; t < 4; t++) h.m.e.emu_limpa(t); h.m.e.emu_nota_set(0, 0, 45, 1); for (let i = 0; i < 5 && !h.aqui(); i++) h.bt('home'); if (h.m.le('toca')) { h.bt('play'); h.ms(400); } const p = h.passos(0); h.bt('play'); h.ms(700); diz(!h.m.le('toca') && h.passos(0) === p, 'outra música nas faixas: aí sim PLAY pergunta antes'); }
{ const h = abre(), num = h.rod(0); h.faixa(1); h.seg('rec'); h.ms(3000); h.sol('rec'); h.ms(300); h.faixa(0); h.bt('play'); h.ms(400); for (let i = 0; i < 6 && h.m.titulo() !== 'TOOLS'; i++) h.bt(i ? 'save' : 'home'), h.ms(100); h.gira('k4', 1); h.ms(200); h.gira('k4', 1); h.ms(500); const n = [0, 1, 2, 3].map(t => h.notas(t)) + ''; for (let i = 0; i < 5 && !h.aqui(); i++) h.bt('home'); h.ms(300); diz(n === '0,0,0,0' && h.aqui() && h.rod(0) !== num, `com NOVO no meio (notas: ${n}), mesmo com uma faixa que já estava vazia, a volta ao criador é outra música (${num} -> ${h.rod(0)})`); }
// ---- 5b. trocar de música não perde a que tem coisas da pessoa: EDIT + OCT- traz exatamente ela; sorteios seguidos não a apagam; sair não traz a antiga
{ const troca = { 'KNOB 1': h => h.gira('k1', 3), 'SELECT': h => h.gira('select', 1), 'REC': h => h.bt('rec') }, volta = h => { h.seg('edit'); h.bt('oct-'); h.sol('edit'); h.ms(500); }, home = h => { h.bt('home'); h.ms(900); for (let i = 0; i < 5 && !h.aqui(); i++) h.bt('home'); h.ms(300); };
  const retrato = h => [0, 1, 2, 3].map(t => [[...Array(576).keys()].map(i => h.m.passo(t, i / 9 | 0, i % 9)), h.m.somDe(t), Object.keys(h.m.id).filter(k => k[0] === 'P').map(k => h.m.val(k, t))].join('|'));
  for (const saiu of [1, 0]) for (const toca of [0, 1]) for (const [n, faz] of Object.entries(troca)) { const h = abre(1, -2); h.faixa(1); h.bt('sel'); h.faixa(0); h.gira('presets', 1); h.ms(400); h.faixa(2); h.nota(3); h.nota(5); h.ms(6000); if (!toca) { h.bt('play'); h.ms(900); } if (saiu) home(h); const num = h.rod(0), a = retrato(h), bpm = h.m.val('G_BPM');
    faz(h); h.ms(1200); const outra = h.rod(0) !== num || n === 'SELECT', mudou = retrato(h) + '' !== a + ''; for (let i = 0; i < 3; i++) { h.bt('rec'); h.ms(900); } volta(h); const b = retrato(h), igual = b.map((x, t) => x === a[t] ? 1 : 0) + ''; const nn = h.rod(0); h.faixa(2); const p2 = h.passos(2); volta(h); const azul = h.passos(2) !== p2 && h.rod(0) === num;
    diz(outra && mudou && igual === '1,1,1,1' && nn === num && h.m.val('G_BPM') === bpm && azul, `${n}, ${toca ? 'tocando' : 'parada'}${saiu ? ', depois de voltar' : ''}, e mais 3 sorteios: EDIT + OCT- traz a ${num} (${nn}) com notas, sons e efeitos (faixas iguais ${igual}), e as notas seguem em azul`); }
  { const h = abre(1, -2); h.faixa(2); h.nota(3); h.ms(4000); h.bt('play'); h.ms(900); home(h); h.gira('k1', 2); h.ms(1200); const b = h.todas() + ''; h.bt('home'); h.ms(700); diz(h.todas() + '' === b, 'voltou, girou KNOB 1 e saiu sem tocar: fica a música que está nas faixas'); for (let i = 0; i < 5 && !h.aqui(); i++) h.bt('home'); h.ms(300); diz(h.todas() + '' === b, 'e a volta segue dela'); }
  { const h = abre(1, -2); h.faixa(0); h.seg('rec'); h.ms(3000); h.sol('rec'); h.nota(2); h.nota(4); h.ms(5000); const a = h.todas() + '', num = h.rod(0); for (let i = 0; i < 3; i++) { h.bt('rec'); h.ms(1200); } volta(h); diz(h.todas() + '' === a && h.rod(0) === num, `com a faixa limpa e tocada por ela, três sorteios: volta a ${num} (${h.rod(0)})`); }
  { const h = new H(), p = h.todas() + ''; h.bt('home'); h.bt('home'); h.ms(700); h.gira('k1', 3); h.ms(1200); h.bt('home'); h.ms(500); diz(h.todas() + '' === p, 'só olhou, sem PLAY: as faixas ficam como estavam antes do criador'); } }
// ---- 6. KNOB 3
{ const h = abre(0), v = []; h.gira('k3', -6); for (let i = 0; i < 6; i++) { v.push(h.rod(2)); h.gira('k3', 1); } diz(v.join() === 'NADA,POUCO,MÉDIO,MUITO,TUDO,JUNTO', `KNOB 3: ${v.join(', ')}`); }
{ const h = abre(1, -2), a = []; h.ms(7000); for (let i = 0; i < 4; i++) { a.push(h.todas() + ''); h.ms(9500); } diz(new Set(a).size === 1, 'NADA: a volta é sempre a mesma'); }
// JUNTO: outras notas, outra harmonia nas três; sem JUNTO, só a faixa tocada
{ const faz = v => { const x = abre(1, v), ref = abre(1, v), m = [0, 0, 0]; x.faixa(2); ref.faixa(2); for (const k of [4, 6, 1, 3]) { x.nota(k, 200); ref.ms(200); ref.ms(80); for (let i = 0; i < 4; i++) { x.ms(400); ref.ms(400); [0, 1, 2].forEach(t => m[t] |= x.passos(t) !== ref.passos(t)); } } return m; };
  const s = faz(3), n = faz(0); diz(s.every(x => x), `JUNTO: baixo, acorde e solo mudam com as teclas (${s})`); diz(!n[0] && !n[1] && n[2], `em MÉDIO, só a faixa tocada (${n})`);
  const h = abre(1, 3), r2 = abre(1, 3); for (const x of [h, r2]) { x.faixa(0); x.bt('sel'); x.faixa(2); } const p = h.passos(0); h.nota(4); h.ms(9000); diz(h.passos(0) === p, 'JUNTO: a faixa travada com SEL não segue'); }
// ---- 7. a FALA: a tecla do NO diz O
{ const h = new H(); h.m.e.emu_motor(0, 5, 11); h.bt('fx'); h.ms(2500); const forma = n => { h.m.midi(0x90, n, 100); h.ms(450); const t = h.m.tela().slice(); h.m.midi(0x80, n, 0); h.ms(3500); let s = 0; for (let y = 146; y < 172; y++) for (let x = 40; x < 200; x++) s += t[y * 240 + x] === 0xffff; return s; }; const o = forma(53), no = forma(66), lo = forma(65), mo = forma(54); diz(o > 0 && no === o && lo !== o && mo !== o, `FALA: o fá sustenido do meio escreve O, como o fá grave (${o}, ${no}); LO e MO ficam (${lo}, ${mo})`); }
console.log(ruim ? `${ruim} FALHAS` : 'tudo certo'); process.exit(ruim ? 1 : 0);
