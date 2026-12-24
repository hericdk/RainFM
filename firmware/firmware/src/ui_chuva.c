/* SPDX-License-Identifier: GPL-3.0-only */
/* chuvaFM: as telas. chuva_draw() é chamada por ui_draw() (ui_draw.c) uma vez por quadro: desenha a tela toda na folha
 * (tela.c) e devolve 1; onde ainda não há tela nova devolve 0 e vale a do Sloop.
 *
 * Uma tela = um desenho solto (as linhas 14 a 172) + o rodapé (174 a 239): o knob da vez grande à esquerda, os outros três
 * pequenos à direita, quatro traços em cima do nome. Em cima, no meio, as marcas das páginas da família.
 * Os desenhos: telas_motor.c (motores e instrumentos), telas_efeito.c (efeitos, movimento, notas), telas_estudio.c
 * (tocar, gravar, música, bateria, menu, camadas), tela_criador.c. Cada um lê trk[], song e ce. */

/* o que um desenho precisa saber neste quadro */
static struct {
    uint32_t t;                  /* ms desde que ligou: o relógio das animações */
    int32_t mexe;                /* a coluna do knob que está sendo girado (0..3), -1 nenhuma: só então entra o azul */
    uint32_t passo;              /* o passo que toca na faixa escolhida; parado, um passo que anda sozinho */
    int32_t pico;                /* o volume que a faixa escolhida fez agora, 0..255, caindo devagar */
    int32_t som[240];            /* a onda da saída agora, -256..256, da esquerda para a direita */
} ce;

static int32_t ce_q(const param_desc_t *d, int32_t v)           /* um valor na sua faixa: 0..256 */
{
    return d->max > d->min ? (v - d->min) * 256 / (d->max - d->min) : 0;
}
POR_NOTA static int32_t ce_p(uint32_t id)                                /* um parâmetro da faixa (os do motor têm a faixa do motor) */
{
    const track_t *t = par_trk(id);
    return ce_q(id >= P_E0 ? &ENGINES[t->eng_req % NENGINES]->edit[(id - P_E0) & 7u] : &TP[id], t->p[id]);
}
static int32_t ce_g(uint32_t id) { return ce_q(&GP[id], song.g[id]); }           /* um ajuste geral */

UI_SMALL static void ce_som(void)
{
    uint32_t w = scope_w, i;
    int32_t pico = 1200;
    for (i = 0; i < 240u; i++) {
        int32_t v = scope_buf[(w + SCOPE_N - 240u + i) & (SCOPE_N - 1u)];
        ce.som[i] = v;
        v = tl_abs(v);
        pico = v > pico ? v : pico;
    }
    for (i = 0; i < 240u; i++)
        ce.som[i] = ce.som[i] * 256 / pico;
}

/* ---- rodapé --- */
typedef struct {
    const char *nome;            /* em português, até 8 letras; 0 = coluna vazia */
    char v[16];                  /* o valor, já com a unidade se couber */
    int32_t q;                   /* 0..256, -1 = sem régua */
    uint8_t n, k;                /* lista de até 16 nomes: quantos e qual (n 0: régua) */
} rod_t;
static rod_t rod[4];
/* a legenda da FALA (0.5, etapa 11), escrita embaixo do rosto: cada sílaba entra à direita da anterior e some no tempo dela, sem esperar as
 * outras. O lugar de cada uma na linha não muda; é a linha inteira que anda, macia e só para a esquerda, para ficar no meio. Vazia, recomeça.
 * t0: quando a sílaba soou; t: até quando a tecla ficou; x: o lugar na linha; s: a sílaba, + 128: junto com a de antes, "+" (telas_motor.c fala_nota) */
#define FA_N 10u
#define FA_CHEIA 350u                                           /* ms inteira depois de soltar a tecla ... */
#define FA_SOME 250u                                            /* ... e sumindo: cinza, depois pontilhada */
static struct { uint32_t q, vez; int32_t x, alvo, fim; struct { uint32_t t0, t; int32_t x; uint8_t s, nota; } s[FA_N]; } fa;
#define ROD_MS 260u
#define ROD_ANDA 10
static struct { uint32_t t0; uint8_t ant, vez; uint8_t ult[NPAGES + 24u]; } rd;
static uint32_t rd_pag = 0xFFFFFFFFu;

