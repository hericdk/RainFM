// SPDX-License-Identifier: GPL-3.0-only
// RainFM, SMK-37 PRO: o que apareceu tocando no aparelho (24/12): NOTE REPEAT que não desligava, AJUDA que não andava, a FORÇA dos pads,
// o banco 2 na HOME CONTROLES, a roda PITCH com FX seguro, a limpeza dos efeitos e a cópia guardada pela 1.0.
//   emulador/compila-smk37.sh && node tests/smk37_uso_test.mjs [folha.png] [--wasm=arquivo] [--copia=arquivo.json]
import fs from 'fs'; import path from 'path'; import { fileURLToPath } from 'url';
const R = path.dirname(fileURLToPath(import.meta.url)) + '/..', { Mao, folha } = await import(R + '/emulador/smk37_mao.mjs');
const op = n => (process.argv.find(a => a.startsWith(`--${n}=`)) || '').slice(n.length + 3) || undefined, WASM = op('wasm'), fotos = [];
let ruim = 0, h, m;
const ok = (o, v, x) => { console.log('  ' + o.padEnd(92), v ? 'ok' : 'FALHOU' + (x === undefined ? '' : ' ' + JSON.stringify(x))); ruim += !v; };
const parte = (n, f) => { console.log('== ' + n); h = new Mao(WASM); m = h.m; try { f(); } catch (e) { ok('sem erro', false, String(e)); } }, foto = () => { h.ms(250); fotos.push(h.tela()); };
const REP = 7, controles = () => { h.bt('patch'); h.bt('patch'); h.bt('patch'); h.ms(1600); };
const conta = ms => { const g = m.le('golpes'); h.ms(ms); return m.le('golpes') - g; };
const bateria = () => { h.knob(7, 3); };

parte('NOTE REPEAT: soltar e desligar', () => {
  bateria();
  h.seg('repeat'); h.ms(500); h.sol('repeat'); ok('seguro 0,6 s sem tocar nada e solto: desligado, luz apagada', m.le('repetir') === 0 && !h.luz(REP), [m.le('repetir'), h.luz(REP)]);
  h.tec(10, 1); h.ms(200); let n = conta(1500); ok('... e a tecla não se repete', n === 0, n); h.tec(10, 0); h.ms(300);
  h.tec(10, 1); h.ms(200); h.seg('repeat'); h.ms(500); h.sol('repeat'); ok('com uma tecla já apertada, seguro e solto: desligado', m.le('repetir') === 0 && !h.luz(REP), m.le('repetir')); h.tec(10, 0); h.ms(300);
  while (m.le('repetir')) h.bt('repeat');
  h.bt('repeat'); ok('um toque liga, com luz', m.le('repetir') > 0 && !!h.luz(REP), h.aviso()); h.tec(10, 1); h.ms(100); n = conta(1500); ok('... e a tecla se repete', n >= 4, n);
  h.bt('repeat'); ok('mais um toque desliga e apaga, com a tecla ainda apertada', m.le('repetir') === 0 && !h.luz(REP), [m.le('repetir'), h.aviso()]); n = conta(1500); ok('... e a repetição se cala na hora', n === 0, n); h.tec(10, 0); h.ms(200);
  while (m.le('repetir')) h.bt('repeat');
  h.bt('repeat'); h.seg('repeat'); h.tecla(12, 3, 40); h.sol('repeat'); ok('desligar tocando ao mesmo tempo também desliga', m.le('repetir') === 0 && !h.luz(REP), m.le('repetir'));
  while (m.le('repetir')) h.bt('repeat');
  h.seg('repeat'); h.ms(400); h.padv(8, 800); h.ms(300); h.sol('repeat'); n = conta(1200); ok('soltar NOTE REPEAT com o pad ainda apertado: cala', n === 0, n); h.padv(8, 0); h.ms(100);
  h.seg('repeat'); h.ms(450); h.seg('patch'); h.ms(1200); h.sol('repeat'); h.sol('patch'); h.ms(100); ok('o menu aberto com ele seguro: solto, a luz apaga', m.le('menu') === 1 && !h.luz(REP), [m.le('menu'), h.luz(REP)]);
});
parte('NOTE REPEAT numa faixa de notas', () => {
  h.bt('repeat'); h.tec(12, 1); h.ms(600); h.bt('repeat'); while (m.le('repetir')) h.bt('repeat'); h.ms(1500); const v = m.le('vozes'); h.ms(700); ok('desligou com a tecla apertada: a nota não volta', m.le('vozes') <= v && !h.luz(REP), [v, m.le('vozes')]); h.tec(12, 0); h.ms(2500); ok('... e nada fica soando', m.le('vozes') === 0, m.le('vozes'));
  const v0 = m.val('G_ROLL'); h.seg('repeat'); h.ms(400); h.knob(1, 1); h.sol('repeat'); ok('seguro + K1: a velocidade, sem ligar', m.val('G_ROLL') === v0 + 1 && m.le('repetir') === 0, [v0, m.val('G_ROLL'), m.le('repetir')]);
  h.seg('chord'); h.ms(500); h.sol('chord'); ok('CHORD seguro e solto: desligado', m.le('acorde') === 0 && !h.luz(9), m.le('acorde'));
});

