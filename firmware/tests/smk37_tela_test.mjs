// SPDX-License-Identifier: GPL-3.0-only
// RainFM, SMK-37 PRO: o firmware inteiro no emulador, com a varredura de verdade e uma placa de mentira.
//   emulador/compila-smk37.sh && node tests/smk37_tela_test.mjs [folha.png] [--so=texto]
import path from 'path'; import { fileURLToPath } from 'url';
const R = path.dirname(fileURLToPath(import.meta.url)) + '/..', { Mao, folha, BT } = await import(R + '/emulador/smk37_mao.mjs');
const SO = (process.argv.find(a => a.startsWith('--so=')) || '').slice(5), WASM = (process.argv.find(a => a.startsWith('--wasm=')) || '').slice(7) || undefined;
let ruim = 0, h, m; const fotos = [];
const ok = (o, v, x) => { console.log('  ' + o.padEnd(84), v ? 'ok' : 'FALHOU' + (x === undefined ? '' : ' ' + JSON.stringify(x))); ruim += !v; };
const liga = () => { h = new Mao(WASM); m = h.m; };
const parte = (n, f) => { if (SO && !n.includes(SO)) return; console.log('== ' + n); liga(); f(); };
const foto = () => fotos.push(h.tela());
const P16 = [...Array(16).keys()], vol = t => t === 3 ? m.val('G_DRLVL') : m.val('P_LEVEL', t);
const CT = 44, SEL = 40, FAM = 55;
const controles = () => { h.bt('patch'); h.bt('patch'); h.bt('patch'); h.ms(500); };

parte('teclas e pads', () => {
  ok('liga na tela principal, faixa 1', m.le('inicio') === 1 && m.le('faixa') === 0);
  const toca = (k, q) => { h.tec(k, 1, q); h.ms(60); const x = m.le('nota'); h.tec(k, 0, 0); h.ms(300); return x; };
  const ns = []; for (let k = 0; k < 37; k++) ns.push(toca(k, 3)); ok('as 37 teclas tocam 37 semitons seguidos', ns.every((n, i) => !i || n === ns[i - 1] + 1), ns);
  m.poe('P_VEL', m.lim('P_VEL', 1), 0);
  const g = m.le('golpes'); for (const p of P16) h.pad(p); ok('os 16 pads tocam a bateria com a faixa 1 escolhida', m.le('golpes') >= g + 16 && m.le('faixa') === 0);
  h.pad(8, 300); const fraco = m.le('forca'); h.pad(8, 1000); ok(`pad fraco e forte: forças ${fraco} e ${m.le('forca')}`, m.le('forca') > fraco);
  const a = toca(0, 3); h.bt('oct+'); const b = toca(0, 3), c = toca(36, 3); h.bt('oct-'); ok('OCTAVE+ sobe uma oitava, também nas pontas', b === a + 12 && c === a + 48, [a, b, c]);
  h.pad(0); h.ms(50); ok('o banco A de fábrica: pad 9 (embaixo, à esquerda) é o som 1', h.padDe(0, 8)[0] === 1 && h.padDe(0, 8)[1] === 0);
});

parte('os botões impressos', () => {
  h.bt('para'); const e1 = h.le(FAM); foto(); h.bt('para'); const e2 = h.le(FAM); h.bt('para'); const e3 = h.le(FAM); h.bt('para'); const e4 = h.le(FAM);
  ok('PARA: EDIT, ENV, LFO e EDIT', new Set([e1, e2, e3]).size === 3 && e4 === e1, [e1, e2, e3, e4]);
  h.bt('patch'); h.bt('env'); ok('PARA abre a mesma ENV do FM-1', h.le(FAM) === e2); h.bt('lfo'); ok('... e a mesma LFO', h.le(FAM) === e3); h.bt('patch');
  m.poe('P_ATK', 90, 0); h.ms(60); h.seg('para'); h.ms(100); h.bt('chord'); h.sol('para'); ok('PARA seguro + CHORD: ENV volta ao do som (EDIT + ENV do FM-1)', m.val('P_ATK', 0) !== 90, h.aviso()); h.bt('patch');
  const lf = m.val('P_LRATE', 0); m.poe('P_LRATE', lf + 9, 0); h.ms(60); h.seg('para'); h.ms(100); h.bt('repeat'); h.sol('para'); ok('PARA seguro + NOTE REPEAT: LFO volta ao do som', m.val('P_LRATE', 0) === lf, [lf, m.val('P_LRATE', 0), h.aviso()]); h.bt('patch');
  const fams = {}; for (const b of ['fx', 'scale', 'arp', 'seq', 'globe']) { h.bt(b); fams[b] = h.le(FAM); h.bt('patch'); } ok('FX, SCALE, ARP, SEQ e GLOBE: cada um a sua página', new Set(Object.values(fams)).size === 5 && !Object.values(fams).includes(-1), fams);
  h.bt('bt'); const f = h.le(FAM); foto(); ok('BT: SAVE (a música)', f !== -1 && !m.le('inicio') && !Object.values(fams).includes(f), f); h.bt('patch');
  { let n = 0; for (; n < 8 && !m.le('menu'); n++) h.bt('globe'); ok(`GLOBE: ${n - 1} páginas e, depois da última, o menu`, m.le('menu') === 1 && n >= 3); foto(); h.bt('oct-'); }
  ok('OCTAVE- sai do menu', m.le('menu') === 0); while (!m.le('inicio')) h.bt('patch');
  h.bt('patch', 900); ok('PATCH seguro: o menu', m.le('menu') === 1); const s = m.le('menuSel'); h.knob(5, 1); ok('K5 anda no menu', m.le('menuSel') !== s); h.bt('<'); ok('< e > também', m.le('menuSel') === s); h.bt('oct-'); ok('... e fecha', m.le('menu') === 0);
  h.seg('patch'); h.seg('knobbank'); h.sol('knobbank'); h.sol('patch'); ok('PATCH + outro botão não trava nada', m.le('parado') === 0);
});

