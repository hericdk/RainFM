// SPDX-License-Identifier: GPL-3.0-only
// chuvaFM 0.2: o que a revisão independente achou, pelos botões.   node tests/retorno01_revisao.mjs
import path from 'path'; import { fileURLToPath } from 'url'; import { Roda } from '../emulador/foto.mjs';
const W = path.dirname(fileURLToPath(import.meta.url)) + '/../build/chuvafm.wasm', novo = () => new Roda(W); let mal = 0;
const ok = (c, n, d = '') => { console.log((n + ' ').padEnd(88, '.'), c ? 'ok' : 'FALHA ' + d); if (!c) mal++; };
const notas = R => { let n = 0; for (let t = 0; t < 4; t++) for (let i = 0; i < 64; i++) n += t < 3 ? (R.m.passo(t, i, 0) ? 1 : 0) : 0; return n; }, faz = (R, s) => s.split(' ').forEach(a => R.faz(a));
{ const R = novo(); faz(R, 'home home 600ms'); const n0 = notas(R); faz(R, 'fx 300ms play 2500ms home rec w4 300ms w6 300ms rec 400ms'); const n1 = notas(R); faz(R, 'home 300ms home 300ms home 300ms home 300ms'); const n2 = notas(R); ok(n0 > 0 && n1 > 0 && n2 >= n1 * .7, 'a música criada e gravada por cima fica depois de andar pelas homes', [n0, n1, n2]); }
{ const R = novo(); faz(R, 'home home 600ms'); const n0 = notas(R); faz(R, 'home 400ms'); ok(n0 > 0 && notas(R) === 0, 'só olhar o criador e sair não deixa nada nas faixas', [n0, notas(R)]); }
{ const R = novo(), e = R.m.e; for (let i = 0; i < 8; i++) e.emu_nota_set(0, i * 2, 53, 1); R.ms(60); const n0 = notas(R); R.faz('home_'); R.ms(900); R.faz('-home'); R.ms(300); R.faz('oct+'); R.ms(300); R.faz('edit_'); R.ms(100); faz(R, 'w0 w0 b0 w1'); R.ms(200); R.faz('-edit'); ok(n0 === 8 && notas(R) === 8, 'na ajuda, EDIT segurado e teclas não apagam notas', [n0, notas(R)]); }
{ const R = novo(), e = R.m.e; for (let i = 0; i < 8; i++) e.emu_nota_set(0, i * 2, 53, 1); faz(R, 'play 700ms'); const toca = R.m.le('toca'); faz(R, 'home home 500ms play 400ms'); ok(toca && !R.m.le('toca') && notas(R) === 8, 'no criador, com a sua música tocando, PLAY para e não troca nada', [toca, R.m.le('toca'), notas(R)]); }
console.log(mal ? mal + ' falhas' : 'revisão do 0.2: tudo certo'); process.exit(mal ? 1 : 0);
