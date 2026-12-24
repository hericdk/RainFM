// SPDX-License-Identifier: GPL-3.0-only
// chuvaFM 0.2, frente NAVEGAÇÃO: cada item do retorno do 0.1, com os botões de verdade no emulador (ui_input várias vezes no mesmo ms).
//   node tests/retorno01_navegacao.mjs [arquivo.wasm]      sai 1 se algo falhar
import path from 'path'; import { fileURLToPath } from 'url'; import { Roda } from '../emulador/foto.mjs';
const W = process.argv[2] || path.dirname(fileURLToPath(import.meta.url)) + '/../build/chuvafm.wasm'; let ruim = 0;
const novo = (...a) => { const r = new Roda(W); r.ms(600); for (const x of a) r.faz(x); return r; };
const tit = r => r.m.titulo(), aviso = r => Buffer.from(r.m.txt(r.m.e.emu_aviso()), 'latin1').toString('utf8');
const diz = (ok, o) => { if (!ok) ruim++; console.log(ok ? 'ok   ' : 'FALHA', o); };
const BOT = ['env', 'lfo', 'fx', 'sel', 'edit', 'glo', 'save', 'arp', 'seq'];

// 2. TAMANHO das notas
{ const r = novo('som:1:0', 'seq', 'w3', 'w5', 'k3+3'); diz(r.m.le('notaDura') === 4 && r.m.le('cursor') === 1, 'SEQ: tocou e girou TAMANHO: muda a última nota tocada (' + r.m.le('notaDura') + ')');
  const s = novo('som:0:0', 'seq', 'w3', 'w5', 'k1-2', 'k3+3'); diz(/CORTA AQUI/.test(aviso(s)), 'SEQ: som de uma nota só: diz por que não cresce'); }
// 5. SAVE sem letra cinza embaixo das caixas
{ const r = novo('save', '1600ms'), t = r.m.tela(); let c = 0, b = 0; for (let y = 98; y < 172; y++) for (let x = 0; x < 240; x++) { const v = t[y * 240 + x]; if (v === 0xFFFF) b++; else if (v && v !== 0x21f) c++; } diz(!c && b > 200, 'SAVE: legenda branca'); }
// 8. a grade dos tambores abre sempre
for (const o of ['home', ...BOT]) { const r = novo('faixa:3', 'seq', 'seq', 'seq', 'seq', o === 'seq' ? 'home' : o, 'seq'); if (tit(r) !== 'DRUMS' || r.m.le('bateriaPag')) diz(0, 'SEQ na bateria, vindo de ' + o + ': ' + tit(r)); }
{ const r = novo('faixa:3', 'seq', 'seq', 'seq', 'seq', 'home', 'seq'); diz(tit(r) === 'DRUMS' && !r.m.le('bateriaPag'), 'SEQ na bateria: abre sempre a grade');
  const s = novo('seq', 'faixa:3'); diz(tit(s) === 'DRUMS', 'SEQ aberto, trocar para a bateria: a grade'); s.faz('faixa:0'); diz(tit(s) === 'NOTES', '  e de volta: as notas'); }
// 9. na última página o botão volta à primeira (0.5, etapa 10c, a pedido; até a 9b parava); e todo botão abre a mesma tela, venha de onde vier
for (const f of [0, 3]) { let volta = [], muda = [];
  for (const b of BOT) { const r = novo('faixa:' + f, b), p1 = tit(r); let ant = p1, vistos = [p1]; for (let i = 0; i < 12; i++) { r.faz(b); const t = tit(r); if (t !== ant && t !== p1 && vistos.includes(t) && !vistos.slice(1).includes(p1)) volta.push(b); vistos.push(t); ant = t; } if (!vistos.slice(1).includes(p1)) volta.push(b + ' não volta');
    for (const o of BOT) if (o !== b) for (const n of [1, 3]) { const s = novo('faixa:' + f, ...Array(n).fill(o), b); if (tit(s) !== p1) muda.push(o + '>' + b + ':' + tit(s)); } }
  diz(!volta.length, `faixa ${f + 1}: todo botão anda página a página e, da última, volta à primeira ${volta}`); diz(!muda.length, `faixa ${f + 1}: nenhum botão muda de tela conforme a origem ${muda}`); }