UI_SMALL static int32_t rod_ex(int32_t u)                /* 0..256 -> 1 - 2^(-10 u), 0..256 */
{
    static const uint8_t E[17] = {0, 90, 148, 186, 211, 227, 237, 244, 248, 251, 253, 254, 255, 255, 255, 255, 255};
    int32_t i = u >> 4;
    return u >= 256 ? 256 : u <= 0 ? 0 : E[i] + (E[i + 1] - E[i]) * (u & 15) / 16;
}
static uint32_t rod_tom(int32_t al) { return al >= 240 ? T_B : al <= 16 ? T_P : T_F0 + (uint32_t)(al - 16) / 32u; }
UI_SMALL static void rod_grande(uint32_t k, int32_t dx, int32_t al, int32_t lv)
{
    uint32_t c = rod_tom(al);
    const char *p;
    int32_t z = 4;
    if (c == T_P || !rod[k].nome)
        return;
    tl_alto(rod[k].nome, 6 + dx, 183, c, 0);
    while (z > 1 && tl_larg(rod[k].v, z) > lv)
        z--;
    for (p = rod[k].v; *p; p++)                                 /* (o acento não encosta no nome) */
        if ((uint8_t)*p > 127u && z > 3)
            z = 3;
    if (z > 1)
        tl_g(rod[k].v, 6 + dx, 230 - 7 * z, c, z, 0);
    else
        tl_alto(rod[k].v, 6 + dx, 212, c, 0);
}
UI_SMALL static void rod_peq(uint32_t k, int32_t y, int32_t dx, int32_t al)
{
    uint32_t c = rod_tom(al);
    if (c == T_P || !rod[k].nome)
        return;
    tl_alto(rod[k].nome, 132 + dx, y, c, 0);
    tl_alto(rod[k].v, 236 + dx, y, c, 2);
}
UI_SMALL static int32_t rod_y(uint32_t k, uint32_t g)    /* a linha do pequeno k quando o grande é g */
{
    uint32_t z, n = 0, p = 0;
    for (z = 0; z < 4u; z++)
        if (rod[z].nome && z != g) {
            if (z < k)
                p++;
            n++;
        }
    return 240 - (int32_t)n * 19 + (int32_t)p * 19;
}
/* pag: um número próprio da tela (as de PAGES usam o seu; as outras, NPAGES + algo até 23): lembra o último knob */
UI_SMALL static void rodape(uint32_t pag)
{
    uint32_t k, n = 0, i, d;
    int32_t lv, u;
    tl_r(0, 174, 240, 66, T_P);
    for (k = 0; k < 4u; k++)
        n += rod[k].nome != 0;
    if (!n)
        return;
    i = rd.ult[pag % sizeof rd.ult] & 3u;
    if (ce.mexe >= 0 && rod[ce.mexe].nome)
        i = (uint32_t)ce.mexe;
    while (!rod[i].nome)
        i = (i + 1u) & 3u;
    if (pag != rd_pag || !rod[rd.ant].nome)
        rd_pag = pag, rd.ant = rd.vez = (uint8_t)i;
    if (i != rd.vez)
        rd.ant = rd.vez, rd.vez = (uint8_t)i, rd.t0 = ce.t;
    rd.ult[pag % sizeof rd.ult] = (uint8_t)i;
    d = ce.t - rd.t0;
    if (d >= ROD_MS)
        rd.ant = (uint8_t)i, d = ROD_MS;
    lv = n > 1u ? 112 : 228;
    if (n > 1u) {
        for (k = 0; k < 4u; k++)                                /* (cada traço no lugar do seu knob, mesmo se falta um antes) */
            if (rod[k].nome)
                tl_r(6 + (int32_t)k * 9, 177, 7, 2, k == i ? T_B : T_CZ);
    }
    u = (int32_t)(d * 256u / ROD_MS);                           /* 0..256 da troca toda */
    if (rd.ant == i)
        rod_grande(i, 0, 256, lv);
    else if (u < 102) {                                         /* os dois que trocam saem (40 % do tempo) ... */
        int32_t s = u * 256 / 102;
        rod_grande(rd.ant, -ROD_ANDA * s / 256, 256 - s, lv);
        rod_peq(i, rod_y(i, rd.ant), ROD_ANDA * s / 256, 256 - s);
    } else {                                                    /* ... e entram, cada um no lugar do outro */
        int32_t e = (u - 102) * 256 / 154, f = ROD_ANDA * (256 - rod_ex(e)) / 256, al = e * 3 / 2;
        rod_grande(i, -f, al, lv);
        rod_peq(rd.ant, rod_y(rd.ant, i), f, al);
    }
    for (k = 0; k < 4u; k++)
        if (rod[k].nome && k != i && k != rd.ant) {             /* os outros dois deslizam na vertical */
            int32_t a = rod_y(k, rd.ant), b = rod_y(k, i);
            rod_peq(k, a + (b - a) * rod_ex(u) / 256, 0, 256);
        }
    if (rod[i].n) {                                             /* lista curta: um ponto por nome */
        int32_t p = rod[i].n > 1u ? (lv - 8) / (rod[i].n - 1) : 0;
        p = p > 11 ? 11 : p;
        for (k = 0; k < rod[i].n; k++)
            if (k == rod[i].k)
                tl_disco(9 + (int32_t)k * p, 236, 3, T_A);
            else
                tl_r(8 + (int32_t)k * p, 235, 2, 2, T_B);
    } else if (rod[i].q >= 0) {
        tl_r(6, 236, lv - 4, 1, T_B);
        tl_r(6, 235, (lv - 4) * clamp(rod[i].q, 0, 256) / 256, 3, T_A);
    }
}
static void rod_zera(void) { memset(rod, 0, sizeof rod); }
UI_SMALL static void rod_texto(uint32_t k, const char *nome, const char *v)      /* sem régua */
{
    rod[k].nome = nome;
    str_cpy(rod[k].v, v, sizeof rod[k].v);
    rod[k].q = -1;
    rod[k].n = 0;
}
UI_SMALL static void rod_num(uint32_t k, const char *nome, int32_t v, int32_t min, int32_t max)
{
    char b[12];
    fmt_int(b, v);
    rod_texto(k, nome, b);
    rod[k].q = max > min ? (v - min) * 256 / (max - min) : 0;
}
/* os valores curtos do Sloop em português: pares "era\0fica\0". Só em listas de nomes; os nomes próprios (DORIAN, USR1...) ficam */
static const char PT_VALOR[] =
    "OFF\0NÃO\0" "DESLIG\0DESLIGADA\0" "ON\0SIM\0" "TRI\0TRIÂNGULO\0" "SAW\0SERRA\0" "SQR\0QUADRADA\0" "RAIN\0CHUVA\0"
    "VINYL\0VINIL\0" "TAPE\0FITA\0" "RADIO\0RÁDIO\0"
    "NOTES\0NOTAS\0" "CLOCK\0RELÓGIO\0" "KEYS\0TECLAS\0" "SEQ\0PASSOS\0" "OUT\0MANDA\0" "NOTE\0NA NOTA\0"
    "FREE\0SOLTA\0" "BI\0DOIS\0" "UNI\0UM\0" "SOFT\0MACIA\0" "HARD\0DURA\0" "FOLD\0DOBRA\0" "CRUSH\0AMASSA\0"
    "PHASR\0FASE\0" "FLANG\0FLANGER\0" "CHOR\0CORO\0" "POLY\0VÁRIAS\0" "MONO\0UMA\0" "LEG\0LIGADA\0" "LAST\0ÚLTIMA\0"
    "LOW\0GRAVE\0" "HIGH\0AGUDA\0" "TIME\0TEMPO\0" "RATE\0VELOC\0" "ROT\0RODA\0" "REUSE\0REPETE\0" "MAJ\0MAIOR\0"
    "MIN\0MENOR\0" "HARM\0MEN HARM\0" "MEL\0MEN MELO\0" "PEN\0PENTA MA\0" "MPEN\0PENTA ME\0" "CHR\0TODAS\0"
    "WHOLE\0TONS\0" "TRIAD\0TRÍADE\0" "7TH\0SÉTIMA\0" "9TH\0NONA\0" "POWER\0QUINTA\0" "SUS4\0SUS 4\0" "SEL\0A FAIXA\0"
    "1BAR\0" "1 COMP\0" "2BAR\0" "2 COMP\0" "4BAR\0" "4 COMP\0"
    "INT\0FM-1\0" "WHITE\0BRANCAS\0" "SNAP\0ENCAIXA\0" "LP\0GRAVES\0" "BP\0MEIO\0" "HP\0AGUDOS\0" "SLOW\0DEVAGAR\0"
    "FAST\0RÁPIDO\0"
    "MUSET\0MUSETE\0" "S&H\0SORTEIO\0" "REC\0AO GRAVAR\0";
