// SPDX-License-Identifier: GPL-3.0-only
// the visit count (Google Analytics, no ads): no cookies until the visitor accepts them; here are that choice and the clicks on outside links
import { ga } from './texto.js';
const K = 'rainfm.cookies', $ = id => document.getElementById(id), bar = $('ck'), le = () => { try { return localStorage.getItem(K); } catch { return null; } };
const guarda = v => { try { localStorage.setItem(K, v); } catch {} try { gtag('consent', 'update', { analytics_storage: v === 'yes' ? 'granted' : 'denied' }); } catch {} bar.hidden = true; };
$('ck-sim').onclick = () => guarda('yes'); $('ck-nao').onclick = () => guarda('no'); $('ck-abre').onclick = () => { bar.hidden = false; $('ck-sim').focus(); };
if (le() === null) bar.hidden = false;
document.addEventListener('click', e => {
  const a = e.target.closest && e.target.closest('a[href]'); if (!a) return; const u = new URL(a.href, location.href), h = u.hostname.replace(/^www\./, '');
  if (a.dataset.baixa) ga('file_download_click', { device: a.dataset.baixa, file: u.pathname.split('/').pop() });
  else if (/^https?:$/.test(u.protocol) && u.host !== location.host) ga('external_link', { target: /github\.com$/.test(h) ? 'github' : 'other', link_domain: h, link_url: u.href.slice(0, 100) });
}, true);