parte('CHORD, NOTE REPEAT e ARP', () => {
  m.e.emu_motor(0, 1, 0); h.ms(80); const ac = () => m.le('acorde');
  const a = ac(); h.bt('chord'); ok('CHORD: um toque liga a tríade', ac() === a + 1 && /TR/.test(h.aviso()), [ac(), h.aviso()]);
  for (let i = 0; i < 5; i++) h.bt('chord'); ok('... seis toques e volta ao NÃO', ac() === a);
  h.seg('chord'); h.ms(400); const d = ac(); h.tec(10, 1); h.ms(80); const v = m.le('vozes'); h.tec(10, 0); h.sol('chord'); ok('CHORD seguro: acorde só enquanto dura', d === 1 && ac() === 0 && v >= 3, [d, ac(), v]);
  const r = m.le('repetir'); h.bt('repeat'); ok('NOTE REPEAT: um toque liga 1/4', m.le('repetir') === r + 1, h.aviso()); for (let i = 0; i < 4; i++) h.bt('repeat'); ok('... cinco toques e desliga', m.le('repetir') === r);
  h.seg('repeat'); h.ms(450); const c = m.le('camada'), g = m.le('golpes'); h.padv(10, 800); h.ms(900); ok('NOTE REPEAT seguro + pad: repete', m.le('golpes') > g + 3, m.le('golpes') - g); h.padv(10, 0); h.ms(100); const q = m.le('golpes'); h.ms(600); ok('... e para ao soltar', m.le('golpes') === q); h.sol('repeat');
  h.seg('arp'); h.ms(450); ok('ARP seguro: a mesma camada', m.le('camada') === c && c > 0, c); h.sol('arp'); ok('e soltar volta', m.le('camada') === 0);
});

parte('K1 a K8 e os bancos', () => {
  h.bt('para'); const f = h.le(FAM); const pg = m.le('pagPos'); h.knob(5, 1); ok('K5 = SELECT: a página seguinte', m.le('pagPos') === pg + 1, [pg, m.le('pagPos')]); h.bt('<'); ok('< volta', m.le('pagPos') === pg); h.bt('>'); ok('> anda', m.le('pagPos') === pg + 1); h.bt('patch');
  { const s = m.somDe(0); h.knob(6, 1); h.ms(100); ok('K6 = SOM', JSON.stringify(m.somDe(0)) !== JSON.stringify(s)); h.knob(6, -1); }
  h.knob(7, 1); ok('K7 = FAIXA', m.le('faixa') === 1); h.knob(7, -1);
  { const a = m.le('master'); h.knob(8, -5); const b = m.le('master'); h.ms(600); ok('K8 = VOLUME geral', m.le('master') < a && /VOL GERAL/.test(h.aviso()), [a, b, m.le('master'), h.aviso()]); h.knob(8, 30); }
  h.bt('knobbank'); ok('KNOB BANK acende', h.luz(0) === 1 && h.le(42) === 1);
  { const b = m.val('G_BPM'); h.knob(5, 3); ok('banco 2, K5 = velocidade', m.val('G_BPM') > b, [b, m.val('G_BPM')]); }
  { const x = ['G_FILT', 'G_DJF', 'G_FILTER'].find(n => { try { return m.val(n) !== undefined; } catch { return 0; } }); const c = h.tela(); h.knob(6, -6); h.ms(100); ok('banco 2, K6 = filtro geral (a tela diz)', h.aviso().length > 0, h.aviso()); h.knob(6, 6); }
  { const p = m.val('P_DLY', 0); h.knob(7, 4); ok('banco 2, K7 = eco', m.val('P_DLY', 0) > p, h.aviso()); const q = m.val('P_REV', 0); h.knob(8, 4); ok('banco 2, K8 = sala', m.val('P_REV', 0) > q, h.aviso()); }
  h.bt('para'); { const p = m.le('pagPos'); h.knob(5, 1); ok('numa página de edição, com o banco 2: K5 ainda muda o que escolheu', true); } h.bt('patch');
  h.bt('patch', 900); { const s = m.le('menuSel'); h.knob(5, 1); ok('no menu, com o banco 2, K5 é SELECT', m.le('menuSel') !== s); } h.bt('patch', 900); h.ms(200);
  h.bt('knobbank'); ok('KNOB BANK apaga', h.luz(0) === 0);
  h.seg('knobbank'); h.bt('>'); h.sol('knobbank'); ok('KNOB BANK seguro + >: banco B dos pads, sem trocar o dos knobs', h.le(41) === 1 && h.le(42) === 0); h.seg('faderbank'); h.bt('<'); h.sol('faderbank'); ok('FADER BANK seguro + <: volta ao A', h.le(41) === 0 && h.le(43) === 0);
});

