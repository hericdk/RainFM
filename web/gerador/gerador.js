/* SPDX-License-Identifier: GPL-3.0-only
 * chuvaFM, teste: o criador de músicas por estilo. Módulo puro (sem DOM, sem som): roda no node, no navegador e no AudioWorklet.
 * Precisa de estilos.js antes (e de niveis.js, para os volumes). Escrito para virar C pequeno: só inteiros, tabelas curtas, nenhum estado escondido no sorteio.
 *
 * A saída são os próprios passos do Sloop (core.h: step_t e dstep_t, 10 bytes cada), 4 faixas de até 64 passos:
 *   faixa 0 baixo, 1 acorde, 2 solo, 3 bateria.
 * Uma VOLTA = 4 compassos (64 passos; 56 no 7/8). Uma CASA = um acorde (um compasso, ou meio nos estilos de casa 8).
 *
 * A SEMENTE escolhe tudo: presets, kit, tom, andamento, progressão, forma, desenhos, fraseado. Semente igual, música igual.
 * Todo sorteio é sorte(semente da faixa, lugar): pedir o mesmo lugar dá sempre o mesmo resultado. Por isso dá para refazer
 * só um pedaço da volta, ou só uma faixa, e o resto sai igual, sem guardar cópia.
 * O OSSO do estilo toca sempre; a CARNE é sorteada e muda sozinha: a cada volta, uma ou duas faixas ganham outra ideia.
 *
 * Nota tocada: vai para a próxima casa livre. Se essa casa ainda não começou nesta volta, entra já nesta volta; senão, na próxima.
 * Ela vira a raiz do acorde daquela casa, a âncora do solo, e conta para descobrir o tom. */
