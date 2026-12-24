/* SPDX-License-Identifier: GPL-3.0-only
 * chuvaFM: o criador de músicas. Escolhe um estilo e toca uma música que não se repete, escrevendo PASSOS COMUNS nas quatro faixas
 * (baixo, acorde, solo, bateria). É o gerador da página (web/gerador/gerador.js) em C: a mesma semente dá as mesmas notas nos dois.
 * Os estilos estão em criador_dados.h, gerado por tools/gen_estilos.mjs. Incluído em felucca.c logo depois de ui.c, com FELUCCA_CRIADOR.
 *
 * Como usar (tudo no laço principal, menos cri_tecla):
 *   cri_abre()                 ao entrar na tela: põe em cri_estado.havia se há música nas faixas (para pedir confirmação)
 *   cri_comeca(estilo, sem)    guarda a música que estava lá, escreve a nova e dá PLAY. sem 0: sorteia. Com o criador já ligado, as faixas
 *                              travadas ficam. Devolve 0 se uma canção (SONG) está tocando: parar antes. Com cri_quieto, só prepara: PLAY toca depois
 *   cri_quadro()               uma vez por volta do laço. Desligado: volta na primeira linha
 *   cri_tecla(t, nota, on)     chamado por seq.c input_on, input_off e drum_input (na interrupção do som). A tecla soa sempre na hora; com a
 *                              música tocando, a nota fica na faixa escolhida, no passo mais perto, a cada volta (cri_m, até 32). Com
 *                              VARIA em JUNTO, baixo, acorde e solo também vão atrás dela, um compasso por nota (cri_recebe). Travada
 *                              com SEL, gravando ou com ARP: só soa. Na faixa que a pessoa editou, gravou ou limpou, soma aos passos dela
 *   cri_tira(faixa)            tira as notas da pessoa dessa faixa
 *   cri_trava(faixa)           trava / destrava. Travada, a faixa não muda mais
 *   cri_troca(faixa, +1 / -1)  outro som (ou kit) da lista do estilo. A música e os efeitos ficam. Trocar pelo botão PRESETS também vale
 *   cri_outra(faixa)           outra ideia para a faixa, as outras não mudam
 *   cri_tom(tom)               outro tom (0 = dó), até a próxima música: as três melodias mudam a partir do próximo passo
 *   cri_para()                 desliga. A música fica nas faixas e segue em laço: salvar, editar, gravar por cima e pôr efeito são os do Sloop
 *   cri_retoma()               liga de novo a mesma música, de onde estava; as faixas mexidas enquanto isso são da pessoa. 0: já é outra música
 *   cri_desfaz()               traz de volta o que havia nas faixas antes do cri_comeca que guardou (passos, sons, efeitos, andamento) e para.
 *                              Era uma música do criador, com coisas da pessoa: cri_retoma() segue dela, com as notas em azul e as travas
 *   cri_nome(estilo), CRI_N    os estilos
 *   cri_estado                 o que a tela lê: ver abaixo
 *
 * Uma VOLTA = 4 compassos = 64 passos, ou 56 num estilo em 7/8 (14 passos por compasso): o LEN das quatro faixas é o da volta, e
 * uma faixa travada é reescrita no compasso novo sem perder nada (cri_compasso). A volta seguinte é escrita quando faltam 2 passos para a virada: tudo menos os 2 que ainda vão tocar,
 * que entram logo depois dela. As contas são feitas numa cópia; as interrupções só fecham na hora de copiar (640 bytes, uns 20 us).
 * Quem mexe numa faixa (edita um passo, grava por cima, carrega outra coisa) ganha: o criador percebe pela soma dos passos e trava a faixa. */

typedef struct {                           /* um estilo: a parte de tamanho fixo. As listas estão em CRI_D, a partir de `onde` */
    uint16_t onde;
    uint8_t bpm[2], swing[2], tom, livre, marcas, ordem, reg[3], gate[3], fx[4], micro[2], cela[8];
} cri_ficha_t;
enum { CM_PENT = 1, CM_ABERTO = 2, CM_SOLTA = 4, CM_DOM = 8, CM_CASA8 = 16, CM_GIRA = 32, CM_CELA = 64, CM_SETE = 128 };       /* marcas */
enum { LI_ESC, LI_AC, LI_TEMP, LI_G, LI_PROG, LI_OSSO, LI_SEC, LI_CARNE, LI_VIRA, LI_BAIXO, LI_ACORDE, LI_SOLO, LI_SOM, LI_KITS = LI_SOM + 3 };
#include "criador_dados.h"

#define CRI UI_SMALL static
#define CRI_P 64                           /* passos de uma faixa: a maior volta */
enum { SO_VAZIO = 0, SO_SEGURA = 1, SO_DADO = 5, SO_ZERO = 32 };   /* solo: 0 pausa, 1 segura; a âncora é 5 nos dados e 32 aqui */
enum { BX_LIGA = 1, BX_R, BX_H, BX_r, BX_5, BX_q, BX_3, BX_6, BX_7, BX_8, BX_n, BX_a, BX_c, BX_s, BX_S };
enum { AC_LIGA = 1, AC_X, AC_x, AC_o, AC_t, AC_b, AC_d, AC_e, AC_f, AC_1 };

/* o que a tela lê */
static struct {
    uint8_t ligado;                        /* o criador está escrevendo */
    uint8_t estilo;
    uint8_t trava;                         /* um bit por faixa: o criador não escreve nela */
    uint8_t sua;                           /* .. porque a pessoa editou, gravou ou limpou (e não por SEL): as teclas ainda somam notas nela */
    uint8_t pronta;                        /* cri_para guardou onde a música estava: cri_retoma */
    uint8_t tom, escala;                   /* 0 = dó; a escala é a de P_SCALE */
    uint8_t passo;                         /* onde a música está, 0 a 63 */
    uint8_t n;                             /* passos da volta: 64, ou 56 no 7/8 */
    uint8_t raiz, menor;                   /* o acorde tocando agora */
    uint8_t havia;                         /* cri_abre: há música nas faixas */
    uint8_t desfaz;                        /* cri_desfaz tem o que devolver */
    uint8_t nova;                          /* há o que perder na próxima troca: voltou agora, ou a pessoa mexeu. cri_comeca guarda antes */
    uint8_t mudou;                         /* sobe a cada volta nova, nota aceita, trava ou troca de som: a tela redesenha as notas */
    uint16_t volta;                        /* voltas tocadas */
    uint32_t semente;
    int8_t oit[NPART];                     /* a oitava de cada faixa, -2 a 2: OCT- e OCT+ */
} cri_estado;
enum { VA_NADA, VA_POUCO, VA_MEDIO, VA_MUITO, VA_TUDO, VA_JUNTO, VA_N };
static uint8_t cri_varia = VA_MEDIO;       /* quanto a música muda sozinha a cada volta (cri_evolui); MÉDIO é o da página. JUNTO: MÉDIO, e atrás das teclas */

typedef struct {
    uint16_t masc, pcs, solo;              /* notas da escala, do acorde, e as que o solo pode usar (um bit por semitom) */
    uint8_t raiz, grau, esc, baixo, ancora, nv, voz[4];
} cri_casa_t;                              /* uma casa = um acorde: um compasso, ou meio */
typedef struct { const uint8_t *d; uint8_t peca, cam; } cri_linha_t;             /* d 0: o tempero; cam: bit 0 osso, bit 1..4 com que energia entra */
static struct cri_s {
    const cri_ficha_t *f;                  /* o estilo */
    uint32_t sem, semH, semF[4], h[4];     /* h: a soma dos passos como o criador os deixou */
    int32_t fim;                           /* a última nota do baixo */
    uint32_t base, ult;                    /* a volta em que PLAY começou; o último passo visto */
    uint16_t escrita, volta, ideia[4], arc; /* arc: a volta para a energia, a quebra, a virada e a harmonia; com NADA e POUCO ela fica para trás */
    uint8_t n, comp;                       /* passos da volta e do compasso: 64 e 16, ou 56 e 14 */
    uint8_t pos, resto, tocava, des_ok;
    uint8_t tom, esc, preso, ac, gira, arco, comeco, cedo, dens, ordem, parte, secao, jeito;                 /* (jeito: os dois modos de cantar do estilo sorteado) */
    int8_t alto;
    uint8_t progs[2][8];                   /* duas harmonias, um grau por meio compasso; + 8: com a sétima maior */
    uint8_t som[3], ref[4];                /* CRI_SOM[] (255: fora da tabela) e o lugar na lista do estilo */
    uint8_t mot[3], pre[3], kit;           /* o som que está na faixa: mudou por fora, o criador acompanha */
    uint32_t hf[4];                        /* a soma dos passos em cri_para */
    uint8_t fx[3][9], fx0[3][9];           /* os efeitos da faixa agora, e como o som os trouxe: diferente (ou 255), a pessoa mexeu, e fica */
    cri_casa_t casas[8];
    uint8_t usr[8][4], nusr[8], casa;      /* VARIA em JUNTO: as notas da pessoa, por casa; a última casa que recebeu */
    uint32_t az[NPART + 1u][2];                /* .. e, um bit por passo, onde elas mudaram a faixa (tela_criador.c) */
    uint8_t des[3][CRI_P];                 /* os desenhos de baixo, acorde e solo desta volta */
    cri_linha_t lin[16];
    uint8_t nlin, temp[16];
} cri;
#define CRI_NUSR(c) cri.nusr[c]
static volatile uint16_t cri_anel[16];                                          /* nota (tambor: a posição), bit 7 apertou, passo << 8, faixa << 14 */
static volatile uint8_t cri_aw, cri_ar;
#define CRI_NM 32u
#define CRI_NP 8u
typedef struct { uint8_t lugar, nota, dura, vel; } cri_minha_t;                 /* uma nota da pessoa: passo | faixa << 6, sem a oitava da faixa; vel: no tambor, LV_* */
static cri_minha_t cri_m[CRI_NM], cri_p[CRI_NP];                                /* as que ficaram na música; as que ainda não: apertadas (dura 0) ou o passo delas não passou */
static uint32_t cri_pa[CRI_NP + 1u];                                            /* .. em que passo, contado do PLAY */
static uint8_t cri_mn, cri_pn;
#define CRI_SOM_N __builtin_offsetof(track_t, v)                                           /* (os dois pedaços de track_t que fazem a música: core.h) */
#define CRI_NOTAS_N (__builtin_offsetof(track_t, lk_n) - __builtin_offsetof(track_t, step))
static struct {                            /* a música de antes */
    int16_t g[G_COUNT];
    int8_t tune[DRUM_LANES], dec[DRUM_LANES];
    struct { uint8_t som[CRI_SOM_N], notas[CRI_NOTAS_N]; } t[NTRK];           /* p[], motor, preset; passos, empurrões, travas, condições */
    uint8_t cri[sizeof cri], estado[sizeof cri_estado], m[sizeof cri_m], mn;  /* e o criador, para seguir dela */
} cri_antes;

/* ---- sorteio: cada decisão tem o seu lugar, então pedir de novo dá o mesmo */
CRI uint32_t cri_sorte(uint32_t s, uint32_t x)
{
    uint32_t h = (s + 0x6D2B79F5u) * 0x9E3779B1u ^ x * 0x27D4EB2Fu;
    h ^= h >> 15;
    h *= 0x85EBCA6Bu;
    h ^= h >> 13;
    h *= 0xC2B2AE35u;
    return h ^ h >> 16;
}
CRI uint32_t cri_lugar(uint32_t t, uint32_t q, uint32_t v, uint32_t i) { return cri_sorte(cri.semF[t], q | (v & 255u) << 8 | i << 16); }
CRI uint32_t cri_pct(uint32_t t, uint32_t q, uint32_t v, uint32_t i) { return cri_lugar(t, q, v, i) % 100u; }
CRI uint32_t cri_pesa(uint32_t n, uint32_t x, uint32_t p) { return n < 2u || x % 100u < p ? 0u : 1u + (x >> 8) % (n - 1u); }   /* o primeiro sai p% das vezes */

