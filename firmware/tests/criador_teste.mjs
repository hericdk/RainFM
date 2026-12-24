#!/usr/bin/env node
/* SPDX-License-Identifier: GPL-3.0-only
 * chuvaFM: prova o criador de músicas em C contra o da página, passo a passo, com o firmware inteiro rodando em wasm.
 *   node tests/criador_teste.mjs [--sementes=20] [--voltas=8] [--fonte=../web/gerador] [--audio=pasta]
 * Precisa de /usr/bin/python3 com ziglang. Os dados (criador_dados.h) têm de ser da mesma versão de --fonte: rode tools/gen_estilos.mjs antes. */
import fs from 'node:fs'; import os from 'node:os'; import path from 'node:path'; import { execFileSync } from 'node:child_process'; import { fileURLToPath } from 'node:url';
import { mundo, listaDe } from '../tools/gen_estilos.mjs';
const R = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..'), op = (n, d) => (process.argv.find(a => a.startsWith('--' + n + '=')) || `--${n}=${d}`).slice(n.length + 3);
const LISTA = listaDe(path.join(R, 'firmware/src/criador_dados.h')), SEM = +op('sementes', 20), VOLTAS = +op('voltas', 8), FONTE = path.resolve(op('fonte', path.join(R, '../web/gerador'))), AUDIO = op('audio', ''), TMP = fs.mkdtempSync(path.join(os.tmpdir(), 'criador-')), W = path.join(TMP, 't.wasm');
const compila = () => { execFileSync('/usr/bin/python3', ['-B', '-m', 'ziglang', 'cc', '--target=wasm32-freestanding', '-O2', '-s', '-fno-builtin', '-ffreestanding', '-nostdlib', '-w', '-DUI_SMALL=', '-Ibuild/gen', '-Ifirmware/src', '-Ifirmware/hal', '-Iemulador', '-Wl,--no-entry', '-Wl,--export-memory', '-Wl,-z,stack-size=1048576', '-Wl,--global-base=1048576', '-o', W, 'tests/criador_teste.c'], { cwd: R, stdio: 'inherit' });
return new WebAssembly.Module(fs.readFileSync(W)); }, MOD = compila(); let mod = MOD; fs.rmSync(TMP, { recursive: true });
const liga = () => { const e = new WebAssembly.Instance(mod, {}).exports; e.emu_flash_vazia(); e.emu_init(); e.emu_start(); e.emu_render(256); return e; };
const js = mundo(FONTE), G = js.Gerador, ES = js.Estilos, TB = 10; let e = liga();
const ids = {}; for (let k = 0; ; k++) { const p = e.emu_nome(k); if (!p) break; const m = new Uint8Array(e.memory.buffer); let s = ''; for (let i = p; m[i]; i++) s += String.fromCharCode(m[i]); ids[s] = e.emu_nome_id(k); }
const tp = (t, n) => e.emu_tp(t, ids[n]), gp = n => e.emu_gp(ids[n]), bytes = t => new Uint8Array(e.memory.buffer, e.t_passos(t), 64 * TB).slice();
let quebras = 0, feitos = 0, erros = 0; const falha = {}, ok = (c, m) => { feitos++; if (!c) { erros++; falha[m] = (falha[m] || 0) + 1; if (falha[m] < 3) console.log('FALHOU', m); } return c; };
const LV = k => js.Estilos.E.find(x => x.id === LISTA[k]).n, iguais = (g, onde) => { let r = true; ok(e.t_le(14, 0) === g.e.n, 'tamanho da volta'); for (let t = 0; t < 4; t++) { const a = bytes(t), b = g.passos[t]; let d = -1; for (let i = 0; i < g.e.n * TB && d < 0; i++) if (a[i] !== b[i]) d = i; if (!ok(d < 0, 'C igual ao JS')) { if (falha['C igual ao JS'] < 6) console.log('   ', onde, 'faixa', t, 'passo', d / 10 | 0, 'C', [...a.slice((d / 10 | 0) * 10, (d / 10 | 0) * 10 + 10)] + '', 'JS', [...b.slice((d / 10 | 0) * 10, (d / 10 | 0) * 10 + 10)] + ''); r = false; } } return r; };
/* anda os dois juntos até o passo abs; faz(abs) acontece logo depois de cada passo novo */
function juntos(g, ate, faz) { let u = juntos.u ?? -1; for (let guarda = 0; u < ate && guarda < 1e6; guarda++) { e.t_anda(4); const p = e.t_passo(); e.t_quadro(); if (p > u) { for (let q = u + 1; q <= p; q++) G.passo(g, q % g.e.n); u = p; if (faz) faz(u); } } juntos.u = u; }
const comeca = (k, s, o) => { e.t_comeca(k, s); juntos.u = -1; return G.nova(LISTA[k], s, o); };

