// SPDX-License-Identifier: GPL-3.0-only
// RainFM, SMK-37 PRO: liga em cima da memória que o SLOOP PRO deixou (uma cópia feita por tools/smk37_copia.py), como na primeira vez depois de instalar.
//   node tests/smk37_primeira_vez.mjs CÓPIA.json [folha.png]
import fs from 'fs'; import os from 'os'; import path from 'path'; import { execFileSync as roda } from 'child_process'; import { fileURLToPath } from 'url';
const R = path.dirname(fileURLToPath(import.meta.url)) + '/..', { Mao, folha } = await import(R + '/emulador/smk37_mao.mjs'), T = fs.mkdtempSync(os.tmpdir() + '/smk37-');
let ruim = 0; const ok = (o, v, x) => { console.log('  ' + o.padEnd(84), v ? 'ok' : 'FALHOU ' + JSON.stringify(x)); ruim += !v; };
const j = JSON.parse(fs.readFileSync(process.argv[2])), ob = Object.fromEntries(j.objects.map(o => [o.id, Buffer.from(o.data, 'base64')]));
fs.writeFileSync(T + '/p', ob[0]); fs.writeFileSync(T + '/s', Buffer.concat([ob[1], ob[9]]));
roda('cc', ['-w', '-DBOARD_SMK37=1', '-I' + R + '/firmware/hal', '-o', T + '/img', R + '/tests/smk37_loja_imagem.c']);
const n = /autosave (\d+), ajustes (\d+)/.exec(roda(T + '/img', [T + '/x']).toString()); roda(T + '/img', [T + '/x', n[1] + '=' + T + '/p', n[2] + '=' + T + '/s']);
const h = new Mao(), m = h.m, f = m.flash(), g = Uint8Array.from(f).fill(0xFF), x = fs.readFileSync(T + '/x'); g.set(x.subarray(0, g.length - 0xD000), 0xD000); m.nasce(g); m.comeca(); h.e = m.e; h.ms(2500);
const fotos = [h.tela()]; ok('liga e fica na tela principal', m.le('inicio') === 1 && m.le('parado') === 0);
const estado = () => JSON.stringify([0, 1, 2].map(t => [m.val('P_E0', t), m.val('P_E1', t), m.val('P_LEVEL', t), m.val('P_ATK', t)]).concat([[m.val('G_BPM')]])), mot = estado(), id = ob[0]; console.log('    ' + mot);
// o projeto do arquivo: valores de 16 bits por faixa (project.c); o LEVEL e o ataque de cada faixa têm de ser os dele

h.bt('fx'); ok('os botões seguem o nosso mapa: FX abre FX', h.le(55) !== -1 && !m.le('inicio')); fotos.push(h.tela()); h.bt('patch'); ok('PATCH volta', m.le('inicio') === 1);
ok('controles de fábrica', h.padDe(0, 8)[0] === 1 && h.padDe(0, 8)[1] === 0); const k = m.le('golpes'); h.pad(8); ok('um pad toca', m.le('golpes') > k);
h.tec(12, 1); h.ms(80); ok('uma tecla toca', m.le('vozes') > 0); h.tec(12, 0); h.bt('play'); h.ms(2500); ok('PLAY toca', m.le('toca') === 1); fotos.push(h.tela()); h.bt('play'); h.ms(9000);
ok('nada gravado fora da área dos projetos', h.e.smk_fora() === 0); const z = m.flash(); m.nasce(z); m.comeca(); h.e = m.e; h.ms(1500); ok('desliga e liga de novo: volta igual', m.le('inicio') === 1 && estado() === mot, [mot, estado()]);
if (process.argv[3]) folha(fotos, process.argv[3], 3); fs.rmSync(T, { recursive: true }); console.log(ruim ? 'PRIMEIRA VEZ: FALHOU' : 'primeira vez no SMK-37: tudo certo'); process.exit(ruim ? 1 : 0);