// HOME
{ const r = novo(), s = []; for (let i = 0; i < 4; i++) { s.push(r.m.le('homeN')); r.faz('home'); } diz(s.join() === '0,1,2,0', 'HOME anda 1, 2, 3, 1'); const x = []; for (const o of BOT) { const q = novo(o, o, 'home'); if (q.m.le('homeN')) x.push(o); } diz(!x.length, 'HOME de qualquer tela: a principal ' + x);
  const c = novo('home', 'home', 'play', '300ms', 'play', '1500ms', 'fx', '800ms'); diz(c.m.le('toca') && tit(c) === 'VCO', 'FX a partir do criador (0.4: dois PLAY, e FX abre no VCO): a música dele segue'); c.faz('home'); diz(c.m.le('homeN') === 0 && c.m.le('toca'), '  e HOME vai à principal, ainda tocando'); }
// SAVE: SELECT de A a D
{ const r = novo('save'), v = []; for (let i = 0; i < 5; i++) { v.push(r.m.val('G_SLOT')); r.faz('select+1'); } diz(v.join() === '1,2,3,4,4' && tit(r) === 'SECTION', 'SAVE: SELECT anda de A a D e para'); }
// HOME 1: FILTRO e ECO da faixa, e da bateria; giro devagar e rápido
const FAIXA = ['home_', '900ms', '-home', 'select+3', 'k1+1', 'oct-'];      // menu, TOCAR, KNOBS DA HOME: o conjunto FAIXA (0.3)
{ const r = novo(...FAIXA, 'k1+3', 'k2-2'); diz(r.m.val('P_TFLT') > 0, 'HOME: KNOB 1 é o FILTRO da faixa'); const e0 = r.m.val('P_DLY'); r.faz('k2+4'); diz(r.m.val('P_DLY') > e0, 'HOME: KNOB 2 é o ECO da faixa');
  const b = novo(...FAIXA, 'faixa:3', 'k1-5', 'k2+6'); diz(b.m.val('P_TFLT', 3) < 0 && b.m.val('G_DRDLY') > 0, 'HOME, bateria: FILTRO e ECO dela');
  const gira = ms => { const q = novo(...FAIXA, 'k1-64', '500ms'), a = q.m.val('P_TFLT'); for (let i = 0; i < 12; i++) { q.m.gira('k1', 1); q.ms(ms); } return q.m.val('P_TFLT') - a; }; const l = gira(120), v = gira(18); diz(l === 12 && v >= 24, `HOME: 12 cliques devagar ${l}, rápido ${v}`);
  const som = (...a) => { const q = novo(...a); q.m.e.emu_nota_set(0, 0, 36, 4); q.m.e.emu_tambor_set(0, 5, 0); q.faz('play'); q.som = []; q.ms(900); return q.som.flatMap(x => [...x]); }, dif = (a, c) => a.reduce((s, x, i) => s + Math.abs(x - c[i]), 0) / a.length;
  const s0 = som(...FAIXA); for (const [n, ...a] of [['FILTRO', 'k1-45'], ['ECO', 'k2+60'], ['FILTRO da bateria', 'faixa:3', 'k1-45'], ['ECO da bateria', 'faixa:3', 'k2+60']]) { const d = dif(s0, som(...FAIXA, ...a)); diz(d > 1e-4, `  ${n}: muda o som (${d.toFixed(4)})`); } }