// ------------------------------------------------------------------ 1. todos os estilos: igual ao JS, osso, escala, passos válidos, sementes
const assin = {}, t0 = Date.now();
for (let k = 0; k < LISTA.length; k++) for (let s = 1; s <= SEM; s++) {
  const sem = s * 7919 % 65521, g = comeca(k, sem), nome = LISTA[k] + '/' + sem; iguais(g, nome + ' começo');
  ok(gp('G_BPM') === g.bpm && gp('G_SWING') === g.swing, 'andamento');
  for (let t = 0; t < 3; t++) { const [m, p] = ES.som(g.som[t].n); ok(e.t_le(0, t) === m && e.t_le(1, t) === p, 'som'); ok(tp(t, 'P_REV') === (g.som[t].p.P_REV ?? g.fx[t][0]) && tp(t, 'P_DLY') === (g.som[t].p.P_DLY ?? g.fx[t][1]), 'efeitos'); const nv = js.Ponte.prototype.nivel.call(null, g, t); ok(Math.abs(tp(t, 'P_LEVEL') - nv) <= 1, 'nível'); }
  ok(tp(3, 'P_E0') === ES.kit(g.som[3]) && gp('G_DRLVL') === js.Ponte.prototype.nivel.call(null, g, 3), 'kit'); ok([...new Int8Array(e.memory.buffer, e.t_micro(0), 64)].every((v, i) => i >= g.e.n || v === g.micro[i]), 'empurrão'); ok([0, 1, 2, 3].every(t => e.t_le(13, t) === g.e.n), 'LEN das quatro faixas é o da volta');
  const a = [0, 1, 2, 3].map(t => Buffer.from(bytes(t)).toString('base64')).join(); (assin[k] ||= new Set()).add(a); if (s <= 3) { e.t_comeca(k, sem); ok(a === [0, 1, 2, 3].map(t => Buffer.from(bytes(t)).toString('base64')).join(), 'mesma semente, mesma música'); juntos.u = -1; }
  for (let v = 0; v < VOLTAS; v++) {
    juntos(g, v * g.e.n + 1); iguais(g, nome + ' volta ' + v); const masc = e.t_le(11, 0);
    for (const o of G.ossoDe(g)) for (const [i, ts] of o.golpes) if (G.quebra(g, i) & 8) quebras++; else ok(ts.some(t => bytes(3)[i * TB + (t >> 3)] >> (t & 7) & 1), 'osso');
    for (let t = 0; t < 3; t++) { const b = bytes(t); for (let i = 0; i < g.e.n; i++) { const p = b.subarray(i * TB, i * TB + TB); ok(p[5] < 3 && p[4] <= 4 && (p[5] !== 0 || p[4] > 0) && (i || p[5] !== 1 || v), 'passo válido'); for (let j = 0; j < p[4]; j++) { const c = g.casas[i / g.e.casa | 0], r = g.som[t].r; ok(p[j] >= 20 && p[j] <= 108, 'nota no teclado'); if (t) ok(c.masc >> p[j] % 12 & 1 || c.pcs >> p[j] % 12 & 1, 'nota na escala'); else ok(!r || p[j] >= r[0] && p[j] <= r[1] + 3, 'baixo na região'); } } }
    juntos(g, v * g.e.n + g.e.n - 3); iguais(g, nome + ' fim da volta ' + v);
  }
}
for (const k in assin) ok(assin[k].size === SEM, 'sementes diferentes, músicas diferentes');
ok(quebras > 1000, 'a quebra cala a bateria em parte das músicas');
console.log(`1. estilos: ${LISTA.length} x ${SEM} sementes x ${VOLTAS * 4} compassos, ${((Date.now() - t0) / 1000).toFixed(0)} s`);