UI_SMALL static const char *pt_valor(const char *v)
{
    const char *p = PT_VALOR;
    while (*p) {
        const char *q = p + str_len(p) + 1u;
        if (str_eq(v, p))
            return q;
        p = q + str_len(q) + 1u;
    }
    return v;
}
UI_SMALL __attribute__((noinline)) static char *fala_texto(uint32_t s, char *b)
{
    uint32_t n = 0;
    if (s > 79u) {                                             /* o ABC: 80 + a letra */
        b[n++] = s < 106u ? (char)(s - 15u) : (char)0xC3;
        if (s > 105u)
            b[n++] = (char)0x87;                               /* Ç */
    } else if (s >> 3)
        b[n++] = " MLNSTRKXP"[s >> 3];
    if (s < 80u)
        b[n++] = "AEIOUAA"[s & 7u];
    if (s < 80u && (s & 7u) > 4u)
        b[n++] = (s & 1u) ? 'I' : 'U';
    b[n] = 0;
    return b + n;
}
UI_SMALL __attribute__((noinline)) static void fala_legenda(int32_t y, int32_t k)      /* na linha y, letra de tamanho k */
{
    uint32_t i, d;
    for (i = 0; fa.q && i < FA_N; i++) {
        char b[6] = "+", *p = b + (fa.s[i].s >> 7);
        int32_t x = 120 + ((fa.s[i].x * 256 + fa.x) * k >> 8);
        d = ce.t - fa.s[i].t;
        if (!fa.s[i].t0 || d >= FA_CHEIA + FA_SOME || x < 2)
            continue;
        fala_texto(fa.s[i].s & 127u, p);
        if (ce.t - fa.s[i].t0 < 45u)                            /* escrevendo: uma letra e, no quadro seguinte, o resto */
            b[1] = 0;
        tl_g(b, x, y, d < FA_CHEIA ? T_B : T_CZ, k, 0);
        if (d >= FA_CHEIA + FA_SOME / 2u)
            tl_rd(x, y, tl_larg(b, k) + k, 7 * k, T_P, 8);
    }
}
UI_SMALL static void rod_param(uint32_t k, const char *nome, const param_desc_t *d, int32_t v)
{
    char b[14];
    const char *un;
    uint32_t n;
    param_format(d, v, b, &un);
    n = str_len(b);
    if (un[0] && un[0] != '%' && d->fmt != F_STEPS && d->fmt != F_SEMI && n + str_len(un) < 7u)
        str_cpy(b + n, un, sizeof b - n);
    if (d == &VOZ_D[1] && v == FALA_ABC)
        str_cpy(b, "ABC", sizeof b);
#if CANTO
    else if (d == &VOZ_D[1] && v >= FALA_CANTO) {
        static const char J[7][9] = {"LALA", "CANÇÃO", "SOUL", "TRIBO", "RAP", "LATINO", "SOLTO"};
        str_cpy(b, J[(v - FALA_CANTO) >> 3], sizeof b);
        n = str_len(b), b[n] = ' ', b[n + 1u] = (char)('1' + (v & 7)), b[n + 2u] = 0;
    }
#endif
    else if (d == &VOZ_D[1] && v)                              /* a sílaba que LETRA prende */
        fala_texto(fala_silaba(TSOM->p, 0), b);
    else if ((d == &VOZ_D[1] || d == &VOZ_D[2]) && !v)
        str_cpy(b, abc_ligado(TSOM) ? "NORMAL" : "TECLA", sizeof b);
    rod_texto(k, nome, d->names || d->fmt == F_ONOFF || d->fmt == F_FILT ? pt_valor(b) : b);
    if ((d->fmt == F_ENUM || d->fmt == F_ONOFF) && d->max - d->min < 16) {
        rod[k].n = (uint8_t)(d->max - d->min + 1), rod[k].k = (uint8_t)(v - d->min);
        if (d->names == N_CD_INST)                                              /* os violões: três pontos, os que o KNOB 1 percorre */
            rod[k].n = 3, rod[k].k = (uint8_t)(v > 2 ? 2 : v);
        if (d->names == N_TRIO_WAVE && TSOM->preset == 9u)                      /* (ENSEMBLE: sem o chiado, 14 formas) */
            rod[k].n = 14, rod[k].k -= (uint8_t)(v > 6 ? 2 : 0);
    } else
        rod[k].q = ce_q(d, v);
}