const pagina = () => m.le('ajuda');
parte('AJUDA: K5 e < >', () => {
  const anda = (o) => { const p = []; h.ms(200); for (let i = 0; i < 4; i++) { h.knob(5, 1); p.push(h.le(57)); } h.bt('>'); p.push(h.le(57)); h.bt('<'); p.push(h.le(57)); h.knob(5, -2); p.push(h.le(57)); ok(o, new Set(p.slice(0, 5)).size === 5 && p[5] === p[3] && p[6] === p[3] - 2, p); };
  const abre = () => { h.bt('patch', 1200); for (let i = 0; i < 40 && !h.le(58); i++) { h.e.smk_abre_ajuda ? h.e.smk_abre_ajuda() : 0; h.ms(60); } };
  const fecha = () => { h.bt('oct-'); h.bt('oct-'); h.ms(100); };
  abre(); ok('abriu', h.le(58) === 1); anda('de fábrica'); foto(); fecha();
  h.roda(2, 474); h.ms(300); abre(); anda('com a roda MOD parada em cima'); fecha(); h.roda(2, 560); abre(); anda('com a MOD no meio'); fecha(); h.roda(2, 625);
  h.fader(2, 60); abre(); for (let i = 0, p = h.le(57); i < 1; i++) { h.e.smk_slider(1, 620); h.ms(80); h.e.smk_slider(1, 632); h.ms(80); h.e.smk_slider(1, 612); h.ms(80); ok('um fader que treme não puxa a página', h.le(57) === p, [p, h.le(57)]); } fecha();
  h.bt('knobbank'); abre(); anda('com o banco 2 de K5 a K8'); fecha(); h.bt('knobbank');
  new Uint8Array(h.e.memory.buffer)[h.e.smk_ctl_ptr() + 4] = 0; abre(); anda('com K5 = NADA'); fecha();
  abre(); h.roda(1, 640); const r = h.le(57); h.roda(1, 540); h.fader(1, 90); ok('mexer a roda e o fader ainda abre o capítulo deles', r !== h.le(57), [r, h.le(57)]); h.knob(5, -20); anda('... e dali K5 anda');
});
parte('PADS: FORÇA na HOME CONTROLES', () => {
  const f = v => { h.padv(8, v); h.ms(60); const x = m.le('forca'); h.padv(8, 0); h.ms(90); return x; };
  const a = [f(300), f(1000)]; ok('de fábrica, a força do dedo', a[1] > a[0], a);
  controles(); h.bt('para'); foto(); h.knob(2, -4); const c = h.ctl(); ok('PARA, K2 até NÃO', c[25] === 1, [...c.slice(4, 28)]); foto(); h.bt('para'); h.bt('patch'); const b = [f(300), f(500), f(1000)]; ok('FORÇA NÃO: fraco e forte saem iguais', b[0] === b[1] && b[1] === b[2] && b[0] > a[0], b);
  controles(); h.bt('para'); h.knob(2, 1); ok('K2 de volta: LEVE', h.ctl()[25] === 0 && h.ctl()[24] === 0); h.knob(2, 2); ok('... NORMAL e FIRME', h.ctl()[24] === 2); h.knob(3, 1); ok('K3: BRILHO', h.ctl()[23] === 2); h.bt('para'); h.bt('patch'); const d = [f(300), f(1000)]; ok('... e a força volta', d[1] > d[0], d);
});