e = liga();
// ------------------------------------------------------------------ 2. travas, igual ao JS; VARIA em SEGUE: a harmonia vai atrás da tecla, no tom, da casa seguinte em diante
for (let k = 0; k < LISTA.length; k++) for (let s = 1; s <= 6; s++) {
  const g = comeca(k, s * 31), V = g.e.n;
  juntos(g, V * 7, u => { if (u === V * 2 + 20) { e.t_trava(s & 3); G.trava(g, s & 3, 1); } if (u === V * 5 + 30) { e.t_trava(s & 3); G.trava(g, s & 3, 0); } if (u % V === 10) iguais(g, LISTA[k] + ' passo ' + u); });
}
{ let mudou = 0, vezes = 0; const notas = (t, V) => { const b = bytes(t), r = []; for (let i = 0; i < V; i++) if (b[i * TB + 5] === 0) for (let j = 0; j < b[i * TB + 4]; j++) r.push(b[i * TB + j]); return r; };
  for (let k = 0; k < LISTA.length; k++) for (let s = 1; s <= 4; s++) {
    e = liga(); e.t_varia(5); e.t_comeca(k, s * 31); e.t_trava(s & 3); const V = e.t_le(14, 0), casa = e.t_le(17, 0), anda = ate => { do { e.t_anda(4); e.t_quadro(); } while (e.t_passo() < ate); };
    for (let n = 0; n < 12; n++) { anda(V + n * 13 + 5); const p = e.t_passo() % V, c = (Math.floor((p + 1) / casa) + 1) % (V / casa), a = [0, 1, 2, 3].map(bytes); e.t_nota(48 + (n * 7 + s) % 24, 1); e.t_nota(0, 0); const b = [0, 1, 2, 3].map(bytes);
      ok(e.t_le(6, c) === 1, 'SEGUE: a nota entra na casa seguinte'); for (let t = 0; t < 4; t++) { let d = -1; for (let i = 0; i < V * TB && d < 0; i++) if (a[t][i] !== b[t][i]) d = i / TB | 0; if (t < 3 && t !== (s & 3) && c) { vezes++; mudou += d >= 0; } ok(d < 0 || t < 3 && t !== (s & 3) && d > p, 'SEGUE: só o que ainda vai tocar muda, nunca a travada nem a bateria'); } }
    anda(V * 4 + 9); const m = e.t_le(11, 0); for (let t = 0; t < 3; t++) ok(notas(t, V).every(x => x >= 20 && x <= 108), 'SEGUE: nota no teclado'); ok(notas(1, V).length === 0 || m, 'SEGUE: escala'); e.t_varia(2); ok([...Array(8).keys()].every(c => !e.t_le(6, c)), 'sair de SEGUE solta a harmonia'); ok(!(e.t_sua() & ~(1 << (s & 3))), 'SEGUE não toma a faixa');
  } ok(mudou > vezes * .4, 'SEGUE: as faixas mudam'); console.log(`   SEGUE: ${mudou} de ${vezes} faixas mudaram na hora`); }
{ let q = 0; for (let k = 0; k < LISTA.length; k++) for (const niv of [0, 1, 3, 4]) { e = liga(); e.t_varia(niv); e.t_comeca(k, 500 + k * 7 + niv); e.t_trava(k & 3); const V = e.t_le(14, 0), casa = e.t_le(17, 0), preso = bytes(k & 3), som = [0, 1, 2].map(t => e.t_le(0, t) * 64 + e.t_le(1, t)) + '';
    for (let v = 1; v < 9; v++) { while (e.t_passo() < v * V + 6) { e.t_anda(4); e.t_quadro(); } ok(!Buffer.compare(preso, bytes(k & 3)), 'VARIA não mexe na faixa travada'); for (let t = 1; t < 3; t++) { const b = bytes(t); for (let i = 0; i < V; i++) if (b[i * TB + 5] === 0) for (let j = 0; j < b[i * TB + 4]; j++) { q++; ok(e.t_le(16, i / casa | 0) >> b[i * TB + j] % 12 & 1, 'VARIA: nota na escala da casa'); } } }
    ok(som === [0, 1, 2].map(t => e.t_le(0, t) * 64 + e.t_le(1, t)) + '', 'VARIA não troca o som sozinho'); } console.log(`   VARIA: ${q} notas conferidas na escala, com uma faixa travada`); }
