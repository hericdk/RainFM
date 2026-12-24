#!/usr/bin/env node
/* SPDX-License-Identifier: GPL-3.0-only
 * chuvaFM: gera firmware/src/criador_dados.h a partir dos estilos do criador de músicas da página (estilos.js, novos.js, niveis.js).
 *   node firmware/tools/gen_estilos.mjs [--estilos=forro,xote,...] [--fonte=pasta dos .js] [--saida=arquivo.h]
 * Para trocar os estilos do aparelho, mude LISTA (ou use --estilos) e rode de novo: criador.c não muda.
 *
 * Como os dados ficam:
 *   desenho    16 passos = 4 números, cada um aponta para uma "célula" de 4 passos (4 símbolos de 4 bits). Bateria, baixo, acorde e
 *              solo têm cada um a sua parte da tabela de células. 0xFF = desenho vazio (baixo: segue o bumbo); 0xFE = 32 passos, 8 números.
 *              Um compasso de 7/8 (14 passos) guarda 16, com os dois últimos vazios.
 *              Na bateria, + 128 no primeiro número: os quatro são iguais a ele; + 128 no segundo: o par se repete.
 *   estilo     uma ficha de tamanho fixo e um trecho de bytes com as listas, na ordem de LI_* (criador.c), cada uma com o tamanho antes.
 *   som        motor, preset, cor e oitava em 16 bits; os que têm região de teclado vêm primeiro. Sem o motor novo, vale o de fábrica. */
import fs from 'node:fs'; import path from 'node:path'; import vm from 'node:vm'; import { fileURLToPath } from 'node:url';
const AQUI = path.dirname(fileURLToPath(import.meta.url)), RAIZ = path.resolve(AQUI, '../..');
/* a lista do SELECT, por vizinhança (0.5, item 31), e o nome de cada vizinhança: a etiqueta em cima do nome (item 48) */
export const CATEGORIAS = [['NORDESTE', 'forro xote xaxado arrasta-pe piseiro maracatu frevo'], ['BAHIA', 'axe ijexa'], ['SAMBA', 'samba samba-enredo pagode'], ['BOSSA E MPB', 'bossa mpb'],
  ['SERTANEJO', 'sertanejo tecnobrega'], ['ROCK E POP', 'rock-br pop-rock math-rock k-pop'], ['RUA', 'funk hip-hop trap reggae'], ['LATINOS', 'reggaeton cumbia cumbia-colombiana salsa son'],
  ['ELETRÔNICOS', 'disco house deep-house dance progressive trance techno dubstep'], ['DRUM AND BASS', 'dnb liquid jungle'], ['CALMOS E ANOS 80', 'lofi anime city-pop synth-pop synthwave']];
/* CANTAR, a última da lista (1.2): não tem ficha; cada número toca a de um dos outros estilos, com a voz no solo (criador.c, tela 11) */
export const VOZ = ['VOZ', 'CANTAR'];
export const LISTA = CATEGORIAS.flatMap(x => x[1].split(' '));
/* As gravações "REAL" moram nos espaços USR, vazios num aparelho comum, e as "FINO" não cabem: no firmware valem os motores. */
const TROCA_REAL = { SAX: 'SAX SOLO', TROMPETE: 'TROMPETE', CLARINETE: 'CLARINETE', VIOLONCELO: 'CELLO BOW' }, FORA = ['SAX TENOR', 'CLARINETE REAL', 'TROMPETE REAL', 'VIOLONCELOS', 'SAX FINO', 'CLARIN FINO', 'TROMP FINO', 'CELOS FINO'];
/* sem o motor novo (firmware sem juntar.py), o som de fábrica mais parecido */
const FABRICA = { PIANO: 'GRAND PNO', 'FELT PNO': 'DUSTY PNO', HONKYTONK: 'GRAND PNO', TUMBAO: 'GRAND PNO', VIOLAO: 'NYLON GTR', 'VIOLAO ACO': 'STEEL GTR', VIOLA: 'STR PLUCK', CAVACO: 'MUTED GTR', 'TRES CUBANO': 'STEEL GTR', REQUINTO: 'NYLON GTR', 'BABY BASS': 'ROUND BASS', 'VIOLAO 7C': 'PLUCK BASS', 'VIOLAO RITMO': 'NYLON GTR',
  SANFONA: 'HARMONICA', 'SANF CHEIA': 'HARMONICA', BANDONEON: 'HARMONICA', ESCALETA: 'HARMONICA', 'SANF BAIXO': 'ROUND BASS', 'ACORD CUMBIA': 'HARMONICA', FLAUTA: 'LOFI FLUTE', PIFANO: 'PAN FLUTE', SAX: 'SYN BRASS', CLARINETE: 'SQR LEAD', QUENA: 'PAN FLUTE',
  'METAIS SALSA': 'HORN STAB', 'METAIS CAI': 'HORN STAB', TROMPETE: 'SYN BRASS', TROMBONE: 'BRASS SECT', 'NAIPE SAX': 'BRASS SECT', 'SAX SOLO': 'SYN BRASS', 'CLARIN CHORO': 'SQR LEAD' };
