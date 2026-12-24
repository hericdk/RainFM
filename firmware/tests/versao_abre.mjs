// SPDX-License-Identifier: GPL-3.0-only
// RainFM: o que um firmware guardou abre igual em outro (a 0.5 na 1.0, e a 1.0 em português na 1.0 em inglês).
//   node tests/versao_abre.mjs antes.wasm depois.wasm [outro.wasm ...]     sai 1 se algo falhar
// O primeiro faz uma música, muda sons e ajustes, guarda a parte A e o seu som, e desliga. Todos ligam com a mesma flash e fazem os mesmos gestos.
import fs from 'fs'; import { Roda } from '../emulador/foto.mjs';
const LE = 'P_ATK P_CHOR P_LEVEL P_TFLT P_SLEN P_SCALE P_ROOT G_BPM G_SWING G_DRREV'.split(' ');
const WS = process.argv.slice(2); if (WS.length < 2) { console.error('uso: versao_abre.mjs antes.wasm depois.wasm ...'); process.exit(2); }
const a = new Roda(WS[0]);
const G = `home home 400ms select+9 300ms play play 1200ms play 400ms home
 faixa:0 som:1:3 P_ATK=37 P_CHOR=55 k3+2 faixa:1 presets+4 P_LEVEL=71 P_TFLT=44 faixa:2 som:3:2 faixa:3 presets+3
 G_BPM=97 G_SWING=23 G_DRREV=40 glo select+2 k1+1 k2+3 home home_ 900ms -home select+1 k1+1 k2+2 select+1 k1+1 k3+1 select+1 k3+1 oct-
 500ms save_ w4 -save 900ms home 500ms`.split(/\s+/);
for (const x of G) a.faz(x);
const antes = JSON.stringify([0, 1, 2, 3].map(t => LE.map(k => a.m.val(k, t)))); const flash = a.m.flash(), usados = flash.reduce((n, v) => n + (v !== 255), 0);
const liga = w => { const r = new Roda(w); r.m.nasce(flash); return r; };
let falhas = 0, som0 = null, fl0 = null, v0 = null; const diz = (ok, t) => { console.log((ok ? 'ok     ' : 'FALHA  ') + t); falhas += !ok; };
diz(LE.every(k => a.m.id[k] !== undefined), 'os nomes dos valores existem'); diz(usados > 2000, `${WS[0].split('/').pop()} guardou ${usados} bytes`);
for (const w of WS) { const n = w.split('/').pop(), r = liga(w); r.ms(4000);
  const v = JSON.stringify([0, 1, 2, 3].map(t => LE.map(k => r.m.val(k, t))));
  r.faz('faixa:0'); r.som = []; for (const x of 'save_ w0 -save home play 9000ms play 1500ms w3_ 600ms -w3 900ms'.split(' ')) r.faz(x);
  const s = Buffer.concat(r.som.map(x => Buffer.from(x.buffer))), f = Buffer.from(r.m.flash()); let pico = 0; for (const b of r.som) for (const x of b) pico = Math.max(pico, Math.abs(x));
  if (!som0) { som0 = s; fl0 = f; v0 = v; diz(pico > .02, `${n}: a música toca (pico ${pico.toFixed(3)}, ${s.length / 8} amostras por lado)`); diz(v === antes, `${n}: liga com os valores de antes de desligar ${v}`); }
  else { diz(v === v0, `${n}: sons e ajustes iguais`); diz(s.equals(som0), `${n}: a mesma música, amostra por amostra`); diz(f.equals(fl0), `${n}: guarda os mesmos bytes`); } }
console.log(falhas ? falhas + ' FALHAS' : 'tudo certo'); process.exit(falhas ? 1 : 0);
