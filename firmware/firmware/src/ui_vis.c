/* SPDX-License-Identifier: GPL-3.0-only */
/* RainFM: os desenhos que dançam (tela cheia). HOME segurado + SELECT, ou o menu, abre; HOME ou outra página fecha; SELECT troca o
 * desenho (o nome e as bolinhas ficam 2 s). Aqui fica o que o GLOBO lê do som: 48 faixas do grave ao agudo (41 Hz a 6,5 kHz) e o
 * volume, a cada 33 ms, de scope_buf (audio.c: a mistura a 22 kHz, sem o volume do aparelho). As chuvas não leem o som: seguem as
 * notas (telas_estudio.c pn_le). Os desenhos: telas_estudio.c (a folha vem depois deste arquivo). Nada disto roda no áudio.
 * 0.5, etapa 3b: ficaram três dos nove; nos ajustes o número guardado é o de antes (panel.c VIS_COD) */
enum { VI_GLOBO, VI_CHUVA, VIS_N };
static const char *const VIS_NAME[VIS_N] = {"GLOBO 3D", "CHUVA 3D"};
/* vis_on, vis_shown_last: ui_draw.c; vis_style: panel.c (fica nos ajustes) */
#define VIS_FFT 512u
#define VIS_B 48
#define VIS_MS 33u
static int16_t vis_re[VIS_FFT] __attribute__((section(".pool"))), vis_im[VIS_FFT] __attribute__((section(".pool")));
#include "scratch.h"
_Static_assert(sizeof main_scratch.vis[0] == VIS_FFT * sizeof(int16_t), "the scratch holds the snapshot");
static uint8_t vis_e[VIS_B];     /* cada faixa agora: 0..255 */
static struct {
    uint32_t t0, troca;          /* a hora da última medida (ms), a hora em que o desenho trocou */
    int32_t ref, vref, vol;      /* a altura do mais forte e o volume mais alto (caem devagar); o volume agora, 0..256 */
    uint8_t n, forte;            /* medidas (só para a queda de ref); a faixa mais forte agora */
} vs;

static int vis_shown(void) { return vis_on && !ui.home && !ui.menu && cur_page()->scope == SC_TRK; }
static void vis_draw(void) {}                   /* (ui_draw.c ainda chama; quem desenha é es_visual) */
static void vis_open(void)
{
    vis_on = 1;
    vs.troca = fm1_ms;
    ui.force = 1;
}
static int32_t vis_cos(uint32_t a) { return SINE[(a + 256u) & 1023u]; }
static void vis_fft(void)
{
    uint32_t i, j = 0, bit, len;
    for (i = 0; i < VIS_FFT; i++) {                 /* Hann window */
        int32_t w = (32768 - vis_cos(i * 2u)) >> 1;
        vis_re[i] = (int16_t)((main_scratch.vis[0][i] * w) >> 15);
        vis_im[i] = 0;
    }
    for (i = 1; i < VIS_FFT; i++) {                 /* bit reversal */
        for (bit = VIS_FFT >> 1; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j) {
            int16_t t = vis_re[i]; vis_re[i] = vis_re[j]; vis_re[j] = t;
        }
    }
    for (len = 2; len <= VIS_FFT; len <<= 1) {      /* radix 2, halved each stage (no overflow) */
        uint32_t half = len >> 1, k;
        for (i = 0; i < VIS_FFT; i += len)
            for (k = 0; k < half; k++) {
                uint32_t a = i + k, b = a + half, ix = k * (1024u / len);
                int32_t wr = vis_cos(ix), wi = -SINE[ix & 1023u];
                int32_t tr = (vis_re[b] * wr - vis_im[b] * wi) >> 15, ti = (vis_re[b] * wi + vis_im[b] * wr) >> 15;
                int32_t ar = vis_re[a], ai = vis_im[a];
                vis_re[b] = (int16_t)((ar - tr) >> 1);
                vis_im[b] = (int16_t)((ai - ti) >> 1);
                vis_re[a] = (int16_t)((ar + tr) >> 1);
                vis_im[a] = (int16_t)((ai + ti) >> 1);
            }
    }
}
UI_SMALL static void vis_mede(void)
{
    uint32_t i, k, passos = (fm1_ms - vs.t0) / VIS_MS, w = scope_w, f = 245u;     /* f: a faixa em raias da FFT, Q8 */
    int32_t soma = 0, topo = 0, v;
    if (passos) {
        if (passos > 8u)                        /* (acabou de abrir) */
            vs.t0 = fm1_ms;
        else
            vs.t0 += passos * VIS_MS;
        for (i = 0; i < VIS_FFT; i++) {
            v = scope_buf[(w + i) & (SCOPE_N - 1u)];
            main_scratch.vis[0][i] = (int16_t)v;
            soma += v < 0 ? -v : v;
        }
        vis_fft();
        for (i = 0; i < VIS_B; i++) {           /* cada faixa: a raia mais forte dela (grave: entre duas raias) */
            uint32_t g = f * 1140u >> 10, a = f >> 8, z = g >> 8, lg = 0;
            int32_t m = 0;
            for (k = a; k <= z + (z == a) && k < VIS_FFT / 2u; k++) {
                int32_t x = vis_re[k] < 0 ? -vis_re[k] : vis_re[k], y = vis_im[k] < 0 ? -vis_im[k] : vis_im[k];
                x = x > y ? x + y / 2 : y + x / 2;
                if (z == a)
                    x = x * (int32_t)(k == a ? 256u - (f & 255u) : f & 255u) >> 8;
                m = x > m ? x : m;
            }
            f = g;
            m = m * (24 + (int32_t)i) / 6;              /* o agudo é mais fraco: sobe um pouco */
            while (((uint32_t)m >> lg) > 1u)
                lg++;
            m = m < 16 ? 0 : (int32_t)(lg * 8u + ((((uint32_t)m << 3) >> lg) & 7u));      /* 8 por 6 dB */
            topo = m > topo ? m : topo;
            m = clamp((m - vs.ref + 56) * 256 / 56, 0, 255);
            m = (m * m >> 8) * (m + 256) >> 9;
            v = vis_e[i] * 212 >> 8;        /* sobe na hora, cai devagar */
            vis_e[i] = (uint8_t)(m > v ? m : v);
        }
        topo = topo < 64 ? 64 : topo;
        vs.ref = topo > vs.ref ? topo : vs.ref - ((vs.n++ & 7u) == 0u && vs.ref > topo);
        soma /= (int32_t)VIS_FFT;
        vs.vref = soma > vs.vref ? soma : vs.vref - vs.vref / 256;
        vs.vref = vs.vref < 600 ? 600 : vs.vref;
        v = soma * 256 / vs.vref;
        vs.vol = (vs.vol + v) / 2;
        for (i = 0, k = 0; i < VIS_B; i++)
            if (vis_e[i] > vis_e[k])
                k = i;
        vs.forte = (uint8_t)k;
    }
}
/* SELECT: o próximo ou o anterior, parando nas pontas */
POR_NOTA static void vis_select(int32_t s)
{
    vis_style = (uint8_t)clamp((int32_t)vis_style + (s > 0 ? 1 : -1), 0, (int32_t)VIS_N - 1);
    vs.troca = fm1_ms;
    ui.force = 1;
    settings_later = 1;                         /* (guardado com os ajustes, quando parar) */
}