console.log('2. travas, e a harmonia que segue as teclas'); e = liga();

// ------------------------------------------------------------------ 3. o que é da pessoa fica: trava, edição, troca de som, efeito, desfazer, parar
for (let k = 0; k < LISTA.length; k++) {
  e = liga(); for (let t = 0; t < 4; t++) e.emu_nota_set(t, 3, 50 + t, 2); e.emu_tambor_set(5, 3, 0); e.emu_motor(1, 5, 2); e.emu_tp_set(1, ids.P_REV, 77); e.emu_gp_set(ids.G_BPM, 133); const antes = [0, 1, 2, 3].map(bytes), pa = [0, 1, 2, 3].map(t => Object.keys(ids).filter(n => n[0] === 'P').map(n => tp(t, n)) + '');
  e.t_comeca(k, 77); juntos.u = -1; const anda = ate => { let u; do { e.t_anda(4); e.t_quadro(); u = e.t_passo(); } while (u < ate); };
  anda(40); e.t_trava(1); const b1 = bytes(1); anda(LV(k) * 4 + 3); ok(!Buffer.compare(b1, bytes(1)), 'faixa travada não muda'); ok(e.t_le(2, 0) === 2, 'só ela travada');
  e.emu_tp_set(2, ids.P_REV, 99); e.emu_tp_set(2, ids.P_DIST, 44); e.t_quadro(); const n0 = bytes(2).filter((x, i) => i % 10 === 5 && x === 0).length; e.emu_motor(2, 1, 7); e.t_quadro(); e.t_anda(4); ok(tp(2, 'P_REV') === 99 && tp(2, 'P_DIST') === 44, 'efeitos ficam ao trocar o som por fora'); ok(Math.abs(bytes(2).filter((x, i) => i % 10 === 5 && x === 0).length - n0) < 12, 'a música fica ao trocar o som'); ok(e.t_le(2, 0) === 2, 'trocar o som não trava');
  e.t_troca(2, 1); ok(tp(2, 'P_REV') === 99, 'efeito fica em cri_troca'); e.t_troca(3, 1); ok(e.t_le(2, 0) === 2, 'trocar o kit não trava');
  e.t_passo_muda(0, 20, 45); const b0 = bytes(0); anda(LV(k) * 6 + 3); ok(!Buffer.compare(b0, bytes(0)), 'passo editado pela pessoa fica'); ok(e.t_le(2, 0) === 3, 'a faixa editada trava');
  e.t_faixa(2); e.t_aperta(5, 1); e.t_quadro(); const f1 = bytes(1), f2 = bytes(2), so2 = e.t_le(2, 0) >> 2 & 1; for (let q = 0; q < 40; q++) { e.t_anda(4); e.t_quadro(); } e.t_aperta(5, 0); for (let q = 0; q < 60; q++) { e.t_anda(4); e.t_quadro(); } ok(so2 || Buffer.compare(f2, bytes(2)), 'a tecla fica na faixa escolhida'); e.t_faixa(1); e.t_aperta(7, 1); e.t_aperta(7, 0); e.t_quadro(); ok(!Buffer.compare(f1, bytes(1)), 'na faixa travada a tecla só soa');
  e.t_para(); const p0 = [0, 1, 2, 3].map(bytes); anda(LV(k) * 8); ok(p0.every((b, t) => !Buffer.compare(b, bytes(t))), 'desligado, nada muda');
  e.t_parar(); for (let i = 0; i < 1400; i++) { e.emu_render(256); e.t_quadro(); } ok(e.emu_le(19) === 0, 'nenhuma nota presa ao parar'); ok(e.t_desfaz() === 1, 'desfaz'); e.t_anda(40); ok(antes.every((b, t) => !Buffer.compare(b, bytes(t))), 'os passos de antes voltam'); ok([0, 1, 2, 3].every(t => pa[t] === Object.keys(ids).filter(n => n[0] === 'P').map(n => tp(t, n)) + ''), 'os sons de antes voltam'); ok(gp('G_BPM') === 133 && e.t_le(0, 1) === 5, 'andamento e motor de antes voltam');
}
// os mesmos sons com a mesma mesa: todos os parâmetros das faixas e os globais, contra ponte.js num firmware ao lado
const daPonte = g => { const x = liga(), m = e; e = x; const P = Object.create(js.Ponte.prototype); P.m = { e: { ...x, memory: x.memory, emu_acel() {} }, poe: (nm, v, t) => nm[0] === 'G' ? x.emu_gp_set(ids[nm], v) : x.emu_tp_set(t, ids[nm], v) }; P.onde = [0, 1, 2, 3].map(t => x.t_passos(t)); P.monta(g); e = m; return x; };
for (let k = 0; k < LISTA.length; k++) for (let s = 1; s <= 4; s++) { e = liga(); const g = comeca(k, s * 97), x = daPonte(g); for (const n in ids) if (n[0] === 'P') for (let t = 0; t < (n.startsWith('P_E') && n !== 'P_E0' ? 3 : 4); t++) { if (/P_(ROOT|SCALE)$/.test(n) || (t === 3 && /P_(LEVEL|REV|DLY|CHOR|DIST|SGATE|VOICE|ATK|DEC|SUS|REL)$/.test(n))) continue; const a = e.emu_tp(t, ids[n]), b = x.emu_tp(t, ids[n]); ok(n === 'P_LEVEL' ? Math.abs(a - b) <= 1 : a === b, `parâmetro ${n} faixa ${t} ${a} ${b}`); } else if (!/G_(ROOT|INFO)/.test(n)) ok(e.emu_gp(ids[n]) === x.emu_gp(ids[n]), 'global ' + n); }
console.log('3. trava, edição, troca, desfazer, parar');