#define PAG_AZUL 1                                              /* (0.5) 1: a marca da página com knob mudado fica azul */
/* as marcas das páginas, em cima no meio: n páginas, a k */
UI_SMALL static void paginas(uint32_t n, uint32_t k)
{
    int32_t x = 120 - (int32_t)(n * 9u + 9u) / 2, c;
    uint32_t j;
    uint8_t idx[16];
    pk_t b;
    if (n < 2u)
        return;
    b.de = 0;
    page_lista(cur_page()->fam, idx, &c);
    tl_r(x - 6, 0, (int32_t)n * 9 + 17, 13, T_P);
    for (j = 0; j < n; j++) {
        tl_r(x, 6, j == k ? 14 : 4, 4, PAG_AZUL && pag_mexida(idx[j], &b, 0) ? T_A : T_B);   /* (azul: a página tem knob mudado; a aberta é a larga) */
        x += j == k ? 18 : 9;
    }
}

/* ---- os nomes em português. Uma linha por página de PAGES (params.c), na mesma ordem: título e os quatro knobs */
static const char *const PT[NPAGES][5] = {
    {"ENV", "SOBE", "DESCE", "FICA", "SOME"},
    {"ENV 2", 0, "ALTURA", "FORMA", "RITMO"},
    {"LFO", "VELOC", "RITMO", "FORMA", "ENTRADA"},
    {"LFO 2", "INÍCIO", "COMEÇO", "LADOS", 0},
    {"LFO 3", "ALTURA", "BALANÇO", "FORMA", "VOLUME"},
    {"SOM DA BATERIA", "VOLUME", "SALA", "ECO", "FILTRO"},
    {"VCO", 0, 0, 0, 0},
    {"VCF", "FILTRO", "ASSOBIO", "ABRE", "ONDA"},
    {"DLY", "TEMPO", "REPETE", "BRILHO", "MISTURA"},
    {"ÓRBITA", "ESTILO", "PEDRAS", "REPETE", "ÓRBITA"},
    {"ECLIPSE", "POEIRA", "RESPIRO", "FILTRO", "ROLO"},
    {"EFEITOS", "SALA", "CORO", "ECO", "SUJEIRA"},
    {"SALA E CORO", "TAMANHO", "ABAFA", "GIRO", "VAIVÉM"},
    {"PEDAL", "TIPO", "A", "B", "C"},
    {"MISTURA", "MOLHADO", 0, 0, 0},
    {"TEXTURA", "FUNDO", "VOLUME", "COR", "MOVIMENTO"},
    {"FATIADOR", "MODO", "DESENHO", "FATIA", "FORÇA"},
    {"TOM", "TOM", "ESCALA", "GUIA", "ACORDE"},
    {"VCO", 0, 0, 0, 0},
    {"ACORDE", "SUBIR", "DEDILHA", "SUAVE", "VOZES"},
    {"SOM", 0, 0, 0, 0},
    {"SOM", 0, 0, 0, 0},
    {"FILTRO DO SOM", "TIPO", "CORTE", "ASSOBIO", "SEGUE"},
    {"DESLIZAR", 0, "DESLIZA", "MODO", "MANDA"},
    {"LARGURA E LADO", "VOZES", "LARGURA", "LADO", "CALAR"},
    {"MESA", "FAIXA 1", "FAIXA 2", "FAIXA 3", "BATERIA"},
    {"GERAL", "TEMPO", "SWING", "CLIQUE", "AFINA"},
    {"DUAS MÃOS", "LIGA", "ESQ", "DIR", "TECLA"},
    {"RELÓGIO", "RELÓGIO", "MANDA", "TEMPO", "CLIQUE"},
    {"MIDI: CANAIS", "FAIXA 1", "FAIXA 2", "FAIXA 3", "BATERIA"},
    {"MIDI: REGRAS", "ENTRA", "OUTROS", "SAI", "ENTORTA"},
    {"TOCAR DE FORA", "EFEITO", "TAMBOR", "REMOTO", "SUAVE"},
    {"PARTES", "PARTE", "APAGAR", "ABRIR", "GUARDAR"},
    {"MÚSICA", 0, 0, 0, 0},
    {"MEUS SONS", "GAVETA", "ABRIR", "APAGAR", "GUARDAR"},
    {"FERRAMENTAS", "LIMPAR", "ZERAR", 0, "NOVO"},
    {"ARPEJO", "MODO", "DIREÇÃO", "OITAVA", "RITMO"},
    {"ARPEJO 2", "TEMPO", "GATE", "SWING", "LOAD"},
    {"NOTAS", "NOTA", "ALTURA", "TAMANHO", "FORÇA"},
    {"NOTAS 2", "NOTA", "ALTURA", "TAMANHO", "FORÇA"},
    {"GRADE", 0, 0, 0, 0},
    {"GRADE 2", 0, 0, 0, 0},
    {"KIT", 0, 0, 0, 0},
    {"TAMBOR", 0, 0, 0, 0},
    {"PADRÃO", "TAMANHO", "RITMO", "SWING", "GATE"},
    {"NO TEMPO", "GRADE", "QUANTO", 0, 0},
    {"FAIXAS", 0, 0, 0, 0},
    {"SONS", 0, 0, 0, 0},
};
static const char *const PT_FAIXA[4] = {"FAIXA 1", "FAIXA 2", "FAIXA 3", "BATERIA"};
static const char *const PT_GRUPO[BK_N] = {"BAIXO", "TECLADO", "PAD", "SOLO", "SOPRO E METAL", "VOZ", "CORDA E SINO", "ACORDE", "EFEITO", "MEUS SONS"};   /* BK_* (ui.c) */

