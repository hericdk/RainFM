#!/usr/bin/env node
/* SPDX-License-Identifier: GPL-3.0-only
 * RainFM: quanto a música do criador muda de uma volta para a outra em cada nível do VARIA, com as quatro faixas soltas.
 *   node tests/varia_mede.mjs [--raiz=firmware de outra versão] [--niveis=0,1,2,3,4] [--sementes=6] [--voltas=16]
 * De cada volta para a seguinte: MUDOU = os passos com nota (na de antes ou na de agora) que não são iguais, em %; FAIXAS = quantas das quatro mudam mais de
 * 15%; IGUAIS = voltas inteiras idênticas à anterior, em %; SONS = trocas de som por 10 voltas. */
import fs from 'node:fs'; import os from 'node:os'; import path from 'node:path'; import { execFileSync } from 'node:child_process'; import { fileURLToPath } from 'node:url';
const op = (n, d) => (process.argv.find(a => a.startsWith('--' + n + '=')) || `--${n}=${d}`).slice(n.length + 3), R = path.resolve(op('raiz', path.join(path.dirname(fileURLToPath(import.meta.url)), '..'))), NIV = op('niveis', '0,1,2,3,4').split(',').map(Number), S = +op('sementes', 6), V = +op('voltas', 16);
const T = fs.mkdtempSync(path.join(os.tmpdir(), 'varia-')), W = path.join(T, 't.wasm');
execFileSync('/usr/bin/python3', ['-B', '-m', 'ziglang', 'cc', '--target=wasm32-freestanding', '-O2', '-s', '-fno-builtin', '-ffreestanding', '-nostdlib', '-w', '-DUI_SMALL=', '-Ibuild/gen', '-Ifirmware/src', '-Ifirmware/hal', '-Iemulador', '-Wl,--no-entry', '-Wl,--export-memory', '-Wl,-z,stack-size=1048576', '-Wl,--global-base=1048576', '-o', W, 'tests/criador_teste.c'], { cwd: R, stdio: 'inherit' });
const M = new WebAssembly.Module(fs.readFileSync(W)); fs.rmSync(T, { recursive: true }); const NOMES = ['NADA', 'POUCO', 'MÉDIO', 'MUITO', 'TUDO', 'SEGUE'], res = {};
for (const n of NIV) {
  const s = { mud: 0, q: 0, fx: 0, ig: 0, som: 0, porF: [0, 0, 0, 0], v: 0 };
  for (let k = 0; k < 45; k++) for (let j = 1; j <= S; j++) {
    const e = new WebAssembly.Instance(M, {}).exports; e.emu_flash_vazia(); e.emu_init(); e.emu_start(); e.emu_render(256); e.t_varia(n); e.t_comeca(k, j * 7919 % 65521); const L = e.t_le(14, 0);
    const passos = () => [0, 1, 2, 3].map(t => Buffer.from(new Uint8Array(e.memory.buffer, e.t_passos(t), L * 10))), sons = () => [0, 1, 2].map(t => e.t_le(0, t) * 64 + e.t_le(1, t)); let a = null, sa;
    for (let v = 0; v < V; v++) {
      for (let g = 0; g < 1e5 && !(e.t_passo() >= v * L + 6); g++) { e.t_anda(4); e.t_quadro(); }
      const b = passos(), sb = sons(); if (a && v > 1) { let tudo = 1, f = 0, dif = 0, tot = 0;      /* (da segunda volta em diante: a primeira é a entrada) */
        for (let t = 0; t < 4; t++) { let d = 0, q = 0; for (let i = 0; i < L; i++) { const x = a[t].subarray(i * 10, i * 10 + 10), y = b[t].subarray(i * 10, i * 10 + 10), ch = z => t < 3 ? z[5] === 0 ? [...z.subarray(0, z[4])].sort() + '' : '' : [...z].map(c => c & 255) + '', tem = z => t < 3 ? z[5] === 0 : z.some(c => c); if (tem(x) || tem(y)) { q++; if (ch(x) !== ch(y)) d++; } } if (d) tudo = 0; if (q && d / q > .15) f++; dif += d; tot += q; s.porF[t] += q ? d / q : 0; }
        s.mud += dif; s.q += tot; s.fx += f; s.ig += tudo; s.som += sb.filter((x, i) => x !== sa[i]).length; s.v++; }
      a = b; sa = sb;
    }
  }
  res[n] = { mudou: 100 * s.mud / s.q, faixas: s.fx / s.v, iguais: 100 * s.ig / s.v }; console.log(`${String(process.argv.some(a => a.startsWith('--raiz')) ? n : NOMES[n]).padEnd(6)} mudou ${(100 * s.mud / s.q).toFixed(1).padStart(5)}%  faixas ${(s.fx / s.v).toFixed(2)}  voltas iguais ${(100 * s.ig / s.v).toFixed(1).padStart(5)}%  baixo ${(100 * s.porF[0] / s.v).toFixed(0)}% acorde ${(100 * s.porF[1] / s.v).toFixed(0)}% solo ${(100 * s.porF[2] / s.v).toFixed(0)}% bateria ${(100 * s.porF[3] / s.v).toFixed(0)}%  sons ${(10 * s.som / s.v).toFixed(1)} em 10 voltas`);
}
if (NIV.join() === '0,1,2,3,4' && !process.argv.some(a => a.startsWith('--raiz'))) { const r = [0, 1, 2, 3, 4].map(i => res[i].mudou), ok = res[0].iguais === 100 && [1, 2, 3, 4].every(i => r[i] > r[i - 1] + (i < 3 ? 12 : 6)); console.log(ok ? 'ok: NADA não muda nada, e cada nível muda mais que o anterior' : 'FALHOU: os níveis não estão separados'); process.exit(ok ? 0 : 1); }