parte('HOME CONTROLES: o banco 2', () => {
  controles(); h.pad(3); h.bt('knobbank'); h.ms(100); ok('KNOB BANK com um pad escolhido: vai a K5, banco 2', h.le(40) === 16 && h.le(42) === 1, [h.le(40), h.le(42)]); foto(); const z = h.ctl(); h.knob(1, 1); const y = h.ctl(); ok('K1 muda só o K5 do banco 2', y[8] !== z[8] && y.slice(4, 8).every((v, i) => v === z[4 + i]), [[...z.slice(4, 12)], [...y.slice(4, 12)]]);
  h.knob(7, 1); h.bt('knobbank'); ok('KNOB BANK de novo: o mesmo knob, no banco 1', h.le(40) === 18 && h.le(42) === 0, [h.le(40), h.le(42)]);
  h.bt('faderbank'); ok('FADER BANK: o fader 1, banco 2', h.le(40) === 20 && h.le(43) === 1); foto(); h.knob(1, -1); const w = h.ctl(); ok('K1 muda só o fader 1 do banco 2', w[16] !== y[16] && w[12] === y[12], [y[16], w[16]]); h.bt('faderbank');
  h.seg('knobbank'); h.bt('>'); h.sol('knobbank'); ok('KNOB BANK + >: segue sendo o banco dos pads', h.le(41) === 1 && h.le(42) === 0);
});

parte('PITCH com FX', () => {
  const PU = 48, L8 = 1, FREIO = 6, r = v => { h.roda(1, v); h.ms(120); };
  r(640); ok('sem FX, entorta', h.le(32) > 7000 && h.le(PU) === -1); r(540);
  h.seg('fx'); h.ms(100); r(640); ok('FX seguro + para cima: LOOP 8, sem entortar', h.le(PU) === L8 && h.le(32) === 0, [h.le(PU), h.le(32)]); r(540); ok('... no meio, desliga', h.le(PU) === -1); r(445); ok('para baixo: FREIO', h.le(PU) === FREIO, h.le(PU)); r(540); ok('... e desliga', h.le(PU) === -1); r(640); r(445); ok('de um lado direto ao outro', h.le(PU) === FREIO); r(540);
  const p = h.le(54); h.sol('fx'); h.ms(200); ok('usou a roda: soltar FX não abre a página dele', h.le(54) === p && h.le(PU) === -1);
  h.seg('fx'); h.ms(100); { let n = 0, a = -1; for (let i = 0; i < 40; i++) { h.e.smk_ana(4, 572 + (i & 1) * 8 - 4); h.ms(40); const x = h.le(PU); n += i > 6 && x !== a; a = x; } ok('parada perto do limite, tremendo: não pisca', n <= 1, n); } r(540); h.sol('fx');
  h.seg('fx'); h.ms(100); r(640); h.sol('fx'); h.ms(100); ok('soltar FX com a roda torta: o efeito acaba e a nota não salta', h.le(PU) === -1 && h.le(32) === 0, [h.le(PU), h.le(32)]); r(590); ok('... até ela voltar ao meio', h.le(32) === 0); r(540); r(640); ok('... e aí entorta de novo', h.le(32) > 7000); 
  h.seg('fx'); h.ms(150); ok('FX apertado com a nota já torta: ela não salta', h.le(32) > 7000 && h.le(PU) === -1); r(540); r(640); ok('... e depois do meio vale o efeito', h.le(PU) === L8); r(540); h.sol('fx');
  h.seg('fx'); h.ms(400); h.padv(1, 800); h.ms(100); const q = h.le(PU); r(640); r(540); ok('o mesmo efeito já num pad: a roda não corta', q === L8 && h.le(PU) === L8, [q, h.le(PU)]); h.padv(1, 0); h.ms(100); ok('... e soltar o pad acaba', h.le(PU) === -1);
  h.tec(5 + 2, 1); h.ms(100); const t = h.le(PU); r(640); r(540); ok('... nem o de uma tecla', t >= 0 && h.le(PU) === t, [t, h.le(PU)]); h.tec(7, 0); h.ms(100); ok('... e soltar a tecla acaba', h.le(PU) === -1); 
  r(640); h.padv(1, 800); h.ms(100); r(540); ok('a roda primeiro e o pad depois: o pad segue', h.le(PU) === L8); h.padv(1, 0); h.sol('fx'); h.ms(200);
  h.seg('fx'); h.ms(300); h.bt('patch'); h.sol('fx'); h.ms(200); r(445); ok('FX preso com PATCH: a roda também', h.le(56) > 0 && h.le(PU) === FREIO, [h.le(56), h.le(PU)]); r(540); h.bt('patch'); h.ms(200); ok('... solta', h.le(56) === 0 && h.le(PU) === -1);
  h.roda(2, 474); h.seg('fx'); h.ms(200); ok('MOD não liga efeito nenhum', h.le(PU) === -1 && h.le(33) > 100); h.sol('fx'); h.roda(2, 625); while (!m.le('inicio')) h.bt('patch');
  controles(); h.roda(1, 640); h.roda(1, 540); ok('a roda escolhida nos CONTROLES', h.le(40) === 24); foto(); h.knob(2, 3); h.knob(3, -1); const c = h.ctl(); ok('K2 e K3 trocam os efeitos', c[26] === L8 + 3 + 1 && c[27] === FREIO - 1 + 1, [c[26], c[27]]); foto(); h.bt('patch'); h.seg('fx'); r(640); ok('... e valem', h.le(PU) === L8 + 3, h.le(PU)); r(540); h.sol('fx');
});