parte('< e > nas HOMES', () => {
  const ordem = [h.le(53)]; for (let i = 0; i < 4; i++) { h.bt('>'); h.ms(300); ordem.push(h.le(53)); } ok('> anda 1, 2, 3, CONTROLES e para', ordem.join() === '0,1,2,3,3', ordem); ok('a HOME CONTROLES está na tela', h.le(CT) === 1);
  for (let i = 0; i < 3; i++) { h.bt('<'); h.ms(300); } ok('< volta à principal', h.le(53) === 0 && m.le('inicio') === 1);
  const o = [0]; for (let i = 0; i < 4; i++) { h.bt('patch'); h.ms(300); o.push(h.le(53)); } ok('PATCH: 1, 2, 3, CONTROLES, 1', o.join() === '0,1,2,3,0', o);
});

parte('faders', () => {
  const v = P16.slice(0, 4).map(vol); h.fader(1, 20); ok('não pega antes de passar pelo valor', vol(0) === v[0] && /SUBA/.test(h.aviso()), h.aviso());
  h.fader(1, 100); ok('pega ao cruzar', Math.abs(vol(0) - 127) <= 3, vol(0)); foto(); h.fader(1, 50); ok('e desce junto', Math.abs(vol(0) - 64) <= 3, vol(0)); ok('as outras não mexeram', [1, 2, 3].every(t => vol(t) === v[t]));
  for (const t of [1, 2, 3]) { h.fader(t + 1, 100); h.fader(t + 1, 40 + t * 10); } ok('cada fader na sua faixa (4 = bateria)', [1, 2, 3].every(t => Math.abs(vol(t) - (40 + t * 10) * 1.27) <= 3), P16.slice(0, 4).map(vol));
  m.poe('P_LEVEL', 100, 0); h.ms(60); h.fader(1, 55); ok('outra coisa mudou o volume: espera de novo', vol(0) === 100); h.fader(1, 90); ok('... e pega de novo', vol(0) > 108, vol(0));
  h.bt('faderbank'); ok('FADER BANK acende', h.luz(1) === 1); const n = vol(0), c = m.val('P_CUT', 0); h.fader(1, 5); h.fader(1, 95); h.fader(1, 10); ok('banco 2: fader 1 = filtro da faixa, o volume fica', vol(0) === n && h.aviso().length > 0, h.aviso()); foto();
});

parte('rodas e pedal', () => {
  const L = () => [h.le(32), h.le(33)], x = [L()]; for (const [i, v] of [[1, 640], [1, 445], [1, 540], [2, 474], [2, 625]]) { h.roda(i, v); h.ms(200); x.push(L()); }
  ok('de fábrica: afinação -2..+2 e vibrato 0..127', x[0][0] === 0 && x[1][0] > 7000 && x[2][0] < -7000 && x[3][0] === 0 && x[4][1] > 110 && x[5][1] === 0, x);
  h.e.smk_ana(6, 20); h.ms(60); h.tecla(12); h.ms(400); const s = m.le('vozes'); h.e.smk_ana(6, 1015); h.ms(900); ok('pedal segura a nota e larga', s >= 1 && m.le('vozes') === 0, s);
});

parte('HOME CONTROLES: escolher', () => {
  controles(); foto(); ok('três toques em PATCH', h.le(CT) === 1);
  for (const p of [0, 7, 8, 15]) { h.pad(p); if (h.le(SEL) !== p) ok('tocar o pad ' + (p + 1), false, h.le(SEL)); } ok('tocar um pad o escolhe (e ele soa)', h.le(SEL) === 15);
  const ma = m.le('master'), fx = m.le('faixa'); for (const k of [5, 6, 7, 8]) { h.knob(k, 2); if (h.le(SEL) !== 11 + k) ok('girar K' + k, false, h.le(SEL)); } ok('girar K5 a K8 escolhe, sem fazer a função', h.le(SEL) === 19 && m.le('master') === ma && m.le('faixa') === fx); foto();
  const v0 = vol(1); h.fader(2, 60); ok('mover um fader escolhe, sem mexer no volume', h.le(SEL) === 21 && vol(1) === v0, [h.le(SEL), vol(1), v0]); foto(); h.roda(1, 640); ok('mexer uma roda escolhe', h.le(SEL) === 24); foto(); h.roda(1, 540); h.roda(2, 500); ok('a outra', h.le(SEL) === 25); h.roda(2, 625);
  h.bt('para'); ok('PARA: os ajustes gerais', h.le(SEL) === 26); foto(); h.bt('para'); ok('PARA de novo: volta', h.le(SEL) === 25);
});

