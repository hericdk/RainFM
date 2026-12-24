// SPDX-License-Identifier: GPL-3.0-only
// RainFM: a FALA no ABC, palavra comprida sem pausa e letras apertadas quase juntas. Na etapa 15, a 13ª letra a menos de 25 ms da anterior travava.
//   node tests/retorno05_abc_fila.mjs [arquivo.wasm]   sai 1 se algo falhar. Cada caso roda num processo, com tempo: travou = falha
import path from 'path'; import { fileURLToPath } from 'url'; import { spawnSync } from 'child_process';
const EU = fileURLToPath(import.meta.url), W = process.argv[2] || path.dirname(EU) + '/../build/chuvafm.wasm', caso = process.argv[3];
const KW = [0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26], KB = [1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25], T = k => KW.includes(k) ? 'w' + KW.indexOf(k) : 'b' + KB.indexOf(k);
if (caso) {
    const { Roda } = await import('../emulador/foto.mjs'), r = new Roda(W); r.ms(300); r.m.e.emu_motor(0, 5, 11); r.ms(100); r.m.poe('P_E1', 71, 0); r.faz('fx'); r.ms(100);
    let s = 7 + +caso; const sorte = n => (s = Math.imul(s, 1103515245) + 12345 >>> 0, (s >>> 16) % n);
    const bate = (k, dt) => { r.m.aperta(T(k), 1); r.ms(dt / 2); r.m.aperta(T(k), 0); r.ms(dt / 2); };
    if (caso === '0') { for (let i = 0; i < 11; i++) bate(i, 60); r.m.aperta(T(11), 1); r.ms(8); r.m.aperta(T(12), 1); r.ms(60); r.m.aperta(T(11), 0); r.m.aperta(T(12), 0); }
    else for (let i = 0; i < 150; i++) bate(sorte(27), sorte(3) ? 4 + sorte(24) : 60 + sorte(80));
    const p = Buffer.from(r.m.txt(r.m.e.emu_abc(0)), 'latin1').toString();
    r.ms(2500); r.som = []; bate(14, 200); bate(8, 200); let e = 0, n = 0, mal = 0; for (const a of r.som) for (const v of a) e += v * v, n++, mal += !(Math.abs(v) <= 1);
    r.som = null; const o = Buffer.from(r.m.txt(r.m.e.emu_abc(0)), 'latin1').toString();
    console.log(`${p} -> ${o}, som ${Math.sqrt(e / n).toFixed(4)}`); process.exit([...p].length <= 12 && o === 'OI' && !mal && e / n > 1e-7 ? 0 : 1);
}
let ruim = 0;
for (const c of ['0', '1', '2', '3']) {
    const r = spawnSync(process.execPath, [EU, W, c], { timeout: 30000, killSignal: 'SIGKILL', encoding: 'utf8' }), ok = r.status === 0;
    if (!ok) ruim++;
    console.log(ok ? 'ok   ' : 'FALHA', c === '0' ? 'a 12ª e a 13ª letra juntas' : `150 letras ao acaso, sorteio ${c}`, r.signal ? 'TRAVOU' : (r.stdout + r.stderr.slice(-400)).trim());
}
process.exit(ruim ? 1 : 0);
