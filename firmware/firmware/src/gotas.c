/* SPDX-License-Identifier: GPL-3.0-only */
/* RainFM: as gotas das notas na mesa (telas_ritmo.c ri_mesa), por cima da chuva solta (ri_chuva, em cinza): cada nota é uma gota que bate na cúpula na hora em que soa.
 *   gt_faixa(i, x, y, yt, yb)   a faixa i na coluna x (60 pontos); y: a base da cúpula; yt: o alto; yb: o chão
 * As gravadas: o padrão é lido à frente (SWING e empurrão do passo contados) e a gota cai já no ponto certo. O respingo e a água vêm de
 * gota_ev (voice.c), das notas que soaram de verdade: tocada ao vivo, ou o ARP, é só um risco curto na hora. Grave à esquerda, agudo à
 * direita, na medida do que a faixa tem; na bateria, cada som no seu lugar. Nota forte, gota mais comprida; sempre
 * de 1 ponto de largura, branca e mais comprida que a solta */
#define GT_QUEDA 480                                    /* ms do alto até bater, a 1/4 de ponto por ms */
static struct { int32_t x, y, yt, lo, hi; uint32_t bat; } gt;
UI_SMALL __attribute__((noinline)) static int32_t gt_dx(uint32_t n)
{
    int32_t v = gt.bat ? (int32_t)lane_of_note(n) * 3 - 22 : ((int32_t)n * 2 - gt.lo - gt.hi) * 22 / (gt.hi - gt.lo > 12 ? gt.hi - gt.lo : 12);
    return clamp(v, -22, 22);
}
UI_SMALL __attribute__((noinline)) static void gt_risco(uint32_t n, uint32_t vel, int32_t ms, int32_t l)     /* a gota a ms de bater, com l de comprimento */
{
    int32_t dx = gt_dx(n), b = gt.y - tl_meia(24, 26, dx) - ms / 4, a = b - l - (int32_t)vel / 10, p = gt.yt;
    if (!p && tl_abs(gt.x + dx - 120) < 27)             /* (no alto do meio ficam os traços das páginas) */
        p = 14;
    a = a < p ? p : a;
    if (b > a)
        tl_r(gt.x + dx, a, 1, b - a, T_B);
}
UI_SMALL __attribute__((noinline)) static void gt_faixa(uint32_t i, int32_t x, int32_t y, int32_t yt, int32_t yb)
{
    const track_t *t = &trk[i];
    uint32_t j, l, into, len, k, div = trk_div(t), sw, bpm = (uint32_t)song.g[G_BPM] * (uint32_t)FS / 1000u, fim = 0xFFFFFFFFu;
    gt.x = x, gt.y = y, gt.yt = yt, gt.bat = (uint32_t)is_drum(t), gt.lo = 127, gt.hi = 0;
    for (k = 0; k < trk_len(t) && !gt.bat; k++)
        for (j = 0; j < t->step[k].n && t->step[k].time == ST_NOTE; j++) {
            l = t->step[k].note[j];
            gt.lo = (int32_t)l < gt.lo ? (int32_t)l : gt.lo, gt.hi = (int32_t)l > gt.hi ? (int32_t)l : gt.hi;
        }
    if (!gt.hi)
        gt.lo = 53 + 12 * song.octave, gt.hi = gt.lo + 26;                     /* (nada gravado: o teclado) */
    if (song.playing) {
        int32_t pos;
        if (live_req >= 0 || (chain_n && live_bar + 1u >= chain_bars) ||       /* a parte vai trocar: só até a virada */
            (arrangement_clock.running && arrangement_clock.bar + 1u >= arrangement.entry[arrangement_clock.index % ARR_STEPS].bars))
            fim = (4u - (clk_beat & 3u)) * BEAT_U - clk_pos;
        k = trk_grid(t, &into, &len);
        sw = swings(div) ? swing_units(t->p[P_SSWING] + song.g[G_SWING], div_units(div)) : 0u;
        for (pos = -(int32_t)into; pos < (int32_t)(GT_QUEDA * bpm) && (pos < 0 || (uint32_t)pos + 256u < fim); pos += (int32_t)len, k++) {
            uint32_t idx = k % trk_len(t) % NSTEP;
            int32_t ms;
            len = k & 1u ? div_units(div) - sw : div_units(div) + sw;
            ms = (pos + micro_units(t, k, len)) / (int32_t)bpm;
            if ((t->seq_abs != SEQ_NONE && (int32_t)(k - t->seq_abs) <= 0) || ms < 0 || (step_fill(t, idx) && (fill_arm || fill_bar_on || fill_held)) || !step_plays(t, idx))
                continue;                               /* (já soou; ou depende de uma VIRADA que pode mudar: nada de prometer) */
            if (gt.bat) {
                const dstep_t *s = &t->dstep[idx];
                uint32_t m = dstep_mask(s) & ~(uint32_t)drum_mute & (energia < -1 ? 0u : energia < 0 ? ~0x397Cu : ~0u);
                for (l = 0; m; l++, m >>= 1)
                    if (m & 1u)
                        gt_risco(LANE_NOTE[l], lvl_vel(dstep_lvl(s, l), 100), ms, 8);
            } else {
                const step_t *s = &t->step[idx];
                int32_t st = t->p[P_STRUM] ? t->p[P_STRUM] : ded_toque;
                for (j = 0; s->time == ST_NOTE && j < s->n; j++) {
                    int32_t r = 0;
                    for (l = 0; l < s->n; l++)          /* DEDILHA: a vez dela no acorde */
                        r += st > 0 ? s->note[l] < s->note[j] : s->note[l] > s->note[j];
                    if (!(s->flags & SF_CONT(j)))
                        gt_risco(s->note[j], step_vel(s, j), ms + r * tl_abs(st), 8);
                }
            }
        }
    }
    for (k = 0; k < 32u; k++) {                         /* o que soou */
        int32_t a = (int32_t)(ce.t - gota_ev[k].t), dx, h, f = gota_ev[k].q & 63;
        if (gota_ev[k].q >> 6 != i || !f || a < 0 || a > 1300)
            continue;
        dx = gt_dx(gota_ev[k].n);
        if (a < 50)
            gt_risco(gota_ev[k].n, (uint32_t)f * 2u, 0, 14);
        if (a < 260) {                                  /* o respingo: abre, sobe e cai; forte, mais alto e com mais dois pontos */
            h = a * (260 - a) / (f > 50 ? 1100 : 2000), l = (uint32_t)(gt.y - tl_meia(24, 26, dx) - 1 - h);
            tl_r(x + dx - 2 - a / 40, (int32_t)l, 1, 1, T_B);
            tl_r(x + dx + 2 + a / 40, (int32_t)l, 1, 1, T_B);
            if (f > 50)
                tl_p(x + dx - 5 - a / 22, (int32_t)l + h / 2, T_B), tl_p(x + dx + 5 + a / 22, (int32_t)l + h / 2, T_B);
        }
        ri_agua(x, y, yb, dx, a, T_B);
    }
}