/* ---- os dados */
#define CF (cri.f)
#define CV ((uint32_t)cri.n)               /* passos da volta: 64, ou 56 no 7/8 */
#define CB ((uint32_t)cri.comp)            /* passos do compasso: 16 ou 14 */
CRI const uint8_t *cri_lista(uint32_t k, uint32_t *n)
{
    const uint8_t *p = CRI_D + CF->onde;
    while (k--)
        p += *p + 1u;
    *n = *p;
    return p + 1;
}
CRI uint32_t cri_cel(uint32_t base, const uint8_t *d, uint32_t i) { return CRI_CEL[base + d[i >> 2]] >> 4u * (i & 3u) & 15u; }
CRI uint32_t cri_bat(const uint8_t *d, uint32_t i)                             /* um passo de um desenho de bateria, de um ou dois compassos */
{
    uint32_t k = i % CB, j = k >> 2;
    if (*d == 0xFEu)
        j = d[1u + j + (i / CB & 1u) * 4u];
    else if (*d & 128u)
        j = *d & 127u;                                                          /* a mesma célula quatro vezes */
    else if (d[1] & 128u)
        j = d[j & 1u] & 127u;                                                   /* o mesmo par duas vezes */
    else
        j = d[j];
    return CRI_CEL[CRI_CB + j] >> 4u * (k & 3u) & 15u;
}
CRI const uint8_t *cri_pula(const uint8_t *d) { return d + (*d == 0xFEu ? 9 : *d & 128u ? 1 : d[1] & 128u ? 2 : 4); }
CRI const uint8_t *cri_bloco(uint32_t lista, uint32_t k, uint32_t *n)           /* o k-ésimo grupo de linhas (seção, virada): n linhas */
{
    const uint8_t *p = cri_lista(lista, n);
    for (;;) {
        uint32_t j = *n = *p++;
        if (!k--)
            return p;
        while (j--)
            p = cri_pula(p + 1);
    }
}
CRI uint32_t cri_casa(void) { return CF->marcas & CM_CASA8 ? 8u : CB; }        /* passos de um acorde */
CRI const uint8_t *cri_som_ref(uint32_t t, uint32_t k, uint32_t *n)             /* o som k da faixa na lista do estilo; *n: quantos há */
{
    const uint8_t *p = cri_lista(LI_SOM + t, n), *fim = p + *n, *r = p;
    uint32_t i;
    for (i = 0; p < fim; i++) {
        if (i == k)
            r = p;
        p += p[1] & 128u ? 3u + 2u * p[2] : 2u;
    }
    *n = i;
    return r;
}
CRI uint32_t cri_cor(uint32_t s) { return s < CRI_NSOM ? CRI_SOM[s] >> 10 & 15u : 0u; }      /* a ordem está em gen_estilos.mjs CORES: apscovfnmb */
CRI int cri_lento(uint32_t t) { uint32_t c = cri_cor(cri.som[t]); return t && (c == 5u || c == 7u); }   /* voz e cama demoram a nascer: nota picada some */

#if CANTO
CRI __attribute__((noinline)) int cri_canta(uint32_t t) { return t < NPART && trk[t].eng_req == 5u && trk[t].p[P_E0] < 0 && trk[t].p[P_E1] >= FALA_CANTO; }
#else
#define cri_canta(t) 0
#endif
/* ---- notas e escalas */
#define CP(n) ((uint32_t)(n) % 12u)
#define TEM(m, n) ((m) >> CP(n) & 1u)
CRI int32_t cri_g(uint32_t g, uint32_t esc)                                     /* o grau g da escala, em semitons */
{
    uint32_t m = SCALE_MASK[esc], s = 0, q = g % 7u;
    for (;; s++)
        if (m >> s & 1u && !q--)
            return (int32_t)(s + g / 7u * 12u);
}
CRI int cri_menor(uint32_t e) { return 0x18C >> e & 1; }                        /* menor, dórico, menor harmônica, frígio */
CRI uint32_t cri_mascara(uint32_t tom, uint32_t esc) { uint32_t m = (uint32_t)SCALE_MASK[esc] << tom; return (m | m >> 12) & 0xFFFu; }
CRI int32_t cri_perto(uint32_t m, int32_t n)                                    /* a nota da máscara mais perto de n */
{
    int32_t d;
    for (d = 0; d < 12; d++) {
        if (TEM(m, n - d))
            return n - d;
        if (TEM(m, n + d))
            return n + d;
    }
    return n;
}
CRI int32_t cri_oitava(uint32_t pc, int32_t alvo) { int32_t d = (int32_t)((uint32_t)(alvo - (int32_t)pc + 120) % 12u); return alvo - d + (d > 6 ? 12 : 0); }
CRI int32_t cri_acima(uint32_t pc, int32_t lo) { return lo + (int32_t)((uint32_t)((int32_t)pc - lo + 120) % 12u); }   /* pc na oitava que começa em lo */
CRI int32_t cri_anda(uint32_t m, int32_t n, int32_t q)                          /* q notas da máscara para cima ou para baixo */
{
    int32_t s = q < 0 ? -1 : 1;
    for (q *= s; q; q--)
        do
            n += s;
        while (!TEM(m, n));
    return n;
}
CRI uint32_t cri_grau(uint32_t pc, uint32_t tom, uint32_t esc)                  /* o grau mais perto de pc */
{
    int32_t m = 12, d;
    uint32_t i, r = 0;
    for (i = 0; i < 7u; i++) {
        d = (int32_t)CP((int32_t)(pc + 30u) - (int32_t)tom - cri_g(i, esc)) - 6;
        if (d < 0)
            d = -d;
        if (d < m) {
            m = d;
            r = i;
        }
    }
    return r;
}
CRI int cri_diminuto(uint32_t g, uint32_t esc)
{
    int32_t a = cri_g(g, esc);
    return cri_g(g + 4u, esc) - a == 6 && cri_g(g + 2u, esc) - a == 3;
}

/* ---- harmonia */
CRI void cri_progressao(uint32_t q)                                             /* da lista do estilo ou, às vezes, inventada por função */
{
    static const uint16_t PLANO[4] = {0x2100, 0x2010, 0x0210, 0x0201};          /* 0 tônica, 1 subdominante, 2 dominante, do primeiro ao quarto */
    static const uint32_t PESO[3] = {0x2550000u, 70451u, 0x6444u};
    static const uint8_t NP[3] = {7, 5, 4};
    uint32_t x = cri_sorte(cri.semH, 10u + q), i, n, ant = 99u;
    uint8_t *r = cri.progs[q];
    const uint8_t *p = cri_lista(LI_PROG, &n);
    int c8 = CF->marcas & CM_CASA8;
    if (q && (x >> 20) % 100u < 25u) {
        memcpy(r, cri.progs[0], 8);
        return;
    }
    if ((x >> 12) % 100u >= CF->livre) {
        p += c8 ? x % (n / 4u) * 4u : x % (n / 2u) * 2u;
        for (i = 0; i < 8u; i++)
            r[i] = c8 ? p[i / 2u] >> 4u * (i & 1u) & 15u : p[i / 4u] >> 4u * (i / 2u & 1u) & 15u;
        return;
    }
    for (i = 0; i < 4u; i++) {
        uint32_t y = cri_sorte(cri.semH, 20u + 8u * q + i), f = PLANO[(x >> 3) & 3u] >> 4u * i & 3u, k = NP[f], v = PESO[f] >> 4u * (y % k) & 15u;
        if (v == ant)
            v = PESO[f] >> 4u * ((y + 1u + (y >> 8) % (k - 1u)) % k) & 15u;
        if (cri_diminuto(v, cri.esc))
            v = f == 2u ? 4u : 3u;
        ant = v;
        r[2u * i] = r[2u * i + 1u] = (uint8_t)(v == 4u && CF->marcas & CM_DOM && cri_menor(cri.esc) ? 12u : v);
    }
}
/* duas voltas numa harmonia, duas na outra; com uma melodia travada, não troca */
CRI uint32_t cri_parte(uint32_t v) { return cri_estado.trava & 7u ? cri.parte : v >> 1 & 1u; }
/* o acorde de uma casa: as notas da pessoa mandam; sem nenhuma, a progressão. Devolve a raiz; pcs: as notas do acorde, se vierem da pessoa */
CRI uint32_t cri_acorde_de(uint32_t c, const uint8_t *nt, uint32_t n, uint32_t parte, cri_casa_t *k, uint8_t *pcs, uint32_t *np)
{
    uint32_t i, j, g = 0, esc = cri.esc, tom = cri.tom;
    *np = 0;
    if (n == 1u) {
        g = cri_grau(nt[0], tom, esc);                                          /* uma nota: a raiz; num acorde diminuto, a terça */
        if (cri_diminuto(g, esc))
            g = (g + 5u) % 7u;
    } else if (n) {                                                             /* várias: a mais grave é a raiz; de três em diante, o acorde é o dela */
        uint32_t baixa = 127u;
        for (i = 0; i < n; i++)
            if (nt[i] < baixa)
                baixa = nt[i];
        g = cri_grau(baixa, tom, esc);
        if (n > 2u) {
            for (i = 0; i < n; i++) {
                uint32_t p = CP((int32_t)tom + cri_g(cri_grau(nt[i], tom, esc), esc));
                for (j = 0; j < *np && pcs[j] != p; j++)
                    ;
                if (j == *np)
                    pcs[(*np)++] = (uint8_t)p;
            }
            if (*np < 3u)
                *np = 0;
        }
    } else {
        g = cri.progs[parte][cri_casa() == 8u ? c : 2u * c];
        if (g & 8u && cri_menor(esc))
            esc = 7u;                                                           /* dominante com a sétima maior: menor harmônica */
        g &= 7u;
        if (cri_diminuto(g, esc))
            g = (g + 5u) % 7u;
    }
    k->grau = (uint8_t)g;
    k->esc = (uint8_t)esc;
    return k->raiz = (uint8_t)CP((int32_t)tom + cri_g(g, esc));
}
/* a inversão mais perto da anterior, sem sair da região */
CRI void cri_vozes(uint8_t *r, const uint8_t *pcs, uint32_t n, const uint8_t *antes, int32_t centro)
{
    uint8_t o[4];
    int32_t m = 1 << 30, d;
    uint32_t i, j, k;
#define CRI_ABS(x) ((d = (x)) < 0 ? -d : d)
    for (i = 0; i < n; i++) {                                                   /* em ordem */
        for (j = i; j && o[j - 1u] > pcs[i]; j--)
            o[j] = o[j - 1u];
        o[j] = pcs[i];
    }
    for (i = 0; i < 4u * n; i++) {                                              /* cada inversão, em quatro oitavas */
        int32_t v[4], u = -1, s = 0, custo = 0;
        for (k = 0; k < n; k++) {
            u++;
            j = o[(i / 4u + k) % n] + 36u + 12u * (i & 3u);
            while ((int32_t)j < u)
                j += 12u;
            v[k] = u = (int32_t)j;
            s += u;
            if (antes)
                custo += 3 * CRI_ABS(u - antes[k]);
            if (k && u - v[k - 1u] < 2)
                custo += k < 2u ? 50 : 12;                                      /* dois vizinhos a um semitom, embaixo, embolam */
        }
        custo += 2 * CRI_ABS(s - centro * (int32_t)n);
        if (v[0] < centro - 14 || u > centro + 16)
            custo += 400;
        if (custo < m) {
            m = custo;
            for (k = 0; k < n; k++)
                r[k] = (uint8_t)v[k];
        }
    }
    if (CF->marcas & CM_ABERTO && n == 4u) {                                    /* a terceira voz desce uma oitava */
        uint8_t x = (uint8_t)(r[2] - 12u);
        for (j = 2; j && r[j - 1u] > x; j--)
            r[j] = r[j - 1u];
        r[j] = x;
    }
}
#if CANTO
/* outra letra; com jeito, também outro modo de cantar: o jeito das sílabas, a boca, o ar, a consoante, com coro ou sozinho */
CRI void cri_canta_muda(uint32_t t, uint32_t jeito)
{
    int16_t *p = trk[t].p;
    uint32_t x = cri_sorte(cri.semF[t], 4000u + cri.escrita), j = (uint32_t)(p[P_E1] - FALA_CANTO) >> 3;
    if (!cri_canta(t) || cri_estado.trava >> t & 1u)
        return;
    if (jeito) {
        j = cri.jeito >> (x & 8u ? 4 : 0) & 15u;                                /* (um dos dois que combinam com o estilo sorteado) */
        p[P_E3] = (int16_t)((int32_t)(x >> 6 & 7u) - 3);
        p[P_E5] = (int16_t)(6u + (x >> 9 & 31u));
        p[P_E2] = (int16_t)(40u + (x >> 14 & 31u));
        p[P_FTYPE] = x >> 19 & 1u ? 96 : 0;
    }
    p[P_E1] = (int16_t)(FALA_CANTO + j * 8u + (x & 7u));
}
#else
#define cri_canta_muda(t, j) ((void)0)
#endif
/* os sons gravados e os instrumentos de verdade têm uma região boa: quantas oitavas mover o centro */
CRI int32_t cri_centro(uint32_t t)
{
    int32_t c = CF->reg[t], f = t == 1u ? 9 : 8, a, b;
    if (t == 1u)
        c += cri.alto;
    if (cri_canta(t))                                                           /* a voz: de sol 3 a mi 5 */
        while (c > 69)
            c -= 12;
    if (cri.som[t] < CRI_NREG) {
        a = CRI_REG[cri.som[t]][0];
        b = CRI_REG[cri.som[t]][1];
        while (c + f > b && c - f > a)
            c -= 12;
        while (c - f < a && c + f < b)
            c += 12;
    }
    return c;
}
/* de onde o solo parte em cada casa: a nota da pessoa, ou uma nota do acorde perto da anterior */
CRI void cri_ancoras(uint32_t c)
{
    int32_t alto = cri_centro(2);
    uint32_t n = CV / cri_casa();
    for (; c < n; c++) {
        cri_casa_t *k = &cri.casas[c];
        int32_t q = (c ? k[-1].ancora : alto) + (int32_t)(cri_lugar(2, 11, 0, c) % 7u) - 3;
        k->ancora = (uint8_t)(CRI_NUSR(c) ? cri_oitava(CP(cri_perto(k->masc, cri.usr[c][0])), alto) : cri_perto(k->pcs, clamp(q, alto - 6, alto + 6)));
    }
}
/* as casas de c em diante, para a volta que está sendo escrita */
CRI void cri_harmonia(uint32_t c)
{
    static const uint8_t RECEITA[6][5] = {{3, 0, 2, 4}, {4, 0, 2, 4, 6}, {4, 2, 4, 6, 8}, {0}, {4, 0, 2, 4, 8}, {4, 0, 2, 4, 5}};
    uint32_t n = CV / cri_casa(), c0 = c, i, np;
    int32_t centro = cri_centro(1);
    for (; c < n; c++) {
        cri_casa_t *k = &cri.casas[c];
        uint8_t pcs[4];
        uint32_t raiz = cri_acorde_de(c, cri.usr[c], CRI_NUSR(c), cri.parte, k, pcs, &np);
        k->masc = (uint16_t)cri_mascara(cri.tom, k->esc);
        k->pcs = 0;
#define GRAU(d) (1u << CP((int32_t)cri.tom + cri_g(k->grau + (d), k->esc)))
        if (cri.ac == 3u) {                                                     /* quintas */
            int32_t r = cri_acima(raiz, centro - 6);
            k->nv = 3;
            k->voz[0] = (uint8_t)r;
            k->voz[1] = (uint8_t)(r + cri_g(k->grau + 4u, k->esc) - cri_g(k->grau, k->esc));
            k->voz[2] = (uint8_t)(r + 12);
        } else {
            if (!np)
                for (np = RECEITA[cri.ac][0], i = 0; i < np; i++)
                    pcs[i] = (uint8_t)CP((int32_t)cri.tom + cri_g(k->grau + RECEITA[cri.ac][i + 1u], k->esc));
            cri_vozes(k->voz, pcs, np, c && k[-1].nv == np ? k[-1].voz : 0, centro);
            k->nv = (uint8_t)np;
        }
        for (i = 0; i < 4u; i++)
            if (i < 3u || cri.ac == 1u || cri.ac == 2u)
                k->pcs |= (uint16_t)GRAU(2u * i);
        for (i = 0; i < k->nv; i++)
            k->pcs |= (uint16_t)(1u << CP(k->voz[i]));
        k->baixo = (uint8_t)cri_acima(raiz, CF->reg[0]);
        k->solo = k->masc;
        if (CF->marcas & CM_PENT) {                                             /* pentatônica + as notas do acorde */
            k->solo &= k->pcs;
            for (i = cri_menor(k->esc) ? 0x64320u : 0x54210u, np = 5; np--; i >>= 4)
                k->solo |= (uint16_t)(1u << CP((int32_t)cri.tom + cri_g(i & 15u, k->esc)));
        }
    }
    cri_ancoras(c0);
}
CRI uint32_t cri_proxima(uint32_t c)                                            /* a raiz da casa seguinte; a última olha para a próxima volta */
{
    cri_casa_t k;
    uint8_t x[4];
    uint32_t i, n = 0;
    if (c + 1u < CV / cri_casa())
        return cri.casas[c + 1u].raiz;
    return cri_acorde_de(0, cri.usr[0], CRI_NUSR(0), cri_parte(cri.arc + (cri_varia > VA_POUCO)), &k, x, &i);
}