// ------------------------------------------------------------------ 3b. 7/8: trocar de compasso tocando, com faixas travadas; parar, tocar, sair, desfazer
{
  const M = LISTA.findIndex((x, k) => LV(k) === 56), O = LISTA.map((x, k) => k).filter(k => LV(k) === 64), rearruma = b => { const r = new Uint8Array(640); for (let i = 0; i < 64; i++) { const c = i >> 4, j = i & 15; r.set(b.subarray(i * TB, i * TB + TB), (j < 14 ? c * 14 + j : 56 + c * 2 + j - 14) * TB); } return r; };
  if (M >= 0) for (const k of O) for (const tr of [1, 2, 4, 8, 5, 15]) {
    e = liga(); e.emu_tp_set(2, ids.P_SLEN, 12); e.t_comeca(k, 50 + tr); let u; const anda = ate => { do { e.t_anda(4); e.t_quadro(); u = e.t_passo(); } while (u < ate); }, lens = () => [0, 1, 2, 3].map(t => e.t_le(13, t)) + '', junto = () => { const n = e.t_le(13, 0), q = e.t_passo() % n; return [0, 1, 2, 3].every(t => [n - 1, 0, 1].includes((e.t_onde(t) - q + n) % n)); };   // (um passo de folga: suingue e empurrão de cada faixa)
    anda(90); for (let t = 0; t < 4; t++) if (tr >> t & 1) e.t_trava(t); const a = [0, 1, 2, 3].map(bytes);
    e.t_comeca(M, 9); ok(lens() === '56,56,56,56', '16 -> 14: LEN das quatro'); for (let t = 0; t < 4; t++) if (tr >> t & 1) ok(!Buffer.compare(bytes(t), rearruma(a[t])), '16 -> 14: a travada perde só os dois últimos passos de cada compasso');
    do { e.t_anda(4); e.t_quadro(); } while (!(e.t_passo() >= 0 && e.t_passo() < 8)); for (let q = 1; q < 12; q++) { anda(q * 23); ok(junto(), 'as quatro faixas no mesmo passo (7/8)'); } for (let t = 0; t < 4; t++) if (tr >> t & 1) ok(!Buffer.compare(bytes(t), rearruma(a[t])), 'a travada não muda no 7/8');
    for (let t = 0; t < 4; t++) if (!(tr >> t & 1)) for (let i = 0; i < 56; i++) ok(t === 3 || bytes(t)[i * TB + 5] < 3, 'passo válido no 7/8');
    e.t_parar(); e.t_anda(8); e.t_quadro(); const pr = [0, 1, 2, 3].map(bytes); e.t_transporte(1); do { e.t_anda(4); } while (e.t_passo() < 0); e.t_quadro(); ok(pr.every((b, t) => !Buffer.compare(b, bytes(t))), 'PARAR e PLAY no 7/8 não mudam os passos'); anda(56 + 5); ok(junto(), 'depois do PLAY, todas na mesma volta de 56');
    e.t_comeca(k, 3); ok(lens() === '64,64,64,64', '14 -> 16: LEN das quatro'); for (let t = 0; t < 4; t++) if (tr >> t & 1) ok(!Buffer.compare(bytes(t), a[t]), '14 -> 16: a travada volta inteira'); do { e.t_anda(4); e.t_quadro(); } while (!(e.t_passo() >= 0 && e.t_passo() < 8)); anda(70); ok(junto(), 'as quatro faixas no mesmo passo (4/4)');
    e.t_comeca(M, 4); anda(30); e.t_para(); ok(lens() === '56,56,56,56', 'sair com HOME: a música fica em 56'); const fica = [0, 1, 2, 3].map(bytes); anda(56 * 3); ok(junto() && fica.every((b, t) => !Buffer.compare(b, bytes(t))), 'e segue em laço, igual'); e.t_desfaz(); e.t_anda(40); ok(lens() === '16,16,12,16', 'desfazer devolve o LEN de cada faixa');
  }
  // uma faixa nascida no 7/8, travada, entra no 4/4 com dois passos de silêncio por compasso, e volta igual
  if (M >= 0) for (let s = 1; s <= 20; s++) { e = liga(); e.t_comeca(M, s); e.t_quadro(); for (let t = 0; t < 4; t++) e.t_trava(t); const a = [0, 1, 2, 3].map(bytes); e.t_comeca(0, s); for (let t = 0; t < 4; t++) for (let i = 0; i < 64; i++) if ((i & 15) > 13) { const p = bytes(t).subarray(i * TB, i * TB + TB); ok(t === 3 ? !p.some(x => x) : p[5] === 2, '14 -> 16: silêncio no fim do compasso'); } e.t_comeca(M, s + 1); ok(a.every((b, t) => !Buffer.compare(b, bytes(t))), '14 -> 16 -> 14: igual'); }
}
console.log('3b. 7/8 e troca de compasso');

