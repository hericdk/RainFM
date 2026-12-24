/* SPDX-License-Identifier: GPL-3.0-only
 * RainFM: the whole firmware inside an AudioWorklet. Needs motor.js loaded first. */
class RainFM extends AudioWorkletProcessor {
  constructor(o) {
    super(); const m = this.m = new globalThis.Sloop.Maquina(o.processorOptions.bytes);
    m.e.emu_semente(o.processorOptions.seed >>> 0); m.e.emu_liga();
    this.fila = []; this.desde = {}; this.gen = -1; this.n = 0;
    this.port.onmessage = e => { const d = e.data; if (d.t === 'aperta') this.fila.push([d.id, d.on]); else if (d.t === 'gira') m.gira(d.id, d.n); else if (d.t === 'solta') { this.fila = []; m.solta(); } };
  }
  // a quick click is shorter than one turn of the firmware's loop: every press and release lasts at least 40 ms
  atende() { while (this.fila.length) { const [id, on] = this.fila[0]; if (this.m.blocos - (this.desde[id] ?? -99) < 14) return; this.fila.shift(); this.desde[id] = this.m.blocos; this.m.aperta(id, on); } }
  mostra() {
    const m = this.m, g = m.e.emu_fb_gen(), d = { luz: m.luzes(), dedos: m.dedos(), giro: { ...m.giro }, mestre: m.mestre };
    if (g !== this.gen) { this.gen = g; d.tela = m.tela().slice(); } this.port.postMessage(d, d.tela ? [d.tela.buffer] : []);
  }
  process(_, s) {
    const [L, R] = s[0]; if (L.length !== 128) return true; this.atende(); const a = this.m.bloco();
    for (let i = 0; i < 128; i++) { L[i] = a[2 * i]; if (R) R[i] = a[2 * i + 1]; }
    if (this.m.quadro && ++this.n % 2 === 0) this.mostra(); return true;
  }
}
registerProcessor('rainfm', RainFM);