/* ---- os desenhos de cada faixa para esta volta */
CRI uint32_t cri_arco(uint32_t h)                                               /* a energia da meia volta h, da segunda volta da música em diante */
{
    static const uint32_t ARCO[4][2] = {{0x54325544u, 0x55424355u}, {0x43255443u, 0x54253554u}, {0x32443554u, 0x54352554u}, {0x55435543u, 0x52554432u}};
    return ARCO[cri.arco][h >> 3 & 1u] >> 4u * (h & 7u) & 15u;
}
CRI int32_t cri_meia(uint32_t i) { return cri.arc ? (int32_t)((cri.arc - 1u) * 2u + i * 2u / CV) : -1; }
CRI uint32_t cri_energia(uint32_t i)                                            /* de 1 a 5, por meia volta: quem toca. O osso não depende dela */
{
    static const uint8_t COMECO[4] = {0x42, 0x43, 0x32, 0x52};
    return cri.arc ? cri_arco((uint32_t)cri_meia(i)) : COMECO[cri.comeco] >> 4u * (i * 2u / CV) & 15u;
}
/* a quebra (o "drop"): a meia volta de energia 2, em que o solo e a percussão saem e a música volta cheia logo depois. A semente varia o que mais
 * sai no fim dela (nada, a bateria, o baixo, ou tudo), por quanto (meio compasso, um, dois; o silêncio, no máximo um) e como a música volta
 * (direto; com prato e bumbo; com rufo de caixa) */
CRI uint32_t cri_quebra_de(int32_t h) { return h < 0 || cri_arco((uint32_t)h) != 2u ? 0u : cri_sorte(cri.sem, 65536u + (uint32_t)h); }
CRI uint32_t cri_quebra(uint32_t i)                                             /* bits: 1 baixo, 2 acorde, 4 solo, 8 bateria, 16 rufo */
{
    uint32_t x = cri_quebra_de(cri_meia(i)), falta = CV / 2u - i % (CV / 2u), q = x % 100u, o = q < 30u ? 0u : q < 55u ? 8u : q < 75u ? 1u : 15u;
    if (!x)
        return 0;
    return (falta <= CB / 2u << (x >> 8) % (o == 15u ? 2u : 3u) ? o : 0u) | ((x >> 12) % 3u == 2u && falta <= 4u ? 16u : 0u);
}
CRI int cri_toca(uint32_t t, uint32_t i)
{
    uint32_t r = 0;
    if (t < NPART && CRI_NUSR(i / cri_casa()))                                  /* VARIA em JUNTO: onde a pessoa tocou, as três respondem */
        return 1;
    while ((cri.ordem >> 2u * r & 3u) != t)                                     /* a ordem de entrada: 0 baixo, 1 acorde, 2 solo */
        r++;
    if (cri_quebra(i) >> t & 1u)
        return 0;
    if (r == 2u && !cri.arc)                                                    /* a terceira, na primeira volta: metade das músicas desde o começo, */
        return cri.cedo < 50u || (cri.cedo < 90u && i >= CV / 2u);              /* 40% na segunda metade, 10% espera a volta seguinte */
    return cri_energia(i) >= 1u << r;
}
CRI uint32_t cri_secao(uint32_t v)                                              /* duas voltas na primeira parte, depois as outras */
{
    uint32_t n = CF->ordem >> 6;
    return n < 2u || (v & 3u) < 2u ? 0u : 1u + (cri_sorte(cri.sem, 600u + (v >> 2)) + v) % (n - 1u);
}
/* uma ideia principal A que dura, e uma B que muda mais. Devolve a forma */
CRI uint32_t cri_duas(uint32_t t, uint32_t n, uint32_t *a, uint32_t *b)
{
    uint32_t s = cri.semF[t], k = cri.ideia[t];
    *a = cri_sorte(s, 100u + k / 3u) % n;
    *b = cri_sorte(s, 120u + k) % n;
    if (*b == *a)
        *b = (*a + 1u + (cri_sorte(s, 140u + k) >> 4) % (n > 1u ? n - 1u : 1u)) % n;
    return cri_sorte(s, 160u + k) & 3u;
}
/* o baixo preso ao bumbo: raiz em cada golpe dele, às vezes quinta ou oitava */
CRI void cri_bumbo(uint8_t *o, uint32_t b, uint32_t longo)
{
    uint32_t i, j, vivo = 0;
    for (i = 0; i < CB; i++) {
        uint32_t hit = 0, y;
        for (j = 0; j < cri.nlin; j++)
            if (cri.lin[j].peca < 4u && cri.lin[j].d) {                         /* bumbo, bumbo 2, zabumba, zabumba aberta */
                y = cri_bat(cri.lin[j].d, b * CB + i);
                hit |= y >= 2u && y <= 4u;
            }
        o[i] = 0;
        if (hit) {
            y = cri_pct(0, 34, cri.ideia[0], b * CB + i);
            o[i] = !i ? BX_H : y < 64u ? BX_R : y < 82u ? BX_5 : y < 92u ? BX_8 : BX_r;
            vivo = longo ? CB : 1u;
        } else if (vivo) {
            o[i] = BX_LIGA;
            vivo--;
        }
    }
}
CRI void cri_des_baixo(void)
{
    /* o mesmo ritmo, outra nota nos passos fracos */
    static const uint16_t TROCA[11] = {[BX_R] = BX_8 | BX_R << 4 | BX_5 << 8 | BX_r << 12, [BX_r] = BX_R | BX_5 << 4 | BX_r << 8 | BX_8 << 12,
        [BX_5] = BX_R | BX_5 << 4 | BX_8 << 8 | BX_3 << 12, [BX_8] = BX_5 | BX_R << 4 | BX_8 << 8 | BX_7 << 12,
        [BX_3] = BX_5 | BX_R << 4 | BX_3 << 8 | BX_5 << 12, [BX_7] = BX_8 | BX_5 << 4 | BX_7 << 8 | BX_7 << 12};
    uint32_t n, a, b, f, i, u;
    const uint8_t *l = cri_lista(LI_BAIXO, &n), *d;
    uint8_t o[16];
    f = cri_duas(0, n / 4u, &a, &b);
    for (u = 0; u < 4u; u++) {
        d = l + 4u * ((f == 0 ? u == 2u : f == 1u ? u & 1u : f == 2u && u == 3u) ? b : a);
        if (*d == 0xFFu)
            cri_bumbo(o, u, d[1]);
        else
            for (i = 0; i < CB; i++)
                o[i] = (uint8_t)cri_cel(CRI_CX, d, i);
        for (i = 0; i < CB; i++) {
            uint32_t x = o[(i + cri.gira) % CB], y = cri_lugar(0, 30, cri.ideia[0], u * CB + i);
            if (u && i & 3u && x < 11u && TROCA[x] && i % cri_casa() && y % 100u < 22u)
                x = TROCA[x] >> 4u * (y >> 8 & 3u) & 15u;
            if (u == 3u && cri_casa() != 8u && i == CB - 2u && x < 2u && !o[CB - 1u] && y % 100u < 45u)
                x = BX_a;                                                       /* chega no próximo acorde andando */
            cri.des[0][u * CB + i] = (uint8_t)x;
        }
    }
}
CRI void cri_des_acorde(void)
{
    uint32_t n, a, b, f, i, u;
    const uint8_t *l = cri_lista(LI_ACORDE, &n), *d;
    f = cri_duas(1, n / 4u, &a, &b);
    for (i = 0; i < CV; i++) {
        uint32_t x, y = cri_pct(1, 31, cri.ideia[1], i);
        u = i / CB;
        d = l + 4u * ((f == 0 ? u == 2u : f == 1u ? u == 3u : f == 2u && u > 1u) ? b : a);
        x = cri_cel(CRI_CA, d, (i + cri.gira) % CB);
        if (u && i & 3u && x == AC_x && y < 20u)
            x = y < 12u ? AC_o : AC_t;
        else if (u && x >= AC_1 && x < AC_1 + 4u && y < 15u)
            x = AC_1 + (x - AC_1 + 1u + y & 3u);
        cri.des[1][i] = (uint8_t)x;
    }
}
/* passo curto 55%, terça 27%, repete ou salta mais 18%; volta quando se afasta */
CRI void cri_contorno(uint8_t *r, uint32_t s, uint32_t q)
{
    static const uint8_t PASSO[10] = {1, 1, 1, 1, 1, 2, 2, 2, 0, 3};
    static const int8_t COMECA[5] = {0, 0, 2, 4, -1};
    int32_t p = COMECA[cri_sorte(s, 260u + q) % 5u], dir = cri_sorte(s, 270u + q) & 1u ? 1 : -1;
    uint32_t i;
    for (i = 0; i < CB; i++) {
        uint32_t y = cri_lugar(2, 42, q, i);
        if (r[i] < 2u)
            continue;
        r[i] = (uint8_t)(SO_ZERO + p);
        if ((y >> 8) % 100u < 32u)
            dir = -dir;
        if (p > 4)
            dir = -1;
        if (p < -1)
            dir = 1;
        p += dir * PASSO[y % 10u];
    }
}
/* um motivo: escrito (com o contorno dele, invertido ou refeito) ou inventado em cima da cela do estilo */
CRI void cri_motivo(uint8_t *r, uint32_t q)
{
    uint32_t s = cri.semF[2], x = cri_sorte(s, 200u + q), i, j, n, y, solta = CF->marcas & CM_SOLTA;
    if (x % 100u < 50u || !(CF->marcas & CM_CELA)) {
        const uint8_t *m = cri_lista(LI_SOLO, &n);
        m += (x >> 8) % (n / 4u) * 4u;
        for (i = 0; i < CB; i++) {
            y = cri_cel(CRI_CS, m, i);
            if (y > 1u)
                y = (x >> 16) % 6u ? SO_ZERO - SO_DADO + y : SO_ZERO + SO_DADO - y;
            r[i] = (uint8_t)y;
        }
        if ((x >> 20) % 100u < 40u)
            cri_contorno(r, s, q);
        return;
    }
    for (i = n = 0; i < CB; i++) {
        r[i] = SO_VAZIO;
        if (n < (solta ? 5u : 8u) && cri_lugar(2, 40, q, i) % (6u + (x >> 12) % 5u) * 10u < (CF->cela[i >> 1] >> 4u * (i & 1u) & 15u) * (solta ? 6u : 9u)) {
            r[i] = SO_ZERO;
            n++;
        }
    }
    if (n < 2u)
        r[0] = r[CB / 2u] = SO_ZERO;
    cri_contorno(r, s, q);
    for (i = 0; i < CB; i++)
        if (r[i] > 1u) {
            for (j = i + 1u; j < CB && r[j] == SO_VAZIO; j++)
                ;
            y = cri_pct(2, 41, q, i);
            if (j - i > 2u && y < 70u)
                for (n = i + 1u; n + 1u < j && n < i + 2u + (y & 3u); n++)
                    r[n] = SO_SEGURA;
        }
}
CRI void cri_fim(uint8_t *o, uint32_t v, uint32_t longa)                        /* a frase pousa em v */
{
    uint32_t i, u = CB;
    while (u && o[u - 1u] < 2u)
        u--;
    if (!u)
        return;
    o[u - 1u] = (uint8_t)v;
    for (i = u; longa && i < CB && i < u + 3u; i++)
        o[i] = SO_SEGURA;
}
/* frase de quatro compassos: pergunta A, resposta a, contraste B, volta c, que pousa; nos estilos soltos, com compassos de silêncio */
CRI void cri_des_solo(void)
{
    static const uint16_t FORMA[2][5] = {{0x3210, 0x3120, 0x3010, 0x1210}, {0x3410, 0x4140, 0x4240, 0x4104, 0x4210}};   /* 0 A, 1 a, 2 B, 3 c, 4 nada */
    uint32_t k = cri.ideia[2], s = cri.semF[2], y = cri_sorte(s, 300u + k), solta = (CF->marcas & CM_SOLTA) != 0, i, u, f;
    uint8_t q[5][16];
    memset(q, 0, sizeof q);
    cri_motivo(q[1], k / 3u);
    cri_motivo(q[2], 60u + k);
    if (cri_sorte(s, 290u + k) & 1u)
        for (i = 0; i < 16u; i++)
            if (q[2][i] > 1u)
                q[2][i] += 2u;
    memcpy(q[0], q[1], 16);
    memcpy(q[3], q[1], 16);
    i = y & 3u;
    if (i < 3u)
        cri_fim(q[0], SO_ZERO + (0x142u >> 4u * i & 15u), 0);
    i = (y >> 4) % 3u;
    cri_fim(q[1], i < 2u ? SO_ZERO : SO_ZERO + 2u, 0);
    cri_fim(q[3], SO_ZERO, 1);
    f = FORMA[solta][(y >> 8) % (solta ? 5u : 4u)];
    if ((f & 15u) == 4u && !k && cri.cedo < 50u)                                /* (quem entra desde o começo não começa calado) */
        f = 0x4210u;
    for (u = 0; u < 4u; u++)
        memcpy(cri.des[2] + CB * u, q[f >> 4u * u & 15u], CB);
}
/* a bateria: osso + seção + a carne sorteada + às vezes um tempero de Euclides */
CRI void cri_linha(const uint8_t *d, uint32_t peca, uint32_t cam)
{
    cri_linha_t *l = &cri.lin[cri.nlin++ & 15u];
    l->d = d;
    l->peca = (uint8_t)peca;
    l->cam = (uint8_t)cam;
}
CRI void cri_des_bateria(void)
{
    uint32_t k = cri.ideia[3], s = cri.semF[3], n, i, j, y, c;
    const uint8_t *p = cri_lista(LI_OSSO, &n), *fim = p + n;
    cri.nlin = 0;
    while (p < fim) {
        cri_linha(p + 1, *p, 1);
        p = cri_pula(p + 1);
    }
    if (CF->ordem >> 6)
        for (p = cri_bloco(LI_SEC, cri.secao, &n); n--; p = cri_pula(p + 1))
            cri_linha(p + 1, *p, 1);
    p = cri_lista(LI_CARNE, &n);
    for (fim = p + n, n = 0; p < fim; n++)                                      /* quantas linhas de carne */
        for (j = p[1], p += 2; j--;)
            p = cri_pula(p);
    p = cri_lista(LI_CARNE, &j);
    for (i = 0; i < n; i++) {                                                   /* a cada ideia, uma linha troca */
        c = *p;
        j = p[1];
        y = cri_lugar(3, 50, (k + n - 1u - i) / n, i) % j;
        for (p += 2; j--; p = cri_pula(p))
            if (!y-- && *p != 0xFFu)
                cri_linha(p, c & 63u, 1u << (c >> 6));
    }
    y = cri_sorte(s, 330u + (k >> 1));
    p = cri_lista(LI_TEMP, &n);
    if (n && y % 100u < 62u) {
        uint32_t h = 0x5753u >> 4u * (y >> 8 & 3u) & 15u;
        for (i = 0; i < 16u; i++)
            cri.temp[i] = (uint8_t)(((i + (y >> 12)) & 15u) * h % 16u < h ? i & 1u ? 1u : 2u : 0u);
        cri_linha(0, p[(y >> 20) % n], 16);
    }
}
#if CANTO
/* a melodia de quem canta: frases com pausa. O ritmo é um para a pergunta e outro para a resposta, e dura duas voltas; em que meios compassos
 * ela canta muda a cada volta (com VARIA em NADA ou POUCO, fica) */