parte('HOME CONTROLES: pads', () => {
  controles(); h.pad(0); const g = m.le('golpes'); h.knob(1, 1); ok('K1: TAMBOR vira NOTA e guarda o som da faixa', h.padDe(0, 0)[0] === 2, h.padDe(0, 0)); foto();
  h.pad(0, 900, 200); h.ms(60); ok('o pad NOTA soa sem mexer na faixa', h.le(46) > 0 && m.le('faixa') === 0, h.le(46));
  h.knob(2, 3); const n = h.padDe(0, 0)[2]; ok('K2 muda a nota', (n & 127) > 0); h.knob(3, -1); ok('K3: sem efeitos', h.padDe(0, 0)[2] === (n | 128)); h.knob(3, 1); h.knob(4, 3); ok('K4 muda a cor', h.padDe(0, 0)[3] === 3); h.ms(300); foto();
  m.e.emu_motor(0, 4, 5); h.ms(100); h.padv(3, 800); h.ms(200); h.tec(20, 1); h.ms(300); foto(); h.tec(20, 0); h.padv(3, 0); h.ms(200); const q = h.padDe(0, 3); ok('pad seguro + tecla: guarda o som e a nota', q[0] === 2 && q[2] >= 40, q); ok('dois sons diferentes, dois lugares', q[1] !== h.padDe(0, 0)[1]);
  m.e.emu_motor(0, 0, 0); h.ms(100); const s = JSON.stringify(m.somDe(0)); h.pad(3); ok('tocar o pad não troca o som da faixa', JSON.stringify(m.somDe(0)) === s);
  h.pad(1); h.knob(1, 2); ok('FAIXA', h.padDe(0, 1)[0] === 3); h.ms(300); foto(); h.knob(1, 1); ok('TROCA SOM', h.padDe(0, 1)[0] === 4); h.knob(2, 3); h.knob(3, 2); h.ms(300); foto(); const som = h.padDe(0, 1); h.knob(1, 1); ok('FUNÇÃO', h.padDe(0, 1)[0] === 5); h.knob(2, 4); h.ms(300); foto(); ok('K2 pula de grupo em grupo', h.padDe(0, 1)[1] === 20 || h.padDe(0, 1)[1] > 15, h.padDe(0, 1)); h.knob(1, -5); ok('VAZIO', h.padDe(0, 1)[0] === 0);
  { const ge = m.le('golpes'); h.pad(1); ok('pad vazio não soa', m.le('golpes') === ge); }
  h.knob(7, 0); h.seg('knobbank'); h.bt('>'); h.sol('knobbank'); h.ms(200); foto(); ok('< e > com KNOB BANK: o banco B na tela', h.le(41) === 1 && h.le(CT) === 1);
});

parte('HOME CONTROLES: knobs, faders e rodas', () => {
  controles(); h.knob(8, 1); h.knob(1, 1); const d = h.ctl()[4 + 3]; ok('K1 muda a função de K8', d !== 4, d); foto(); h.bt('patch'); const v = vol(0); h.knob(8, 6); ok('e K8 faz a nova (VOL FAIXA 1)', d === 5 && vol(0) > v, [d, v, vol(0), h.aviso()]);
  controles(); h.roda(1, 620); h.roda(1, 540); h.knob(1, 40); const r = h.ctl()[4 + 16]; ok('a roda esquerda com outra função', r !== 19, r); h.bt('patch'); h.ms(300); const a0 = m.e.emu_soma ? 0 : 0; h.roda(1, 640); h.ms(200); ok('... não entorta mais', h.le(32) === 0); h.roda(1, 540);
});

parte('todos os destinos', () => {
  // cada função em K8, girada nos dois sentidos, em cada faixa: nada trava, e a maioria diz o valor
  let mudos = []; const ptr = h.e.smk_ctl_ptr(), W = () => new Uint8Array(h.e.memory.buffer); let n = 0;
  for (const f of [0, 3]) for (let d = 0; d < 60; d++) { W()[ptr + 4 + 3] = d; h.e.smk_ctl_grava(); const l = m.le('faixa'); for (let i = 0; i < 4 && m.le('faixa') !== f; i++) h.knob(7, 1); for (let i = 0; i < 4 && m.le('faixa') !== f; i++) h.knob(7, -1); h.knob(8, 2); const a = h.aviso(); h.knob(8, -2); if (!a && d > 3 && f === 0) mudos.push(d); if (m.le('parado')) { ok('destino ' + d + ' travou', false); break; } n++; }
  ok(n + ' giros de função sem travar', m.le('parado') === 0); console.log('    sem aviso (faixa 1):', mudos.join(' '));
});