// PLAY: o segundo toque para e corta notas, eco e sala, sem estalo; segurado, só abre as camadas
{ const prep = (...a) => { const r = novo(...a); for (const [k, v] of [['P_DLY', 120], ['P_REV', 120]]) r.m.poe(k, v, 0); r.m.poe('G_DFDBK', 110); r.m.poe('G_DMIX', 127); r.m.poe('G_RSIZE', 127); for (let i = 0; i < 16; i += 4) r.m.e.emu_nota_set(0, i, 48 + i, 3); return r; };
  const corta = (r, n) => { const antes = []; r.som = antes; r.ms(1500); r.m.aperta('play', true); r.ms(90); r.m.aperta('play', false); const dep = []; r.som = dep; r.ms(900); const x = [...antes, ...dep].flatMap(a => [...a]); let salto = 0, normal = 0; const lim = antes.length * 256; for (let i = 2; i < x.length; i++) { const d = Math.abs(x[i] - x[i - 2]); if (i < lim) normal = Math.max(normal, d); else salto = Math.max(salto, d); }
    const pico = l => l.reduce((m, a) => a.reduce((n, v) => Math.max(n, Math.abs(v)), m), 0), fim = pico(dep.slice(80)), ini = pico(antes); diz(!r.m.le('toca') && ini > .02 && fim < .002 && salto < Math.max(.05, normal * 2), `${n}: parou e calou (antes ${ini.toFixed(3)}, depois ${fim.toFixed(4)}; maior degrau ${salto.toFixed(3)}, tocando ${normal.toFixed(3)})`); };
  let r = prep(); r.faz('play'); r.ms(1500); corta(r, 'PLAY de novo'); r.faz('play'); r.ms(500); diz(r.m.le('toca'), '  e toca outra vez');
  r = prep(); r.m.aperta('w5', true); r.faz('play'); r.ms(900); corta(r, 'PLAY de novo, com uma tecla presa');
  r = novo('home', 'home', 'play', '300ms', 'play', '3500ms'); corta(r, 'PLAY de novo, no criador (0.4: o primeiro PLAY pede o segundo)');
  r = prep(); for (const k of ['w4', 'w5', 'w6', 'w7']) { r.faz('save_'); r.faz(k); r.faz('-save'); r.ms(300); } for (const k of ['save', 'save', 'oct-']) r.faz(k); r.faz('play'); r.ms(1500); diz(r.m.le('toca') && r.m.le('musica'), '  (modo música tocando)'); corta(r, 'PLAY de novo, no modo música');
  for (const tela of ['home', 'fx', 'seq']) for (const toca of [0, 1]) { const q = prep(tela); if (toca) { q.faz('play'); q.ms(700); } const p0 = q.m.le('toca'); let mexeu = 0; q.m.aperta('play', true); for (let i = 0; i < 40; i++) { q.ms(30); mexeu += q.m.le('toca') !== p0; } const abriu = q.m.le('camadas'); q.m.aperta('play', false); q.ms(400); diz(abriu && q.m.le('camadas') && !mexeu && q.m.le('toca') === p0, `PLAY segurado 1 s (${tela}, ${toca ? 'tocando' : 'parado'}): as camadas, e a música não muda`); q.faz('play'); diz(q.m.le('toca') === (toca ? 0 : 1), '  PLAY lá dentro toca e para'); q.faz('home'); diz(!q.m.le('camadas') && q.m.le('homeN') === 0, '  HOME fecha, na principal'); } }
// as camadas: três passadas gravadas, desfeitas e refeitas uma a uma
{ const r = novo('som:1:0'); r.m.e.emu_nota_set(0, 0, 48, 1); r.faz('play'); const n = () => { let c = 0; for (let i = 0; i < 64; i++) c += r.m.passo(0, i, 2) === 0 ? r.m.passo(0, i, 1) : 0; return c; }, h = [n()];
  for (const k of ['w4', 'w6', 'w8']) { while (r.m.le('batida') % 4 || r.m.le('pos') > 300) r.ms(10); r.faz('rec'); r.ms(700); r.faz(k); r.ms(400); r.faz('rec'); h.push(n()); r.ms(2200); }
  r.faz('play'); r.m.aperta('play', true); r.ms(1100); r.m.aperta('play', false); r.ms(100); const d = []; for (let i = 0; i < 4; i++) { r.faz('oct-'); d.push(n()); } const f = []; for (let i = 0; i < 4; i++) { r.faz('oct+'); f.push(n()); }
  diz(h.join() === '1,2,3,4' && d.slice(0, 3).join() === '3,2,1' && f.slice(-1)[0] === 4, `gravações por cima: ${h}; desfazer ${d}; refazer ${f}`);
  r.faz('k1-1'); diz(r.m.val('P_MUTE', 0) === 1, 'camadas: KNOB 1 para a esquerda cala a faixa 1'); r.faz('k1+1'); diz(r.m.val('P_MUTE', 0) === 0, '  para a direita, ouve'); }
