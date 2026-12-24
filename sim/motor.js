/* SPDX-License-Identifier: GPL-3.0-only
 * chuvaFM: a máquina (o SLOOP 2.8.5 em sloop.wasm) e quem aperta os botões dela nos roteiros.
 * O mesmo arquivo serve ao AudioWorklet da página e aos testes em node. Nada de DOM aqui. */
(function (G) {
'use strict';
const FS = 44100, BLOCO = 128, QUADRO = 6;                              // um quadro de tela a cada 6 blocos (~17 ms)
const BOTAO = { 'oct-': 0, 'oct+': 1, fx: 2, sel: 3, env: 4, lfo: 5, edit: 6, glo: 7, home: 8, save: 9, arp: 10, seq: 11, play: 12, rec: 13 };
const KNOB = { select: 0, algorithm: 1, k1: 2, k2: 3, k3: 4, k4: 5, presets: 6 };
const BRANCAS = [0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26], PRETAS = [1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25];
// a matriz de LEDs do aparelho: [linha][coluna] -> 0..13 botão, 14..40 tecla
const MATRIZ = [null, [5, 11, 4, 10, 3, 9, 2, 8, -1, -1, -1], [34, 35, 36, 37, 38, 40, 39, 13, 7, 6, 12], [23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33], [0, 1, 15, 14, 17, 16, 19, 18, 20, 21, 22]];
const NOME = []; for (const k in BOTAO) NOME[BOTAO[k]] = k; BRANCAS.forEach((n, i) => { NOME[14 + n] = 'w' + i; }); PRETAS.forEach((n, i) => { NOME[14 + n] = 'b' + i; });
const teclaDe = id => { const i = +id.slice(1); return id[0] === 'w' ? BRANCAS[i] : PRETAS[i]; }, ehTecla = id => /^[wb]\d+$/.test(id);
// o que emu_le sabe ler, na ordem de chuvafm_porta.c
const LE = {}; ['toca', 'rec', 'faixa', 'oitava', 'solo', 'camada', 'trava', 'menu', 'inicio', 'pedal', 'pedalQuer', 'arremesso', 'armado', 'livre', 'prontas', 'musica', 'parte', 'fill', 'fillBar', 'tamborMudo', 'batida', 'pos', 'vis', 'visEstilo', 'aprende', 'tambor', 'desfazer', 'cpu', 'som', 'vozes', 'favoritos', 'meusSons', 'fila', 'parado', 'ms', 'ficha', 'contagem', 'master', 'menuSel', 'srec', 'bateriaPag', 'golpes', 'forca', 'nota', 'caneta', 'ajustes', 'luzes', 'estouro', 'familia', 'pagPos', 'pagN', 'cursor', 'notaForca', 'notaDura', 'tamborPasso', 'homeN', 'camadas', 'zoom', 'conjunto', 'forca2', 'acorde', 'repetir', 'subir', 'dobra', 'meu0', 'meu1', 'meu2', 'meu3', 'energia', 'personal', 'tecla', 'maos', 'volume', 'oitavaCri', 'vozesPor', 'grupo', 'aviso', 'dedilha', 'acordeNotas', 'bal', 'notaTecla', 'maosModo', 'limite', 'instrumento', 'areia', 'some', 'cresce', 'cedo', 'estilo', 'versao', 'desenho', 'pontos'].forEach((n, i) => { LE[n] = i; });

class Maquina {
  constructor(bytes) { this.mod = bytes instanceof WebAssembly.Module ? bytes : new WebAssembly.Module(bytes); this.nasce(null); }
  nasce(flash) {                                                       // ligar na tomada: com a flash guardada, ou vazia
    this.e = new WebAssembly.Instance(this.mod, {}).exports; const e = this.e;
    if (flash) new Uint8Array(e.memory.buffer, e.emu_flash_ptr(), flash.length).set(flash); else e.emu_flash_vazia();
    e.emu_init(); this.notas = 0; this.botoes = 0; this.blocos = 0; this.mestre = 820; this.giro = { select: 0, algorithm: 0, k1: 0, k2: 0, k3: 0, k4: 0, presets: 0 };
    if (!this.id) { this.id = {}; for (let k = 0, n; (n = this.txt(e.emu_nome(k))); k++) this.id[n] = e.emu_nome_id(k); }
  }
  flash() { this.e.emu_guarda(); return new Uint8Array(this.e.memory.buffer, this.e.emu_flash_ptr(), this.e.emu_flash_size()).slice(); }
  comeca() { this.e.emu_start(); }
  txt(p) { if (!p) return ''; const m = new Uint8Array(this.e.memory.buffer); let s = ''; for (; m[p]; p++) s += String.fromCharCode(m[p]); return s; }
  // uma foto da máquina inteira: volta exatamente ao mesmo ponto
  foto() { return { e: this.e, m: this.e.memory.buffer.slice(0), notas: this.notas, botoes: this.botoes, mestre: this.mestre, giro: { ...this.giro } }; }
  volta(f) { this.e = f.e; new Uint8Array(this.e.memory.buffer).set(new Uint8Array(f.m)); this.notas = f.notas; this.botoes = f.botoes; this.mestre = f.mestre; this.giro = { ...f.giro }; }
  // ---- mãos
  aperta(id, on) { if (ehTecla(id)) { const b = 1 << teclaDe(id); this.notas = on ? this.notas | b : this.notas & ~b; } else { const b = 1 << BOTAO[id]; this.botoes = on ? this.botoes | b : this.botoes & ~b; } this.e.emu_input(this.notas >>> 0, this.botoes >>> 0); }
  gira(id, n) { if (id === 'master') return this.volume(this.mestre + n * 32); if (n) { this.e.emu_enc(KNOB[id], n); this.giro[id] += n; } }
  volume(v) { this.mestre = Math.max(0, Math.min(1023, Math.round(v))); this.e.emu_adc_set(4, this.mestre); }
  solta() { this.notas = this.botoes = 0; this.e.emu_input(0, 0); }
  midi(st, a, b) { this.e.emu_midi((((st >> 4) & 15) | st << 8 | (a & 127) << 16 | (b & 127) << 24) >>> 0); }
  relogio(st) { this.e.emu_midi((0xF | st << 8) >>> 0); }
  dedos() { const r = []; for (let i = 0; i < 14; i++) if (this.botoes >> i & 1) r.push(NOME[i]); for (let i = 0; i < 27; i++) if (this.notas >> i & 1) r.push(NOME[14 + i]); return r; }   // o que está apertado agora
  // ---- leitura
  le(n) { return this.e.emu_le(LE[n]); }
  val(n, t) { const i = this.id[n]; return n[0] === 'G' ? this.e.emu_gp(i) : this.e.emu_tp(t === undefined ? this.le('faixa') : t, i); }
  lim(n, q, t) { return this.e.emu_lim(n[0] === 'G' ? 255 : t === undefined ? this.le('faixa') : t, this.id[n], q); }
  poe(n, v, t) { const i = this.id[n]; if (n[0] === 'G') this.e.emu_gp_set(i, v); else this.e.emu_tp_set(t === undefined ? this.le('faixa') : t, i, v); }
  passo(t, i, q = 0) { return this.e.emu_passo(t, i, q); }
  titulo() { return this.txt(this.e.emu_titulo()); }
  aviso() { return this.e.emu_aviso ? this.txt(this.e.emu_aviso()) : ''; }                             // o recado que está na tela agora
  somDe(t) { return this.txt(this.e.emu_som(t)); }
  rod(k) { return this.e.emu_rod ? [this.txt(this.e.emu_rod(k)), this.txt(this.e.emu_rod(k + 4))] : ['', '']; }   // o knob k do rodapé: nome e valor, como na tela
  // ---- 128 amostras; devolve a vista [L, R, L, R...]. Uma vez em seis roda também a tela
  bloco() { const e = this.e; e.emu_render(BLOCO); const a = new Float32Array(e.memory.buffer, e.emu_audio_ptr(), 2 * BLOCO); if (++this.blocos % QUADRO === 0) { e.emu_frame(); this.quadro = true; } else this.quadro = false; return a; }
  tela() { return new Uint16Array(this.e.memory.buffer, this.e.emu_fb_ptr(), 57600); }
  luzes() {                                                            // { id: 2 aceso, 1 fraquinho }
    const m = this.e.memory.buffer, a = new Uint8Array(m, this.e.emu_led_ptr(), 11), d = new Uint8Array(m, this.e.emu_led_dim_ptr(), 11), r = {};
    for (let l = 1; l < 5; l++) for (let c = 0; c < 11; c++) { const k = MATRIZ[l][c]; if (k < 0) continue; const v = a[c] >> l & 1 ? 2 : d[c] >> l & 1 ? 1 : 0; if (v) r[NOME[k]] = v; } return r; }
}

// ------------------------------------------------------------------ quem toca os roteiros: só botões, knobs e teclas, como uma mão
class Mao {
  constructor(m, o = {}) { this.m = m; this.o = o; this.falas = []; this.provas = {}; }
  diz(txt, lado) { this.fala = { txt, lado: lado || 0 }; this.falas.push(this.fala); if (this.aoFalar) this.aoFalar(this.fala); }   // lado: 1 antes, 2 depois
  valor(chave, v, lado = 2) { this.diz({ knob: chave, v }, lado); }
  prova(nome, v) { (this.provas[nome] = this.provas[nome] || []).push(v); }   // o que o firmware guarda, anotado na hora
  on(id) { this.m.aperta(id, 1); } off(id) { this.m.aperta(id, 0); }
  *toque(id, ms = 70) { this.on(id); yield ms; this.off(id); yield 60; }
  *gira(k, n, ms = 45) { const d = Math.sign(n); for (let i = 0; i < Math.abs(n); i++) { this.m.gira(k, d); yield ms; } }   // um clique do knob por vez
  // gira até o firmware guardar o valor pedido (é ele quem diz onde parou)
  *ate(k, nome, alvo, ms = 350, t) {
    const m = this.m, ini = m.val(nome, t), n = Math.max(1, Math.round(ms / 40)); let ant = null, x = ini;
    for (let i = 1; i <= n; i++) { const q = Math.round(ini + (alvo - ini) * i / n) - m.val(nome, t); if (q) m.gira(k, q); yield 40; }
    for (let i = 0; i < 90 && (x = m.val(nome, t)) !== alvo; i++) { if (ant !== null && (x === ant || Math.sign(alvo - x) !== Math.sign(alvo - ant))) break; ant = x; m.gira(k, alvo - x > 0 ? 1 : -1); yield 40; }
    this.prova(nome, ini); this.prova(nome, m.val(nome, t)); }
  *pagina(botao, titulo) { const m = this.m; if (botao === 'save' && m.le('inicio')) yield* this.toque('env');   // na tela das faixas, SAVE abre a música
    yield* this.toque(botao); for (let i = 0; i < 12 && m.titulo() !== titulo; i++) { yield* this.toque(botao, 60); } if (m.titulo() !== titulo) throw new Error('não achei a página ' + titulo + ' (parei em ' + m.titulo() + ')'); }
  *faixa(n) { for (let i = 0; i < 6 && this.m.le('faixa') !== n; i++) yield* this.gira('algorithm', n > this.m.le('faixa') ? 1 : -1); yield 60; }
  *nota(ids, ms = 300, pausa = 60) { ids = [].concat(ids); ids.forEach(i => this.on(i)); yield ms; ids.forEach(i => this.off(i)); yield pausa; }
  *frase(lista, ms = 260, pausa = 40) { for (const n of lista) { if (n === null) yield ms + pausa; else yield* this.nota(n, ms, pausa); } }
  *tempos(n) { yield n * 60000 / this.m.val('G_BPM'); }
  *ate1(max = 4000) { let t = 0; const m = this.m; while (m.le('toca') && t < max && !(m.le('batida') % 4 === 3 && m.le('pos') > 930)) { yield 6; t += 6; } }   // até a virada do compasso
}
// anda junto com o áudio: antes de cada bloco, faz o que já venceu
class Toca {
  constructor(m, roteiro, o) { this.m = m; this.mao = new Mao(m, o); this.g = roteiro(this.mao, o || {}); this.em = 0; this.t = 0; this.fim = false; }
  antes() { while (!this.fim && this.t >= this.em) { const r = this.g.next(); if (r.done) { this.fim = true; this.m.solta(); } else this.em += (r.value || 0) * FS / 1000; } this.t += BLOCO; }
}
G.Sloop = { Maquina, Mao, Toca, FS, BLOCO, BOTAO, KNOB, ehTecla };
})(typeof globalThis !== 'undefined' ? globalThis : self);