CRI void cri_des_canto(void)
{
    static const uint8_t RIT[8] = {0x15, 0x35, 0x49, 0x2D, 0x17, 0x25, 0x0D, 0x53};                /* bit 0: a primeira colcheia */
    static const uint8_t FRASE[8] = {0x33, 0xCC, 0x37, 0xF0, 0x73, 0x3C, 0x13, 0x6C};              /* bit 0: o primeiro meio compasso */
    static const int8_t GR[8] = {0, 1, 2, 0, -1, 2, 1, 3};
    uint32_t i, s = cri.semF[2] + cri.ideia[2], x = cri_sorte(s, 4100u + (cri.arc >> 1)), y = FRASE[cri_sorte(s, 4200u + cri.arc) & 7u];
    for (i = 0; i < CV; i++) {
        uint32_t k = i % CB, b = i >= CV / 2u && x >> 13 & 1u, m = RIT[x >> (b ? 3 : 0) & 7u];
        cri.des[2][i] = (uint8_t)(!(y >> i / (CB / 2u) & 1u) ? SO_VAZIO : !(k & 1u) && m >> (k >> 1) & 1u ? SO_ZERO + GR[(x >> (b ? 9 : 6)) + (k >> 1) * (1u + (x >> 12 & 1u) * 2u) & 7u] : SO_SEGURA);
    }
}
#endif
CRI void cri_desenha(uint32_t t)
{
    if (cri_estado.trava & cri.des_ok & 1u << t)
        return;
    cri.des_ok |= (uint8_t)(1u << t);
    if (!t)
        cri_des_baixo();
    else if (t == 1u)
        cri_des_acorde();
    else if (t == 2u)
#if CANTO
    {
        if (cri_canta(2))
            cri_des_canto();
        else
            cri_des_solo();
    }
#else
        cri_des_solo();
#endif
    else
        cri_des_bateria();
}