parte('limpar os efeitos', () => {
  const E = ['P_DLY', 'P_REV', 'P_CHOR'], le = () => E.map(p => m.val(p, 0)), z = le(), suja = () => { for (const p of E) m.poe(p, 77, 0); h.ms(60); };
  suja(); h.seg('para'); h.ms(100); h.bt('fx'); h.sol('para'); h.ms(100); ok('PARA + FX, na principal: todos os efeitos da faixa', String(le()) === String(z), [le(), z, h.aviso()]);
  h.seg('para'); h.ms(80); h.bt('oct-'); h.sol('para'); h.ms(100); ok('PARA + OCT-: voltam', le().every(v => v === 77), le());
  h.bt('fx'); let i = 0; for (; i < 12; i++) { suja(); const a = String(le()); h.seg('para'); h.ms(100); h.bt('fx'); h.sol('para'); h.ms(100); const b = le(); if (b.some((v, j) => v === z[j])) break; h.bt('>'); } ok('numa página de FX, um toque limpa os da página aberta', i < 12, [i, le(), h.aviso()]);
  suja(); h.seg('para'); h.ms(100); h.bt('fx', 1200); h.sol('para'); h.ms(100); ok('... com FX por 1 segundo, todos os da faixa', String(le()) === String(z), [le(), z, h.aviso()]);
});