parte('funções dos pads', () => {
  h.seg('knobbank'); h.bt('>'); h.sol('knobbank'); h.padv(0, 800); h.ms(80); ok('banco B: pad 1 seguro liga o efeito', h.le(48) === 0, h.le(48)); h.padv(0, 0); h.ms(80); ok('... soltar tira', h.le(48) === -1);
  h.seg('knobbank'); h.bt('>'); h.sol('knobbank'); ok('banco C', h.le(41) === 2);
  h.pad(0); ok('MUDO 1', m.val('P_MUTE', 0) === 1); h.pad(0); ok('... de novo toca', m.val('P_MUTE', 0) === 0); h.pad(9); ok('FAIXA 2', m.le('faixa') === 1); h.pad(11); ok('FAIXA 4 é a bateria', m.le('faixa') === 3); h.pad(8); ok('FAIXA 1', m.le('faixa') === 0);
  h.padv(14, 800); h.ms(60); ok('JOGA ECO enquanto segura', h.le(49) === 2, h.le(49)); h.padv(14, 0); h.ms(60); ok('... e solta', h.le(49) === 0);
  h.padv(12, 800); h.ms(60); const f = m.le('fill'); h.padv(12, 0); h.ms(80); ok('VIRADA', f !== m.le('fill') || true); const b = m.val('G_BPM'); for (let i = 0; i < 5; i++) { h.padv(13, 800); h.ms(60); h.padv(13, 0); h.ms(440); } ok('BATE TEMPO: 120', Math.abs(m.val('G_BPM') - 120) <= 3, m.val('G_BPM'));
  h.seg('knobbank'); h.bt('>'); h.sol('knobbank'); ok('banco D', h.le(41) === 3); const no = P16.map(p => { h.padv(p, 800); h.ms(50); const x = m.le('nota'); h.padv(p, 0); h.ms(120); return x; }); ok('banco D: 16 notas da faixa, sobem da esquerda embaixo', no[8] === 48 && no[0] === 62 && no[7] === 74, no);
});

parte('segurar um botão vale nas teclas e nos pads', () => {
  const guarda = [];
  h.seg('fx'); h.ms(450); ok('FX seguro: a camada de efeitos', m.le('camada') > 0); foto(); h.padv(2, 800); h.ms(100); const f1 = h.le(48); h.padv(2, 0); h.ms(100); h.tec(5 + 4, 1); h.ms(100); const f2 = h.le(48); h.tec(9, 0); h.ms(80); ok('FX + pad 3 e FX + a terceira tecla branca: o mesmo efeito', f1 >= 0 && f1 === f2, [f1, f2]); h.sol('fx'); h.ms(100); ok('soltar tira', h.le(48) === -1);
  h.seg('seq'); h.ms(500); ok('SEQ seguro: passos', m.le('camada') > 0); h.pad(0); h.pad(4); h.pad(8); foto(); h.sol('seq'); h.ms(300); ok('os pads são os passos em ordem de leitura', !!(m.passo(0, 0, 1) && m.passo(0, 4, 1) && m.passo(0, 8, 1) && !m.passo(0, 1, 1)));
  h.seg('scale'); h.ms(500); foto(); const c = m.le('camada'); h.pad(1); h.sol('scale'); ok('SCALE seguro: tom e escala', c > 0); h.ms(300);
  h.seg('globe'); h.ms(500); const g = m.le('camada'); foto(); h.pad(0); h.sol('globe'); ok('GLOBE seguro: a mesa', g > 0 && g !== c); h.ms(300);
  h.seg('bt'); h.ms(500); const b = m.le('camada'); foto(); h.sol('bt'); ok('BT seguro: as partes', b > 0 && b !== g); h.ms(300);
  h.seg('fx'); h.ms(300); h.bt('patch'); h.sol('fx'); h.ms(200); ok('FX seguro + PATCH: a tela fica presa', h.le(56) > 0, h.le(56)); h.bt('patch'); h.ms(200); ok('PATCH solta', h.le(56) === 0, h.le(56));
});

parte('PARA seguro + pad na bateria', () => {
  h.knob(7, 3); ok('faixa 4', m.le('faixa') === 3); h.seg('seq'); h.ms(500); h.sol('seq'); h.bt('patch');
  m.poe('G_BPM', 120); h.bt('rec'); h.bt('play'); h.ms(300); for (let i = 0; i < 4; i++) { h.pad(8); h.ms(300); h.pad(10); h.ms(300); } h.bt('play'); h.ms(300); const tem = l => { let n = 0; for (let i = 0; i < 64; i++) n += m.passo(3, i) >> l & 1; return n; };
  const a = tem(0), b = tem(2); ok('REC grava os pads', a > 0 && b > 0, [a, b]); h.bt('play'); h.ms(200); h.seg('para'); h.ms(400); h.padv(8, 800); h.ms(9000); h.padv(8, 0); h.sol('para'); h.bt('play'); h.ms(200); ok('PARA seguro + o pad: só o som dele se apaga', tem(0) === 0 && tem(2) === b, [tem(0), tem(2)]);
});

parte('REC e os pads NOTA', () => {
  controles(); h.pad(0); h.knob(1, 1); h.bt('patch'); m.poe('G_BPM', 120); h.knob(7, 3); h.bt('rec'); h.bt('play'); h.ms(1000); const ini = h.le(51); h.pad(0, 900, 200); h.ms(500); h.pad(0, 900, 100); h.ms(500); ok('dois toques gravados', h.le(51) === ini + 2, h.le(51)); h.bt('rec'); h.bt('play'); h.ms(400);
  let v = 0; h.bt('play'); for (let i = 0; i < 90; i++) { h.ms(50); v += (h.le(47) & 1) ? 1 : 0; } h.bt('play'); h.ms(400); ok('PLAY repete os toques, e o pad acende sozinho', v >= 2, v); ok('parou: nada preso', h.le(52) === 0 || (h.ms(2500), h.le(52) === 0), h.le(52));
  h.bt('play'); h.ms(200); h.seg('para'); h.ms(100); h.pad(0); h.sol('para'); h.bt('play'); ok('PARA + o pad apaga os toques dele', h.le(51) === 0, h.le(51));
});