// PARTE VAZIA explica
{ const r = novo('save', 'save', 'oct-', 'play'); diz(/NADA GUARDADO NA PARTE A/.test(aviso(r)) && !r.m.le('toca'), 'modo música sem partes: ' + aviso(r)); const s = novo('save_', 'w1', '-save'); diz(/PARTE B/.test(aviso(s)), 'SAVE + tecla de parte vazia: ' + aviso(s)); }
// REC: 1 a 4 voltas
{ const r = novo('som:1:0'); r.m.e.emu_nota_set(0, 0, 48, 1); r.faz('rec'); const v = []; for (let i = 0; i < 5; i++) { v.push(r.m.val('P_SLEN', 0)); r.faz('k1+1'); } diz(v.join() === '16,32,48,64,64', 'REC: TAMANHO 1, 2, 3 e 4 voltas'); }
// trocar de som sem recado em cima
{ const r = novo(); let a = ''; for (let i = 0; i < 30; i++) { r.faz('presets+1'); a += aviso(r); } diz(!a, 'trocar de som: nenhum recado ' + a); }
// ---- aceitação do 0.2
// REC em LIVRE, tudo vazio: PLAY fecha a gravação e toca (e nada se perde, nem curtinha)
for (const [fecha, ms] of [['play', 1900], ['rec', 1900], ['play', 60]]) { const r = novo('som:1:0', 'rec', 'w3'); r.ms(ms / 2 | 0); r.faz('w5'); r.ms(ms / 2 | 0); const l = r.m.le('livre'); r.faz(fecha); r.ms(400); let n = 0; for (let i = 0; i < 64; i++) n += r.m.passo(0, i, 2) === 0 ? r.m.passo(0, i, 1) : 0; diz(l === 1 && n === 2 && r.m.le('toca') === 1 && !r.m.le('livre'), `REC LIVRE, ${ms} ms, ${fecha} fecha: ${n} notas guardadas, tocando`); r.faz('play'); r.ms(200); diz(!r.m.le('toca'), '  e PLAY depois para'); }
{ const r = novo('som:1:0', 'rec', 'w3', '700ms', 'w5', '700ms'); r.m.aperta('play', true); r.ms(1300); r.m.aperta('play', false); r.ms(300); diz(r.m.le('toca') === 1 && r.m.passo(0, 0, 1) === 1 && !r.m.le('camadas'), 'REC LIVRE: PLAY demorado também só fecha'); }
// HOME 2: SELECT anda de grupo em grupo (bateria: de kit em kit), para nas pontas, e não mexe na velocidade
{ const r = novo('home'), b = r.m.val('G_BPM'), v = [r.m.le('som')]; for (let i = 0; i < 14; i++) { r.faz('select+1'); v.push(r.m.le('som')); } const fim = v.at(-1), unicos = new Set(v).size; for (let i = 0; i < 16; i++) r.faz('select-1'); diz(unicos >= 8 && v.at(-2) === fim && r.m.le('som') === 0 && r.m.val('G_BPM') === b && r.m.le('homeN') === 1, `HOME 2: SELECT passa por ${unicos} grupos e para nas pontas`);
  const d = novo('faixa:3', 'home'), s = new Set(); for (let i = 0; i < 60; i++) { s.add(d.m.somDe(3)); d.faz('presets-1'); } const p = d.m.somDe(3); d.faz('presets+1'); const q = d.m.somDe(3); for (let i = 0; i < 60; i++) d.faz('presets+1'); const u = d.m.somDe(3); d.faz('presets+1'); diz(p === 'FORRO' && q === 'SAMBA' && u === d.m.somDe(3) && u === 'SYN4' && d.m.val('G_BPM') === b, `HOME 2, bateria: PRESETS de kit em kit, de ${p} a ${u}`); const g = novo('faixa:3', 'home', 'select-9'), w = [g.m.somDe(3)]; for (let i = 0; i < 5; i++) { g.faz('select+1'); w.push(g.m.somDe(3)); } diz(w.join() === 'FORRO,ACOUSTIC,USR1,SYN1,SYN1,SYN1', `  SELECT de grupo em grupo (10c; era o KNOB 1): ${w}`); }