parte('o recado das rodas', () => {
  const q = () => h.le(59) ? h.aviso() : '', cala = (ms = 900) => h.ms(ms), num = s => parseFloat(s.replace(/^[^\d+-]*/, '')), nome = s => s.replace(/ [+-]?[\d.]+( ST)?$/, '');
  const treme = (i, v, a, n = 60) => { let x = 0; for (let k = 0; k < n; k++) { h.e.smk_ana(3 + i, v + (k * 7 % (2 * a + 1)) - a); h.ms(33); x += k > 25 && h.le(59) > 0; } return x; };
  cala(); ok('nada mexido: sem recado', q() === '', q());
  h.roda(1, 640); let a = q(); foto(); ok('PITCH para cima: o nome e +2.0 ST', num(a) === 2 && / ST$/.test(a) && h.le(61) === 119 && h.le(62) > 100, [a, h.le(61), h.le(62)]); const pn = nome(a); cala(); ok('... parada em cima, o recado sai no tempo dele', q() === '', q());
  h.roda(1, 590); a = q(); ok('meio caminho: valor e barra menores', / \+\d\.\d ST$/.test(a) && num(a) > 0.3 && num(a) < 1.9 && h.le(62) < 100, [a, h.le(62)]);
  h.roda(1, 445); a = q(); foto(); ok('para baixo: -2.0 ST, a barra vai para a esquerda', num(a) === -2 && h.le(61) < 5 && h.le(61) + h.le(62) === 121, [a, h.le(61), h.le(62)]); h.roda(1, 540); a = q(); ok('de volta ao meio: 0.0, só a marca do centro', / 0\.0 ST$/.test(a) && h.le(61) === 119 && h.le(62) === 2, [a, h.le(61), h.le(62)]); cala(); ok('... e some', q() === '');
  h.roda(2, 550); a = q(); const vn = nome(a); foto(); ok('MOD: outro nome, o valor em 0 a 100 e a barra da esquerda', vn !== pn && num(a) === Math.trunc(h.le(33) * 100 / 127) && h.le(61) === 0 && h.le(62) > 60 && h.le(62) < 200, [a, h.le(33), h.le(62)]);
  h.roda(2, 474); ok('MOD no alto: 100', num(q()) === 100 && h.le(62) === 240, [q(), h.le(62)]); cala(); ok('MOD parada no alto: o recado sai', q() === '');
  h.roda(2, 550); ok('MOD parada no meio, tremendo: o recado sai e não volta', treme(2, 550, 3) === 0); ok('PITCH torta, tremendo: idem', (h.roda(1, 600), treme(1, 600, 3)) === 0); h.roda(1, 540); cala();
  { const t = () => Buffer.compare(Buffer.from(h.tela().buffer), z), z = Buffer.from((h.ms(100), h.tela()).buffer); let n = 0; for (let k = 0; k < 20; k++) { h.e.smk_ana(5, 550 + k % 5 - 2); h.ms(50); n += t() !== 0; } const y = Buffer.from(h.tela().buffer); let p = 0; const b = Buffer.from(h.tela().buffer); for (let k = 0; k < 20; k++) { h.ms(50); p += Buffer.compare(Buffer.from(h.tela().buffer), b) !== 0; } ok('MOD tremendo: a tela não muda mais do que com ela quieta', n <= p + 1, [n, p]); }
  h.roda(2, 625); cala(); h.knob(8, 1); { const k = q(); h.roda(2, 500); ok('o recado de outro controle acaba primeiro', k !== '' && q() === k, [k, q()]); cala(); h.roda(2, 625); cala(); }
  { h.bt('play'); h.bt('rec'); h.ms(1200); h.roda(1, 640); const r = [m.le('toca'), nome(q())]; ok('gravando: a afinação ainda se vê, e a gravação segue', r[0] === 1 && r[1] === pn, r); h.roda(1, 540); h.bt('rec'); h.bt('play'); cala(1500); }
  h.seg('fx'); h.ms(100); h.roda(1, 640); a = q(); foto(); ok('FX + PITCH para cima: LOOP 8', a === 'LOOP 8' && h.le(60) === 3, [a, h.le(60)]); h.ms(2500); ok('... fica enquanto o efeito dura', q() === 'LOOP 8'); h.roda(1, 445); a = q(); foto(); ok('para baixo: outro nome', a !== '' && a !== 'LOOP 8' && h.le(48) === 6, a); h.roda(1, 540); ok('no meio: sai com o efeito', q() === '' && h.le(48) === -1, q());
  h.roda(1, 640); h.sol('fx'); h.ms(60); ok('largar FX: sai, sem recado de afinação', q() === '', q()); h.roda(1, 540); cala();
  h.seg('fx'); h.ms(200); h.padv(1, 800); h.ms(100); h.roda(1, 445); ok('o efeito é de um pad: a roda não diz nada', q() === '' && h.le(48) === 1, [q(), h.le(48)]); h.padv(1, 0); h.roda(1, 540); h.sol('fx'); cala();
  for (const [n, abre, fecha] of [['menu', () => h.bt('patch', 900), () => h.bt('patch', 900)], ['AJUDA', () => { h.e.smk_abre_ajuda(); h.ms(200); }, () => h.bt('patch')], ['criador', () => { h.bt('patch'); h.bt('patch'); }, () => { while (!m.le('inicio') || h.le(53)) h.bt('>'); }], ['REC armado', () => h.bt('rec'), () => h.bt('rec')]]) {
    while (!m.le('inicio')) h.bt('patch'); if (n === 'criador' && !h.le(53)) h.bt('patch'); abre(); cala(1200); h.roda(2, 520); h.roda(1, 640); const c = h.le(60); ok(`${n}: as rodas não abrem recado`, !c, [q(), c]); h.roda(1, 540); h.roda(2, 625); cala(); if (n === 'criador') { h.bt('patch'); } else fecha(); cala(); if (n === 'criador') { h = new Mao(WASM); m = h.m; } }
});

parte('as rodas na HOME CONTROLES e com outra função', () => {
  controles(); const col = (x, y) => { const t = h.tela(); return t[y * 240 + x]; }, topo = x => { for (let y = 38; y < 66; y++) { const c = col(x, y); if (c && c === col(x + 1, y) && c === col(x + 2, y) && c === col(x, y + 1)) return y; } return -1; };
  h.ms(600); const p0 = topo(10), m0 = topo(20); ok('em repouso: PITCH no meio, MOD embaixo', p0 > 48 && p0 < 54 && m0 > 57, [p0, m0]);
  h.roda(1, 640); h.ms(200); ok('PITCH sobe no desenho, sem recado', topo(10) < p0 - 5 && !h.le(60), [p0, topo(10)]); foto(); h.roda(1, 445); h.ms(200); ok('... e desce', topo(10) > p0 + 5, [p0, topo(10)]); h.roda(1, 540);
  h.roda(2, 474); h.ms(200); ok('MOD para cima sobe no desenho', topo(20) < m0 - 12, [m0, topo(20)]); foto();
  h.roda(2, 625); const d = () => h.ctl()[21]; h.knob(1, 9); const c = d(); ok('MOD com outra função', c !== 18 && c !== 4, c); h.bt('patch'); h.ms(900); while (!m.le('inicio')) h.bt('patch'); h.ms(700); const era = h.aviso(); h.roda(2, 540); ok('... o recado diz a função e o valor dela', h.le(60) === 2 && h.aviso() !== era && /\S/.test(h.aviso()), [h.aviso(), c]); foto(); h.ms(900); h.roda(2, 625); h.ms(900);
  new Uint8Array(h.e.memory.buffer)[h.e.smk_ctl_ptr() + 21] = 0; h.roda(2, 500); ok('NADA: sem recado', h.le(59) === 0 || h.le(60) !== 2, h.aviso()); h.roda(2, 625);
});