/* o nome do som da faixa c em b (13) */
UI_SMALL static void som_nome(uint32_t c, char *b)
{
    if (c == TRK_DRUM)
        str_cpy(b, DRUM_KIT_NAMES[drum_kit()], 13);
    else
        trk_short_name(c, b);
}
UI_SMALL static uint32_t som_banco(uint32_t c)            /* o lugar em BANK do som de fábrica da faixa; NBANK ou mais: som do usuário */
{
    uint32_t n = user_of(&trk[c]) < UP_SLOTS ? NBANK : fav_key_de(&trk[c]);      /* (o VIOLAO ACO, fora da lista, não tem lugar) */
    return n < NBANK ? n : NBANK;
}
UI_SMALL static uint32_t som_grupo(uint32_t c)            /* BK_* do som de fábrica da faixa; 99: som do usuário */
{
    uint32_t n = som_banco(c);
    return n < NBANK ? BANK[n].kind : 99u;
}

static void ce_nada(void) {}                    /* sem desenho próprio: ce_colunas */
UI_SMALL static void ce_colunas(void)                    /* os quatro knobs como colunas: o que falta desenhar usa isto */
{
    uint32_t k;
    for (k = 0; k < 4u; k++) {
        int32_t x = 14 + (int32_t)k * 56, h;
        if (!rod[k].nome)
            continue;
        h = rod[k].n > 1u ? 140 * rod[k].k / (rod[k].n - 1) : 140 * clamp(rod[k].q, 0, 256) / 256;
        tl_r(x, 28, 44, 1, T_B);
        tl_r(x, 168 - h, 44, h, (int32_t)k == ce.mexe ? T_A : T_B);
        tl_r(x, 168, 44, 1, T_B);
    }
}
#include "desenhos12.h"
#undef TSEL                      /* (0.5) as telas dos motores desenham o som que a página edita: na faixa dividida, o do lado escolhido */
#define TSEL TSOM
static uint8_t tc_voz;                                                         /* mt_le e dn_rosto: a faixa que canta, na janela do criador */
#include "telas_motor.c"
#undef TSEL
#define TSEL (&trk[song.sel])
#include "telas_efeito.c"
#include "telas_ritmo.c"
#include "telas_estudio.c"