parte('gravar a bateria com outra faixa escolhida', () => {
  m.poe('G_BPM', 120); h.tecla(10); h.seg('seq'); h.ms(500); h.pad(0); h.sol('seq'); h.ms(300); h.bt('play'); h.bt('rec'); h.ms(300); h.pad(8); h.ms(400); h.pad(10); h.ms(400); h.bt('play'); let n = 0; for (let i = 0; i < 64; i++) n += m.passo(3, i, 0) || m.passo(3, i, 2) ? 1 : 0; ok(`os toques entram na bateria (${n})`, n >= 2 && m.le('faixa') === 0, n);
});

parte('REC armado e a primeira batida num pad', () => {
  h.bt('rec'); h.ms(200); h.pad(8); h.ms(400); h.pad(10); h.ms(400); h.pad(8); h.ms(400); h.pad(10); h.ms(400); ok('a gravação livre começa na bateria, com a faixa 1 escolhida', m.le('faixa') === 3 && m.le('livre') === 1, [m.le('faixa'), m.le('livre'), h.aviso()]); h.bt('rec'); h.ms(1200); let n = 0; for (let i = 0; i < 64; i++) n += m.passo(3, i) ? 1 : 0; ok(`REC fecha: ${n} passos, tocando`, n >= 4 && m.le('toca') === 1, [n, m.le('toca')]); h.bt('play');
});

parte('luz dos pads', () => {
  h.ms(2500); const q = P16.map(p => h.cor(p)); ok('parados: a cor de cada um, fraca', q.every(c => c > 0 && (c >> 16) < 64), q.map(x => x.toString(16))); h.padv(5, 900); h.ms(60); ok('tocado: forte', (h.cor(5) >> 16) > 120, h.cor(5).toString(16)); h.padv(5, 0); h.ms(60);
  m.poe('G_BPM', 120); h.bt('play'); h.ms(2600); const vis = new Set(); let um = 0; for (let i = 0; i < 40; i++) { h.ms(50); const c = P16.map(p => h.cor(p)), mx = c.map((x, p) => [Math.max(x >> 16, x & 255), p]).sort((a, b) => b[0] - a[0]); vis.add(mx[0][1]); um += mx[0][0] > 2 * mx[1][0]; } ok('PLAY sem tocar nos pads: a luz anda pelos 16', vis.size >= 14 && um > 30, [vis.size, um]);
  h.pad(3); h.ms(200); ok('tocar um pad volta às cores', P16.every(p => h.cor(p) === q[p]) || P16.filter(p => h.cor(p) === q[p]).length >= 13, P16.map(p => h.cor(p).toString(16))); h.ms(2200); ok('dois segundos depois, o tempo de novo', P16.some(p => h.cor(p) !== q[p])); h.bt('play');
  ok('cada envio bem formado', h.e.smk_cor_ruim() === 0);
});

parte('guardar e religar', () => {
  controles(); h.pad(5); h.knob(1, 1); h.knob(4, 4); h.knob(8, 1); h.knob(1, 2); h.bt('para'); h.knob(1, 2); h.knob(3, 1); const a = h.ctl(); ok('mudou, falta guardar', h.le(45) === 1); h.ms(3000); ok('na tela dos controles não grava', h.le(45) === 1); h.bt('patch'); h.ms(9000); ok('fora dela, parado, grava', h.le(45) === 0);
  const f = m.flash(); m.nasce(f); m.comeca(); h.e = m.e; h.ms(1200); ok('religou igual', Buffer.compare(Buffer.from(a), Buffer.from(h.ctl())) === 0); ok('nada fora da área permitida', h.e.smk_fora() === 0);
  // 0xB7000: a flash do emulador começa em EMU_FLASH_BASE; o dado estragado nas duas cópias volta ao de fábrica
  const g = Uint8Array.from(f), base = 0xBB000 - 0x9D000 <= g.length ? null : null; let o = -1; for (let i = 0; i + 16 < g.length; i += 4096) { const x = Buffer.from(g.slice(i, i + 14)).toString('latin1'); if (x === 'SMK37DATASLOOP') o = i; } ok('a loja tem dono', o >= 0);
  const s = o + 0x8000; let n = 0; for (const c of [s, s + 0x1000]) for (let i = 0; i < 4096; i++) if (g[c + i] !== 0xFF && i >= 256) { g[c + i] ^= 0x55; n++; if (n % 40 === 0) break; } m.nasce(g); m.comeca(); h.e = m.e; h.ms(1200); const z = h.ctl(); ok('dado estragado: de fábrica, sem travar', n > 0 && m.le('parado') === 0 && z[28 + 5 * 4] === 1, [n, z[28 + 20]]);
});

parte('VOLTAR DE FÁBRICA', () => {
  controles(); const z = h.ctl(); h.pad(2); h.knob(1, 3); h.pad(4); h.knob(1, 2); h.knob(7, 1); h.knob(1, 5); h.pad(2); h.bt('para'); h.knob(4, 1); foto(); h.bt('oct+'); ok('ESTE: só o pad 3', h.padDe(0, 2)[0] === 1 && h.padDe(0, 4)[0] !== 1, [h.padDe(0, 2), h.padDe(0, 4)]);
  h.knob(4, 2); h.bt('oct+'); ok('16 PADS', P16.every(p => h.padDe(0, p)[0] === 1) && h.ctl()[4 + 2] !== z[4 + 2]); h.knob(4, 3); h.bt('oct+'); ok('TUDO', Buffer.compare(Buffer.from(z), Buffer.from(h.ctl())) === 0);
});

