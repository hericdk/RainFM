// SPDX-License-Identifier: GPL-3.0-only
// chuvaFM: toques curtos com o laço como no aparelho (ui_input várias vezes no mesmo ms). Achado da revisão de 17/12.
//   node tests/laco_real_teste.mjs
import path from 'path'; import { fileURLToPath } from 'url'; import { Roda } from '../emulador/foto.mjs';
const W = path.dirname(fileURLToPath(import.meta.url)) + '/../build/chuvafm.wasm', R = new Roda(W), m = R.m; let ruim = 0, perg = 0;
for (let i = 0; i < 200; i++) { R.ms(37 + i % 23); m.aperta('play', true); R.ms(90); m.aperta('play', false); R.ms(120); if (!m.le('toca')) ruim++; m.aperta('play', true); R.ms(80); m.aperta('play', false); R.ms(80); }
m.e.emu_nota_set(0, 0, 48, 1); m.e.emu_nota_set(0, 4, 50, 1); R.faz('home'); R.faz('home');
for (let i = 0; i < 200; i++) { R.ms(31 + i % 19); m.aperta('play', true); R.ms(70); m.aperta('play', false); R.ms(300); const a = m.tela().slice(); R.ms(900); const t = m.tela(); let azul = 0; for (let y = 120; y < 172; y++) for (let x = 0; x < 240; x++) if (t[y * 240 + x] === 0x21f) azul++; if (m.le('toca')) perg++; R.faz('home'); R.ms(100); R.faz('home'); R.ms(100); R.faz('home'); }
const r2 = new Roda(W); for (const a of ['fx', 'fx', 'fx', 'fx', 'fx', 'fx', 'k4+20', '1500ms', 'edit_', 'fx', '-edit', '200ms']) r2.faz(a); const z = r2.m.val('P_DIST'); for (const a of ['edit_', 'fx', '-edit', '200ms', 'edit_', 'oct-', '-edit', '200ms']) r2.faz(a); const v = r2.m.val('P_DIST'), volta = z === 0 && v > 0 ? 0 : 1;
console.log('limpar duas vezes e desfazer:', volta ? 'PERDEU' : 'ok', z, v);
console.log('PLAY curto que não tocou:', ruim, 'de 200; criador que começou sem confirmar:', perg, 'de 200'); process.exit(ruim || perg || volta ? 1 : 0);