(function (G) {
'use strict';
const ES = G.Estilos, { E, RECEITAS, TAMBOR } = ES;
const NP = 64, TB = 10, BAIXO = 0, ACORDE = 1, SOLO = 2, BATERIA = 3, REFILA = 8, MEMORIA = 8, FAIXAS = [0, 1, 2, 3];
const NOTA = 0, LIGA = 1, PAUSA = 2, NORMAL = 0, FANTASMA = 1, FRACA = 2, FORTE = 3, DESLIZA = 2;   // ST_*, LV_* e SF_SLIDE do Sloop
const VAZIO = 127, SEGURA = 126;                                        // no solo: pausa e nota segurada
// as sete escalas de sete notas que servem de harmonia, pelo número de P_SCALE
const ESC = { 1: [0, 2, 4, 5, 7, 9, 11], 2: [0, 2, 3, 5, 7, 8, 10], 3: [0, 2, 3, 5, 7, 9, 10], 4: [0, 2, 4, 5, 7, 9, 10], 7: [0, 2, 3, 5, 7, 8, 11], 8: [0, 1, 3, 5, 7, 8, 10], 9: [0, 2, 4, 6, 7, 9, 11] };
const MODOS = [1, 2, 3, 4, 7, 8, 9], NOME_ESC = { 1: 'maior', 2: 'menor', 3: 'dórico', 4: 'mixolídio', 7: 'menor harmônica', 8: 'frígio', 9: 'lídio' };
const NOMES = ['Dó', 'Dó#', 'Ré', 'Ré#', 'Mi', 'Fá', 'Fá#', 'Sol', 'Sol#', 'Lá', 'Lá#', 'Si'];
const menor = e => e === 2 || e === 3 || e === 7 || e === 8;
const mascara = (tom, esc) => { let m = 0; for (let i = 0; i < 7; i++) m |= 1 << (tom + ESC[esc][i]) % 12; return m; };
const tem = (m, n) => m >> (n % 12) & 1;
const TONS = [0, 2, -2, 3, -3, 5, -5, 1];                               // quanto o tom pode se afastar do preferido do estilo
/* a energia de cada meia volta, de 1 a 5. Quem entra: 1 a primeira faixa, 2 a segunda e os pratos, 3 a percussão, 4 o solo, 5 o tempero.
 * O osso não depende dela: toca sempre. */
const COMECO = ['24', '34', '23', '25'], ARCOS = ['4455234555342455', '3445523445535245', '4553442345525345', '3455345523445525'];
const CHANCE = [40, 55, 72], T_PRATOS = 4, T_PERC = 8, T_TEMPERO = 16;

function sorte(sem, x) { let h = Math.imul(sem + 0x6D2B79F5 | 0, 0x9E3779B1) ^ Math.imul(x, 0x27D4EB2F); h ^= h >>> 15; h = Math.imul(h, 0x85EBCA6B); h ^= h >>> 13; h = Math.imul(h, 0xC2B2AE35); return (h ^ h >>> 16) >>> 0; }
const lugar = (q, v, i) => q | (v & 255) << 8 | i << 16;                // qual decisão, em que volta ou ideia, em que passo
const de = (l, x) => l[x % l.length], pesa = (l, x, p) => l.length < 2 || x % 100 < p ? l[0] : l[1 + (x >>> 8) % (l.length - 1)];   // a primeira da lista sai p% das vezes

// ------------------------------------------------------------------ preparar os desenhos (em C isto já vem pronto em tabela)
for (const e of E) { e.motivos = e.solo.map(l => l.split(/\s+/).map(x => x === '.' ? VAZIO : x === '=' ? SEGURA : +x)); e.n = e.passos * e.comp; e.nc = e.n / e.casa; e.tons = e.tons || TONS.map(d => (e.tom + d + 12) % 12); e.niveis = (G.Niveis || {})[e.id] || null; }
const estiloDe = q => { const e = typeof q === 'number' ? E[q] : E.find(x => x.id === q); if (!e) throw new Error('estilo que não existe: ' + q); return e; };

// ------------------------------------------------------------------ começar: a semente escolhe tudo
// base: a música de agora. As faixas travadas nela ficam como estão (notas, som e efeito), e com uma melodia travada o tom e a harmonia também
function nova(qual, semente, o = {}) {
  let e = estiloDe(qual); const sem = semente >>> 0, r = q => sorte(sem, q); if (e.calma && r(912) & 1) e = estiloDe(e.calma);   // o ANIME tem duas versões: a rápida e a calma
  const b = o.base || null, tr = b ? b.trava : 0, outro = b && b.e !== e, mel = tr & 7;
  const g = { e, sem, semH: r(900), semF: [0, 0, 0, 0], ideia: [0, 0, 0, 0], preso: 0, volta: 0, escrita: 0, relogio: 0, resto: 0, trava: tr, mudo: b ? b.mudo : 0, usr: Array.from({ length: e.nc }, () => []), fila: [], cursor: -1, memoria: [], fimBaixo: -1, sujo: [],
    tom: o.tom ?? de(e.tons, r(901)), esc: o.esc ?? pesa(e.esc, r(902), 60), ac: pesa(e.ac, r(903), 55), bpm: e.bpm[0] + r(904) % (e.bpm[1] - e.bpm[0] + 1), swing: e.swing[0] + r(905) % (e.swing[1] - e.swing[0] + 1),
    gira: e.gira && r(906) & 1 ? e.passos / 2 : 0, arco: r(907) % ARCOS.length, comeco: r(908) % COMECO.length, cedo: r(913) % 100, dens: r(909) % 3, alto: [-3, 0, 0, 2, 4][r(910) % 5], ordem: r(911) % 100 < 70 ? e.entra : e.entra[1] + e.entra[0] + e.entra[2],
    som: [null, null, null, null], fx: e.fx.map((f, t) => f.map((v, k) => v ? Math.max(0, Math.min(110, v + r(920 + 2 * t + k) % 21 - 10)) : 0)), efe: [{}, {}, {}, {}], progs: null, prog: '', secao: 0,
    casas: Array.from({ length: e.nc }, () => ({ raiz: 0, grau: 0, esc: e.esc[0], tom: 0, masc: 0, voz: [0, 0, 0], baixo: 0, ancora: 0, dele: null })),
    passos: FAIXAS.map(() => new Uint8Array(NP * TB)), alvo: [0, 1, 2].map(() => new Uint8Array(NP)), des: [null, null, null, null], bat: null, micro: new Int8Array(NP) };
  for (const t of FAIXAS) g.semF[t] = sorte(sem, 1000 + t);
  sorteiaSons(g); for (let i = 0; i < e.n; i++) g.micro[i] = e.micro[i % e.passos & 3];
  if (b) g.efe = b.efe.map(x => ({ ...x })); if (!tr && b) g.efe = [{}, {}, {}, {}];
  const A = progressaoNova(g, 0); g.progs = [A, progressaoNova(g, 1)];
  if (tr) { g.bpm = b.bpm; g.swing = b.swing; }
  if (mel) { for (const k of ['tom', 'esc', 'ac', 'alto', 'gira']) g[k] = b[k]; g.preso = b.preso; g.progs = b.progs.slice(); g.prog = b.prog; g.semH = b.semH; if (b.e === e) g.usr = b.usr.map(x => x.slice()); }
  for (const t of FAIXAS) if (tr >> t & 1) { g.semF[t] = b.semF[t]; g.ideia[t] = b.ideia[t]; g.som[t] = b.som[t]; g.fx[t] = b.fx[t]; if (outro) continue; g.passos[t].set(b.passos[t]); if (t < 3) g.alvo[t].set(b.alvo[t]); } else if (b) g.efe[t] = {};
  volta(g); if (outro) for (const t of FAIXAS) if (tr >> t & 1) poe(g, t, pega(b, t)); return g;
}
// presets: por faixa, da lista do estilo. O solo nunca sai com a mesma cor do acorde
function sorteiaSons(g) { const e = g.e, r = q => sorte(g.sem, 930 + q); g.som[0] = pesa(e.som[0], r(0), 34); g.som[1] = pesa(e.som[1], r(1), 34); const cor = ES.corDe(g.som[1].n), l = e.som[2].filter(x => ES.corDe(x.n) !== cor && x.n !== g.som[1].n); g.som[2] = pesa(l.length ? l : e.som[2].filter(x => x.n !== g.som[1].n), r(2), 34); g.som[3] = pesa(e.kits, r(3), 45); }
// escreve a volta inteira que g.escrita diz, com as ideias de agora
function volta(g) { g.prog = parteDe(g, g.escrita); g.secao = secaoDe(g, g.escrita); for (const t of [3, 0, 1, 2]) desenha(g, t); harmonia(g, 0); for (const t of [3, 0, 1, 2]) escreve(g, t, 0, g.e.n); }
// a música anda: a volta seguinte, com uma ou duas faixas ganhando outra ideia
function evolui(g) { g.escrita++; const x = sorte(g.sem, 3000 + g.escrita), muda = t => { if (!(g.trava >> t & 1)) g.ideia[t]++; }; muda(x & 3); if ((x >>> 4) % 100 < 45) muda((x & 3) + 1 + (x >>> 12) % 3 & 3); }

// ------------------------------------------------------------------ harmonia
const grauDe = (pc, tom, esc) => { let m = 12, r = 0; for (let i = 0; i < 7; i++) { const d = Math.abs((pc - tom - ESC[esc][i] + 30) % 12 - 6); if (d < m) { m = d; r = i; } } return r; };   // o grau mais perto
const doGrau = (g, tom, esc) => tom + ESC[esc][g % 7] + 12 * Math.floor(g / 7);
const diminuto = (g, esc) => (ESC[esc][(g + 4) % 7] - ESC[esc][g] + 12) % 12 === 6 && (ESC[esc][(g + 2) % 7] - ESC[esc][g] + 12) % 12 === 3;
// uma progressão: da lista do estilo ou, em `livre`% das músicas, inventada por função (tônica, subdominante, dominante) com pesos
const PLANOS = ['TTSD', 'TSTD', 'TSDT', 'STDT'], PESO_T = [0, 0, 0, 0, 5, 5, 2], PESO_S = [3, 3, 3, 1, 1], PESO_D = [4, 4, 4, 6];
function progressaoNova(g, q) {
  const e = g.e, x = sorte(g.semH, 10 + q); if (q && (x >>> 20) % 100 < 25) return g.progs ? g.progs[0] : progressaoNova(g, 0); if ((x >>> 12) % 100 >= e.livre) return de(e.prog, x);
  const pl = PLANOS[(x >>> 3) % 4]; let r = '', ant = -1; for (let i = 0; i < 4; i++) { const y = sorte(g.semH, 20 + 8 * q + i), l = pl[i] === 'T' ? PESO_T : pl[i] === 'S' ? PESO_S : PESO_D; let v = l[y % l.length]; if (v === ant) v = l[(y + 1 + (y >>> 8) % (l.length - 1)) % l.length]; if (diminuto(v, g.esc)) v = pl[i] === 'D' ? 4 : 3; ant = v; r += v === 4 && e.dom && menor(g.esc) ? 'e' : v; } return e.casa * 2 === e.passos ? [...r].map(c => c + c).join('') : r;
}
const parteDe = (g, v) => g.trava & 7 && g.prog ? g.prog : g.progs[v % 4 >= 2 ? 1 : 0];   // duas voltas numa harmonia, duas na outra; com melodia travada, não troca
// o acorde de uma casa: as notas da pessoa mandam; sem nenhuma, a progressão
function acordeDe(g, c, notas, prog) {
  const r = { tom: g.tom, esc: g.esc, grau: 0, raiz: 0, pcs: null };
  if (notas.length) {
    let grau;
    if (notas.length === 1) { grau = grauDe(notas[0] % 12, r.tom, r.esc); if (diminuto(grau, r.esc)) grau = (grau + 5) % 7; }   // raiz; num acorde diminuto a nota vira a terça
    else { let m = -1; grau = 0; const baixa = Math.min(...notas) % 12; for (let k = 0; k < 7; k++) { let p = 0; for (const n of notas) for (let j = 0; j < 4; j++) if (n % 12 === doGrau(k + 2 * j, r.tom, r.esc) % 12) p += j < 3 ? 4 : 3; if (doGrau(k, r.tom, r.esc) % 12 === baixa) p += 2; if (diminuto(k, r.esc)) p -= 2; if (p > m) { m = p; grau = k; } } }
    r.grau = grau; if (notas.length > 2) { r.pcs = []; for (const n of notas) { const p = doGrau(grauDe(n % 12, r.tom, r.esc), r.tom, r.esc) % 12; if (!r.pcs.includes(p) && r.pcs.length < 4) r.pcs.push(p); } if (r.pcs.length < 3) r.pcs = null; }
  } else { const x = prog.charCodeAt(c % prog.length); if (x >= 97) { r.grau = x - 97; if (menor(r.esc)) r.esc = 7; } else r.grau = x - 48; if (diminuto(r.grau, r.esc)) r.grau = (r.grau + 5) % 7; }   // letra: dominante com a sétima maior
  r.raiz = doGrau(r.grau, r.tom, r.esc) % 12; return r;
}
// a inversão mais perto da anterior, sem sair da região
function vozes(pcs, antes, centro, aberto) {
  const n = pcs.length, o = pcs.slice().sort((a, b) => a - b); let m = 1 << 30, r = null;
  for (let inv = 0; inv < n; inv++) for (let oit = 3; oit < 7; oit++) {
    const v = []; let u = -1; for (let k = 0; k < n; k++) { let x = o[(inv + k) % n] + 12 * oit; while (x <= u) x += 12; v.push(x); u = x; }
    let s = 0; for (const x of v) s += x; let custo = Math.abs(s - centro * n) * 2; if (antes) for (let k = 0; k < n; k++) custo += 3 * Math.abs(v[k] - antes[Math.min(k, antes.length - 1)]);
    if (v[0] < centro - 14 || v[n - 1] > centro + 16) custo += 400; for (let k = 1; k < n; k++) if (v[k] - v[k - 1] < 2) custo += k < 2 ? 50 : 12; if (custo < m) { m = custo; r = v; }   // (dois vizinhos a um semitom, embaixo, embolam)
  }
  if (aberto && n === 4) { r[2] -= 12; r.sort((a, b) => a - b); } return r;
}
const perto = (pc, alvo) => { let n = alvo - (alvo - pc + 120) % 12; if (alvo - n > 6) n += 12; return n; };   // a oitava de pc mais perto do alvo
const casaBaixo = (pc, lo) => lo + (pc - lo + 120) % 12;
// a região boa de um som (os gravados e os instrumentos de verdade têm uma): quantas oitavas mover o centro
const cabe = (s, centro, folga) => { const f = s && s.r; if (!f) return centro; while (centro + folga > f[1] && centro - folga > f[0]) centro -= 12; while (centro - folga < f[0] && centro + folga < f[1]) centro += 12; return centro; };
const centros = g => { const [, c, a] = g.e.reg; return [cabe(g.som[1], c + g.alto, 9), cabe(g.som[2], a, 8)]; };
// calcula as casas de `ini` em diante para a volta que está sendo escrita
function harmonia(g, ini) {
  const e = g.e, lo = e.reg[0], [centro] = centros(g);
  for (let c = ini; c < e.nc; c++) {
    const k = g.casas[c], a = acordeDe(g, c, g.usr[c], g.prog), v = c ? g.casas[c - 1] : null; k.tom = a.tom; k.esc = a.esc; k.grau = a.grau; k.raiz = a.raiz; k.masc = mascara(a.tom, a.esc); k.dele = g.usr[c].length ? g.usr[c] : null;
    if (g.ac === 3) { const r = casaBaixo(a.raiz, centro - 6), q = r + (doGrau(a.grau + 4, 0, a.esc) - doGrau(a.grau, 0, a.esc)); k.voz = [r, q, r + 12]; }
    else { const p = a.pcs || RECEITAS[g.ac].map(d => doGrau(a.grau + d, a.tom, a.esc) % 12); k.voz = vozes(p, v && v.voz.length === p.length ? v.voz : null, centro, e.aberto); }
    k.pcs = 0; for (let j = 0; j < 4; j++) if (j < 3 || g.ac === 1 || g.ac === 2) k.pcs |= 1 << doGrau(a.grau + 2 * j, a.tom, a.esc) % 12; for (const n of k.voz) k.pcs |= 1 << n % 12;
    k.baixo = casaBaixo(a.raiz, lo); k.solo = escadaDo(k, e);
  }
  ancoras(g, ini);
}
// de onde o solo parte em cada casa: a nota da pessoa, ou uma nota do acorde perto da anterior
function ancoras(g, ini) {
  const [, alto] = centros(g);
  for (let c = ini; c < g.e.nc; c++) {
    const k = g.casas[c]; if (k.dele) { k.ancora = perto(naEscala(k.dele[0], k.masc) % 12, alto); continue; }
    const u = c ? g.casas[c - 1].ancora : alto, q = u + (sorte(g.semF[SOLO], lugar(11, 0, c)) % 7) - 3; k.ancora = perto3(k.pcs, Math.max(alto - 6, Math.min(alto + 6, q)));
  }
}
function perto3(masc, n) { for (let d = 0; d < 12; d++) { if (tem(masc, n - d)) return n - d; if (tem(masc, n + d)) return n + d; } return n; }   // a nota da máscara mais perto
const naEscala = (n, masc) => perto3(masc, n);
function escadaDo(k, e) { if (!e.pent) return k.masc; let m = k.pcs & k.masc; const p = menor(k.esc) ? [0, 2, 3, 4, 6] : [0, 1, 2, 4, 5]; for (const d of p) m |= 1 << doGrau(d, k.tom, k.esc) % 12; return m; }   // pentatônica + as notas do acorde
function anda(masc, n, q) { const s = q < 0 ? -1 : 1; for (q = Math.abs(q); q; q--) do n += s; while (!tem(masc, n)); return n; }
// a raiz da casa seguinte (a última olha para a próxima volta)
function proxima(g, c) { const e = g.e; if (c + 1 < e.nc) return g.casas[c + 1].raiz; const f = g.fila.filter(x => !x.entrou && x.volta === g.escrita + 1 && x.casa === 0).map(x => x.nota); return acordeDe(g, 0, f.length ? f : g.usr[0], parteDe(g, g.escrita + 1)).raiz; }

// ------------------------------------------------------------------ os desenhos de cada faixa para esta volta: quatro compassos
const energia = (g, i) => +(g.escrita ? ARCOS[g.arco][((g.escrita - 1) % 8) * 2 + (i >= g.e.n / 2 ? 1 : 0)] : COMECO[g.comeco][i >= g.e.n / 2 ? 1 : 0]);
const LETRA = { b: 0, a: 1, s: 2 }, LIMIAR = [1, 2, 4], toca_ = (g, t, i) => {
  const r = [...g.ordem].findIndex(x => LETRA[x] === t); if (quebra(g, i) >> t & 1) return false;
  if (r === 2 && !g.escrita) return g.cedo < 50 || (g.cedo < 90 && i >= g.e.n / 2);   // a terceira, na primeira volta: metade das músicas desde o começo, 40% na segunda metade, 10% espera
  return energia(g, i) >= LIMIAR[r];
};
/* a quebra (o "drop"): a meia volta de energia 2, em que o solo e a percussão saem e a música volta cheia logo depois. A semente varia o que mais
 * sai no fim dela (nada, a bateria, o baixo, ou tudo), por quanto (meio compasso, um, dois; o silêncio, no máximo um) e como a música volta
 * (direto; com prato e bumbo; com rufo de caixa). h: qual meia volta, desde a segunda volta da música */
function sorteQuebra(g, h) { return h < 0 || ARCOS[g.arco][h % 16] !== '2' ? null : sorte(g.sem, 0x10000 + h); }
const meia = (g, i) => g.escrita ? (g.escrita - 1) * 2 + (i >= g.e.n / 2 ? 1 : 0) : -1;
function quebra(g, i) {                                                 // bits: 1 baixo, 2 acorde, 4 solo, 8 bateria, 16 rufo
  const x = sorteQuebra(g, meia(g, i)); if (x === null) return 0; const m = g.e.n / 2, falta = m - i % m, q = x % 100, o = q < 30 ? 0 : q < 55 ? 8 : q < 75 ? 1 : 15, dura = g.e.passos >> 1 << (x >>> 8) % (o === 15 ? 2 : 3);
  return (falta <= dura ? o : 0) | ((x >>> 12) % 3 === 2 && falta <= 4 ? 16 : 0);
}
const pedaco = (l, b, P) => l.length > P ? l.slice((b & 1) * P, (b & 1) * P + P) : l;   // o compasso b de um desenho de um ou dois compassos
const secaoDe = (g, v) => { const n = g.e.secoes ? g.e.secoes.length : 0; if (n < 2 || v % 4 < 2) return 0; return 1 + (sorte(g.sem, 600 + (v >> 2)) + v) % (n - 1); };   // duas voltas na primeira parte, depois as outras
function desenha(g, t) { if (g.trava >> t & 1 && g.des[t]) return; g.des[t] = [desBaixo, desAcorde, desSolo, desBateria][t](g, g.semF[t], g.ideia[t]); }
// uma ideia principal A que dura, e uma B que muda mais: A A' B A''. Devolve [A, B, forma]
function duas(lista, s, k) { const a = sorte(s, 100 + (k / 3 | 0)) % lista.length; let b = sorte(s, 120 + k) % lista.length; if (b === a) b = (a + 1 + (sorte(s, 140 + k) >>> 4) % Math.max(1, lista.length - 1)) % lista.length; return [lista[a], lista[b], sorte(s, 160 + k) % 4]; }
const TROCA = { R: '8R5r', r: 'R5r8', 5: 'R583', 8: '5R87', 3: '5R35', 7: '8577' };
function desBaixo(g, s, k) {
  const e = g.e, P = e.passos, [A, B, f] = duas(e.baixo, s, k), r = [];
  for (let b = 0; b < e.comp; b++) {
    const usaB = f === 0 ? b === 2 : f === 1 ? b & 1 : f === 2 ? b === 3 : 0; let l = usaB ? B : A; l = l[0] === 'K' ? doBumbo(g, b, l.length > 1) : pedaco(l, b, P); let o = ''; const c8 = e.casa * 2 === P;
    for (let i = 0; i < P; i++) {
      let x = l[(i + g.gira) % P]; const y = sorte(s, lugar(30, k, b * P + i));
      if (b && i % 4 && TROCA[x] && i % e.casa && y % 100 < 22) x = TROCA[x][(y >>> 8) % 4];                              // o mesmo ritmo, outra nota nos passos fracos
      if (b === 3 && !c8 && i === P - 2 && (x === '.' || x === '-') && l[P - 1] === '.' && y % 100 < 45) x = 'a';           // chega no próximo acorde andando
      o += x;
    }
    r.push(o);
  }
  return r;
}
// o baixo preso ao bumbo: raiz em cada golpe dele, às vezes quinta ou oitava nos fracos
function doBumbo(g, b, longo) {
  const P = g.e.passos, hit = new Uint8Array(P); for (const l of g.bat || []) if (/^(bumbo|bumbo2|zabumba|zababerta)$/.test(l.peca) && !l.tempero) { const d = pedaco(l.d, b, P); for (let i = 0; i < P; i++) if ('oxX'.includes(d[i])) hit[i] = 1; }
  let o = '', vivo = 0; for (let i = 0; i < P; i++) { if (hit[i]) { const y = sorte(g.semF[0], lugar(34, g.ideia[0], b * P + i)) % 100; o += !i ? 'H' : y < 64 ? 'R' : y < 82 ? '5' : y < 92 ? '8' : 'r'; vivo = longo ? P : 1; } else if (vivo) { o += '-'; vivo--; } else o += '.'; } return o;
}
function desAcorde(g, s, k) {
  const e = g.e, P = e.passos, [A, B, f] = duas(e.acorde, s, k), r = [];
  for (let b = 0; b < e.comp; b++) { const l = pedaco((f === 0 ? b === 2 : f === 1 ? b === 3 : f === 2 ? b > 1 : 0) ? B : A, b, P); let o = ''; for (let i = 0; i < P; i++) { let x = l[(i + g.gira) % P]; const y = sorte(s, lugar(31, k, b * P + i)) % 100; if (b && i % 4 && x === 'x' && y < 20) x = y < 12 ? 'o' : 't'; else if (b && x >= '1' && x <= '4' && y < 15) x = '' + (1 + (+x + y) % 4); o += x; } r.push(o); } return r;
}
// um motivo: escrito (com o contorno dele, invertido ou refeito) ou inventado em cima da cela do estilo
const PASSO = [1, 1, 1, 1, 1, 2, 2, 2, 0, 3];
function motivo(g, s, q) {
  const e = g.e, P = e.passos, x = sorte(s, 200 + q), r = new Array(P).fill(VAZIO), max = e.solta ? 5 : 8;
  if (x % 100 < 50 || !e.cela) { const m = e.motivos[(x >>> 8) % e.motivos.length], vira = (x >>> 16) % 6 === 0 ? -1 : 1; for (let i = 0; i < P; i++) r[i] = m[i] < SEGURA ? m[i] * vira : m[i]; if ((x >>> 20) % 100 < 40) contorno(r, s, q); return r; }
  let n = 0; const corta = 6 + (x >>> 12) % 5; for (let i = 0; i < P && n < max; i++) { const y = sorte(s, lugar(40, q, i)); if (y % corta < +e.cela[i] * (e.solta ? .6 : .9)) { r[i] = 0; n++; } } if (n < 2) { r[0] = 0; r[e.passos >> 1] = 0; }
  contorno(r, s, q); for (let i = 0; i < P; i++) if (r[i] < SEGURA) { let j = i + 1; while (j < P && r[j] === VAZIO) j++; const vao = j - i, y = sorte(s, lugar(41, q, i)) % 100; if (vao > 2 && y < 70) for (let z = i + 1; z < Math.min(j - 1, i + 2 + y % 4); z++) r[z] = SEGURA; } return r;
}
// passo curto 55%, salto de terça 27%, repete ou salta mais 18%; volta quando se afasta
function contorno(r, s, q) { let p = [0, 0, 2, 4, -1][sorte(s, 260 + q) % 5], dir = sorte(s, 270 + q) & 1 ? 1 : -1; for (let i = 0; i < r.length; i++) { if (r[i] >= SEGURA) continue; r[i] = p; const y = sorte(s, lugar(42, q, i)); if ((y >>> 8) % 100 < 32) dir = -dir; if (p > 4) dir = -1; if (p < -1) dir = 1; p += dir * PASSO[y % 10]; } }
// som que demora a nascer (voz, cama, sopro gravado) não serve para nota picada: a nota segue até a próxima, no máximo três passos
const estica = (g, t, ini, i) => ES.lento(g.som[t]) && i - ini < 3;
const ultimo = r => { for (let i = r.length - 1; i >= 0; i--) if (r[i] < SEGURA) return i; return -1; }, comFim = (r, v, longa) => { const o = r.slice(), u = ultimo(o); if (u < 0) return o; o[u] = v; if (longa) for (let i = u + 1; i < Math.min(o.length, u + 4); i++) o[i] = SEGURA; return o; };
const FORMAS = [['AaBc', 'ABac', 'AaAc', 'AaBa'], ['Aa.c', 'A.a.', 'A.B.', '.Aa.', 'AaB.']];
// frase de quatro compassos: pergunta A, resposta A', contraste B, volta A'' que pousa. B e as respostas mudam a cada ideia; o tema A dura três
function desSolo(g, s, k) {
  const e = g.e, A = motivo(g, s, k / 3 | 0), B = motivo(g, s, 60 + k).map(x => x < SEGURA ? x + (sorte(s, 290 + k) & 1 ? 2 : 0) : x), y = sorte(s, 300 + k), q = { A: comFim(A, [2, 4, 1, A[Math.max(0, ultimo(A))]][y % 4]), a: comFim(A, [0, 0, 2][(y >>> 4) % 3]), B, c: comFim(A, 0, 1), '.': A.map(() => VAZIO) };
  let f = de(FORMAS[e.solta ? 1 : 0], y >>> 8); if (f[0] === '.' && !k && g.cedo < 50) f = 'AaB.';   // (quem entra desde o começo não começa calado)
  return [...f].map(c => q[c]);
}
// a bateria: osso + parte (seção) + a carne sorteada + às vezes um tempero de Euclides
function desBateria(g, s, k) {
  const e = g.e, kt = g.som[3], l = [], poe = (peca, c, d, osso, tempero) => l.push({ peca, t: ES.tamborDe(kt, peca), c, d, osso, tempero, j: l.length });
  for (const [p, d] of e.osso) poe(p, 0, d, 1); if (e.secoes) for (const p in e.secoes[g.secao]) poe(p, 0, e.secoes[g.secao][p], 1);
  const n = e.carne.length; for (let j = 0; j < n; j++) { const [p, c, ...op] = e.carne[j], d = op[sorte(s, lugar(50, (k + n - 1 - j) / n | 0, j)) % op.length]; if (d) poe(p, c, d, 0); }   // a cada ideia, uma linha troca
  const y = sorte(s, 330 + (k >> 1)); if (e.tempero.length && y % 100 < 62) { const h = [3, 5, 7, 5][(y >>> 8) % 4], rot = (y >>> 12) % e.passos; let d = ''; for (let i = 0; i < e.passos; i++) d += (i + rot) % e.passos * h % e.passos < h ? i & 1 ? 'g' : 'o' : '.'; poe(e.tempero[(y >>> 20) % e.tempero.length], T_TEMPERO, d, 0, 1); }
  g.bat = l; return l;
}

// ------------------------------------------------------------------ escrever os passos [de, ate) de uma faixa
function limpa(b, i) { b.fill(0, i * TB, i * TB + TB); b[i * TB + 5] = PAUSA; }
function poeNota(b, i, ns, nivel, marca) { const p = i * TB; b.fill(0, p, p + TB); for (let k = 0; k < ns.length && k < 4; k++) b[p + k] = ns[k]; b[p + 4] = Math.min(4, ns.length); b[p + 5] = NOTA; b[p + 6] = marca || 0; b[p + 7] = 100; b[p + 8] = nivel * 85; }   // 85 = 01010101: o mesmo nível nas quatro
function poeLiga(b, i) { b.fill(0, i * TB, i * TB + TB); b[i * TB + 5] = LIGA; }
function escreve(g, t, ini, ate) {
  if (g.trava >> t & 1) return; ini = Math.max(0, ini); ate = Math.min(g.resto ? g.e.n - 2 : g.e.n, ate); if (ini >= ate) return;
  [baixo, acorde, solo, bateria][t](g, ini, ate); g.sujo.push([t, ini, ate]);
}
function baixo(g, ini, ate) {
  const e = g.e, b = g.passos[BAIXO], al = g.alvo[BAIXO], P = e.passos, lo = e.reg[0], sim = i => g.des[0][Math.floor(i / P)][i % P], on = i => toca_(g, BAIXO, i);
  for (let i = ini; i < ate; i++) {
    const c = Math.floor(i / e.casa), k = g.casas[c]; let x = sim(i), nivel = NORMAL, marca = 0; al[i] = c; if (!on(i)) { limpa(b, i); if (i === e.n - 1) g.fimBaixo = -1; continue; }
    if (x === '-' && i % e.casa === 0) {                              // nota segurada por cima da troca de acorde: só se já for a raiz nova
      let u = g.fimBaixo, j = i - 1; while (j >= 0 && b[j * TB + 5] === LIGA) j--; if (i) u = j >= 0 ? b[j * TB + 4] ? b[j * TB] : -1 : u; if (u < 0 || u % 12 !== k.raiz || (i && !on(i - 1))) x = 'R';
    }
    const r = k.baixo, up = d => r + doGrau(k.grau + d, 0, k.esc) - doGrau(k.grau, 0, k.esc); let n = r;
    if (x === '-') { let j = i; while (j > 0 && sim(j) === '-') j--; if ((j || sim(0) !== '-') && (sim(j) === '.' || !on(j))) limpa(b, i); else { poeLiga(b, i); if (i) al[i] = al[i - 1]; } continue; }
    switch (x) {
      case '.': limpa(b, i); if (i === e.n - 1) g.fimBaixo = -1; continue;
      case 'H': nivel = FORTE; break; case 'r': nivel = FRACA; break; case '5': n = up(4); break; case 'q': n = up(4) - 12; if (n < lo - 5) n += 12; break; case '3': n = up(2); break; case '6': n = up(5); break; case '7': n = up(6); break; case '8': n = r + 12; nivel = FRACA; break;
      case 'n': n = casaBaixo(proxima(g, c), lo); al[i] = c + 1; break; case 'a': case 'c': { const p = casaBaixo(proxima(g, c), lo); n = anda(k.masc, p, x === 'a' ? -1 : 1); nivel = FRACA; if (n < lo - 5) n += 12; break; }
      case 's': marca = DESLIZA; break; case 'S': marca = DESLIZA; n = r + 12; break;
    }
    if (nivel === NORMAL && i % 4 && sorte(g.semF[BAIXO], lugar(2, g.escrita, i)) % 100 < 14) nivel = FRACA; const rg = g.som[BAIXO].r; let nn = n + (g.som[BAIXO].oit || 0); if (rg) { while (nn < rg[0]) nn += 12; while (nn > rg[1] + 3) nn -= 12; } poeNota(b, i, [nn], nivel, marca); if (i >= e.n - 4) g.fimBaixo = n;
  }
}
function acorde(g, ini, ate) {
  const e = g.e, b = g.passos[ACORDE], P = e.passos, on = i => toca_(g, ACORDE, i);
  for (let i = ini; i < ate; i++) {
    const c = Math.floor(i / e.casa), k = g.casas[c], d = g.des[1][Math.floor(i / P)]; let x = d[i % P]; g.alvo[ACORDE][i] = c; if (!on(i)) { limpa(b, i); continue; }
    const v = k.voz, m = v.length; if (x === '-') { if (i % e.casa === 0) x = 'x'; else { let j = i; while (j % P && d[j % P] === '-') j--; if (d[j % P] === '.' || !on(j)) limpa(b, i); else poeLiga(b, i); continue; } }
    if (x === '.') { let j = i; while (j % P && i - j < 4 && d[j % P] === '.') j--; if (i % e.casa && d[j % P] !== '.' && j < i && estica(g, ACORDE, j, i) && b[(i - 1) * TB + 5] !== PAUSA) poeLiga(b, i); else limpa(b, i); continue; }
    let ns = v, nivel = NORMAL; if (x === 'X') nivel = FORTE; else if (x === 'o') nivel = FRACA; else if (x === 'g') nivel = FANTASMA; else if (x === 't') ns = v.slice(-2); else if (x === 'b') ns = [v[0]]; else if (x === 'd' || x === 'e' || x === 'f') { const z = v[Math.min(m - 1, x === 'd' ? 0 : x === 'e' ? 1 : 2)]; ns = [z, z + 12]; } else if (x >= '1' && x <= '4') ns = [+x <= m ? v[+x - 1] : v[0] + 12]; else if (x >= '5' && x <= '7') ns = [v[(+x - 5) % m] + 12];
    poeNota(b, i, ns, nivel, 0);
  }
}
function solo(g, ini, ate) {
  const e = g.e, b = g.passos[SOLO], P = e.passos, [, alto] = centros(g), ficha = i => g.des[2][Math.floor(i / P)][i % P];
  for (let i = ini; i < ate; i++) {
    const c = Math.floor(i / e.casa), k = g.casas[c]; let q = ficha(i); g.alvo[SOLO][i] = c; let ord2 = 0, resta = 0; for (let j = c * e.casa; j < (c + 1) * e.casa; j++) if (ficha(j) < SEGURA) { if (j < i) ord2++; else resta++; }
    const falta = k.dele ? Math.min(2, k.dele.length) - ord2 : 0;       // a nota da pessoa aparece sempre: se a frase cala nesta casa, ela entra no começo
    if (k.dele && i === c * e.casa && ord2 + resta < 1) q = 0; else if (k.dele && ord2 + resta < 1 && i < c * e.casa + 3) q = SEGURA;
    if (q === VAZIO && i % P && b[(i - 1) * TB + 5] !== PAUSA) { let j = i - 1; while (j % P && ficha(j) >= SEGURA) j--; if (estica(g, SOLO, j, i)) q = SEGURA; }
    if (!toca_(g, SOLO, i) && !k.dele || q === VAZIO) { limpa(b, i); continue; }
    if (q === SEGURA) { if (i % P && b[(i - 1) * TB + 5] !== PAUSA) poeLiga(b, i); else limpa(b, i); continue; }
    let n, nivel = i % 4 ? FRACA : NORMAL; const cauda = i + 1 < e.n && ficha(i + 1) === SEGURA && (i + 1) % P, forte = i % 4 === 0 || cauda, r = sorte(g.semF[SOLO], lugar(3, g.escrita, i));
    if (falta > 0) { n = k.ancora + naEscala(k.dele[ord2], k.masc) - naEscala(k.dele[0], k.masc); n = perto(n % 12, alto + (ord2 ? 2 : 0)); nivel = NORMAL; }   // o que a pessoa tocou aparece, na ordem em que ela tocou
    else {
      if (!forte && g.escrita && Math.floor(i / P) & 1 && r % 100 < 14) { limpa(b, i); continue; }   // respira, só nas respostas e depois da primeira volta
      let p = q; if (!forte && g.escrita && r % 100 > 90) p += r >>> 8 & 1 ? 1 : -1; n = anda(k.solo, k.ancora, p); if (forte && !tem(k.pcs & k.solo, n) && (r >>> 12) % 4) n = perto3(k.pcs & k.solo, n);
    }
    while (n > alto + 11) n -= 12; while (n < alto - 11) n += 12; poeNota(b, i, [n], nivel, 0);
  }
}
const FORCA = { g: FANTASMA, o: FRACA, x: NORMAL, X: FORTE, 1: FANTASMA, 2: FRACA, 3: NORMAL, 4: NORMAL, r: FRACA, R: FRACA, Q: FRACA }, RUFO = { r: 1, R: 2, Q: 3 };
const laneDe = (t, f) => Array.isArray(t) ? t[f] : t;                   // num kit com dois jeitos da mesma peça, a força escolhe qual: [normal, fantasma, fraca, forte]
function bateria(g, ini, ate) {
  const e = g.e, b = g.passos[BATERIA], P = e.passos, l = g.des[3], vira = g.escrita & 1, fim = e.n - P, vd = de(e.virada, sorte(g.semF[BATERIA], 400 + g.escrita)), kt = g.som[3];
  const bate = (i, t, f, rep) => { const p = i * TB, n = laneDe(t, f), w = (n & 3) * 2, q = n >> 2, ja = b[p + (n >> 3)] >> (n & 7) & 1; if (ja && f !== FORTE && f !== NORMAL) return; b[p + (n >> 3)] |= 1 << (n & 7); b[p + 2 + q] = b[p + 2 + q] & ~(3 << w) | f << w; b[p + 6 + q] = b[p + 6 + q] & ~(3 << w) | rep << w; };
  for (let i = ini; i < ate; i++) {
    b.fill(0, i * TB, i * TB + TB); const n = energia(g, i), cam = (n > 0 ? 2 : 0) | (n > 1 ? T_PRATOS : 0) | (n > 2 ? T_PERC : 0) | (n > 4 ? T_TEMPERO : 0), vi = vira && i >= fim, baixa = g.escrita && n < 3;
    const qb = quebra(g, i), volta = i % (e.n / 2) ? null : sorteQuebra(g, meia(g, i) - 1); if (qb & 16) bate(i, ES.tamborDe(kt, 'caixa'), [FRACA, FRACA, NORMAL, FORTE][i & 3], 0);   // a quebra: o rufo que chama a volta
    if (qb & 8) continue;
    if (volta !== null && (volta >>> 12) % 3 === 1) { bate(i, ES.tamborDe(kt, 'prato'), NORMAL, 0); bate(i, ES.tamborDe(kt, 'bumbo'), FORTE, 0); }
    if (i === 0 && g.escrita && !(g.escrita & 1) && n > 3 && e.casa === P) bate(0, ES.tamborDe(kt, 'prato'), FRACA, 0);   // depois da virada, um prato
    for (const x of l) {                                              // o osso vem primeiro: nada apaga, nem a virada
      if (!x.osso && (!(cam & x.c) || vi && vd.some(v => v[0] === x.peca))) continue; const c = x.d[(i + g.gira) % x.d.length]; if (c === '.') continue;
      if (c >= '1' && c <= '4' && sorte(g.semF[BATERIA], lugar(16 + x.j, g.escrita, i)) % 100 >= (c === '4' ? CHANCE[g.dens] >> 1 : CHANCE[g.dens])) continue;
      if (c === 'g' && !x.osso && !g.dens && n < 5 && sorte(g.semF[BATERIA], lugar(60 + x.j, g.ideia[3], i % P)) % 3 === 0) continue;   // música de pouca densidade: menos fantasmas
      let f = FORCA[c]; if (baixa && f === FORTE) f = NORMAL; bate(i, x.t, f, RUFO[c] || 0);
    }
    if (vi) for (const [p, d] of vd) { const c = d[(i - fim) % d.length]; if (c !== '.') bate(i, ES.tamborDe(kt, p), FORCA[c], RUFO[c] || 0); }
  }
}

// ------------------------------------------------------------------ a pessoa tocando
// o tom mais provável para as últimas notas: pesa mais o que é recente; prefere o jeito do estilo e o que divide mais notas com a escala de agora
function detecta(notas, tom, esc, preferida) {
  let melhor = null, seg = -1e9; const n = notas.length, ja = mascara(tom, esc); if (!n || notas.slice(-4).every(x => tem(ja, x))) return { tom, esc, folga: 0 };   // tudo cabe no tom de agora: não muda nada
  const peso = new Array(12).fill(0); for (let i = 0; i < n; i++) peso[notas[i] % 12] += i >= n - 4 ? 8 : 3; const ini = notas[Math.max(0, n - 4)] % 12, fim = notas[n - 1] % 12, baixa = Math.min(...notas.slice(-4)) % 12;
  for (let t = 0; t < 12; t++) for (const s of MODOS) {
    const m = mascara(t, s); let p = 0; for (let k = 0; k < 12; k++) p += peso[k] * (m >> k & 1 ? 2 : -6);
    if (ini === t) p += 5; if (fim === t) p += 4; if (baixa === t) p += 4; if (peso[t]) p += 6; if (peso[(t + 7) % 12]) p += 3; if (peso[(t + (menor(s) ? 3 : 4)) % 12]) p += 3;
    if (s === preferida) p += 8; else if (menor(s) === menor(preferida)) p += 2; for (let k = m & ja; k; k &= k - 1) p += 2; if (s === 7) p -= 4; if (s === 9 || s === 8) p -= 2; if (t === tom) p += 5;
    if (!melhor || p > melhor.p) { seg = melhor ? melhor.p : seg; melhor = { tom: t, esc: s, p }; } else if (p > seg) seg = p;
  }
  return { tom: melhor.tom, esc: melhor.esc, folga: melhor.p - seg };
}
// uma tecla. `junto`: outra tecla ainda está apertada (é um acorde). Devolve a ficha que entrou na fila
function toca(g, nota, junto) {
  const e = g.e, agora = g.relogio, abs = g.volta * e.n + agora;
  if (!g.preso) { g.memoria.push(nota); if (g.memoria.length > MEMORIA) g.memoria.shift(); const d = detecta(g.memoria, g.tom, g.esc, e.esc[0]); g.tom = d.tom; g.esc = d.esc; }
  let casa; const ult = g.fila[g.fila.length - 1];
  if (junto && ult && !ult.entrou && g.fila.filter(f => f.volta === ult.volta && f.casa === ult.casa).length < 4) casa = ult.volta * e.nc + ult.casa;
  else {
    casa = Math.floor((abs + 1) / e.casa) + 1;                          // a primeira casa que ainda não começou (com um passo de folga para escrever)
    if (g.cursor >= casa) casa = g.cursor + 1; const teto = (g.escrita + 2) * e.nc; if (casa >= teto) casa = Math.max(Math.floor((abs + 1) / e.casa) + 1, (g.escrita + 1) * e.nc);   // fila cheia: volta ao começo dela
    g.cursor = casa; g.fila = g.fila.filter(f => f.entrou || f.volta * e.nc + f.casa !== casa);
  }
  const f = { nota, casa: casa % e.nc, volta: Math.floor(casa / e.nc), passo: casa % e.nc * e.casa, pedida: abs, entrou: 0, quando: -1 }; g.fila.push(f); while (g.fila.length > 2 * REFILA) g.fila.shift();
  if (f.volta === g.escrita) aplica(g, f);                              // ainda dá nesta volta
  else if (f.volta === g.escrita + 1 && f.casa === 0) for (const t of [0, 1, 2]) escreve(g, t, Math.max(e.n - 4, (g.volta - g.escrita) * e.n + agora + 2), e.n);   // a antecipação do baixo, no fim desta volta, já aponta para ela
  return f;
}
// põe as notas da casa na harmonia e reescreve só o que ainda não tocou
function aplica(g, f) { const e = g.e, pos = (g.volta - g.escrita) * e.n + g.relogio; g.usr[f.casa] = g.fila.filter(x => x.volta === f.volta && x.casa === f.casa).map(x => x.nota); harmonia(g, f.casa); for (let t = 0; t < 3; t++) escreve(g, t, Math.max(0, pos + 2), e.n); }
const chegam = g => { for (const f of g.fila) if (f.volta === g.escrita) g.usr[f.casa] = g.fila.filter(x => x.volta === f.volta && x.casa === f.casa).map(x => x.nota); };
// avisa que o passo `p` (0 a n-1) começou. Devolve as fichas que acabaram de entrar
function passo(g, p) {
  const e = g.e, novas = []; if (p < g.relogio) g.volta++; g.relogio = p;
  if (p === 1 && g.resto) { g.resto = 0; for (const t of [3, 0, 1, 2]) escreve(g, t, e.n - 2, e.n); }
  if (p >= e.n - 2 && g.escrita === g.volta) { evolui(g); chegam(g); volta2(g); }
  for (const f of g.fila) if (!f.entrou && (g.volta > f.volta || (g.volta === f.volta && p >= f.passo))) { f.entrou = 1; f.quando = g.volta * e.n + p; novas.push(f); }
  return novas;
}
function volta2(g) { const n = g.e.n; g.resto = 0; g.prog = parteDe(g, g.escrita); g.secao = secaoDe(g, g.escrita); for (const t of [3, 0, 1, 2]) desenha(g, t); harmonia(g, 0); for (const t of [3, 0, 1, 2]) escreve(g, t, 0, n - 2); g.resto = 1; }   // a próxima volta: tudo menos os dois passos que ainda vão tocar
/* o que ainda vai tocar por causa das teclas: [{ ficha, faixa, passo, dura, notas, volta }]. É a música de verdade, calculada antes:
 * para a volta seguinte, uma cópia da música anda sozinha até lá. Vale até a pessoa tocar outra tecla. */
function copia(g) { const c = { ...g, usr: g.usr.map(x => x.slice()), fila: g.fila.map(f => ({ ...f })), memoria: g.memoria.slice(), casas: g.casas.map(k => ({ ...k })), passos: g.passos.map(b => b.slice()), alvo: g.alvo.map(b => b.slice()), ideia: g.ideia.slice(), semF: g.semF.slice(), som: g.som.slice(), des: g.des.slice(), progs: g.progs.slice(), efe: g.efe.map(x => ({ ...x })), sujo: [] }; return c; }
function esperando(g) {
  const r = [], vai = g.fila.map((f, q) => [f, q]).filter(([f]) => !f.entrou); if (!vai.length) return r; const e = g.e, pos = g.volta * e.n + g.relogio;
  const junta = (x, v, ate) => { for (let t = 0; t < 3; t++) for (const n of notasDe(x, t)) { if (n.passo >= ate) continue; const abs = v * e.n + n.passo, casa = v * e.nc + n.alvo; if (abs <= pos) continue; for (const [f, q] of vai) if (f.volta * e.nc + f.casa === casa && n.notas.some(k => k % 12 === naEscalaPc(x, n.alvo % e.nc, f.nota))) r.push({ ficha: q, faixa: t, passo: n.passo, dura: n.dura, notas: n.notas, volta: v }); } };
  junta(g, g.escrita, g.resto ? e.n - 2 : e.n); if (vai.some(([f]) => f.volta > g.escrita)) { const c = copia(g); if (c.resto) { c.resto = 0; for (const t of [3, 0, 1, 2]) escreve(c, t, e.n - 2, e.n); junta(c, c.escrita, e.n); r.splice(0, r.length, ...r.filter((x, i) => r.findIndex(y => y.faixa === x.faixa && y.passo === x.passo && y.volta === x.volta && y.ficha === x.ficha) === i)); } evolui(c); chegam(c); volta2(c); c.resto = 0; for (const t of [3, 0, 1, 2]) escreve(c, t, e.n - 2, e.n); junta(c, c.escrita, e.n); }
  return r;
}
const naEscalaPc = (g, c, nota) => naEscala(nota, g.casas[c].masc) % 12;

// ------------------------------------------------------------------ mexer numa faixa só
const posicao = g => (g.volta - g.escrita) * g.e.n + g.relogio;
function reescreve(g, t) { desenha(g, t); if (t === ACORDE) harmonia(g, 0); if (t === SOLO) ancoras(g, 0); escreve(g, t, posicao(g) + 2, g.e.n); }
function refaz(g, t) {                                                  // outra ideia para a faixa; as outras não mudam
  if (g.trava >> t & 1) return false; const e = g.e, antes = g.passos[t].slice(0, e.n * TB), s0 = g.semF[t], guarda = g.sujo, bat = g.bat;
  for (let k = 1; k < 16; k++) { g.semF[t] = sorte(s0, 2000 + k); g.sujo = []; g.des[t] = null; desenha(g, t); if (t === SOLO) ancoras(g, 0); [baixo, acorde, solo, bateria][t](g, 0, e.n); let dif = 0; for (let i = 0; i < e.n; i++) { let d = 0; for (let j = 0; j < TB; j++) d |= g.passos[t][i * TB + j] ^ antes[i * TB + j]; if (d) dif++; } if (dif >= 4) break; }
  const fim = g.resto ? e.n - 2 : e.n, ini = Math.max(0, posicao(g) + 2), novo = g.passos[t].slice(ini * TB, fim * TB); g.passos[t].set(antes); if (fim > ini) { g.passos[t].set(novo, ini * TB); guarda.push([t, ini, fim]); } g.sujo = guarda; return true;
}
const trava = (g, t, on) => { g.trava = on ? g.trava | 1 << t : g.trava & ~(1 << t); if (!on) { g.des[t] = null; reescreve(g, t); } };
const cala = (g, t, on) => { g.mudo = on ? g.mudo | 1 << t : g.mudo & ~(1 << t); };
// outro preset, pelo nome (qualquer um do Sloop) ou o próximo da lista do estilo. As notas ficam; só mudam de oitava se o som pedir
function trocaSom(g, t, nome) {
  const l = t === BATERIA ? g.e.kits : g.e.som[t], n = x => x.n || x; if (nome === undefined) { const i = l.findIndex(x => n(x) === n(g.som[t])); g.som[t] = l[(i + 1) % l.length]; }
  else if (t === BATERIA) { if (!ES.existeKit(nome)) return null; g.som[t] = nome; } else { const x = l.find(y => y.n === nome); if (!x && !ES.existe(nome)) return null; g.som[t] = x || { n: nome, p: { ...ES.JEITO[nome] }, oit: t === BAIXO ? ES.OITAVA[nome] || 0 : 0, r: ES.regiao(nome) }; }
  if (!(g.trava >> t & 1)) { g.des[t] = null; reescreve(g, t); } return n(g.som[t]);
}
const EFEITOS = ['sujeira', 'coro', 'eco', 'sala', 'filtro', 'volume'];
const efeito = (g, t, nome, v) => { if (!EFEITOS.includes(nome)) throw new Error('efeito que não existe: ' + nome); if (v === null) delete g.efe[t][nome]; else g.efe[t][nome] = v | 0; };   // null volta ao do estilo
function esquece(g) { g.usr = g.usr.map(() => []); g.fila = []; g.memoria = []; g.cursor = -1; if (!(g.trava & 7)) { g.tom = de(g.e.tons, sorte(g.sem, 901)); g.esc = pesa(g.e.esc, sorte(g.sem, 902), 60); } }   // volta à harmonia do estilo (na próxima volta)
function recomeca(g) { g.volta = g.escrita = g.relogio = g.resto = 0; g.cursor = -1; g.fimBaixo = -1; for (const f of g.fila) if (!f.entrou) g.usr[f.casa] = g.fila.filter(x => !x.entrou && x.casa === f.casa).map(x => x.nota); g.fila = []; for (const t of FAIXAS) if (!(g.trava >> t & 1)) { g.ideia[t] = 0; g.des[t] = null; } if (!g.bat) desenha(g, 3); volta(g); }   // PLAY: do começo, com os sons, as travas e as notas que já estavam
const prende = (g, tom, esc) => { g.preso = tom === null ? 0 : 1; if (g.preso) { g.tom = tom; g.esc = esc; } };

// ------------------------------------------------------------------ guardar, abrir e levar uma faixa
const B64 = 'ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/';
const paraTexto = b => { let s = ''; for (let i = 0; i < b.length; i += 3) { const x = b[i] << 16 | (b[i + 1] || 0) << 8 | (b[i + 2] || 0); s += B64[x >> 18] + B64[x >> 12 & 63] + (i + 1 < b.length ? B64[x >> 6 & 63] : '=') + (i + 2 < b.length ? B64[x & 63] : '='); } return s; };
const doTexto = (s, n) => { const b = new Uint8Array(n); let o = 0; for (let i = 0; i + 3 < s.length; i += 4) { const x = [0, 1, 2, 3].map(k => Math.max(0, B64.indexOf(s[i + k]))), v = x[0] << 18 | x[1] << 12 | x[2] << 6 | x[3]; for (const y of [v >> 16, v >> 8 & 255, v & 255]) if (o < n) b[o++] = y; } return b; };
// uma faixa sozinha, com o som, o efeito e a harmonia em que foi escrita
const pega = (g, t) => ({ faixa: t, estilo: g.e.id, n: g.e.n, passosCompasso: g.e.passos, casa: g.e.casa, passos: paraTexto(g.passos[t].subarray(0, g.e.n * TB)), alvo: t < 3 ? [...g.alvo[t].subarray(0, g.e.n)] : null, som: t === BATERIA ? g.som[t] : { ...g.som[t] }, fx: g.fx[t] ? g.fx[t].slice() : null, efe: { ...g.efe[t] }, casas: g.casas.map(k => ({ raiz: k.raiz, masc: k.masc })) });
/* põe essa faixa em outra música e trava. As notas acompanham a harmonia de lá: cada uma anda o que a raiz da casa andou, e cai na escala.
 * igual: sem adaptar (é a mesma música). */
function poe(g, t, f, igual) {
  if (!!(t === BATERIA) !== !!(f.faixa === BATERIA)) return false; const e = g.e, orig = doTexto(f.passos, f.n * TB), b = g.passos[t], P = f.passosCompasso;
  if (igual && f.n === e.n) { b.set(orig); if (t < 3 && f.alvo) g.alvo[t].set(f.alvo); }
  else for (let i = 0; i < e.n; i++) {
    const bar = Math.floor(i / e.passos), k = i % e.passos, j = k < P ? bar % (f.n / P) * P + k : -1; if (j < 0) { if (t === BATERIA) b.fill(0, i * TB, i * TB + TB); else limpa(b, i); continue; }
    b.set(orig.subarray(j * TB, j * TB + TB), i * TB); if (t === BATERIA) continue; const c = Math.floor(i / e.casa), de_ = f.casas[(f.alvo ? f.alvo[j] : Math.floor(j / f.casa)) % f.casas.length], para = g.casas[c]; g.alvo[t][i] = c;
    if (b[i * TB + 5] === NOTA) { const d = (para.raiz - de_.raiz + 18) % 12 - 6; for (let q = 0; q < b[i * TB + 4]; q++) b[i * TB + q] = Math.max(20, Math.min(103, naEscala(b[i * TB + q] + d, para.masc))); }
  }
  g.som[t] = f.som; if (f.fx) g.fx[t] = f.fx.slice(); g.efe[t] = { ...f.efe }; g.trava |= 1 << t; g.sujo.push([t, 0, e.n]); return true;
}
// a música inteira, do jeito que está tocando agora. JSON puro
const salva = (g, nome) => ({ chuvaFM: 'musica', v: 2, nome: nome || g.e.nome, estilo: g.e.id, semente: g.sem, tom: g.tom, esc: g.esc, bpm: g.bpm, swing: g.swing, mudo: g.mudo, travaAntes: g.trava, resto: { semH: g.semH, semF: g.semF.slice(), ideia: g.ideia.slice(), ac: g.ac, gira: g.gira, arco: g.arco, comeco: g.comeco, dens: g.dens, alto: g.alto, ordem: g.ordem, preso: g.preso, progs: g.progs.slice(), prog: g.prog, escrita: g.escrita, usr: g.usr.map(x => x.slice()) }, faixas: FAIXAS.map(t => pega(g, t)) });
/* abre: as notas voltam exatamente como foram guardadas, com as quatro faixas travadas (senão a música seguiria mudando). Destravar uma faixa
 * devolve a variação a ela, dali para a frente. */
// estilos que saíram em 17/12/2026: uma música guardada neles abre no parente mais próximo (as notas e os sons são os guardados)
const HERDEIRO = { dub: 'reggae', 'uk-garage': 'house', drill: 'trap', amapiano: 'afro-house', electro: 'synth-pop', merengue: 'bachata', dembow: 'reggaeton', guaracha: 'house', 'partido-alto': 'samba', choro: 'samba' };
function abre(d) {
  if (!d || d.chuvaFM !== 'musica' || !Array.isArray(d.faixas) || d.faixas.length !== 4) throw new Error('este arquivo não é uma música do RainFM'); const g = nova(HERDEIRO[d.estilo] || d.estilo, d.semente, { tom: d.tom, esc: d.esc }), r = d.resto;
  for (const k of ['semH', 'ac', 'gira', 'arco', 'comeco', 'dens', 'alto', 'ordem', 'preso', 'prog']) g[k] = r[k]; g.semF = r.semF.slice(); g.ideia = r.ideia.slice(); g.progs = r.progs.slice(); g.usr = r.usr.map(x => x.slice()); g.bpm = d.bpm; g.swing = d.swing; g.mudo = d.mudo & 15;
  g.des = [null, null, null, null]; for (const t of FAIXAS) g.som[t] = d.faixas[t].som; g.trava = 7; volta(g); for (const t of FAIXAS) poe(g, t, d.faixas[t], 1); g.trava = 15; return g;
}

// ------------------------------------------------------------------ ler de volta (para telas e testes)
function notasDe(g, t) {                                                // [{ passo, dura, notas, nivel, marca, alvo }] ou, na bateria, [{ passo, tambor, nivel, rufo }]
  const r = [], b = g.passos[t], n = g.e.n; if (t === BATERIA) { for (let i = 0; i < n; i++) for (let l = 0; l < 16; l++) if (b[i * TB + (l >> 3)] >> (l & 7) & 1) r.push({ passo: i, tambor: l, nivel: b[i * TB + 2 + (l >> 2)] >> (l & 3) * 2 & 3, rufo: 1 + (b[i * TB + 6 + (l >> 2)] >> (l & 3) * 2 & 3) }); return r; }
  for (let i = 0; i < n; i++) { const p = i * TB; if (b[p + 5] === NOTA && b[p + 4]) { let d = 1; while (i + d < n && b[(i + d) * TB + 5] === LIGA) d++; r.push({ passo: i, dura: d, notas: [...b.subarray(p, p + b[p + 4])], nivel: b[p + 8] & 3, marca: b[p + 6], alvo: g.alvo[t][i] }); } } return r;
}
// quanto do tempo a faixa soa, de 0 a 1, pelos desenhos (a mesa usa isso: acorde cheio e longo soa mais alto que o mesmo acorde picado)
function ocupa(g, t) { const d = g.des[t]; let n = 0, tot = 0; if (t === BATERIA) return .5; for (const b of d) { let m = 0, u = 0; for (const x of b) { if (t === SOLO ? x !== VAZIO : x !== '.') { u++; if (t === ACORDE ? x !== '-' && x !== 'b' && !(x >= '1' && x <= '7') : 1) m++; } } if (u) { n += u; tot += b.length; } } return tot ? Math.max(.1, n / tot) : .5; }
// o osso que a bateria tem de ter na volta que está escrita: [{ peca, tambores, passos }] de um ou dois compassos
function ossoDe(g) { const e = g.e, P = e.passos, l = e.osso.slice(); if (e.secoes) l.push(...Object.entries(e.secoes[g.secao])); return l.map(([peca, d]) => { const t = ES.tamborDe(g.som[3], peca), golpes = []; for (let i = 0; i < e.n; i++) { const c = d[(i + g.gira) % d.length]; if (c !== '.' && !(c >= '1' && c <= '4')) golpes.push([i, Array.isArray(t) ? [...new Set(t)] : [t]]); } return { peca, golpes }; }); }
const nomeTom = (tom, esc) => NOMES[tom] + ' ' + NOME_ESC[esc], nomeAcorde = k => NOMES[k.raiz] + (menor3(k) ? 'm' : '');
const menor3 = k => (ESC[k.esc][(k.grau + 2) % 7] - ESC[k.esc][k.grau] + 12) % 12 === 3;
// o que os dados de um estilo ocupam em C: 4 bits por passo nos desenhos, um byte no resto
function peso(e) {
  const meio = l => Math.ceil(l / 2), soma = (l, f) => l.reduce((a, x) => a + f(x), 0), linha = ([, d]) => 1 + meio(d.length);
  const q = { cabeca: 2 + 2 + 2 + 4 + 1 + e.esc.length + e.ac.length + 3 + 3 + 6 + 4 + meio(e.passos) + e.tempero.length + Object.keys(e.g).length * 2, progressoes: soma(e.prog, p => 1 + meio(p.length)), osso: soma(e.osso, linha) + (e.secoes ? soma(e.secoes, s => 1 + soma(Object.entries(s), linha)) : 0), carne: soma(e.carne, ([, , ...o]) => 2 + soma(o, d => d ? 1 + meio(d.length) : 1)), virada: soma(e.virada, v => 1 + soma(v, linha)), baixo: soma(e.baixo, l => l[0] === 'K' ? 1 : meio(l.length)), acorde: soma(e.acorde, l => meio(l.length)), solo: soma(e.motivos, l => meio(l.length)), sons: soma(e.som, f => soma(f, x => 2 + Object.keys(x.p).length * 2)) + e.kits.length * 2, nome: 10 };
  q.total = Object.values(q).reduce((a, b) => a + b, 0); return q;
}
G.Gerador = { nova, toca, passo, refaz, trava, cala, trocaSom, efeito, EFEITOS, esquece, recomeca, prende, detecta, esperando, salva, abre, pega, poe, notasDe, ossoDe, quebra, ocupa, energia, nomeTom, nomeAcorde, mascara, peso, sorte, harmonia, acordeDe, ESC, MODOS, NOMES, NOME_ESC, NP, TB, BAIXO, ACORDE, SOLO, BATERIA };
})(typeof globalThis !== 'undefined' ? globalThis : self);
