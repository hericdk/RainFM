// SPDX-License-Identifier: GPL-3.0-only
// RainFM installer: the FM-1 and the SMK-37 PRO over USB, with Web MIDI (Chrome or Edge). The update protocol is Felucca's / SLOOP's (fm1ota.js).
import { productOf, logicalImage, sha256hex } from './fm1pkg.js';
import { Updater } from './fm1ota.js';
import { pacote } from './pacotes.js';
import { T, L, aoTrocar, ga } from '../texto.js';
const $ = id => document.getElementById(id), todos = s => [...document.querySelectorAll(s)], bar = $('barra'), vao = todos('[data-ap]'), opc = todos('input[name=fw]');
let ult = null, gravando = false, mao = false, fw = 'en';
const diz = (k, a = '') => { ult = [k, a]; $('estado').textContent = T(k) + a; }, anota = t => { $('registro').textContent += t + '\n'; };
// the firmware follows the language of the page until someone picks the other one
const escolhe = l => { if (gravando) return; fw = l; opc.forEach(o => { o.checked = o.value === l; }); todos('.fw').forEach(e => { e.textContent = T('fw_' + l); }); todos('[data-baixa]').forEach(a => { a.href = pacote(a.dataset.baixa, l).url; }); };
opc.forEach(o => { o.onchange = () => { mao = true; escolhe(o.value); }; });
aoTrocar(() => { if (ult) diz(...ult); escolhe(mao ? fw : L()); });
if (!navigator.requestMIDIAccess) { vao.forEach(b => { b.disabled = true; }); diz('i_nomidi'); }
addEventListener('beforeunload', e => { if (gravando) { e.preventDefault(); e.returnValue = ''; } });
// every byte is pinned by the sha256; the identity inside the package has to be the one of the button too
async function baixa(P) {
  for (const cache of ['no-cache', 'reload']) { const r = await fetch(P.url, { cache }); if (!r.ok) throw new Error('HTTP ' + r.status); const b = new Uint8Array(await r.arrayBuffer()); if (await sha256hex(b) === P.sha256 && productOf(b) === P.product) return logicalImage(b); }
  throw Object.assign(new Error('sha256'), { code: 'badpkg' });
}
const passo = (k, a, f) => { anota(k + ' ' + (a ?? '')); if (k === 'verify') bar.value = Math.min(6, a / 12); if (k === 'write') bar.value = 6 + 94 * (f || 0); if (k === 'done') bar.value = 100; diz('i_' + k); };
const trava = v => { gravando = v; [...opc, ...vao].forEach(e => { e.disabled = v; }); };
vao.forEach(b => { b.onclick = async () => {
  if (gravando) return; const ap = b.dataset.ap, P = pacote(ap, fw); trava(true); b.classList.add('indo'); bar.hidden = false; bar.value = 0; diz('i_start'); anota(P.url); const que = { device: ap, firmware: fw }; ga('install_start', que);
  try {
    const imagem = await baixa(P); let midi; try { midi = await navigator.requestMIDIAccess({ sysex: true }); } catch (e) { throw Object.assign(e, { code: 'denied' }); }
    await new Updater(midi, anota).run(imagem, P.product, passo); ga('install_done', que);
  } catch (e) { ga('install_error', { ...que, reason: String(e && e.code || e && e.message || e).slice(0, 80) }); const c = e && e.code, k = c === 'model' ? 'i_model_' + ap : 'i_' + c; if (c && T(k) !== k) diz(k, e.detail ? ' ' + e.detail : ''); else diz('i_error', String(e && e.message || e)); anota(String(e && e.message || e)); $('detalhe').hidden = false; if (bar.value < 7) bar.hidden = true; }
  b.classList.remove('indo'); trava(false);
}; });