typedef void (*cena_t)(void);
static const cena_t CENA[NPAGES] = {             /* a mesma ordem de PAGES; ce_nada = ce_colunas */
    ce_env, ce_env_dest, ce_lfo, ce_lfo, ce_lfo_dest, ce_bateria_envio, ce_motor, ce_filtro, ce_eco, ce_orbita, ce_mestre, ce_envios,
    ce_sala, ce_pedal, ce_pedal_mix, ce_textura, ce_fatiador,
    ce_tom, ce_motor, ce_acorde,
    ce_motor, ce_motor, ce_filtro_som, ce_vozes, ce_vozes2, ce_mesa, ce_geral,
    ce_maos,
    ce_relogio,
    ce_midi, ce_midi_regras, ce_midi3, ce_partes, ce_nada, ce_gavetas, ce_ferramentas, ce_arp, ce_arp2,
    ce_nada, ce_nada, ce_nada, ce_nada, ce_nada, ce_nada, ce_padrao, ce_tempo, ce_nada, ce_nada,
};

/* os quatro knobs de uma página comum, do jeito que page_desc (params.c) os dá */
UI_SMALL __attribute__((noinline)) static void rod_pagina(void)
{
    const page_t *pg = cur_page();
    uint32_t k;
    rod_zera();
    for (k = 0; k < 4u; k++) {
        int16_t *vp;
        const param_desc_t *d = page_desc(pg, k, &vp);
        const char *n = pg->scope == SC_ENGINE ? motor_nome(TSOM->eng_req % NENGINES, px_lado(pg, pg->id[k]) - P_E0) : PT[ui.page][1u + k];
        if (!d || !d->label || d->label[0] == '-' || !vp)
            continue;
        if (pg->id[k] >= P_IA && pg->id[k] <= P_IC)
            n = pedal_nome(d->label);
        if (d == &PXD[PX_ALADO - PX_AMODO])
            n = "LADO";
        if (pg->id[k] == PX_BRILHO && is_drum(TSEL))        /* (a bateria não tem envelope: a sala dela) */
            n = "SALA";
        if (pg->scope == SC_GLOBAL && (pg->id[k] == G_LOAD || pg->id[k] == G_SAVE || pg->id[k] == G_CLRSEQ ||
                                       pg->id[k] == G_INITSND || pg->id[k] == G_NEWPRJ))
            rod_texto(k, n, ui.arm == pg->id[k] && ui.arm_t ? "DE NOVO" : "GIRE");
        else if (pg->id[k] == PX_2ESQ || pg->id[k] == PX_2DIR) {   /* (o teclado dividido: o nome do som) */
            char b[14];
            lista_nome((uint32_t)*vp, b);
            rod_texto(k, n, b);
        } else if (d == &GP[G_DRLVL])                        /* (a mesa e o volume da bateria: 0 a 100, como na HOME) */
            rod_num(k, n, *vp * 100 / 127, 0, 100);
        else
            rod_param(k, n ? n : d->label, d, *vp);
    }
}