/* (0.5) os onze kits que saíram: o estilo passa a usar o par que fica (o mesmo de tools/gen_drumkits.py SAI); se o par já está na lista, só sai */
const KIT_SAI = { SYNTHWV: '80S', HOUSE: '909', DEMBOW: '808', DUBSTEP: '909', HYPER: 'JUNGLE', GARAGE: 'JUNGLE', DISCO: '909', PHONK: 'TRAP', AMAPIANO: '808', DRILL: '808', 'D.HOUSE': '909' };
export const kitsDe = e => [...new Set(e.kits.map(k => KIT_SAI[k] || k))];
const KIT_FABRICA = { FORRO: 'LATIN', SAMBA: 'LATIN', PAGODE: 'LATIN', 'FUNK BR': '808', SALSA: 'LATIN', MERENGUE: 'LATIN' }, KIT1 = 46;
const MOTOR = { 12: 'PIANO', 13: 'CORDAS', 14: 'SANFONA', 15: 'SOPRO', 16: 'METAIS' };
const NOME = { forro: 'FORRÓ', 'arrasta-pe': 'ARRASTA-PÉ', 'samba-enredo': 'SAMBA-ENREDO', axe: 'AXÉ', ijexa: 'IJEXÁ', funk: 'FUNK BR', 'rock-br': 'ROCK BR', son: 'SON CUBANO', 'cha-cha-cha': 'CHA-CHA-CHÁ', 'cumbia-colombiana': 'CUMBIA COL.', 'pop-rock': 'POP ROCK', 'math-rock': 'MATH ROCK', 'synth-pop': 'SYNTH POP', 'city-pop': 'CITY POP', lofi: 'LO-FI', 'hip-hop': 'HIP-HOP', 'deep-house': 'DEEP HOUSE', 'afro-house': 'AFRO HOUSE', dnb: 'DRUM+BASS', liquid: 'LIQUID DNB' };   // o resto: o código em maiúsculas

/* os estilos que estão de fato no criador_dados.h (os testes leem daqui) */
export const listaDe = arq => / estilos: ([a-z -]+)\n/.exec(fs.readFileSync(arq, 'utf8'))[1].split(' ');
/* os módulos da página num mundo só deles, com a troca das gravações: o mesmo mundo serve para os testes (firmware/tests/criador_teste.mjs) */
export function mundo(fonte) {
  const g = { console }; g.globalThis = g; vm.createContext(g); const roda = n => vm.runInContext(fs.readFileSync(path.join(fonte, n), 'utf8'), g, { filename: n });
  roda('novos.js'); const T = g.TimbresMapa; for (const n of FORA) delete T.sons[n]; T.apelidos = { ...T.apelidos, ...TROCA_REAL }; roda('estilos.js'); for (const e of g.Estilos.E) e.kits = kitsDe(e); roda('niveis.js'); roda('gerador.js'); if (fs.existsSync(path.join(fonte, 'ponte.js'))) roda('ponte.js'); return g;
}
/* a tela atrás de cada estilo (tela_criador.c tc_chuva): 0 a 3 a cena do trem (0 dia, 1 noite, 2 noite com a chuva das notas, 3 sol em faixas), 4 túnel de luz, 5 sol, 6 praia,
 * 7 fogueira, 8 paredão, 9 guarda-chuvas, 10 tempestade */
