/* SPDX-License-Identifier: GPL-3.0-only
 * chuvaFM 0.2: nos kits novos, com as vozes todas ocupadas, quem sai é sempre a mais fraca (o surdo de samba não é mais cortado no meio). */
#define main hostsim_main
#include "hostsim.c"
#undef main
static void block(void) { int32_t out[CTL * 2]; mix_block(out, CTL); }
int main(void)
{
    static const char *const P[16] = {"x.......x......o", ".o..o...o.o.o...", "XggxgxgxXggxgxgx", "", "", "g.x.g.x.g.x.g.x.", "x..x..o.x..x..o.", "X.x.xX.x.X.x.xX.", "x...x.....x...x.",
                                      "....X.......X...", "..........o.xxXx", "", "", "xgoxxgoxxgoxxgox", "..x...x...x...x.", "..x...xx..x.x..."};
    uint32_t kit, s, l, b, v, roubos, fortes, ruim = 0;
    host_tracks_init();
    for (kit = DRUM_NOVO; kit < DRUM_KITS; kit++) {
        memset(&drums, 0, sizeof drums);
        drums_set = -2;
        TDRUM->p[P_E0] = (int16_t)kit, TDRUM->p[P_MUTE] = 0;
        for (s = roubos = fortes = 0; s < 256u; s++) {
            for (l = 0; l < 16u; l++)
                if (P[l][0] && P[l][s & 15u] != '.') {
                    int32_t antes[NDRUM], menos = 0x7FFFFFFF;
                    uint32_t cheia = 1, propria = 0, idade[NDRUM];
                    for (v = 0; v < NDRUM; v++) {
                        cheia &= drums.v[v].active, idade[v] = drums.v[v].age, propria |= drums.v[v].active && drums.v[v].note == LANE_NOTE[l];
                        antes[v] = drums.v[v].active ? drum_soa(v) : 0;
                        menos = antes[v] < menos ? antes[v] : menos;
                    }
                    drum_on(LANE_NOTE[l], 100);
                    for (v = 0; v < NDRUM && cheia && !propria && LANE_NOTE[l] != 44u && LANE_NOTE[l] != 42u; v++)      /* (4 e 6 calam a 5 de propósito) */
                        if (drums.v[v].age != idade[v])
                            roubos++, fortes += antes[v] > menos;
                }
            for (b = 0; b < FS * 15u / 100u / CTL; b++)
                block();
        }
        printf("%-8s vozes cedidas %3u, com outra mais fraca soando %u\n", DRUM_KIT_NAMES[kit], roubos, fortes);
        ruim += fortes;
    }
    return ruim != 0u;
}