static struct { uint8_t on, p, sel; } aj;   /* a ajuda (tela_ajuda.c): aberta, página, a faixa de antes */
static uint32_t ch_pag = 0xFFFFFFFFu, ch_pag_t;  /* a página mostrada e desde quando: o nome dela fica 1,4 s */
UI_SMALL static void ch_titulo(uint32_t pag, const char *s)
{
    if (aj.on)
        return;
    if (pag != ch_pag)
        ch_pag = pag, ch_pag_t = ce.t;
    if (ce.t - ch_pag_t < 1400u && s) {
        int32_t w = tl_larg(s, 2);
        tl_r(120 - w / 2 - 6, 15, w + 12, 25, T_P);
        tl_g(s, 121, 23, T_B, 2, 1);
    }
}
UI_SMALL static void ch_recado(void)                      /* o recado curto do firmware, numa tira em cima */
{
    if (!ui.msg_t)
        return;
    tl_r(0, 0, 240, ui_dica ? 41 : 22, T_P);
    tl_r(0, ui_dica ? 41 : 22, 240, 1, T_CZ);
    tl_alto(ui.msg, 121, 4, T_B, 1);
#if BOARD_SMK37
    if (smk_aviso && smk_aviso < 3u)                 /* a barra da roda, no lugar da linha, com uma folga embaixo */
        tl_r(0, 23, 240, 3, T_P), tl_r(smk_barra[0], 22, smk_barra[1], 2, T_A);
#endif
    if (ui_dica)
        tl_alto(ui_dica, 121, 23, T_B, 1);
}

/* o selo, de quem é a página (0.4 em FX; 0.5 também em SEL, ENV, LFO, EDIT e SEQ): TUDO a música toda; NO PLAY só o que a música toca
 * (os passos); FAIXA a faixa escolhida; na faixa dividida, ESQUERDA ou DIREITA quando a página é do som de uma mão só. A partir de x */
