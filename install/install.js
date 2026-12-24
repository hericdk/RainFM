// SPDX-License-Identifier: GPL-3.0-only
// RainFM installer: the FM-1 over USB, with Web MIDI (Chrome or Edge). The update protocol is Felucca's / SLOOP's (fm1ota.js).
import { productOf, logicalImage, sha256hex } from './fm1pkg.js';
import { Updater } from './fm1ota.js';
import { T, L, aoTrocar } from '../texto.js';
// both packages are for the FM-1; the only difference is the language of the screens
const pac = (l, sha256) => ({ url: `release/rainfm-1.0-fm1-${l}.fwsc`, product: 'FM-1_900', sha256 }), PKGS = { pt: pac('pt', 'c8c48930ab4f5661076c6356e35dbe08450067009ae58f29bbc8f43b36783816'), en: pac('en', 'c034d50f8de65b996ec2a1b7e6d697b4d1e03a3f7ac9a3cb532aef78986af409') };
const $ = id => document.getElementById(id), go = $('instalar'), bar = $('barra'), TOTAL = 74 + 1179;
let ult = ['i_pronto', ''], gravando = false;
const diz = (k, a = '') => { ult = [k, a]; $('estado').textContent = T(k) + a; }, anota = t => { $('registro').textContent += t + '\n'; };
// the firmware follows the language of the page until someone picks the other one
const opc = [...document.querySelectorAll('input[name=fw]')]; let mao = false, PKG = PKGS.en;
const escolhe = l => { if (gravando) return; PKG = PKGS[l]; opc.forEach(o => { o.checked = o.value === l; }); $('baixar').href = PKG.url; };
opc.forEach(o => { o.onchange = () => { mao = true; escolhe(o.value); }; });
aoTrocar(() => { diz(...ult); if (!mao) escolhe(L()); });
if (!navigator.requestMIDIAccess) { go.disabled = true; diz('i_nomidi'); }
addEventListener('beforeunload', e => { if (gravando) { e.preventDefault(); e.returnValue = ''; } });
async function pacote(PKG) {
  for (const cache of ['no-cache', 'reload']) { const r = await fetch(PKG.url, { cache }); if (!r.ok) throw new Error('HTTP ' + r.status); const b = new Uint8Array(await r.arrayBuffer()); if (await sha256hex(b) === PKG.sha256 && productOf(b) === PKG.product) return logicalImage(b); }
  throw Object.assign(new Error('sha256'), { code: 'badpkg' });
}
const passo = (k, a) => { anota(k + ' ' + (a ?? '')); if (k === 'verify') bar.value = Math.min(100, a / TOTAL * 100); if (k === 'write') bar.value = Math.min(100, (74 + a) / TOTAL * 100); if (k === 'done') bar.value = 100; if (['start', 'verify', 'loader', 'write', 'reboot', 'done'].includes(k)) diz('i_' + k); };
go.onclick = async () => {
  if (gravando) return; gravando = true; const P = PKG; opc.forEach(o => { o.disabled = true; }); go.disabled = true; bar.hidden = false; bar.value = 0; diz('i_start');
  try {
    const imagem = await pacote(P); let midi; try { midi = await navigator.requestMIDIAccess({ sysex: true }); } catch (e) { throw Object.assign(e, { code: 'denied' }); }
    const up = new Updater(midi, anota), ota = await up.find(id => /^ota-/i.test(id.model), true);
    if (ota) { ota.link.close(); diz(await up.resume(imagem, passo) ? 'i_done' : 'i_stopped'); } else await up.install(imagem, P.product, passo);
  } catch (e) { const k = 'i_' + (e && e.code); if (e && e.code && T(k) !== k) diz(k, e.detail ? ' ' + e.detail : ''); else diz('i_error', String(e && e.message || e)); anota(String(e && e.message || e)); $('detalhe').hidden = false; }
  gravando = false; go.disabled = false; opc.forEach(o => { o.disabled = false; });
};
