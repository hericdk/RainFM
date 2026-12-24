// SPDX-License-Identifier: GPL-3.0-only
// chuvaFM: aperta botões do firmware no emulador e tira fotos da tela (e grava o som).
//   node emulador/foto.mjs <pasta de saída> [--wasm=arquivo] [--folha=nome.png] [--som=nome.wav] [--quadros=pasta,fps] ação ação ...
// Ações: env (toque) · fx_ (segura) · -fx (solta) · k1+5 select-1 presets+3 algorithm+1 (giros, um por quadro) · w0 b3 (teclas, toque) · w0_ (segura)
//   500ms (espera) · @nome (foto) · P_ATK=90 ou G_BPM=120 (valor direto) · som:ENGINE:PRESET (troca o som da faixa) · faixa:2
import fs from 'fs'; import zlib from 'zlib'; import path from 'path'; import { fileURLToPath } from 'url';
const AQUI = path.dirname(fileURLToPath(import.meta.url)); (0, eval)(fs.readFileSync(AQUI + '/motor.js', 'utf8'));
const { Maquina, FS, BLOCO } = globalThis.Sloop;
const crc = b => zlib.crc32 ? zlib.crc32(b) : (() => { let c, r = -1; for (const x of b) { c = (r ^ x) & 255; for (let k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320 ^ c >>> 1 : c >>> 1; r = r >>> 8 ^ c; } return ~r >>> 0; })();
export function png(w, h, rgb) { const l = Buffer.alloc((w * 3 + 1) * h); for (let y = 0; y < h; y++) rgb.copy(l, y * (w * 3 + 1) + 1, y * w * 3, (y + 1) * w * 3); const p = (t, d) => { const b = Buffer.alloc(12 + d.length); b.writeUInt32BE(d.length, 0); b.write(t, 4); d.copy(b, 8); b.writeUInt32BE(crc(b.subarray(4, 8 + d.length)), 8 + d.length); return b; }, c = Buffer.alloc(13); c.writeUInt32BE(w, 0); c.writeUInt32BE(h, 4); c[8] = 8; c[9] = 2; return Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), p('IHDR', c), p('IDAT', zlib.deflateSync(l)), p('IEND', Buffer.alloc(0))]); }
export function rgb(tela, k = 2) { const W = 240 * k, b = Buffer.alloc(W * W * 3); for (let y = 0; y < W; y++) for (let x = 0; x < W; x++) { const c = tela[(y / k | 0) * 240 + (x / k | 0)], o = (y * W + x) * 3; b[o] = (c >> 11) * 255 / 31; b[o + 1] = (c >> 5 & 63) * 255 / 63; b[o + 2] = (c & 31) * 255 / 31; } return b; }
export class Roda {
  constructor(wasm) { this.m = new Maquina(fs.readFileSync(wasm)); this.m.comeca(); this.som = null; this.aoQuadro = null; this.ms(400); }
  ms(n) { const q = Math.round(n * FS / 1000 / BLOCO); for (let i = 0; i < q; i++) { const a = this.m.bloco(); if (this.som) this.som.push(Float32Array.from(a)); if (this.m.quadro && this.aoQuadro) this.aoQuadro(); } }
  faz(a) {
    const m = this.m; let r;
    if ((r = /^(\d+)ms$/.exec(a))) this.ms(+r[1]);
    else if ((r = /^([PG]_\w+)=(-?\d+)$/.exec(a))) { m.poe(r[1], +r[2]); this.ms(40); }
    else if ((r = /^som:(\d+):(\d+)$/.exec(a))) { m.e.emu_motor(m.le('faixa'), +r[1], +r[2]); this.ms(60); }
    else if ((r = /^faixa:(\d)$/.exec(a))) { const d = +r[1] - m.le('faixa'); for (let i = 0; i < Math.abs(d); i++) { m.gira('algorithm', Math.sign(d)); this.ms(40); } }
    else if ((r = /^(\w+?)([+-]\d+)$/.exec(a)) && r[1] !== 'oct') { for (let i = 0; i < Math.abs(+r[2]); i++) { m.gira(r[1], Math.sign(+r[2])); this.ms(34); } }
    else if (a[0] === '-') { m.aperta(a.slice(1), false); this.ms(50); }
    else if (a.endsWith('_')) { m.aperta(a.slice(0, -1), true); this.ms(50); }
    else { m.aperta(a, true); this.ms(70); m.aperta(a, false); this.ms(70); }
  }
}
if (process.argv[1] === fileURLToPath(import.meta.url)) {
  const ar = process.argv.slice(2), sai = ar.shift(), op = Object.fromEntries(ar.filter(a => a.startsWith('--')).map(a => a.slice(2).split('='))), ac = ar.filter(a => !a.startsWith('--')); fs.mkdirSync(sai, { recursive: true });
  const r = new Roda(op.wasm || AQUI + '/../build/chuvafm.wasm'), fotos = []; if (op.som) r.som = [];
  if (op.quadros) { const [p, fps] = op.quadros.split(','), dt = 1000 / (+fps || 30); fs.mkdirSync(p, { recursive: true }); let t = 0, n = 0; r.aoQuadro = () => { t += 6 * BLOCO / FS * 1000; while (n * dt <= t) fs.writeFileSync(`${p}/${String(n++).padStart(5, '0')}.png`, png(480, 480, rgb(r.m.tela()))); }; }
  for (const a of ac) if (a[0] === '@') { const t = r.m.tela().slice(); fotos.push(t); if (!op.folha) fs.writeFileSync(`${sai}/${a.slice(1)}.png`, png(480, 480, rgb(t))); } else r.faz(a);
  if (op.folha) { const c = Math.min(4, fotos.length), l = Math.ceil(fotos.length / c), W = c * 250 + 10, H = l * 250 + 10, b = Buffer.alloc(W * H * 3, 60); fotos.forEach((t, i) => { const s = rgb(t, 1), x0 = 10 + i % c * 250, y0 = 10 + (i / c | 0) * 250; for (let y = 0; y < 240; y++) s.copy(b, ((y0 + y) * W + x0) * 3, y * 720, (y + 1) * 720); }); fs.writeFileSync(`${sai}/${op.folha}`, png(W, H, b)); }
  if (op.som) { const x = r.som.flatMap(a => [...a]), b = Buffer.alloc(44 + x.length * 2); b.write('RIFF', 0); b.writeUInt32LE(36 + x.length * 2, 4); b.write('WAVEfmt ', 8); b.writeUInt32LE(16, 16); b.writeUInt16LE(1, 20); b.writeUInt16LE(2, 22); b.writeUInt32LE(FS, 24); b.writeUInt32LE(FS * 4, 28); b.writeUInt16LE(4, 32); b.writeUInt16LE(16, 34); b.write('data', 36); b.writeUInt32LE(x.length * 2, 40); x.forEach((v, i) => b.writeInt16LE(Math.max(-1, Math.min(1, v)) * 32767 | 0, 44 + i * 2)); fs.writeFileSync(`${sai}/${op.som}`, b); }
  console.log(fotos.length, 'fotos');
}