/* ---- escrever os passos [de, ate) de uma faixa numa cópia dela */
CRI void cri_poe(step_t *b, uint32_t tempo) { memset(b, 0, sizeof *b); b->time = (uint8_t)tempo; }
CRI void cri_poe_nota(step_t *b, const uint8_t *nt, uint32_t n, uint32_t nivel, uint32_t marca)
{
    cri_poe(b, ST_NOTE);
    b->n = (uint8_t)n;
    while (n--)
        b->note[n] = nt[n];
    b->flags = (uint8_t)marca;
    b->vel = 100;
    b->lvl = (uint8_t)(nivel * 85u);
}
CRI void cri_baixo(step_t *b, uint32_t i, uint32_t ate)
{
    const uint8_t *d = cri.des[0];
    uint32_t casa = cri_casa(), j;
    int32_t lo = CF->reg[0];
    for (; i < ate; i++) {
        uint32_t c = i / casa, x = d[i], nivel = LV_NORM, marca = 0;
        const cri_casa_t *k = &cri.casas[c];
        int32_t n = k->baixo, g0 = cri_g(k->grau, k->esc);
        uint8_t nt;
        if (!cri_toca(0, i)) {
            cri_poe(&b[i], ST_REST);
            if (i == CV - 1u)
                cri.fim = -1;
            continue;
        }
        if (x == BX_LIGA && !(i % casa)) {                                      /* nota segurada por cima da troca de acorde: só se já for a raiz nova */
            int32_t u = cri.fim;
            if (i) {
                for (j = i; j && b[j - 1u].time == ST_TIE; j--)
                    ;
                if (j)
                    u = b[j - 1u].n ? b[j - 1u].note[0] : -1;
            }
            if (u < 0 || CP(u) != k->raiz || (i && !cri_toca(0, i - 1u)))
                x = BX_R;
        }
        if (x == BX_LIGA) {
            for (j = i; j && d[j] == BX_LIGA; j--)
                ;
            cri_poe(&b[i], (j || d[0] != BX_LIGA) && (!d[j] || !cri_toca(0, j)) ? ST_REST : ST_TIE);
            continue;
        }
        if (!x) {
            cri_poe(&b[i], ST_REST);
            if (i == CV - 1u)
                cri.fim = -1;
            continue;
        }
#define SOBE(q) (cri_g(k->grau + (q), k->esc) - g0)
        switch (x) {
        case BX_H: nivel = LV_HARD; break;
        case BX_r: nivel = LV_SOFT; break;
        case BX_5: n += SOBE(4u); break;
        case BX_q:
            n += SOBE(4u) - 12;
            break;
        case BX_3: n += SOBE(2u); break;
        case BX_6: n += SOBE(5u); break;
        case BX_7: n += SOBE(6u); break;
        case BX_8: n += 12; nivel = LV_SOFT; break;
        case BX_n:
        case BX_a:
        case BX_c:
            n = cri_acima(cri_proxima(c), lo);
            if (x != BX_n) {
                n = cri_anda(k->masc, n, x == BX_a ? -1 : 1);
                nivel = LV_SOFT;
            }
            break;
        case BX_S: n += 12; /* fallthrough */
        case BX_s: marca = SF_SLIDE; break;
        }
        if (n < lo - 5)
            n += 12;
        if (nivel == LV_NORM && i & 3u && cri_pct(0, 2, cri.arc, i) < 14u)
            nivel = LV_SOFT;
        if (i >= CV - 4u)
            cri.fim = n;
        if (cri.som[0] < CRI_NSOM) {
            if (CRI_SOM[cri.som[0]] >> 14 & 1u)
                n += 12;
            if (cri.som[0] < CRI_NREG) {
                while (n < CRI_REG[cri.som[0]][0])
                    n += 12;
                while (n > CRI_REG[cri.som[0]][1] + 3)
                    n -= 12;
            }
        }
        nt = (uint8_t)n;
        cri_poe_nota(&b[i], &nt, 1, nivel, marca);
    }
}
CRI void cri_acorde(step_t *b, uint32_t i, uint32_t ate)
{
    const uint8_t *d = cri.des[1];
    uint32_t casa = cri_casa(), j;
    for (; i < ate; i++) {
        const cri_casa_t *k = &cri.casas[i / casa];
        uint32_t x = d[i], m = k->nv, n = m, nivel = LV_NORM;
        uint8_t v[4];
        if (!cri_toca(1, i)) {
            cri_poe(&b[i], ST_REST);
            continue;
        }
        if (x == AC_LIGA) {
            if (i % casa) {
                for (j = i; j % CB && d[j] == AC_LIGA; j--)
                    ;
                cri_poe(&b[i], !d[j] || !cri_toca(1, j) ? ST_REST : ST_TIE);
                continue;
            }
            x = AC_x;
        }
        if (!x) {                                                               /* som lento: segura até três passos */
            for (j = i; j % CB && i - j < 4u && !d[j]; j--)
                ;
            cri_poe(&b[i], i % casa && d[j] && cri_lento(1) && i - j < 3u && b[i - 1u].time != ST_REST ? ST_TIE : ST_REST);
            continue;
        }
        memcpy(v, k->voz, 4);
        if (x == AC_X) {
            nivel = LV_HARD;
        } else if (x == AC_o) {
            nivel = LV_SOFT;
        } else if (x == AC_t) {
            v[0] = v[m - 2u];
            v[1] = v[m - 1u];
            n = 2;
        } else if (x == AC_b) {
            n = 1;
        } else if (x >= AC_d && x <= AC_f) {                                    /* uma voz em oitava */
            j = x - AC_d;
            v[0] = v[j < m ? j : m - 1u];
            v[1] = (uint8_t)(v[0] + 12u);
            n = 2;
        } else if (x >= AC_1) {                                                 /* 1 a 4: uma nota; 5 e 6: uma oitava acima */
            j = x - AC_1;
            v[0] = (uint8_t)(j < 4u ? j < m ? v[j] : v[0] + 12u : v[(j - 4u) % m] + 12u);
            n = 1;
        }
        cri_poe_nota(&b[i], v, n, nivel, 0);
    }
}
CRI void cri_solo(step_t *b, uint32_t i, uint32_t ate)
{
    const uint8_t *d = cri.des[2];
    uint32_t casa = cri_casa(), j;
    int32_t alto = cri_centro(2);
    for (; i < ate; i++) {
        uint32_t c = i / casa, ini = c * casa, q = d[i], ord = 0, resta = 0, dele = CRI_NUSR(c) | (uint32_t)cri_canta(2) << 8, forte, r, nivel = i & 3u ? LV_SOFT : LV_NORM;
        const cri_casa_t *k = &cri.casas[c];
        int32_t n;
        uint8_t nt;
        for (j = ini; j < ini + casa; j++)
            if (d[j] > 1u) {
                if (j < i)
                    ord++;
                else
                    resta++;
            }
        if ((uint8_t)dele && !(ord + resta) && i < ini + 3u)                             /* a nota da pessoa aparece sempre: se a frase cala nesta casa, entra no começo */
            q = i == ini ? SO_ZERO : SO_SEGURA;
        if (q == SO_VAZIO && i % CB && b[i - 1u].time != ST_REST && cri_lento(2)) {
            for (j = i - 1u; j % CB && d[j] < 2u; j--)
                ;
            if (i - j < 3u)
                q = SO_SEGURA;
        }
        if (q == SO_VAZIO || (!dele && !cri_toca(2, i)) || (q == SO_SEGURA && !(i % CB && b[i - 1u].time != ST_REST))) {
            cri_poe(&b[i], ST_REST);
            continue;
        }
        if (q == SO_SEGURA) {
            cri_poe(&b[i], ST_TIE);
            continue;
        }
        forte = !(i & 3u) || (i + 1u < CV && (i + 1u) % CB && d[i + 1u] == SO_SEGURA);
        r = cri_lugar(2, 3, cri.arc, i);
        if ((uint8_t)dele && ord < ((uint8_t)dele < 2u ? (uint8_t)dele : 2u)) {                            /* o que a pessoa tocou, na ordem em que ela tocou */
            n = k->ancora + cri_perto(k->masc, cri.usr[c][ord]) - cri_perto(k->masc, cri.usr[c][0]);
            n = cri_oitava(CP(n + 120), alto + (ord ? 2 : 0));
            nivel = LV_NORM;
        } else {
            n = (int32_t)q - SO_ZERO;
            if (!forte && cri.arc) {
                if (!dele && i / CB & 1u && r % 100u < 14u) {                            /* respira, só nas respostas e depois da primeira volta */
                    cri_poe(&b[i], ST_REST);
                    continue;
                }
                if (r % 100u > 90u)
                    n += r >> 8 & 1u ? 1 : -1;
            }
            n = cri_anda(k->solo, k->ancora, n);
            j = k->pcs & k->solo;
            if (forte && !TEM(j, n) && r >> 12 & 3u)
                n = cri_perto(j, n);
        }
        while (n > alto + 11)
            n -= 12;
        while (n < alto - 11)
            n += 12;
        nt = (uint8_t)n;
        cri_poe_nota(&b[i], &nt, 1, nivel, 0);
    }
}
CRI void cri_bate(dstep_t *b, uint32_t peca, uint32_t c)                        /* c: o símbolo do desenho */
{
    uint32_t f = 0x2A09C9u >> 2u * (c - 1u) & 3u, rep = c > 8u ? c - 8u : 0u, n, q, w, kit = (uint32_t)TDRUM->p[P_E0];
    n = CRI_TAM[CRI_PECA[kit >= CRI_K(0, 99u) && kit < CRI_K(6u, 99u) ? kit - CRI_K(0, 99u) + 1u : 0u][peca]] >> 4u * f & 15u;      /* num kit com dois jeitos da mesma peça, a força escolhe */
    q = n >> 2;
    w = 2u * (n & 3u);
    if (b->on[n >> 3] >> (n & 7u) & 1u && f != LV_HARD && f != LV_NORM)
        return;
    b->on[n >> 3] |= (uint8_t)(1u << (n & 7u));
    b->lvl[q] = (uint8_t)((b->lvl[q] & ~(3u << w)) | f << w);
    b->rat[q] = (uint8_t)((b->rat[q] & ~(3u << w)) | rep << w);
}
CRI void cri_bateria(dstep_t *b, uint32_t i, uint32_t ate)
{
    static const uint8_t CHANCE[3] = {40, 55, 72};
    uint32_t n, nv, nl, j, m;
    const uint8_t *p = cri_lista(LI_VIRA, &n), *fim = p + n, *vd;
    for (nv = 0; p < fim; nv++)                                                 /* quantas viradas o estilo tem */
        for (j = *p++; j--;)
            p = cri_pula(p + 1);
    vd = cri_bloco(LI_VIRA, cri_sorte(cri.semF[3], 400u + cri.arc) % nv, &nl);
    for (; i < ate; i++) {
        uint32_t e = cri_energia(i), cam = e > 4u ? 30u : e > 2u ? 14u : e > 1u ? 6u : 2u, vi = cri.arc & 1u && i >= CV - CB;
        uint32_t qb = cri_quebra(i);
        memset(&b[i], 0, sizeof b[i]);
        if (qb & 16u)                                                           /* a quebra: o rufo que chama a volta */
            cri_bate(&b[i], CRI_CAIXA, (0x4322u >> 4u * (i & 3u)) & 15u);
        if (qb & 8u)
            continue;
        if (!(i % (CV / 2u)) && (m = cri_quebra_de(cri_meia(i) - 1)) != 0 && (m >> 12) % 3u == 1u) {
            cri_bate(&b[i], CRI_PRATO, 3);
            cri_bate(&b[i], 0, 4);
        }
        if (!i && cri.arc && !(cri.arc & 1u) && e > 3u && cri_casa() != 8u)
            cri_bate(b, CRI_PRATO, 2);                                          /* depois da virada, um prato */
        for (j = 0; j < cri.nlin; j++) {                                        /* o osso vem primeiro: nada apaga, nem a virada */
            const cri_linha_t *l = &cri.lin[j];
            uint32_t osso = l->cam & 1u, c;
            if (!osso) {
                if (!(cam & l->cam))
                    continue;
                for (m = vi ? nl : 0u, p = vd; m && *p != l->peca; m--)
                    p = cri_pula(p + 1);
                if (m)
                    continue;                                                   /* a virada usa esta peça */
            }
            c = l->d ? cri_bat(l->d, i + cri.gira) : cri.temp[(i + cri.gira) % CB];
            if (!c || (c >= 5u && c <= 8u && cri_pct(3, 16u + j, cri.arc, i) >= (uint32_t)CHANCE[cri.dens] >> (c == 8u)))
                continue;
            if (c == 1u && !osso && !cri.dens && e < 5u && !(cri_lugar(3, 60u + j, cri.ideia[3], i % CB) % 3u))
                continue;                                                       /* música de pouca densidade: menos fantasmas */
            cri_bate(&b[i], l->peca, c == 4u && cri.arc && e < 3u ? 3u : c);
        }
        if (vi)
            for (m = nl, p = vd; m--; p = cri_pula(p + 1))
                if ((j = cri_bat(p + 1, i % CB)) != 0)
                    cri_bate(&b[i], *p, j);
    }
}

/* ---- levar a cópia para a faixa */
CRI uint32_t cri_soma(const step_t *s)
{
    const uint8_t *p = (const uint8_t *)s;
    uint32_t h = 1, i;
    for (i = 0; i < sizeof(step_t) * CRI_P; i++)
        h = h * 16777619u ^ p[i];
    return h;
}
/* a nota da pessoa no lugar do que a faixa tocava ali, só nos passos ini..ate: nada fica por baixo dela, e ela segura até a nota seguinte se a que
 * saiu segurava. junto: é mais uma de um acorde que a pessoa tocou de uma vez. No tambor, as peças somam */
CRI void cri_soma_minha(const cri_minha_t *m, step_t *b, uint32_t ini, uint32_t ate, uint32_t junto)
{
    uint32_t t = m->lugar >> 6, a = m->lugar & 63u, j;
    uint8_t nota;
    if (t == TRK_DRUM) {
        if (a >= ini && a < ate)
            dstep_set((dstep_t *)(void *)&b[a], m->nota, m->vel, 0);
        return;
    }
    nota = (uint8_t)clamp(m->nota + 12 * cri_estado.oit[t], 0, 127);
    for (j = a; j < ate && j < a + m->dura; j++) {
        step_t *s = &b[j];
        if (j < ini)
            continue;
        if (j > a)
            cri_poe(s, ST_TIE);
        else if (!junto || s->time != ST_NOTE) {
            cri_poe_nota(s, &nota, 1, LV_NORM, 0);
            if (m->vel > s->vel)
                s->vel = m->vel;
        } else if (s->n < 4u)
            s->note[s->n++] = nota;
    }
}
__attribute__((noinline)) CRI void cri_passos(uint32_t t, step_t *b, uint32_t ini, uint32_t ate)
{
    uint32_t de = ini;
    if (!t)
        cri_baixo(b, ini, ate);
    else if (t == 1u)
        cri_acorde(b, ini, ate);
    else if (t == 2u)
        cri_solo(b, ini, ate);
    else
        cri_bateria((dstep_t *)(void *)b, ini, ate);
    for (; t < NPART && ini < ate; ini++)                                       /* OCT- e OCT+ no criador: a faixa inteira muda de oitava */
        for (uint32_t k = 0; k < b[ini].n && k < 4u; k++)
            b[ini].note[k] = (uint8_t)(b[ini].note[k] + 12 * cri_estado.oit[t]);
    for (uint32_t k = 0; k < cri_mn; k++)                                       /* (as de um acorde estão seguidas na lista) */
        if (cri_m[k].lugar >> 6 == t)
            cri_soma_minha(&cri_m[k], b, de, ate, k && cri_m[k - 1u].lugar == cri_m[k].lugar);
}
CRI void cri_dela(uint32_t m) { cri_estado.sua |= (uint8_t)(m & ~(uint32_t)cri_estado.trava); cri_estado.trava |= (uint8_t)m; cri_estado.nova |= (uint8_t)m; }     /* as faixas m são da pessoa agora */
CRI void cri_escreve(uint32_t t, uint32_t ini, uint32_t ate)
{
    step_t b[CRI_P];
    track_t *f = &trk[t];
    if (cri.resto && ate > CV - 2u)
        ate = CV - 2u;                                                       /* os dois últimos ainda são da volta que toca */
    if (cri_estado.trava >> t & 1u || ini >= ate)
        return;
    if (cri_soma(f->step) != cri.h[t]) {                                        /* alguém mexeu na faixa: ela é da pessoa agora */
        cri_dela(1u << t);
        return;
    }
    memcpy(b, f->step, sizeof b);
    cri_passos(t, b, ini, ate);
    for (uint32_t i = ini; i < ate; i++) {                         /* VARIA em JUNTO: em azul, só o que a tecla mudou */
        uint32_t m = 1u << (i & 31u), *z = &cri.az[t][i >> 5];
        if (!CRI_NUSR(i / cri_casa()))
            *z &= ~m;
        else if (i / cri_casa() == cri.casa && (memcmp(b[i].note, f->step[i].note, 4) || b[i].time != f->step[i].time))
            *z |= m;
    }
    fm1_irq_off();
    memcpy(f->step + ini, b + ini, (ate - ini) * sizeof *b);
    fm1_irq_on();
    cri.h[t] = cri_soma(b);
}
CRI void cri_todas(uint32_t ini, uint32_t ate)
{
    uint32_t t;
    for (t = 0; t < NTRK; t++)
        cri_escreve(t ^ 3u, ini, ate);                                          /* (a bateria primeiro) */
}
CRI void cri_prepara(void)                                                      /* os desenhos e a harmonia da volta `escrita` */
{
    cri.parte = (uint8_t)cri_parte(cri.arc);
    cri.secao = (uint8_t)cri_secao(cri.arc);
    cri_desenha(3);                                                             /* (o baixo pode seguir o bumbo) */
    cri_desenha(0);
    cri_desenha(1);
    cri_desenha(2);
    cri_harmonia(0);
}
CRI void cri_esquece(void);
__attribute__((noinline)) CRI void cri_evolui(void)                                                       /* a volta seguinte. VARIA diz quanto muda */
{
    uint32_t x = cri_sorte(cri.sem, 3000u + ++cri.escrita), t = x & 3u, v = cri_varia, livre, b = 1u << t, q;
    for (q = 0; q < NTRK; q++)                                                  /* desfez o que tinha mexido: a faixa volta a ser do criador */
        if ((cri_estado.sua & ~song.rec) >> q & 1u && cri_soma(trk[q].step) == cri.h[q])
            cri_estado.sua ^= (uint8_t)(1u << q), cri_estado.trava ^= (uint8_t)(1u << q);
    livre = ~(uint32_t)cri_estado.trava;
    if (v > VA_POUCO || (v && !(cri.escrita & 3u)))                             /* NADA: a mesma volta, sempre. POUCO: a energia anda a cada quatro */
        cri.arc++;
    if (v < VA_MEDIO)
        b = v && cri.escrita & 1u ? b : 0u;                                     /* POUCO: uma faixa, volta sim, volta não */
    else if ((x >> 4) % 100u < 45u || v == VA_MUITO)
        b |= 1u << (t + 1u + (x >> 12) % 3u & 3u);                              /* MÉDIO e JUNTO: uma ou duas, outra ideia */
    if (v == VA_MUITO || v == VA_TUDO)                                          /* MUITO: três, com o desenho principal também; TUDO: as quatro, do zero */
        for (b = v == VA_TUDO ? 15u : 15u ^ b & 1u << t, q = 0; q < NTRK; q++)
            if (b & livre & 1u << q)
                cri.semF[q] = cri_sorte(cri.semF[q], 2002u + cri.escrita);
    if (v == VA_TUDO) {
        if (!(cri.arc & 1u) && !(cri_estado.trava & 7u)) {                      /* .. a harmonia: a que não está tocando, que entra daqui a duas voltas */
            cri.semH = cri_sorte(cri.semH, cri.escrita);
            cri_progressao(cri_parte(cri.arc) ^ 1u);
        }
    }
    for (t = 0; t < NTRK; t++)
        if ((b & livre) >> t & 1u)
            cri.ideia[t]++, cri_canta_muda(t, v > VA_MEDIO);
    cri_prepara();
}
CRI void cri_completa(void)                                                     /* os dois passos que faltavam */
{
    if (cri.resto) {
        cri.resto = 0;
        cri_todas(CV - 2u, CV);
    }
}
/* as notas que ainda vão tocar por causa das teclas, para a tela: as que já estão nos passos e, para a volta seguinte, a conta de verdade,
 * feita numa cópia e desfeita */