// ------------------------------------------------------------------ 4. som de verdade, e o volume contra o da página
if (AUDIO) {
  fs.mkdirSync(AUDIO, { recursive: true }); const FS = 44100;
  const mede = x => { let s = 0, p = 0, c = 0; for (let i = 0; i < x.length; i++) { s += x[i] * x[i]; const a = Math.abs(x[i]); if (a > p) p = a; if (a >= .9999) c++; } const bl = []; for (let i = 0; i + 8820 <= x.length; i += 8820) { let q = 0; for (let j = 0; j < 8820; j++) q += x[i + j] ** 2; bl.push(q / 8820); } bl.sort((a, b) => a - b); return { rms: +(10 * Math.log10(s / x.length)).toFixed(1), pico: +(20 * Math.log10(p)).toFixed(1), cortadas: c, fraco: +(10 * Math.log10(bl[bl.length * .1 | 0] + 1e-12)).toFixed(1) }; };
  const toca = (seg, quadro) => { const o = new Float32Array(seg * FS * 2); let w = 0, acc = 0; e.emu_adc_set(4, 820); while (w < o.length) { if (quadro && acc++ % 3 === 0) quadro(); e.emu_render(256); const f = new Float32Array(e.memory.buffer, e.emu_audio_ptr(), 512); o.set(f.subarray(0, Math.min(512, o.length - w)), w); w += 512; } return o; };
  const wav = (n, x) => { const b = Buffer.alloc(44 + x.length * 2); b.write('RIFF', 0); b.writeUInt32LE(36 + x.length * 2, 4); b.write('WAVEfmt ', 8); b.writeUInt32LE(16, 16); b.writeUInt16LE(1, 20); b.writeUInt16LE(2, 22); b.writeUInt32LE(FS, 24); b.writeUInt32LE(FS * 4, 28); b.writeUInt16LE(4, 32); b.writeUInt16LE(16, 34); b.write('data', 36); b.writeUInt32LE(x.length * 2, 40); for (let i = 0; i < x.length; i++) b.writeInt16LE(Math.max(-32768, Math.min(32767, Math.round(x[i] * 32767))), 44 + i * 2); fs.writeFileSync(n, b); };
  const med = {}; for (const id of ['forro', 'samba', 'salsa', 'house']) {
    const k = LISTA.indexOf(id); e = liga(); e.t_comeca(k, 2026); const c = toca(16, () => e.emu_frame()), n = path.join(AUDIO, id); wav(n + '.wav', c); execFileSync('afconvert', ['-f', 'm4af', '-d', 'aac', '-b', '160000', n + '.wav', n + '.m4a']); fs.rmSync(n + '.wav');
    // a página: o JS escreve os mesmos passos no mesmo firmware, com a mesa de ponte.js
    e = liga(); const g = G.nova(id, 2026), poe = (nm, v, t) => nm[0] === 'G' ? e.emu_gp_set(ids[nm], v) : e.emu_tp_set(t, ids[nm], v), P = Object.create(js.Ponte.prototype); P.m = { e: { ...e, memory: e.memory, emu_acel() {} }, poe }; P.onde = [0, 1, 2, 3].map(t => e.t_passos(t)); P.monta(g); e.emu_render(2048); e.emu_input(0, 0); let u = -1;
    e.t_transporte?.(1); const j = toca(16, () => { e.emu_frame(); const p = e.t_passo(); if (p >= 0 && p !== u) { for (let q = u + 1; q <= p; q++) G.passo(g, q % g.e.n); u = p; P.leva(g); } }); med[id] = { C: mede(c), JS: mede(j) };
  }
  console.log('4. som', JSON.stringify(med, null, 1)); fs.writeFileSync(path.join(AUDIO, 'medidas.json'), JSON.stringify(med, null, 1));
}
console.log('memória: cri', e.t_le(8, 0), 'cri_antes', e.t_le(9, 0), 'cri_estado', e.t_le(15, 0)); console.log(erros ? `${erros} FALHAS em ${feitos}` : `tudo certo: ${feitos} conferências`, falha); process.exit(erros ? 1 : 0);