const TELAS = ['anime', 'dnb liquid jungle', 'lofi', 'city-pop k-pop', 'deep-house disco dance progressive techno trance dubstep', 'synthwave synth-pop', 'bossa mpb ijexa reggae reggaeton cumbia cumbia-colombiana salsa son',
  'forro xote xaxado arrasta-pe piseiro sertanejo tecnobrega', 'funk hip-hop trap', 'samba samba-enredo pagode axe maracatu frevo', 'rock-br pop-rock math-rock house'].map(x => x.split(' '));
const COD = { bat: '.goxX1234rRQ', baixo: '.-RHr5q3678nacsS', acorde: '.-Xxotbdef123456' }, CORES = 'apscovfnmb', ORDENS = ['abs', 'bas', 'bsa', 'sba', 'asb', 'sab'];
/* um passo do solo em 4 bits: 0 pausa, 1 segura, v + 5 os graus de -3 a 10 */
const codSolo = x => { if (x === '.') return 0; if (x === '=') return 1; const v = +x + 5; if (!(v >= 2 && v <= 15)) throw Error('solo fora da faixa: ' + x); return v; };

export function gera(g, lista) {
  const ES = g.Estilos, NV = lista.length; lista = lista.concat(lista.includes('anime') ? ['anime-calma'] : []); const E = lista.map(id => { const e = ES.E.find(x => x.id === id); if (!e) throw Error('estilo que não existe: ' + id); return e; }), CEL = { bat: [], baixo: [], acorde: [], solo: [] };
  const quer = (x, m) => { if (!x) throw Error(m); };
  const celulas = (tipo, l) => { const r = []; for (let i = 0; i < l.length; i += 4) { const v = l[i] | l[i + 1] << 4 | l[i + 2] << 8 | l[i + 3] << 12, t = CEL[tipo]; let k = t.indexOf(v); if (k < 0) k = t.push(v) - 1; quer(k < 254, 'células demais: ' + tipo); r.push(k); } return r; };
  const des = (tipo, s) => { const l = tipo === 'solo' ? s.trim().split(/\s+/).map(codSolo) : [...s].map(c => { const k = COD[tipo].indexOf(c); quer(k >= 0, 'símbolo ' + c); return k; }); if (l.length % 7 === 0) for (let i = l.length; i > 0; i -= 14) l.splice(i, 0, 0, 0);
    quer(l.length === 16 || (tipo === 'bat' && l.length === 32), 'desenho de ' + l.length + ' passos: ' + s); const c = celulas(tipo, l); if (tipo !== 'bat') return c; if (l.length === 16) quer(c[0] < 126 && c[1] < 126, 'células de bateria demais'); return l.length > 16 ? [0xFE, ...c] : c.every(x => x === c[0]) ? [c[0] | 128] : c[0] === c[2] && c[1] === c[3] ? [c[0], c[1] | 128] : c; };
  // peças: as quatro que o baixo segue primeiro, depois o prato
  const PEC = ['bumbo', 'bumbo2', 'zabumba', 'zababerta', 'prato'], peca = p => { let k = PEC.indexOf(p); if (k < 0) { quer(ES.PECAS[p] !== undefined, 'peça ' + p); k = PEC.push(p) - 1; } quer(k < 64, 'peças demais'); return k; };
  // sons
  const SOM = new Map(); for (const e of E) for (const f of e.som) for (const x of f) if (!SOM.has(x.n)) SOM.set(x.n, x); const nomes = [...SOM.keys()].sort((a, b) => !SOM.get(a).r - !SOM.get(b).r), NREG = nomes.filter(n => SOM.get(n).r).length; quer(nomes.length < 255, 'sons demais');
  const macro = n => { const [m, p] = ES.som(n), x = SOM.get(n), cor = CORES.indexOf(ES.corDe(n)), oit = x.oit ? 1 : 0; quer(p < 32 && cor >= 0 && (!x.oit || x.oit === 12), n); if (m < 12) return `CRI_S(${m}, ${p}, ${cor}, ${oit})`; const [m2, p2] = ES.som(FABRICA[n]); return `CRI_S(CRI_${MOTOR[m]}(${p}, ${m2}, ${p2}), ${cor}, ${oit})`; };
  const N = g.Niveis, nivel = (e, t, n) => ((N[e.id] || {})[t] || {})[n] || (N._geral[t] || {})[n] || [94, 78, 86, 60][t];
  const ref = (e, t) => x => { const p = Object.entries(x.p), k = nomes.indexOf(x.n); return [k, nivel(e, t, x.n) | (p.length ? 128 : 0), ...(p.length ? [p.length, ...p.flat()] : [])]; };
  // as células que começam um desenho curto vêm primeiro: só elas precisam caber em 7 bits (o oitavo marca repetição)
  const todos = E.flatMap(e => [...e.osso, ...(e.secoes || []).flatMap(Object.entries), ...e.virada.flat()].map(l => l[1]).concat(e.carne.flatMap(l => l.slice(2)))).filter(Boolean); for (const d of todos) if (d.length <= 16) celulas('bat', [...d.slice(0, 8)].map(c => COD.bat.indexOf(c)));
  const EST = E.map(e => {
    quer((e.passos === 16 || (e.passos === 14 && !e.tempero.length && !e.gira)) && e.comp === 4, e.id + ': compasso de 16 ou 14 passos'); quer(e.casa === e.passos || (e.casa === 8 && e.passos === 16), e.id + ': casa'); quer(e.tons.every((t, i) => t === (e.tom + [0, 2, -2, 3, -3, 5, -5, 1][i] + 12) % 12), e.id + ': tons próprios'); quer(!e.fx[0][0] && !e.fx[0][1], e.id + ': efeito no baixo'); quer(Object.keys(e.g).every(k => /^G_(DUCK|DTIME|DFDBK|DRREV|DRDLY|TXSRC|TXLVL|DUST|FILT)$/.test(k)), e.id + ': global novo'); quer(!e.gira || e.gira === 1, 'gira');
    const prog = p => { const l = [...p].map(c => c >= 'a' ? c.charCodeAt() - 97 + 8 : +c); let r = l; if (e.casa === 8) { while (r.length < 8) r = r.concat(l); } else quer(l.length === 4, 'progressão ' + p); const b = []; for (let i = 0; i < r.length; i += 2) b.push(r[i] | r[i + 1] << 4); return b; };
    const linha = ([p, d]) => [peca(p), ...des('bat', d)], C = { 2: 1, 4: 2, 8: 3 };
    const L = [e.esc, e.ac, e.tempero.map(peca), Object.entries(e.g).flat(), e.prog.flatMap(prog), e.osso.flatMap(linha), (e.secoes || []).flatMap(s => { const l = Object.entries(s).map(linha); return [l.length, ...l.flat()]; }),
      e.carne.flatMap(([p, c, ...o]) => [peca(p) | C[c] << 6, o.length, ...o.flatMap(d => d ? des('bat', d) : [0xFF])]), e.virada.flatMap(v => [v.length, ...v.flatMap(linha)]),
      e.baixo.flatMap(d => d[0] === 'K' ? [0xFF, d.length > 1 ? 1 : 0, 0, 0] : des('baixo', d)), e.acorde.flatMap(d => des('acorde', d)), e.solo.flatMap(d => des('solo', d)), ...[0, 1, 2].map(t => e.som[t].flatMap(ref(e, t))),
      e.kits.flatMap(k => [ES.kit(k) >= KIT1 ? `CRI_K(${ES.kit(k) - KIT1}, ${ES.kit(KIT_FABRICA[k])})` : ES.kit(k), nivel(e, 3, k)])];
    const cela = e.cela.padEnd(16, '0'), bits = e.pent | e.aberto << 1 | e.solta << 2 | e.dom << 3 | (e.casa === 8) << 4 | (e.gira ? 1 : 0) << 5 | (e.cela ? 1 : 0) << 6 | (e.passos === 14 ? 1 : 0) << 7, nsec = (e.secoes || []).length; quer(ORDENS.includes(e.entra), 'ordem'); quer(e.som.every(f => f.length <= 8), 'sons por faixa'); quer(e.osso.length + 2 + e.carne.length + 1 <= 16, 'linhas de bateria');
    return { e, ficha: [e.bpm[0], e.bpm[1] - e.bpm[0] + 1, e.swing[0], e.swing[1] - e.swing[0] + 1, e.tom, e.livre, bits, [...e.entra].reduce((a, c, i) => a | 'bas'.indexOf(c) << 2 * i, 0) | nsec << 6, ...e.reg, ...e.gate, ...e.fx[1], ...e.fx[2], ...[0, 2].map(i => (e.micro[i] & 15) | (e.micro[i + 1] & 15) << 4), ...Array.from({ length: 8 }, (_, i) => +cela[2 * i] | +cela[2 * i + 1] << 4)], bytes: L.flatMap(l => { quer(l.length < 256, e.id + ': lista longa demais'); return [l.length, ...l]; }) };
  });
  // onde cada peça mora em cada kit: um número da tabela de tambores (um por força: normal, fantasma, fraca, forte)
  const TAM = [], mapa = n => PEC.map(p => { const t = ES.tamborDe(n, p), v = Array.isArray(t) ? t.reduce((a, x, i) => a | x << 4 * i, 0) : t * 0x1111; let k = TAM.indexOf(v); if (k < 0) k = TAM.push(v) - 1; return k; });
  const MAPA = [null, 'FORRO', 'SAMBA', 'PAGODE', 'FUNK BR', 'SALSA', 'MERENGUE'].map(mapa); ['FORRO', 'SAMBA', 'PAGODE', 'FUNK BR', 'SALSA', 'MERENGUE'].forEach((k, i) => quer(ES.kit(k) === KIT1 + i, 'kit ' + k));
  const hex = v => '0x' + v.toString(16).toUpperCase().padStart(4, '0'), quebra = (l, n = 24) => { let s = ''; for (let i = 0; i < l.length; i += n) s += '    ' + l.slice(i, i + n).join(', ') + ',\n'; return s; }; let pos = 0;
  const base = {}; let nb = 0; for (const k in CEL) { base[k] = nb; nb += CEL[k].length; } const lista16 = nomes.map(macro), nbytes = EST.reduce((a, x) => a + x.bytes.length, 0);
  const nomesE = EST.slice(0, NV).map(x => { const n = NOME[x.e.id] || x.e.id.toUpperCase(); quer(n.length <= 12, 'nome longo: ' + n); return n; });
  const pesos = { celulas: nb * 2, fichas: EST.length * (EST[0].ficha.length + 2), listas: nbytes, sons: nomes.length * 2 + NREG * 2, pecas: MAPA.flat().length + TAM.length * 2, nomes: nomesE.reduce((a, n) => a + Buffer.byteLength(n) + 1, 0) + EST.length };
  const txt = `/* SPDX-License-Identifier: GPL-3.0-only
 * chuvaFM: os dados do criador de músicas. GERADO por firmware/tools/gen_estilos.mjs a partir de web/gerador: não editar à mão.
 * Padrões rítmicos genéricos, escritos para este projeto (fontes em _estudo/estilos.md). estilos: ${lista.slice(0, NV).join(' ')}
 * ${NV} estilos, ${Object.values(pesos).reduce((a, b) => a + b)} bytes: ${Object.entries(pesos).map(([k, v]) => k + ' ' + v).join(', ')}. */
${Object.values(MOTOR).map(m => `#ifdef ENGI_${m}\n#define CRI_${m}(p, m2, p2) ENGI_${m}, p\n#else\n#define CRI_${m}(p, m2, p2) m2, p2\n#endif`).join('\n')}
#ifdef DRUM_NOVO                       /* (os kits brasileiros e latinos) */
#define CRI_K(k, de_fabrica) (DRUM_NOVO + (k))
#else
#define CRI_K(k, de_fabrica) (de_fabrica)
#endif
#define CRI_S(...) CRI_S_(__VA_ARGS__)
#define CRI_S_(motor, preset, cor, oitava) (uint16_t)((motor) | (preset) << 5 | (cor) << 10 | (oitava) << 14)
#define CRI_N ${NV + 1}u
#define CRI_VOZ ${NV}u                       /* CANTAR: a base é a de outro estilo, e o solo é a voz */
enum { ${EST.map(x => 'CRI_' + x.e.id.toUpperCase().replace(/-/g, '_')).join(', ')} };
static const char CRI_NOME[] =            /* um atrás do outro */
${quebra([...nomesE, VOZ[1]].map(n => `"${n}\\0"`), 8).replace(/, /g, ' ').replace(/,\n/g, '\n').trimEnd()};
static const uint8_t CRI_CHUVA[CRI_N] = {${lista.slice(0, NV).map(id => { const k = TELAS.findIndex(l => l.includes(id)); quer(k >= 0, id + ': sem tela'); return k; }).join(', ')}, 11};   /* o desenho de fundo da tela */
static const char CRI_CAT[] =             /* a vizinhança: o último estilo dela e o nome */
${(() => { let n = 0; return CATEGORIAS.map(([nome, l]) => { n += l.split(' ').filter(x => lista.includes(x)).length; return `    "\\${n.toString(8)}" "${nome}\\0"`; }).join('\n'); })()}
    "\\${(NV + 1).toString(8)}" "${VOZ[0]}\\0";
/* células de 4 passos: bateria, baixo, acorde, solo */
enum { CRI_CB = ${base.bat}, CRI_CX = ${base.baixo}, CRI_CA = ${base.acorde}, CRI_CS = ${base.solo} };
static const uint16_t CRI_CEL[${nb}] = {
${quebra(Object.values(CEL).flat().map(hex), 16)}};
/* sons: motor, preset, cor (${CORES}), uma oitava acima; os ${NREG} primeiros têm região */
#define CRI_NSOM ${nomes.length}u
#define CRI_NREG ${NREG}u
static const uint16_t CRI_SOM[CRI_NSOM] = {
${lista16.map((m, i) => `    ${m}, /* ${nomes[i]} */`).join('\n')}
};
static const uint8_t CRI_REG[CRI_NREG][2] = {${nomes.slice(0, NREG).map(n => `{${SOM.get(n).r}}`).join(', ')}};
/* peças da bateria: ${PEC.map((p, i) => i + ' ' + p).join(', ')} */
enum { CRI_PRATO = 4, CRI_CAIXA = ${PEC.indexOf('caixa')} };
static const uint16_t CRI_TAM[${TAM.length}] = {${TAM.map(hex).join(', ')}};
static const uint8_t CRI_PECA[7][${PEC.length}] = {   /* kits de fábrica, depois os seis novos */
${MAPA.map(m => '    {' + m.join(', ') + '},').join('\n')}
};
static const cri_ficha_t CRI_F[${EST.length}] = {   /* depois da lista, a versão calma do ANIME */
${EST.map(x => { const f = x.ficha; let i = 0; const t = n => { const l = f.slice(i, i += n); return n > 1 ? `{${l.join(', ')}}` : l[0]; }; const s = `    {${pos}, ${[t(2), t(2), t(1), t(1), t(1), t(1), t(3), t(3), t(4), t(2), t(8)].join(', ')}}, /* ${x.e.nome} */`; pos += x.bytes.length; return s; }).join('\n')}
};
static const uint8_t CRI_D[${nbytes}] = {
${EST.map(x => `    /* ${x.e.nome} */\n` + quebra(x.bytes)).join('')}};
`;
  return { txt, pesos, nomes, pecas: PEC };
}
if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const op = n => (process.argv.find(a => a.startsWith('--' + n + '=')) || '').slice(n.length + 3), fonte = op('fonte') || path.join(RAIZ, 'web/gerador'), saida = op('saida') || path.join(RAIZ, 'firmware/firmware/src/criador_dados.h');
  const r = gera(mundo(fonte), op('estilos') ? op('estilos').split(',') : LISTA); fs.writeFileSync(saida, r.txt); console.log(saida, r.pesos, 'total', Object.values(r.pesos).reduce((a, b) => a + b));
}