CRI void cri_esperando(void) { cri_estado.mudou++; }
/* ---- os sons */
#define CRI_FX(j) ((j) < 4u ? P_DIST + (j) : P_ITYPE - 4u + (j))                /* DST CHO DLY REV, e o INSERT */
CRI void cri_anota(uint32_t t)                                                  /* o que a faixa tem agora: som e efeitos */
{
    uint32_t j;
    if (t == TRK_DRUM) {
        cri.kit = (uint8_t)TDRUM->p[P_E0];
        return;
    }
    cri.mot[t] = trk[t].eng_req;
    cri.pre[t] = trk[t].preset;
    for (j = 0; j < 9u; j++)
        cri.fx[t][j] = (uint8_t)trk[t].p[CRI_FX(j)];
}
/* o volume medido do som neste estilo; uma faixa cheia e longa desce um pouco, uma picada sobe (2 pontos = 1 dB) */
CRI int32_t cri_nivel(uint32_t t, int32_t v)
{
    uint32_t i, j, n = 0, tot = 0, q, org = cri_cor(cri.som[t]) == 4u, f = org ? 4447u : 4730u, m = org ? 4268u : 4402u;
    int32_t c = 0;
    for (i = 0; i < CV; i += CB) {
        uint32_t u = 0;
        for (j = 0; j < CB; j++)
            u += cri.des[t][i + j] != 0;
        n += u;
        tot += u ? CB : 0u;
    }
    q = tot ? n * 8192u / tot : 4096u;
    if (q < 819u)
        q = 819u;
    for (; c < 9 && q * m >> 12 <= 4096u; c++)
        q = q * f >> 12;
    for (; c > -9 && q << 12 > 4096u * m; c--)
        q = (q << 12) / f;
    return clamp(v + c, 0, 127);
}
/* depois que um preset entra: o que a música precisa, o que o estilo pede (r: a referência do som, 0 se veio de fora) e os efeitos da faixa */
CRI void cri_veste(uint32_t t, const uint8_t *r)
{
    track_t *f = &trk[t];
    uint32_t j;
    f->p[P_AMODE] = 0;
    if (t < 2u)
        f->p[P_VOICE] = t ? V_POLY : V_MONO;
    if (!t)
        f->p[P_CHOR] = 0;                                                       /* (grave sem coro) */
    for (j = 0; j < 9u; j++) {
        if (cri.fx[t][j] != cri.fx0[t][j] || (j & 14u) == 2u)                   /* o que a pessoa mexeu fica; eco e sala são os do estilo */
            f->p[CRI_FX(j)] = cri.fx[t][j];
    }
    f->p[P_SGATE] = CF->gate[t];
    if (cri_lento(t) && f->p[P_SGATE] < 108)
        f->p[P_SGATE] = 108;
    if (r) {
        if (r[1] & 128u)
            for (j = 0; j < r[2]; j++)
                f->p[r[3u + 2u * j]] = (int8_t)r[4u + 2u * j];
        f->p[P_LEVEL] = (int16_t)cri_nivel(t, r[1] & 127u);
    }
    for (j = 0; j < 9u; j++)
        if (cri.fx[t][j] == cri.fx0[t][j])
            cri.fx0[t][j] = (uint8_t)f->p[CRI_FX(j)];
        else
            cri.fx0[t][j] = 255u;
    cri_anota(t);
}
CRI void cri_poe_som(uint32_t t)                                                /* o som cri.ref[t] da lista do estilo */
{
    uint32_t n;
    const uint8_t *r;
    if (t == TRK_DRUM) {
        r = cri_lista(LI_KITS, &n) + 2u * cri.ref[3];
        TDRUM->p[P_E0] = r[0];
        song.g[G_DRLVL] = r[1];
        cri_anota(3);
        return;
    }
    r = cri_som_ref(t, cri.ref[t], &n);
    cri.som[t] = *r;
    n = CRI_SOM[cri.som[t]];
    set_engine_of(&trk[t], n & 31u);                                            /* (fecha e abre as interrupções sozinho) */
    fm1_irq_off();
    apply_preset_to(&trk[t], n >> 5 & 31u);
    cri_veste(t, r);
    fm1_irq_on();
}
static int cri_cuida(const track_t *t)                                          /* fx_clean.c fxm_leva: cri_veste leva os efeitos desta faixa */
{
    return cri_estado.ligado && cri_soma(t->step) == cri.h[trk_index(t)];
}
CRI uint32_t cri_livre(void) { return cri.escrita == cri.volta && cri.tocava ? cri.pos + 2u : 0u; }      /* o primeiro passo que ainda dá para escrever */
/* outra conta para uma faixa só, do próximo passo livre em diante */
CRI void cri_refaz(uint32_t t)
{
    if (cri_estado.trava >> t & 1u)
        return;
    cri.des_ok &= (uint8_t)~(1u << t);
    cri_desenha(t);
    if (t == 1u)
        cri_harmonia(0);
    else if (t == 2u)
        cri_ancoras(0);
    cri_escreve(t, cri_livre(), CV);
}
CRI void cri_acha(uint32_t t)                                                   /* o som que a pessoa pôs na faixa t: qual é, na tabela */
{
    uint32_t i, n = (uint32_t)(trk[t].eng_req | trk[t].preset << 5);
    for (i = 0; i < CRI_NSOM && (CRI_SOM[i] & 1023u) != n; i++)
        ;
    cri.som[t] = (uint8_t)(i < CRI_NSOM ? i : 255u);
}
CRI void cri_sons(void)                                                         /* o som mudou por fora (PRESETS, kit)? a música acompanha */
{
    uint32_t t;
    for (t = 0; t < NPART; t++) {
        const track_t *f = &trk[t];
        if (f->eng_req != cri.mot[t] || f->preset != cri.pre[t]) {
            if (cri_soma(f->step) != cri.h[t]) {                                /* não é mais a nossa música (uma seção, um projeto) */
                cri_anota(t);
                cri_dela(1u << t);
                continue;
            }
            cri_acha(t);
            fm1_irq_off();
            cri_veste(t, 0);
            fm1_irq_on();
            cri_refaz(t);
            cri_esperando();
        }
        cri_anota(t);
    }
    if (TDRUM->p[P_E0] != cri.kit) {
        cri_anota(3);
        cri_refaz(3);
    }
}

/* ---- a pessoa tocando */
/* o tom mais provável para as últimas notas: pesa mais o que é recente; prefere o jeito do estilo e o que divide mais notas com a escala de agora */
CRI void cri_mostra(void)                                                       /* o tom, para a tela e para a tecla SEL (gravar por cima já na escala) */
{
    uint32_t t;
    cri_estado.tom = cri.tom;
    cri_estado.escala = cri.esc;
    for (t = 0; t < NPART; t++) {
        trk[t].p[P_ROOT] = cri.tom;
        trk[t].p[P_SCALE] = cri.esc;
    }
}
/* VARIA em JUNTO, uma tecla: baixo, acorde e solo vão atrás dela, na primeira casa que ainda não começou, e assim ficam nas voltas seguintes.
 * junto: outra ainda está apertada (é um acorde) */
CRI void cri_recebe(uint32_t nota, uint32_t junto)
{
    uint32_t casa = cri_casa(), c = (cri.pos + 1u) / casa + 1u, v = cri_livre(), t;
    if (c >= CV / casa) {                                                       /* a primeira da volta que vem: daqui até lá, só o baixo que já aponta para ela */
        c = 0;
        if (v && v < CV - 4u)
            v = CV - 4u;
    }
    if (!junto || c != cri.casa)
        cri.nusr[c] = 0;
    cri.casa = (uint8_t)c;
    if (cri.nusr[c] < 4u)
        cri.usr[c][cri.nusr[c]++] = (uint8_t)nota;
    if (c || !v)
        cri_harmonia(c);
    for (t = 0; t < NPART; t++)
        cri_escreve(t, v, CV);
}
CRI int cri_minha_a(uint32_t t)                                                 /* a faixa t ainda recebe notas da pessoa? Travada com SEL, não */
{
    if (!(cri_estado.trava >> t & 1u) && cri_soma(trk[t].step) != cri.h[t])
        cri_dela(1u << t);
    return !((cri_estado.trava & ~cri_estado.sua) >> t & 1u);
}
/* a nota i das que esperam entra na lista e nos passos da faixa dela. Das outras faixas nada muda */
__attribute__((noinline)) CRI void cri_fica(uint32_t i)
{
    cri_minha_t m = cri_p[i];
    uint32_t t = m.lugar >> 6, k, j, n = CV, ac = (cri_pa[i] << 2 | t) + 1u, junto = ac == cri_pa[CRI_NP];                 /* (cri_pa[CRI_NP]: a última que ficou; outra igual é do mesmo acorde) */
    step_t b[CRI_P];
    for (cri_pn--, k = i; k < cri_pn; k++)
        cri_p[k] = cri_p[k + 1u], cri_pa[k] = cri_pa[k + 1u];
    if (!cri_minha_a(t))
        return;
    cri_pa[CRI_NP] = ac;
    if (cri_varia == VA_JUNTO && t < NPART) {                                   /* perto do que ela tocou, na escala e no ritmo da faixa */
        k = m.lugar & 63u;
        m.nota = (uint8_t)cri_perto(cri.casas[k / cri_casa()].masc, m.nota);
        if (trk[t].step[k].time != ST_NOTE)
            m.lugar &= (uint8_t)~1u;
    }
    if (t < NPART)
        m.nota = (uint8_t)clamp(m.nota - 12 * cri_estado.oit[t], 0, 127);
    if (cri_estado.sua >> t & 1u) {                                             /* a faixa é da pessoa: a nota soma aos passos dela, e EDIT + OCT- desfaz, */
        k = trk_len(&trk[t]);                                                   /* uma volta por vez (o LEN dela pode ser outro) */
        n = k < n ? k : n;
        if (trk[t].p[P_SDIV] != 2)
            return;
        m.lugar = (uint8_t)((m.lugar & 63u) % n | t << 6);
        undo_mark(&trk[t], 0x40000003u | (uint32_t)cri.volta << 2);
        cri_estado.nova = 1;
        goto soma;
    }
    for (k = j = 0; j < cri_mn; j++)                                            /* saem as dela que estavam debaixo desta (no tambor, só a mesma peça) */
        if (cri_m[j].lugar >> 6 != t || (t < NPART ? junto || (uint32_t)(cri_m[j].lugar - m.lugar) >= m.dura : cri_m[j].lugar != m.lugar || cri_m[j].nota != m.nota))
            cri_m[k++] = cri_m[j];
    if (k == CRI_NM)                                                            /* cheia: sai a mais antiga */
        for (k = 0; k + 1u < CRI_NM; k++)
            cri_m[k] = cri_m[k + 1u];
    cri_m[k] = m;
    cri_mn = (uint8_t)(k + 1u);
soma:
    memcpy(b, trk[t].step, sizeof b);
    cri_soma_minha(&m, b, 0, n, junto);
    fm1_irq_off();
    memcpy(trk[t].step, b, sizeof b);
    fm1_irq_on();
    if (!(cri_estado.sua >> t & 1u))
        cri.h[t] = cri_soma(b);
    cri_estado.mudou++;
}
CRI void cri_teclas(uint32_t toca)                                              /* cri_quadro: as teclas que chegaram, e as que já podem ficar */
{
    uint32_t e, i, d;
    while (cri_ar != cri_aw) {
        e = cri_anel[cri_ar++ % NELEM(cri_anel)];
        d = ((e >> 8 & 63u) + CV - cri.pos) % CV;                               /* o passo dela em relação ao de agora */
        d = cri.ult + d - (d >= CV / 2u ? CV : 0u);
        for (i = 0; i < cri_pn && (cri_p[i].dura || cri_p[i].nota != (e & 127u)); i++)
            ;
        if (!(e & 128u)) {
            if (i < cri_pn)
                cri_p[i].dura = (uint8_t)clamp((int32_t)(d - cri_pa[i]), 1, 16);
        } else if (cri_pn < CRI_NP) {
            if (cri_varia == VA_JUNTO && e >> 14 < NPART) {
                for (i = 0; i < cri_pn && cri_p[i].dura; i++)                   /* (outra ainda apertada: é um acorde) */
                    ;
                cri_recebe(e & 127u, i < cri_pn);
            }
            cri_p[cri_pn].lugar = (uint8_t)(e >> 8);
            cri_p[cri_pn].nota = (uint8_t)(e & 127u);
            cri_p[cri_pn].dura = e >> 14 == TRK_DRUM;
            cri_p[cri_pn].vel = (uint8_t)(e >> 14 == TRK_DRUM ? toc_lvl() : toc_vel(toc_lvl()));
            cri_pa[cri_pn++] = d;
        }
    }
    for (i = 0; i < cri_pn;) {                                                  /* solta, e o passo já passou (senão ela soaria duas vezes) */
        if (!cri_p[i].dura && (!toca || (int32_t)(cri.ult - cri_pa[i]) >= 16))
            cri_p[i].dura = (uint8_t)clamp((int32_t)(cri.ult - cri_pa[i]), 1, 16);
        if (cri_p[i].dura && (!toca || (int32_t)(cri.ult - cri_pa[i]) > 0))
            cri_fica(i);
        else
            i++;
    }
}
CRI int cri_tira(uint32_t t)                                                    /* EDIT + OCT-: as notas da pessoa saem da faixa t. 1: havia */
{
    uint32_t i, n = 0;
    if (!cri_estado.ligado || !cri_minha_a(t) || cri_estado.trava >> t & 1u)
        return 0;
    for (i = 0; i < cri_mn; i++)
        if (cri_m[i].lugar >> 6 != t)
            cri_m[n++] = cri_m[i];
    if (n == cri_mn)
        return 0;
    cri_mn = (uint8_t)n;
    cri_escreve(t, 0, CV);
    if (cri_varia == VA_JUNTO)
        cri_esquece();
    cri_estado.mudou++;
    return 1;
}
POR_NOTA static int cri_quer(const track_t *t)                                  /* a tecla tocada agora fica na faixa? */
{
    uint32_t i = trk_index(t);
    return cri_estado.ligado && song.playing && !(((cri_estado.trava & ~cri_estado.sua) | song.rec) >> i & 1u) && (i >= NPART || !t->p[P_AMODE]);
}
/* seq.c input_on, input_off e drum_input, na interrupção do som: a tecla soa como sempre; com a música do criador tocando, ela também vai
 * para a fila, com o passo mais perto. Não fica: faixa travada, gravando, ou com o ARP ligado */