parte('ligar com a MOD fora do zero', () => { const f = m.flash(); m.nasce(f); m.comeca(); h.e = m.e; h.e.smk_ana(5, 520); let n = 0; for (let k = 0; k < 60; k++) { h.ms(33); n += h.le(60) !== 0; } ok('não abre recado sozinha', n === 0, n); });

parte('fora das rodas: DOBRA nas duas, VOL TOQUE na MOD, que só sobe', () => {
  const lista = (mexe, le) => { h = new Mao(WASM); m = h.m; h.ms(300); controles(); mexe(); h.knob(1, -60); const l = [le()]; for (let k = 0; k < 60; k++) { h.knob(1, 1); if (le() === l[l.length - 1]) break; l.push(le()); } return l; };
  const pt = lista(() => { h.roda(1, 640); h.roda(1, 540); }, () => h.ctl()[20]), md = lista(() => { h.roda(2, 500); h.roda(2, 625); }, () => h.ctl()[21]);
  ok('PITCH oferece, MOD não; o resto é igual', pt.includes(42) && !md.includes(42) && pt.filter(x => x !== 42).join() === md.join() && !pt.includes(4) && !pt.includes(47) && pt.length === 38, [pt.join(), md.join()]);
  const kn = lista(() => h.knob(5, 1), () => h.ctl()[4]); ok('knob: como antes, as 47', kn.length === 47 && kn.includes(42) && kn.includes(47), kn.length);
  const volta = (i, d) => { const c = h.ctl(); c[i] = d; new Uint8Array(h.e.memory.buffer).set(c, h.e.smk_raw_ptr()); return [h.e.smk_devolve(12, c.length), h.ctl()[i]].join(); };
  ok('quem as guardou na roda volta à de fábrica; knob e fader ficam', volta(21, 42) === '0,18' && volta(20, 42) === '0,42' && volta(4, 42) === '0,42' && volta(12, 42) === '0,42' && volta(20, 47) === '0,19' && volta(21, 47) === '0,18' && volta(4, 47) === '0,47' && volta(12, 47) === '0,47', [volta(21, 42), volta(20, 42)]);
});

const copia = op('copia');
if (copia) parte('a cópia guardada pela 1.0', () => {
  const it = JSON.parse(fs.readFileSync(copia)).objects.find(x => x.id === 12), b = Buffer.from(it.data, 'base64');
  ok('884 bytes', b.length === 884, b.length); new Uint8Array(h.e.memory.buffer).set(b, h.e.smk_raw_ptr()); const r = h.e.smk_devolve(12, b.length), c = Buffer.from(h.ctl()); ok('aceita, sem mudar um byte', r === 0 && Buffer.compare(b, c) === 0, r);
  ok('FORÇA segue valendo e a roda com os efeitos de fábrica', c[25] === 0 && c[26] === 0 && c[27] === 0, [...c.slice(24, 28)]); h.seg('fx'); h.roda(1, 640); ok('... LOOP 8 em cima', h.le(48) === 1); h.roda(1, 540); h.sol('fx');
  controles(); h.bt('para'); h.knob(2, -4); h.bt('para'); h.bt('patch'); h.ms(9000); const f = m.flash(); m.nasce(f); m.comeca(); h.e = m.e; h.ms(1200); ok('gravou a escolha nova e religou com ela', h.ctl()[25] === 1 && h.le(45) === 0);
});
const sai = process.argv.slice(2).find(a => a.endsWith('.png')); if (sai) folha(fotos, sai, 4);
console.log(ruim ? `${ruim} FALHARAM` : 'uso do SMK-37: tudo certo');
process.exit(ruim ? 1 : 0);