// SEQ, KIT: o número e a barra seguem a lista, como em HOME 2
{ const ler = kits => { const r = novo('faixa:3', 'home', 'presets-60', `presets+${kits}`, 'edit', '1600ms'), t = r.m.tela(); let barra = 0; for (let x = 6; x < 116; x++) barra += t[235 * 240 + x] === 0x21f; return [tit(r), r.m.somDe(3), barra, t.slice(200 * 240, 232 * 240).join()]; }, a = ler(0), m = ler(19), z = ler(49);       /* (0.5, etapa 3: 39 kits na lista, eram 50; o do meio é o 20o) */ diz(a[0] === 'KIT' && a[1] === 'FORRO' && a[2] === 0 && m[2] > 40 && m[2] < 70 && z[1] === 'SYN4' && z[2] > 100 && a[3] !== m[3], `SEQ, KIT: FORRO no começo, ${z[1]} no fim (barra ${a[2]}, ${m[2]}, ${z[2]})`); }
// TEXTURA (0.4): soa sempre que ligada, também parada; a tela não pede PLAY
{ const r = novo(...Array(10).fill('fx'), 'G_TXSRC=1', 'G_TXLVL=90', '600ms'); r.som = []; r.ms(1000); let e = 0, n = 0; for (const a of r.som) for (const v of a) e += v * v, n++;
  const t = r.m.tela(); let w = 0; for (let y = 86; y < 100; y++) for (let x = 45; x < 196; x++) w += t[y * 240 + x] === 0xFFFF;
  diz(tit(r) === 'TEXTURE' && !r.m.le('toca') && Math.sqrt(e / n) > 0.001, `TEXTURA parada: soa sem PLAY (rms ${Math.sqrt(e / n).toFixed(4)}), sem aviso`); }
// PRESETS fora das telas em que vale: avisa, e o som fica
// (0.5, etapa 2a: PRESETS troca o som em toda página, sem recado; antes dizia "SOM: TROQUE NA HOME". Nas notas continua sendo o zoom)
{ const x = []; for (const o of ['env', 'lfo', 'fx', 'sel', 'edit', 'glo', 'save', 'arp']) { const r = novo(o), s = r.m.somDe(0); r.faz('presets+1'); if (aviso(r) || r.m.somDe(0) === s) x.push(o); } const n = novo('seq'), sn = n.m.somDe(0); n.faz('presets+1'); diz(!x.length && !aviso(n) && n.m.somDe(0) === sn, 'PRESETS numa página: troca o som, sem recado; nas notas, aproxima ' + x); }
// os pequenos: avisos e telas
{ const r = novo('play', 'save', 'k4+2', '2400ms'), a = aviso(r); r.ms(900); diz(a === 'PARE PARA GUARDAR' && !aviso(r), 'PARE PARA GUARDAR fica 3 s'); const q = novo('save', 'k4+1'), d = aviso(q); q.faz('fx'); diz(/DE NOVO/.test(d) && !aviso(q), 'DE NOVO some ao sair da tela'); q.faz('save'); q.faz('k4+1'); diz(/DE NOVO/.test(aviso(q)), '  e volta a perguntar');
  const m = novo('home_', '900ms', '-home', 'select+5', 'k3+1'); diz(m.m.le('menu') === 2, 'menu: o knob abre SOBRE (0.5: é o KNOB 3; LIMPAR MIDI saiu)'); }
console.log(ruim ? ruim + ' FALHAS' : 'retorno 0.1, navegação: tudo certo'); process.exit(ruim ? 1 : 0);