POR_NOTA static int cri_tecla(const track_t *t, uint32_t nota, uint32_t on)
{
    uint32_t i = trk_index(t), q;
    if (!cri_quer(t) || (uint8_t)(cri_aw - cri_ar) >= NELEM(cri_anel))
        return 0;
    q = (clk_beat * 4u + (clk_pos + BEAT_U / 8u) / (BEAT_U / 4u)) % cri.n;
    cri_anel[cri_aw % NELEM(cri_anel)] = (uint16_t)(nota | on << 7 | q << 8 | i << 14);
    RING_PUBLISH();
    cri_aw++;
    return 0;
}

/* ---- por fora */
static const char *cri_nome(uint32_t e)
{
    const char *s = CRI_NOME;
    for (e %= CRI_N; e--; s++)
        while (*s)
            s++;
    return s;
}
CRI void cri_abre(void) { cri_estado.havia = (uint8_t)!project_empty(); }
__attribute__((noinline)) CRI void cri_leva(void *a, void *b, uint32_t n, uint32_t volta) { memcpy(volta ? a : b, volta ? b : a, n); }
CRI void cri_guarda(uint32_t volta)                                             /* a música de antes: guarda (0) ou devolve (1) */
{
    uint32_t t;
#define CRI_LEVA(a, b) cri_leva(&(a), &cri_antes.b, sizeof(a), volta)
    CRI_LEVA(song.g, g);
    CRI_LEVA(drum_tune, tune);
    CRI_LEVA(drum_dec, dec);
    CRI_LEVA(cri, cri);
    CRI_LEVA(cri_estado, estado);
    CRI_LEVA(cri_m, m);
    CRI_LEVA(cri_mn, mn);
    for (t = 0; t < NTRK; t++) {
        track_t *f = &trk[t];
        uint8_t e = f->engine;                                                  /* (o motor que soa troca sozinho: voice.c engine_block) */
        cri_leva(f, cri_antes.t[t].som, CRI_SOM_N, volta);
        cri_leva(f->step, cri_antes.t[t].notas, CRI_NOTAS_N, volta);
        if (volta) {
            f->engine = e;
            f->lk_n = 0;
            fm6_track_loaded(f);
        }
    }
}
CRI void cri_para(void)
{
    if (!cri_estado.ligado)
        return;
    cri_completa();
    for (uint32_t t = 0; t < NTRK; t++)
        cri.hf[t] = cri_soma(trk[t].step);
    cri_estado.ligado = 0;
    cri_estado.pronta = 1;
    cri_estado.mudou++;
}
__attribute__((noinline)) CRI int cri_retoma(void)
{
    uint32_t t, abs, novas = 0;
    for (t = 0; t < NTRK; t++)
        novas += cri_soma(trk[t].step) != cri.hf[t];
    if (!cri_estado.pronta || novas == NTRK)
        return 0;                                                               /* (as quatro mudaram: um projeto aberto, uma parte, a música apagada) */
    for (t = 0; t < NTRK; t++) {
        if (cri_soma(trk[t].step) != cri.h[t])
            cri_dela(1u << t);
        if (t < NPART && (trk[t].eng_req != cri.mot[t] || trk[t].preset != cri.pre[t]))
            cri_acha(t);
        cri_anota(t);                                                           /* (som e efeitos como a pessoa deixou) */
    }
    fm1_irq_off();
    cri.tocava = song.playing && !transport_req;
    abs = clk_beat * 4u + clk_pos / (BEAT_U / 4u);
    cri_ar = cri_aw;
    fm1_irq_on();
    cri.ult = abs;
    cri.base = cri.escrita - abs / CV;                                          /* a volta que está nas faixas é a que toca agora */
    cri_pn = 0;
    cri_estado.pronta = 0;
    cri_estado.ligado = cri_estado.nova = 1;
    cri_esperando();
    return 1;
}
static uint8_t cri_quieto;                 /* 1: cri_comeca só deixa a música pronta nas faixas, sem PLAY */
CRI void cri_esquece_undo(void) { undo.valid = undo.undone = undo_i = undo_n = 0; }
CRI int cri_desfaz(void)
{
    uint32_t t;
    if (!cri_estado.desfaz)
        return 0;
    if (!cri_quieto)
        cri_esquece_undo();                                                     /* (o desfazer era da música do criador) */
    transport_req = 2;
    panic_req = (1u << NTRK) - 1u;
    fm1_irq_off();
    for (t = 0; t < NPART; t++)
        sound_change(&trk[t]);
    cri_guarda(1);
    cri_estado.desfaz = 0;
    fm1_irq_on();
    sync_reload = 1;
    ui.force = 1;
    return 1;
}
/* uma faixa travada entra numa música de outro compasso: 16 -> 14, cada compasso perde os dois últimos passos, e eles vão para o fim do padrão
 * (56 a 63), que o 7/8 não toca; 14 -> 16, voltam de lá. Nada se perde, e as quatro faixas viram o compasso juntas. O LEN acompanha, se for
 * de compassos inteiros; em outro ritmo (DIV) a faixa já andava sozinha, e fica como está. Os dados já são os do estilo novo */
