// SPDX-License-Identifier: GPL-3.0-only
// RainFM installer: the FM-1 over USB, with Web MIDI (Chrome or Edge). The update protocol is Felucca's / SLOOP's (fm1ota.js).
import { productOf, logicalImage, sha256hex } from './fm1pkg.js';
import { Updater } from './fm1ota.js';
import { T, aoTrocar } from '../texto.js';
const PKG = { url: 'release/rainfm-0.5.fwsc', product: 'FM-1_900', sha256: '97439910d687c95a587367f271959d4cdecbd84f06451c284fd588ee9254c998' };
const $ = id => document.getElementById(id), go = $('instalar'), bar = $('barra'), TOTAL = 74 + 1179;
let ult = ['i_pronto', ''], gravando = false;
const diz = (k, a = '') => { ult = [k, a]; $('estado').textContent = T(k) + a; }, anota = t => { $('registro').textContent += t + '\n'; };
aoTrocar(() => diz(...ult));
if (!navigator.requestMIDIAccess) { go.disabled = true; diz('i_nomidi'); }
addEventListener('beforeunload', e => { if (gravando) { e.preventDefault(); e.returnValue = ''; } });
async function pacote() {
  for (const cache of ['no-cache', 'reload']) { const r = await fetch(PKG.url, { cache }); if (!r.ok) throw new Error('HTTP ' + r.status); const b = new Uint8Array(await r.arrayBuffer()); if (await sha256hex(b) === PKG.sha256 && productOf(b) === PKG.product) return logicalImage(b); }
  throw Object.assign(new Error('sha256'), { code: 'badpkg' });
}
const passo = (k, a) => { anota(k + ' ' + (a ?? '')); if (k === 'verify') bar.value = Math.min(100, a / TOTAL * 100); if (k === 'write') bar.value = Math.min(100, (74 + a) / TOTAL * 100); if (k === 'done') bar.value = 100; if (['start', 'verify', 'loader', 'write', 'reboot', 'done'].includes(k)) diz('i_' + k); };
go.onclick = async () => {
  if (gravando) return; gravando = true; go.disabled = true; bar.hidden = false; bar.value = 0; diz('i_start');
  try {
    const imagem = await pacote(); let midi; try { midi = await navigator.requestMIDIAccess({ sysex: true }); } catch (e) { throw Object.assign(e, { code: 'denied' }); }
    const up = new Updater(midi, anota), ota = await up.find(id => /^ota-/i.test(id.model), true);
    if (ota) { ota.link.close(); diz(await up.resume(imagem, passo) ? 'i_done' : 'i_stopped'); } else await up.install(imagem, PKG.product, passo);
  } catch (e) { const k = 'i_' + (e && e.code); if (e && e.code && T(k) !== k) diz(k, e.detail ? ' ' + e.detail : ''); else diz('i_error', String(e && e.message || e)); anota(String(e && e.message || e)); $('detalhe').hidden = false; }
  gravando = false; go.disabled = false;
};