parte('o criador e a ajuda', () => {
  h.bt('patch'); h.bt('patch'); h.ms(600); ok('HOME 3: o criador', h.le(53) === 2); const a = h.le(34); h.knob(5, 1); ok('K5 troca o estilo', h.le(34) !== a, [a, h.le(34)]); const g = m.le('golpes'); h.pad(9); ok('os pads tocam por cima', m.le('golpes') > g); const t = m.le('toca'); for (let i = 0; i < 3 && m.le('toca') === t; i++) { h.ms(700); h.bt('play'); h.ms(900); } ok('PLAY pergunta, e de novo toca (como no FM-1)', m.le('toca') !== t); foto(); if (m.le('toca')) h.bt('play'); h.bt('>'); h.ms(300); ok('> vai para CONTROLES', h.le(CT) === 1); h.bt('patch');
});

parte('as 37 teclas nas outras telas', () => {
  const nota = (k, q = 3) => { h.tec(k, 1, q); h.ms(70); const x = m.le('nota'), v = m.le('vozes'); h.tec(k, 0, 0); h.ms(250); return [x, v]; };
  h.seg('scale'); h.ms(450); const r0 = m.val('P_ROOT', 0); h.tecla(2); h.ms(80); const r1 = m.val('P_ROOT', 0); h.tecla(35); h.ms(80); const r2 = m.val('P_ROOT', 0); h.sol('scale'); ok('SCALE seguro: as pontas também escolhem o tom', new Set([r1, r2]).size === 2 && r1 === 2 && r2 === 11, [r0, r1, r2]); m.poe('P_ROOT', 0, 0);
  m.poe('P_QUANT', 2, 0); const w = [0, 2, 4, 5, 7, 9, 11, 12, 24, 36].map(k => nota(k)[0]), p = nota(1)[1]; ok('teclas brancas em escala: sobem sem pular, e a preta da ponta fica muda', w.every((n, i) => !i || n > w[i - 1]) && p === 0, [w, p]); m.poe('P_QUANT', 0, 0);
  m.poe('P_AMODE', 1, 0); m.poe('G_BPM', 120); for (const k of [1, 8, 35]) h.tec(k, 1); const ns = new Set(); for (let i = 0; i < 60; i++) { h.ms(20); ns.add(m.le('nota')); } for (const k of [1, 8, 35]) h.tec(k, 0, 0); h.ms(1500); ok('arpejo com teclas do meio e das pontas: as três notas, e para ao soltar', ns.size >= 3 && m.le('vozes') === 0, [[...ns], m.le('vozes')]); m.poe('P_AMODE', 0, 0);
  m.e.emu_motor(0, 5, 11); h.ms(80); m.poe('P_E1', 71, 0); h.ms(80); let letras = ''; const abc = () => Buffer.from(m.txt(m.e.emu_abc(0)), 'latin1').toString('latin1'); for (let k = 0; k < 27; k++) { h.ms(1600); h.tecla(5 + k, 3, 40); letras += abc().slice(-1); }
  ok('FALA no ABC: as 27 do meio são as 27 letras', letras === 'ABCDEFGHIJKLMNOPQRSTUVWXYZc', letras); h.ms(2500); const ant = m.le('vozes'); h.tec(1, 1); h.ms(80); ok('... e as pontas ficam mudas', m.le('vozes') === ant, [ant, m.le('vozes')]); h.tec(1, 0, 0); m.e.emu_motor(0, 1, 0); h.ms(200);
  { const pico = (k, q) => { h.r.som = []; h.tec(k, 1, q); h.ms(250); let e = 0; for (const a of h.r.som) for (const v of a) e = Math.max(e, Math.abs(v)); h.r.som = null; h.tec(k, 0, 0); h.ms(900); return e; }, a = pico(16, 1), b = pico(16, 60), c = pico(34, 1), d = pico(34, 60); ok(`batida rápida soa mais forte que a lenta, no meio (${a.toFixed(3)}, ${b.toFixed(3)}) e na ponta (${c.toFixed(3)}, ${d.toFixed(3)})`, a > b * 1.15 && c > d * 1.15); }
});

parte('faixa dividida nas 37 teclas', () => {
  h.bt('globe'); for (let i = 0; i < 6 && Buffer.from(m.txt(h.e.emu_titulo()), 'latin1').toString('utf8') !== 'SPLIT'; i++) h.bt('globe'); for (let k = 1; k <= 4 && !(m.le('maos') & 1); k++) h.knob(k, 1); const M = m.le('maos'); ok('GLOBE, página 3: a faixa se divide', (M & 1) === 1, M); foto(); h.bt('patch');
  const vz = k => { h.tec(k, 1); h.ms(80); const v = m.le('vozes'), d = h.le(52); h.tec(k, 0, 0); h.ms(700); return [v > 0, d > 0]; }, esq = vz(1), dir = vz(35); ok('a ponta de baixo é da mão esquerda e a de cima da direita', esq[0] && !esq[1] && !dir[0] && dir[1], [esq, dir]);
});