UI_SMALL static void selo(int32_t x, int32_t y)
{
    const page_t *pg = cur_page();
    uint32_t f = pg->fam;
    if (f != FAM_FX && f != FAM_SCL && f != FAM_ENV && f != FAM_LFO && f != FAM_EDIT && f != FAM_SEQ && pg->id[0] != PX_2M)
        return;
    tl_alto(pg->scope == SC_GLOBAL ? "TUDO" : f == FAM_SEQ ? "NO PLAY" :
            split_on && song.sel == mao_trk && som_par(pg->id[pg->id[0] == 0xFFu]) ? mao_lado ? "DIREITA" : "ESQUERDA" : "FAIXA", x, y, T_CZ, 0);
}
#include "tela_criador.c"
#include "telas_desenhos.c"
/* a tela de agora: a que tem jeito próprio, ou a página comum com o rodapé (a ajuda também a chama, para as miniaturas) */
UI_SMALL __attribute__((noinline)) static int chuva_tela(void)
{
    uint32_t pag = ui.page, n, k;
    track_t *t = TSEL;
    if (estudio_draw())                               /* as telas com jeito próprio (telas_estudio.c) */
        return 1;
    if (is_drum(t) && !page_for_drum(cur_page())) {
        tl_g("BATERIA", 121, 70, T_B, 4, 1);
        tl_alto("ESTA PÁGINA É DAS FAIXAS 1 A 3", 121, 112, T_B, 1);
        ch_titulo(pag, 0);
    } else {
        rod_pagina();
        if (CENA[pag] == ce_nada)
            ce_colunas();
        else
            CENA[pag]();
        tl_r(0, 174, 240, 66, T_P);
        rodape(pag);
        selo(3, 3);
        if (cur_page()->scope == SC_ENGINE)             /* (0.5) a tela VCO: o nome da nota tocada, no canto */
            es_nota(237, 3, 2), fala_legenda(149, 3);
        if (split_vale && cur_page()->fam == FAM_ARP)   /* a faixa dividida: as mãos e qual lado arpeja (ARP 2, LADO) */
            mao_mini(4, 18, T_P, T_B), tl_g(arp_lado ? arp_lado == 1u ? "ARPEJA E" : "ARPEJA D" : "ARPEJAM E+D", 58, 21, T_B, 1, 0);
        ch_titulo(pag, cur_page()->graph == GR_SLOTS ? 0 : cur_page()->scope == SC_ENGINE && cur_page()->fam == FAM_EDIT ? motor_titulo(TSOM->eng_req % NENGINES) : PT[pag][0]);
    }
    k = page_pos(&n);
    if (!ui.msg_t)
        paginas(n, k - 1u);
    return 1;
}
#include "tela_ajuda.c"
static uint8_t ch_nova;                          /* a tela mostrada é nova (a folha está na tela) */
#if BOARD_SMK37
static int ct_shown(void);                    /* a HOME CONTROLES (smk37_controles.c) */
static void ct_draw(void);
#endif
UI_SMALL __attribute__((noinline)) static int chuva_draw(void)
{
    track_t *t = TSEL;
    ce.t = fm1_ms;
    ce.mexe = ui.hot_t ? (int32_t)ui.hot_col : -1;
    ce.passo = song.playing ? t->seq_idx % NSTEP : ce.t / 150u % 16u;
    {
        int32_t p = is_drum(t) ? drums.peak : t->peak, v = p > 32767 ? 255 : p / 128;
        if (is_drum(t)) drums.peak = 0; else t->peak = 0;
        ce.pico = v > ce.pico ? v : ce.pico - (ce.pico + 15) / 16;
    }
    if (!ch_nova || ui.force)
        tl_tudo();
    tl_fina = tl_tem && !aj_shown();             /* a folha fina (tela.c) em toda tela: vão só as colunas que mudaram. A ajuda encolhe a folha no lugar, fica fora */
    tl_limpa();
    rod_zera();
    if (aj_shown())
        aj_draw();
    else if (cam_shown() && ui.layer == LY_PLAY)
        ri_camadas();
#if BOARD_SMK37
    else if (ct_shown() && !ui.hold_kind && ui.layer == LY_PLAY)
        ct_draw();
#endif
    else if (criador_aberto() && !ui.menu && !ui.hold_kind && ui.layer == LY_PLAY)
        tc_draw();
    else {
        chuva_tela();
        if (!ui.home && cur_page()->fam != FAM_TRK)   /* (0.5) fora das HOMES: a janela lateral da faixa, da mão ou do som novo */
            es_aviso(40, 1);
    }
    ch_recado();
    tl_manda();
    tl_fina = 0;
    ch_nova = 1;
    return 1;
}
