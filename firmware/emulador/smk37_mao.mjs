// SPDX-License-Identifier: GPL-3.0-only
// RainFM, SMK-37 PRO: as mãos no emulador, pelos nomes impressos no teclado. Usado pelos testes, fotos e vídeo.
//   import { Mao } from './smk37_mao.mjs';  const h = new Mao(); h.bt('patch'); h.pad(0); h.knob(5, 2);
//   node emulador/smk37_mao.mjs <pasta> [--wasm=arquivo] [--folha=nome.png] ação ...
//   ações: patch (toque) · fx_ (segura) · -fx (solta) · k5+3 (K1..K8) · p3 ou p3:600 (pad 1..16, força) · p3_ -p3 · t12 (tecla 0..36) t12_ -t12 · f1=80 (fader, 0..100)
//   roda1=900 (leitura) · 500ms · @nome (foto) · P_ATK=90 · som:MOTOR:SOM
import fs from 'fs'; import path from 'path'; import { fileURLToPath } from 'url';
import { Roda, png, rgb } from './foto.mjs';
const AQUI = path.dirname(fileURLToPath(import.meta.url));
export const BT = { knobbank: 0, faderbank: 1, '<': 2, '>': 3, 'oct-': 4, 'oct+': 5, arp: 6, repeat: 7, scale: 8, chord: 9, globe: 10, bt: 11, patch: 12, para: 13, fx: 14, seq: 15, play: 16, rec: 17, env: 20, lfo: 21 };
export class Mao {
  constructor(wasm) { this.r = new Roda(wasm || AQUI + '/../build/smk37/rainfm-smk37.wasm'); this.m = this.r.m; this.e = this.m.e; this.f = [0, 0, 0, 0]; this.apertados = new Set(); this.teclas = new Set(); this.ms(900); }
  ms(n) { this.r.ms(n); }
  seg(n) { this.apertados.add(n); this.e.smk_botao(BT[n], 1); this.ms(60); }
  sol(n) { this.apertados.delete(n); this.e.smk_botao(BT[n], 0); this.ms(90); }
  bt(n, ms = 80) { this.apertados.add(n); this.e.smk_botao(BT[n], 1); this.ms(ms); this.sol(n); }
  padv(p, v) { this.e.smk_pad(p, v); }
  pad(p, v = 800, ms = 60) { this.padv(p, v); this.ms(ms); this.padv(p, 0); this.ms(70); }
  tec(k, on, q = 3) { on ? this.teclas.add(k) : this.teclas.delete(k); this.e.smk_tecla(k, on, q); }
  tecla(k, q = 3, ms = 60) { this.tec(k, 1, q); this.ms(ms); this.tec(k, 0, 0); this.ms(80); }
  knob(k, n) { this.e.smk_knob(k - 1, n); this.ms(Math.abs(n) * 24 + 50); }
  fader(i, v) { const de = this.f[i - 1], n = 10; for (let k = 1; k <= n; k++) { this.e.smk_slider(i - 1, Math.round((de + (v - de) * k / n) * 10.16)); this.ms(30); } this.f[i - 1] = v; this.ms(60); }
  roda(i, v) { this.e.smk_ana(3 + i, v); this.ms(120); }
  le(i) { return this.e.smk_le(i); }
  ctl() { return Uint8Array.from(new Uint8Array(this.e.memory.buffer, this.e.smk_ctl_ptr(), this.e.smk_ctl_tam())); }
  padDe(b, p) { return [...this.ctl().slice(28 + (b * 16 + p) * 4, 32 + (b * 16 + p) * 4)]; }        // tipo, a, b, cor
  luz(i) { return new Uint8Array(this.e.memory.buffer, this.e.emu_led_ptr(), 19)[i]; }
  cor(p) { return this.e.smk_cor(p); }
  aviso() { return Buffer.from(this.m.txt(this.e.emu_aviso()), 'latin1').toString('utf8'); }
  tela() { return this.m.tela().slice(); }
  faz(a) {
    let r;
    if ((r = /^(\d+)ms$/.exec(a))) this.ms(+r[1]);
    else if ((r = /^k(\d)([+-]\d+)$/.exec(a))) this.knob(+r[1], +r[2]);
    else if ((r = /^p(\d+)(?::(\d+))?$/.exec(a))) this.pad(+r[1] - 1, +(r[2] || 800));
    else if ((r = /^p(\d+)_$/.exec(a))) { this.padv(+r[1] - 1, 800); this.ms(80); }
    else if ((r = /^-p(\d+)$/.exec(a))) { this.padv(+r[1] - 1, 0); this.ms(80); }
    else if ((r = /^t(\d+)$/.exec(a))) this.tecla(+r[1]);
    else if ((r = /^t(\d+)_$/.exec(a))) { this.tec(+r[1], 1); this.ms(60); }
    else if ((r = /^-t(\d+)$/.exec(a))) { this.tec(+r[1], 0); this.ms(60); }
    else if ((r = /^f(\d)=(\d+)$/.exec(a))) this.fader(+r[1], +r[2]);
    else if ((r = /^roda(\d)=(\d+)$/.exec(a))) this.roda(+r[1], +r[2]);
    else if ((r = /^([PG]_\w+)=(-?\d+)$/.exec(a))) { this.m.poe(r[1], +r[2]); this.ms(40); }
    else if ((r = /^som:(\d+):(\d+)$/.exec(a))) { this.e.emu_motor(this.m.le('faixa'), +r[1], +r[2]); this.ms(60); }
    else if (a[0] === '-') this.sol(a.slice(1));
    else if (a.endsWith('_')) this.seg(a.slice(0, -1));
    else if (a in BT) this.bt(a);
    else throw new Error('ação? ' + a);
  }
}
export function folha(fotos, sai, col = 4) { const c = Math.min(col, fotos.length), l = Math.ceil(fotos.length / c), W = c * 250 + 10, H = l * 250 + 10, b = Buffer.alloc(W * H * 3, 60); fotos.forEach((t, i) => { const s = rgb(t, 1), x0 = 10 + i % c * 250, y0 = 10 + (i / c | 0) * 250; for (let y = 0; y < 240; y++) s.copy(b, ((y0 + y) * W + x0) * 3, y * 720, (y + 1) * 720); }); fs.writeFileSync(sai, png(W, H, b)); }
if (process.argv[1] === fileURLToPath(import.meta.url)) {
  const ar = process.argv.slice(2), sai = ar.shift(), op = Object.fromEntries(ar.filter(a => a.startsWith('--')).map(a => a.slice(2).split('='))), ac = ar.filter(a => !a.startsWith('--')); fs.mkdirSync(sai, { recursive: true });
  const h = new Mao(op.wasm), fotos = [];
  for (const a of ac) if (a[0] === '@') { const t = h.tela(); fotos.push(t); if (!op.folha) fs.writeFileSync(`${sai}/${a.slice(1)}.png`, png(480, 480, rgb(t))); } else h.faz(a);
  if (op.folha) folha(fotos, `${sai}/${op.folha}`);
  console.log(fotos.length, 'fotos');
}