CRI void cri_compasso(track_t *f)
{
    step_t b[CRI_P];
    int8_t m[CRI_P];
    uint8_t c[CRI_P], de[CRI_P];
    uint32_t i, j, velho = 30u - CB, len = trk_len(f), nossa = cri_soma(f->step) == cri.h[trk_index(f)];
    if (f->p[P_SDIV] != 2 || len % velho)
        return;
    memcpy(b, f->step, sizeof b);
    memcpy(m, f->micro, sizeof m);
    for (i = 0; i < CRI_P; i++) {
        c[i] = (uint8_t)step_fill(f, i);
        j = i & 15u;
        j = j < 14u ? (i >> 4) * 14u + j : 56u + (i >> 4) * 2u + j - 14u;       /* o passo i do 4/4 mora em j no 7/8 */
        if (CB == 14u)
            de[j] = (uint8_t)i;
        else
            de[i] = (uint8_t)j;
    }
    fm1_irq_off();
    for (i = 0; i < CRI_P; i++) {
        f->step[i] = b[de[i]];
        f->micro[i] = m[de[i]];
        step_fill_set(f, i, c[de[i]]);
    }
    for (j = 0; j < NLOCK; j++)
        for (i = 0; i < CRI_P; i++)
            if (f->lock[j].step == de[i]) {
                f->lock[j].step = (uint8_t)i;
                break;
            }
    f->p[P_SLEN] = (int16_t)(len / velho * CB);
    fm1_irq_on();
    if (nossa)
        cri.h[trk_index(f)] = cri_soma(f->step);
}
CRI int cri_comeca(uint32_t estilo, uint32_t sem)
{
    uint32_t t, i, n, x, tr = cri_estado.ligado ? cri_estado.trava : 0u, mel = tr & 7u, casa0 = cri_estado.ligado ? cri_casa() : 0u, comp0 = cri.comp, lig = cri_estado.ligado;
    uint8_t l[8];
    const uint8_t *p;
#define SO(q) cri_sorte(cri.sem, (q))
    if (song.playing && arrangement_enabled)
        return 0;
    arrangement_enabled = 0;
    chain_n = song.rec = rec_wait = 0;
    if (!lig || cri_mn || cri_estado.nova) {                                    /* a música de antes, ou a do criador com coisas da pessoa: os locks em vigor voltam à base primeiro */
        cri_para();
        fm1_irq_off();
        for (t = 0; t < NTRK; t++)
            locks_restore(&trk[t]);
        cri_guarda(0);
        fm1_irq_on();
        cri_estado.desfaz = 1;
        cri_estado.nova = cri_estado.pronta = 0;
        if (lig || !cri_quieto)
            cri_esquece_undo();                                                 /* (era da música de antes; só preparada, em PLAY) */
        if (!lig) {
            cri_estado.sua = 0;
            memset(&cri, 0, sizeof cri);
        }
    }
    if (!sem)
        sem = (fm1_ticks() ^ fm1_ms * 40503u) % 65535u + 1u;                    /* (curta, para caber na tela e dar para anotar) */
    n = cri_estado.estilo;
    cri_estado.estilo = (uint8_t)(estilo % CRI_N);
    x = cri_estado.estilo;
    if (x == CRI_VOZ) {                                                         /* CANTAR: o número escolhe em que estilo ela canta */
        enum { LALA, CANCAO, SOUL, TRIBO, RAP, LATINO, SOLTO };                 /* (canta_silaba) */
        static const uint8_t BASE[12][2] = {{CRI_HOUSE, SOUL | LALA << 4}, {CRI_BOSSA, LALA | CANCAO << 4}, {CRI_HIP_HOP, RAP | SOUL << 4}, {CRI_DNB, SOUL | TRIBO << 4},
                                            {CRI_LOFI, SOUL | LALA << 4}, {CRI_SAMBA, TRIBO | LALA << 4}, {CRI_REGGAE, CANCAO | SOUL << 4}, {CRI_SYNTH_POP, SOLTO | CANCAO << 4},
                                            {CRI_MPB, CANCAO | LALA << 4}, {CRI_DISCO, SOUL | LALA << 4}, {CRI_POP_ROCK, CANCAO | SOLTO << 4}, {CRI_REGGAETON, LATINO | RAP << 4}};
        const uint8_t *q = BASE[cri_sorte(sem, 914) % 12u];
        x = q[0];
        cri.jeito = q[1];
        if (!(tr & 4u) && !cri_canta(2)) {
            set_engine_of(&trk[2], 5u);
            fm1_irq_off();
            apply_preset_to(&trk[2], 12u);
            fm1_irq_on();
        }
    } else if (!(tr & 4u) && x != n && cri_canta(2))                        /* outro estilo: volta o solo dele */
        trk[2].p[P_E1] = 0;
    cri.f = &CRI_F[x == CRI_ANIME && cri_sorte(sem, 912) & 1u ? CRI_N - 1u : x];      /* (o ANIME tem duas versões: a calma vem depois da lista) */
    cri.comp = CF->marcas & CM_SETE ? 14u : 16u;
    cri.n = cri_estado.n = (uint8_t)(4u * CB);
    for (t = 0; t < NTRK; t++)
        if (tr >> t & 1u && comp0 != CB)
            cri_compasso(&trk[t]);
    cri_estado.semente = cri.sem = sem;
    cri_estado.trava = (uint8_t)tr;
    cri_estado.sua &= (uint8_t)tr;
    cri_estado.volta = 0;
    memset(cri_estado.oit, 0, sizeof cri_estado.oit);
    cri.escrita = cri.volta = 0;
    cri.arc = cri_varia < VA_MEDIO;                                             /* (a volta 0 é a entrada, sem todo mundo: parada, começa da seguinte) */
    cri.pos = cri.resto = cri.tocava = cri.des_ok = 0;
    cri.preso = cri.preso && mel;
    cri.base = 0;
    cri.ult = 0;
    cri.fim = -1;
    cri_ar = cri_aw;
    cri_mn = cri_pn = 0;
    /* a semente escolhe tudo. Com uma faixa travada, o andamento fica; com uma melodia travada, o tom e a harmonia também */
    if (!tr) {
        song.g[G_BPM] = (int16_t)(CF->bpm[0] + SO(904) % CF->bpm[1]);
        song.g[G_SWING] = (int16_t)(CF->swing[0] + SO(905) % CF->swing[1]);
    }
    cri.arco = SO(907) & 3u;
    cri.comeco = SO(908) & 3u;
    cri.cedo = (uint8_t)(SO(913) % 100u);
    cri.dens = (uint8_t)(SO(909) % 3u);
    cri.ordem = CF->ordem & 63u;
    if (SO(911) % 100u >= 70u)                                                  /* (a segunda entra primeiro) */
        cri.ordem = (uint8_t)((cri.ordem >> 2 & 3u) | (cri.ordem & 3u) << 2 | (cri.ordem & 48u));
    if (!mel) {
        static const int8_t ALTO[5] = {-3, 0, 0, 2, 4}, TONS[8] = {0, 2, 10, 3, 9, 5, 7, 1};
        cri.semH = SO(900);
        cri.tom = (uint8_t)((CF->tom + TONS[SO(901) & 7u]) % 12);
        p = cri_lista(LI_ESC, &n);
        cri.esc = p[cri_pesa(n, SO(902), 60)];
        p = cri_lista(LI_AC, &n);
        cri.ac = p[cri_pesa(n, SO(903), 55)];
        cri.gira = CF->marcas & CM_GIRA && SO(906) & 1u ? 8u : 0u;
        cri.alto = ALTO[SO(910) % 5u];
        cri_progressao(0);
        cri_progressao(1);
    }
    if (!mel || casa0 != cri_casa())
        memset(cri.nusr, 0, sizeof cri.nusr);
    /* os sons: o solo nunca sai com a mesma cor do acorde */
    for (t = 0; t < NTRK; t++)
        if (!(tr >> t & 1u)) {
            cri.semF[t] = SO(1000u + t);
            cri.ideia[t] = 0;
        }
    for (t = 0; t < 2u; t++)
        if (!(tr >> t & 1u)) {
            cri_som_ref(t, 0, &n);
            cri.ref[t] = (uint8_t)cri_pesa(n, SO(930u + t), 34);
            cri.som[t] = *cri_som_ref(t, cri.ref[t], &n);
        }
    if (!(tr & 4u)) {
        cri_som_ref(2, 0, &n);
        for (t = 0; t < 2u; t++) {
            for (i = x = 0; i < n; i++) {
                uint32_t q, s = *cri_som_ref(2, i, &q);
                if (s != cri.som[1] && (t || cri_cor(s) != cri_cor(cri.som[1])))
                    l[x++] = (uint8_t)i;
            }
            if (x)
                break;
        }
        cri.ref[2] = x ? l[cri_pesa(x, SO(932), 34)] : 0u;
        cri.som[2] = *cri_som_ref(2, cri.ref[2], &n);
    }
    cri_lista(LI_KITS, &n);
    if (!(tr & 8u)) {
        cri.ref[3] = (uint8_t)cri_pesa(n / 2u, SO(933), 45);
        TDRUM->p[P_E0] = cri_lista(LI_KITS, &n)[2u * cri.ref[3]];               /* (antes de escrever: o kit diz onde cada peça mora) */
    }
    /* os passos */
    cri_prepara();
    fm1_irq_off();
    for (t = 0; t < NTRK; t++)
        if (!(tr >> t & 1u)) {
            steps_clear(&trk[t]);
            for (i = 0; i < CRI_P; i++)
                trk[t].micro[i] = (int8_t)((int32_t)((CF->micro[i >> 1 & 1u] >> 4u * (i & 1u) & 15u) ^ 8u) - 8);
            trk[t].p[P_SLEN] = (int16_t)CV;
            trk[t].p[P_SDIV] = 2;
            trk[t].p[P_SSWING] = trk[t].p[P_MUTE] = trk[t].p[P_TFLT] = trk[t].p[P_ITYPE] = trk[t].p[P_CHORD] = 0;
            trk[t].p[P_AMODE] = trk[t].p[P_AHOLD] = 0;
            cri.h[t] = cri_soma(trk[t].step);
        }
    fm1_irq_on();
    cri_todas(0, CV);
    /* os sons, os efeitos e o resto da mesa */
    for (t = 0; t < NPART; t++)
        if (!(tr >> t & 1u)) {
            memset(cri.fx[t], 0, sizeof cri.fx[t]);
            for (i = 0; t && i < 2u; i++) {
                x = CF->fx[2u * t - 2u + i];
                cri.fx[t][3u - i] = (uint8_t)(x ? clamp((int32_t)(x + SO(920u + 2u * t + i) % 21u) - 10, 0, 110) : 0);
            }
            memcpy(cri.fx0[t], cri.fx[t], sizeof cri.fx[t]);
            if (cri_canta(t))                                                   /* quem canta segue cantando, com outra letra */
                cri_canta_muda(t, 1), cri_acha(t), cri_veste(t, 0);
            else
                cri_poe_som(t);
        }
    if (!(tr & 8u)) {
        static const uint8_t MESA[] = {G_DUCK, G_DTIME, G_DFDBK, G_DRREV, G_DRDLY, G_TXSRC, G_TXLVL, G_DUST, G_FILT};
        for (i = 0; i < sizeof MESA; i++)
            song.g[MESA[i]] = GP[MESA[i]].def;
        for (p = cri_lista(LI_G, &n); n; n -= 2u, p += 2)
            song.g[p[0]] = p[1];
        memset(drum_tune, 0, sizeof drum_tune);
        memset(drum_dec, 0, sizeof drum_dec);
        drum_mute = 0;
        cri_poe_som(3);
    }
    song.solo = 0;
    cri_mostra();
    cri_estado.mudou++;
    cri_estado.ligado = 1;
    if (!cri_quieto)
        transport_req = 1;                                                      /* PLAY, do começo */
    ui.force = 1;
    return 1;
}
/* a música que ele deixou pronta ainda é só dele: ninguém tocou, travou, editou nem gravou (tela_criador.c: só assim HOME a tira) */
CRI int cri_intacta(void)
{
    uint32_t t;
    for (t = 0; t < NTRK; t++)
        if (cri_soma(trk[t].step) != cri.h[t])
            return 0;
    return cri_quieto && !cri_estado.trava && !song.playing;
}
CRI void cri_trava(uint32_t t)
{
    if (t >= NTRK || !cri_estado.ligado)
        return;
    if (cri_estado.sua >> t & 1u)                                               /* devolve ao criador uma faixa mexida: EDIT + OCT- a traz de volta */
        undo_mark(&trk[t], (undo_sess += 4u) | 3u);
    cri_estado.sua &= (uint8_t)~(1u << t);
    cri_estado.trava ^= (uint8_t)(1u << t);
    if (!(cri_estado.trava >> t & 1u)) {
        cri.h[t] = cri_soma(trk[t].step);
        cri_refaz(t);
    }
    cri_esperando();
}
CRI void cri_outra(uint32_t t)
{
    if (t >= NTRK || !cri_estado.ligado)
        return;
    cri.semF[t] = cri_sorte(cri.semF[t], 2001);
    cri_canta_muda(t, 1);
    cri_refaz(t);
    cri_esperando();
}
CRI void cri_troca(uint32_t t, int32_t passo)
{
    uint32_t n;
    if (t >= NTRK || !cri_estado.ligado)
        return;
    if (t < NPART)
        cri_som_ref(t, 0, &n);
    else {
        cri_lista(LI_KITS, &n);
        n /= 2u;
    }
    cri.ref[t] = (uint8_t)((cri.ref[t] % n + (passo < 0 ? n - 1u : 1u)) % n);
    cri_poe_som(t);
    cri_refaz(t);
    cri_esperando();
    ui.force = 1;
}
CRI void cri_oitava_da(uint32_t t, int32_t d)                                    /* a faixa t uma oitava acima ou abaixo, já do próximo passo em diante */
{
    cri_estado.oit[t] = (int8_t)clamp(cri_estado.oit[t] + d, -2, 2);
    cri_escreve(t, cri_livre(), CV);
    cri_esperando();
}
CRI void cri_tom(uint32_t tom)
{
    uint32_t t;
    if (!cri_estado.ligado)
        return;
    for (t = 0; t < cri_mn; t++)                                                /* as notas da pessoa vão junto, pelo caminho mais curto */
        if (cri_m[t].lugar >> 6 < NPART)
            cri_m[t].nota = (uint8_t)clamp(cri_m[t].nota + (int32_t)((tom + 18u - cri.tom) % 12u) - 6, 0, 127);
    cri.tom = (uint8_t)tom;
    cri.preso = 1;
    cri_harmonia(0);
    cri_mostra();
    for (t = 0; t < NPART; t++)
        cri_escreve(t, cri_livre(), CV);
    cri_esperando();
}
CRI void cri_esquece(void)
{
    memset(cri.nusr, 0, sizeof cri.nusr);
    cri_harmonia(0);
    for (uint32_t t = 0; t < NPART; t++)
        cri_escreve(t, cri_livre(), CV);
    cri_esperando();
}
CRI void cri_varia_gira(int32_t d)                                              /* KNOB 3 */
{
    uint32_t antes = cri_varia;
    cri_varia = (uint8_t)clamp(cri_varia + d, 0, VA_N - 1);
    if (antes == VA_JUNTO && cri_varia != antes && cri_estado.ligado)
        cri_esquece();                                                          /* a harmonia volta a ser a do estilo */
}

__attribute__((noinline)) CRI void cri_quadro(void)
{
    uint32_t abs, toca, i, novo = 0;
    if (!cri_estado.ligado)
        return;
    fm1_irq_off();
    toca = song.playing && !transport_req;
    abs = clk_beat * 4u + clk_pos / (BEAT_U / 4u);
    fm1_irq_on();
    if (song.playing && cri_quieto && !cri_estado.sua)
        cri_esquece_undo();
    if (song.playing)
        cri_quieto = 0;                                                         /* (tocou, por qualquer caminho: a música é da pessoa) */
    cri_dela(song.rec & 15u);                                                   /* gravar por cima: a faixa é da pessoa */
    if (!toca || !cri.tocava || abs < cri.ult) {                                /* parou, ou o relógio recomeçou: a volta que está nas faixas inteira */
        if (cri.tocava || cri.resto) {
            cri_completa();
            cri.volta = cri.escrita;
        }
        cri.pos = 0;
        cri.base = cri.escrita;
        cri.tocava = (uint8_t)toca;
        if (!toca) {
            cri_teclas(0);
            cri_sons();
            return;
        }
    }
    cri.ult = abs;
    cri.volta = (uint16_t)(cri.base + abs / CV);
    cri.pos = (uint8_t)(abs % CV);
    if (cri.resto && cri.volta == cri.escrita && cri.pos)
        cri_completa();
    while (cri.volta > cri.escrita || (cri.volta == cri.escrita && cri.pos >= CV - 2u)) {
        cri.resto = 0;
        cri_evolui();
        cri.resto = 1;
        cri_todas(0, CV);
        novo = 1;
    }
    cri_sons();
    cri_teclas(1);
    cri_estado.passo = cri.pos;
    cri_estado.volta = cri.volta;
    if (cri.escrita == cri.volta) {                                             /* (nos dois últimos passos a casa já é a da volta seguinte) */
        const cri_casa_t *k = &cri.casas[cri.pos / cri_casa()];
        cri_estado.raiz = k->raiz;
        cri_estado.menor = cri_g(k->grau + 2u, k->esc) - cri_g(k->grau, k->esc) == 3;
    }
    if (novo)
        cri_esperando();
}