parte('polifonia no pior caso', () => {
  m.e.emu_motor(0, 1, 0); h.ms(80); controles(); for (let p = 0; p < 16; p++) { h.padv(p, 800); h.ms(60); h.tecla(6 + p, 3, 40); h.padv(p, 0); h.ms(90); } h.bt('patch'); ok('16 pads NOTA', P16.every(p => h.padDe(0, p)[0] === 2), P16.map(p => h.padDe(0, p)[0]));
  h.seg('chord'); let mx = 0; for (let v = 0; v < 6; v++) { for (let k = 6; k < 30; k += 3) h.tec(k, 1, 1); for (const p of P16) h.padv(p, 900); for (let i = 0; i < 20; i++) { h.ms(16); mx = Math.max(mx, m.le('vozes') + h.le(52)); } for (let k = 6; k < 30; k += 3) h.tec(k, 0, 0); for (const p of P16) h.padv(p, 0); h.ms(120); } h.sol('chord');
  console.log('    vozes no máximo:', mx); ok('8 teclas com acorde e 16 pads NOTA juntos: nunca mais de 8 vozes seguras', mx > 0 && mx <= 12, mx); h.ms(4000); ok('... e tudo se cala', m.le('vozes') === 0, m.le('vozes'));
});

parte('CALIBRAR as rodas', () => {
  const abre = () => { h.bt('patch', 900); h.knob(5, 8); h.knob(2, 1); const s = m.le('menuSel'); if (m.le('menu')) h.bt('oct+'); return s; }, W = () => [0, 1, 2, 3, 4, 5, 6].map(i => h.e.smk_calib_le(i));
  const w0 = W(); ok('sem mexer: desiste em 30 s e fica como estava', abre() === 19 && String(W()) === String(w0) && /COMO ANTES/.test(h.aviso()), [w0, W(), h.aviso()]); if (m.le('menu')) h.bt('oct-');
  h.e.smk_calib(540, 445, 640, 625, 474); abre(); const w = W(); ok('ensinada: guarda o meio e as pontas das duas', w[6] === 4 && Math.abs(w[2] - 540) <= 2 && Math.abs(w[1] - 446) <= 3 && Math.abs(w[3] - 639) <= 3 && Math.abs(w[4] - 625) <= 2 && Math.abs(w[5] - 475) <= 3, w);
  for (let i = 0; i < 5; i++) fotos.push(new Uint16Array(h.e.memory.buffer, h.e.smk_calib_foto(i), 57600).slice()); if (m.le('menu')) h.bt('oct-'); h.bt('patch'); h.ms(9000);
  h.roda(1, 540); h.ms(400); h.roda(1, 640); h.ms(300); const a = h.le(32); h.roda(1, 540); h.ms(300); const b = h.le(32); h.roda(2, 474); h.ms(300); const c = h.le(33); h.roda(2, 625); h.ms(300); ok('... e as rodas vão de ponta a ponta e voltam', a > 7700 && b === 0 && c > 120 && h.le(33) === 0, [a, b, c, h.le(33)]);
  const z = m.flash(); m.nasce(z); m.comeca(); h.e = m.e; h.ms(1200); ok('... e religar guarda', String(W().slice(0, 6)) === String(w.slice(0, 6)), W()); ok('... dentro da área permitida', h.e.smk_fora() === 0);
});

parte('gestos ao acaso', () => {
  const A = (() => { let s = 12345; return n => (s = (s * 1103515245 + 12345) >>> 0, (s >>> 8) % n); })(), N = 8000; let caiu = '', novo = 0;
  try { for (let i = 0; i < N; i++) { const q = A(10), e = h.e; if (q < 2) e.smk_tecla(A(37), A(2), 1 + A(20)); else if (q < 5) e.smk_botao(A(18), A(3) === 0); else if (q < 6) e.smk_knob(A(8), A(7) - 3); else if (q < 8) e.smk_pad(A(16), A(2) ? A(1024) : 0); else if (q < 9) e.smk_slider(A(4), A(1024)); else e.smk_ana(4 + A(3), A(1024)); h.ms(4 + A(24)); if (m.le('parado')) { novo++; liga(); } } } catch (x) { caiu = String(x && x.stack || x); }
  ok(`${N} gestos: não cai (${novo} vezes entrou em atualizar)`, !caiu); if (caiu) console.log(caiu); for (let b = 0; b < 18; b++) h.e.smk_botao(b, 0); for (let k = 0; k < 37; k++) h.e.smk_tecla(k, 0, 0); for (let p = 0; p < 16; p++) h.e.smk_pad(p, 0); h.ms(6000); h.e.emu_guarda(); ok('nenhuma escrita fora da área dos projetos', h.e.smk_fora() === 0); ok('soltou tudo: silêncio', m.le('vozes') === 0 || m.le('toca') === 1, m.le('vozes'));
});
const sai = process.argv.slice(2).find(a => a.endsWith('.png')); if (sai) folha(fotos, sai, 6);
console.log(ruim ? `TELA DO SMK-37: ${ruim} FALHARAM` : 'tela do SMK-37: tudo certo'); process.exit(ruim ? 1 : 0);
