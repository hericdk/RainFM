/* SPDX-License-Identifier: GPL-3.0-only */
/* chuvaFM, SMK-37 PRO: a entrada inteira contra uma placa de mentira (smk37_placa_sim.h). O código é o do aparelho
 * (hal/smk37_input.h); as tabelas REF_* são as do fabricante (m-vave/smk37_open 931d8c0b8c app/board/scan.c e panel.c),
 * copiadas de lá e não de smk37_input.h: um código trocado num dos dois lados falha aqui. */
#define SMK37_SIM
#include <stdint.h>
#include <stdio.h>
#include <string.h>
static uint32_t agora;                              /* 24 por us */
#define FM1_TICKS_PER_US 24u
static uint32_t fm1_ticks(void) { return agora; }
#define FM1_INPUT_IDLE() (agora += 60u)
#include "smk37_input.h"
#include "../firmware/src/bootguard.h"

static int ruim;
static void ok(const char *o, int v) { printf("  %-78s %s\n", o, v ? "ok" : "FALHOU"); ruim += !v; }

/* scan.c keymap, btnmap, encodermap, led_map, padmap, mpmap */
static const uint8_t REF_TECLA[37][2] = {
    {0x10,0x52},{0X20,0x72},{0x30,0x92},{0x40,0xb2},{0x50,0xd2},{0X60,0xf2},{0x70,0xe2},{0x80,0Xc2},{0x90,0xa2},{0xa0,0x82},
    {0Xc0,0X62},{0xd0,0x42},{0xe0,0X22},{0xf0,0x12},{0xb0,0x32},{0x11,0x33},{0X21,0x43},{0x31,0x53},{0x41,0X63},{0x51,0x73},
    {0X61,0x83},{0x71,0x93},{0x81,0xa3},{0x91,0xb3},{0xa1,0Xc3},{0Xb1,0xd3},{0Xc1,0xe3},{0xd1,0X23},{0xe1,0x13},{0xf1,0x14},
    {0X64,0X24},{0x74,0x34},{0x84,0x44},{0x94,0x54},{0xa4,0xd4},{0xb4,0xf4},{0Xc4,0xe4}};
static const uint8_t REF_BOTAO[18] = {0x26,0x76,0x96,0x56,0x66,0x36,0x75,0x65,0x25,0x45,0x15,0x86,0x95,0x55,0x85,0x35,0x16,0x46};
static const uint8_t REF_KNOB[8][2] = {{0x97,0xa7},{0x37,0x47},{0x17,0x27},{0xb7,0xc7},{0x57,0x67},{0x77,0x87},{0xd7,0xe7},{0xf7,0x07}};
static const uint8_t REF_LUZ[19] = {0x0c,0x12,0x00,0x10,0x0d,0x1d,0x02,0x01,0x09,0x08,0x0b,0x0a,0x11,0x19,0x18,0x1a,0x1c,0x1e,0x1b};
static const uint8_t REF_PAD[16] = {1,2,3,0,4,7,5,6,9,10,11,8,12,15,13,14};   /* [endereço + 8 x seletor] */
static const uint8_t REF_MP[6] = {1,2,3,0,4,5};

static void tique(void)
{
    agora += 100u * FM1_TICKS_PER_US;
    fm1_input_tick();
}
static void quadros(uint32_t n) { for (n *= 16u; n; n--) tique(); }
static void giros(uint32_t n) { for (n *= 24u; n; n--) tique(); }            /* giros analógicos (2,4 ms) */
static void esvazia(void) { while (smk_fila_pega() >= 0) ; fm1_input_edges(0); fm1_input_note_edges(); }

/* aperta a tecla k com ms entre os contatos; devolve a força lida (0: nada) e confere que só ela soou */
static uint32_t toca(uint32_t k, uint32_t q)
{
    uint32_t f = 0;
    esvazia();
    sim_contato[REF_TECLA[k][0]] = 1;
    quadros(q);
    sim_contato[REF_TECLA[k][1]] = 1;
    quadros(3);
    if (fm1_in.keys == (uint64_t)1 << k)
        f = fm1_in.key_vel[k];
    if (k >= 5u && k < 32u) {
        if (fm1_in.notes != 1u << (k - 5u) || fm1_input_note_edges() != 1u << (k - 5u) || smk_fila_pega() >= 0)
            f = 0;
    } else if (fm1_in.notes || smk_fila_pega() != (int32_t)(k << 8 | f) || smk_fila_pega() >= 0) {
        f = 0;
    }
    sim_contato[REF_TECLA[k][0]] = sim_contato[REF_TECLA[k][1]] = 0;
    quadros(6);
    if (fm1_in.keys || fm1_in.notes || ((k < 5u || k >= 32u) && smk_fila_pega() != (int32_t)(k << 8)))
        f = 0;
    return f;
}
static void knob(uint32_t k, int dir, uint32_t cliques)
{
    static const uint8_t F[4] = {0, 2, 3, 1};
    uint32_t i, f = 0;
    for (i = 0; i < cliques * 4u; i++) {
        f = (f + (dir > 0 ? 1u : 3u)) & 3u;
        sim_contato[REF_KNOB[k][0]] = F[f] & 1u;
        sim_contato[REF_KNOB[k][1]] = F[f] >> 1;
        quadros(3);
    }
}
/* 40 cliques, n tiques (0,1 ms) por passagem */
static int32_t gira(uint32_t k, int dir, uint32_t n)
{
    static const uint8_t F[4] = {0, 2, 3, 1};
    uint32_t i, t, f = 0;
    for (i = 0; i < 160u; i++)
        for (f += dir > 0 ? 1u : 3u, t = 0; t < n; t++) {
            sim_contato[REF_KNOB[k][0]] = F[f & 3u] & 1u;
            sim_contato[REF_KNOB[k][1]] = F[f & 3u] >> 1;
            tique();
        }
    quadros(250);
    return fm1_enc_take(k);
}
static void pad(uint32_t p, uint32_t v)             /* por REF_PAD: onde o fabricante diz que o pad p está */
{
    uint32_t i;
    for (i = 0; i < 16u; i++)
        if (REF_PAD[i] == p)
            sim_ana[i >> 3][i & 7u] = (uint16_t)v;
}

int main(void)
{
    uint32_t i, j, k, n, bom, a, b;
    int32_t e_;
    for (i = 0; i < 8u; i++)
        sim_ana[0][i] = sim_ana[1][i] = 40, sim_ana[2][i] = 500;
    fm1_input_init();
    quadros(400);
    esvazia();

    sim_contato[REF_BOTAO[4]] = 1;                  /* como recovery.c recovery_key: sem interrupção, 50 ms ao ligar */
    for (i = agora; agora - i < 50u * 1000u * FM1_TICKS_PER_US;)
        fm1_input_scan();
    ok("OCTAVE- seguro ao ligar: o resgate abre", bootguard_manual(fm1_in.buttons));
    sim_contato[REF_BOTAO[5]] = 1;
    for (i = agora; agora - i < 50u * 1000u * FM1_TICKS_PER_US;)
        fm1_input_scan();
    ok("OCTAVE- e OCTAVE+ juntos: não é resgate, é o ajuste dos controles", !bootguard_manual(fm1_in.buttons) &&
       (fm1_in.buttons & FM1_OCT_BOTH) == FM1_OCT_BOTH);
    sim_contato[REF_BOTAO[4]] = sim_contato[REF_BOTAO[5]] = 0;
    quadros(20);
    esvazia();

    for (i = 0, bom = 1; i < 37u; i++)
        bom &= SMK_TECLA[i][0] == REF_TECLA[i][0] && SMK_TECLA[i][1] == REF_TECLA[i][1];
    ok("tabela das 37 teclas igual à do fabricante", (int)bom);
    ok("tabela dos 18 botões igual", !memcmp(SMK_BOTAO, REF_BOTAO, 18));
    ok("tabela dos 8 knobs igual", !memcmp(SMK_KNOB, REF_KNOB, 16));
    ok("luzes: 17 iguais, PLAY vermelho e REC trocados entre si (anotado em smk37_input.h)",
       !memcmp(SMK_LUZ, REF_LUZ, 17) && SMK_LUZ[17] == REF_LUZ[18] && SMK_LUZ[18] == REF_LUZ[17]);
    for (i = 0, bom = 1; i < 16u; i++)
        bom &= SMK_PAD_EM[i & 7u] + (i & 8u) == REF_PAD[i];
    ok("seletor dos pads igual", (int)bom);
    ok("seletor dos sliders igual", !memcmp(SMK_SLIDER_EM, REF_MP, 4));
    for (i = 0, bom = 1; i < 256u; i++) {           /* nenhum código em dois lugares */
        for (j = 0, n = 0; j < 37u; j++) n += (SMK_TECLA[j][0] == i) + (SMK_TECLA[j][1] == i);
        for (j = 0; j < 18u; j++) n += SMK_BOTAO[j] == i;
        for (j = 0; j < 8u; j++) n += (SMK_KNOB[j][0] == i) + (SMK_KNOB[j][1] == i);
        bom &= n <= 1u;
    }
    ok("nenhum código da matriz em dois controles", (int)bom);

    for (i = 0, bom = 1; i < 37u; i++)
        bom &= toca(i, 3) != 0u;
    ok("cada uma das 37 teclas: soa sozinha, as 27 do meio nos bits do FM-1, as pontas na fila, e solta", (int)bom);
    a = toca(12, 1), b = toca(12, 12), k = toca(12, 45);
    printf("  força da tecla 12: rápida %u, média %u, lenta %u\n", a, b, k);
    ok("mais rápida = mais forte, sempre 1..127", a > b && b > k && a <= 127u && k >= 1u);
    sim_contato[REF_TECLA[20][0]] = 1;
    quadros(50);
    ok("só o contato de cima: nenhuma nota", !fm1_in.keys);
    sim_contato[REF_TECLA[20][0]] = 0;
    quadros(6);
    for (i = 5; i < 15u; i++) sim_contato[REF_TECLA[i][0]] = sim_contato[REF_TECLA[i][1]] = 1;
    quadros(4);
    ok("dez teclas juntas", fm1_in.notes == 0x3FFu);
    for (i = 5; i < 15u; i++) sim_contato[REF_TECLA[i][0]] = sim_contato[REF_TECLA[i][1]] = 0;
    quadros(6);

    for (i = 0, bom = 1; i < 74u; i++) {            /* um quadro com os dois contatos, ou só o de baixo */
        esvazia();
        sim_contato[REF_TECLA[i >> 1][1]] = 1;
        sim_contato[REF_TECLA[i >> 1][0]] = i & 1u;
        quadros(1);
        sim_contato[REF_TECLA[i >> 1][0]] = sim_contato[REF_TECLA[i >> 1][1]] = 0;
        quadros(6);
        bom &= !fm1_in.keys && !fm1_input_note_edges() && smk_fila_pega() < 0;
    }
    ok("leitura errada de um quadro numa tecla: nenhuma nota", (int)bom);
    for (i = 0, bom = 1; i < 37u; i++)
        bom &= toca(i, 0) >= 120u;
    ok("batida rápida, os dois contatos juntos: toca, com a força máxima", (int)bom);

    for (i = 0, bom = 1; i < 18u; i++) {
        uint32_t s, p;
        esvazia();
        sim_contato[REF_BOTAO[i]] = 1;
        quadros(4);
        p = fm1_input_edges(&s);
        bom &= p == 1u << i && !s && fm1_in.buttons == 1u << i;
        sim_contato[REF_BOTAO[i]] = 0;
        quadros(8);
        p = fm1_input_edges(&s);
        bom &= !p && s == 1u << i && !fm1_in.buttons;
    }
    ok("cada um dos 18 botões: aperta e solta, só ele", (int)bom);
    esvazia();
    for (i = 0; i < 40u; i++) { sim_contato[REF_BOTAO[14]] = i & 1u; quadros(1); }
    sim_contato[REF_BOTAO[14]] = 0;
    quadros(8);
    ok("contato tremendo um quadro: nenhum aperto", !fm1_input_edges(0));

    for (i = 0, bom = 1; i < 8u; i++) {
        for (j = 0; j < 8u; j++) fm1_enc_take(j);
        knob(i, 1, 5);
        for (j = 0; j < 8u; j++) bom &= fm1_enc_take(j) == (j == i ? 5 : 0);
        knob(i, -1, 3);
        for (j = 0; j < 8u; j++) bom &= fm1_enc_take(j) == (j == i ? -3 : 0);
    }
    for (i = 0; i < 30u && bom; i++) {              /* trocando de sentido a cada clique: nenhum se perde */
        knob(3, 1, 1);
        bom &= fm1_enc_take(3) == 1;
        knob(3, -1, 1);
        bom &= fm1_enc_take(3) == -1;
    }
    sim_contato[REF_KNOB[3][1]] = 1;                /* um esbarrão sem clique */
    quadros(4);
    sim_contato[REF_KNOB[3][1]] = 0;
    quadros(250);
    bom &= fm1_enc_take(3) == 0 && fm1_in.enc_cnt[3] == 0;
    ok("cada um dos 8 knobs: 5 cliques para um lado, 3 para o outro, só ele", (int)bom);

    for (i = 0, bom = 1; i < 8u; i++)               /* (os contatos do K8 são lidos a 1,5 ms um do outro: acima disso, só K1 a K7) */
        bom &= gira(i, 1, 24) == 40 && gira(i, -1, 24) == -40 && gira(i, 1, 18) == 40 && gira(i, -1, 18) == -40 &&
               (i == 7u || (gira(i, 1, 12) == 40 && gira(i, -1, 12) == -40));
    ok("giro rápido, 104 e 138 cliques por segundo (K1 a K7: 208): nenhum se perde", (int)bom);
    for (i = 0; i < 100u; i++) {                    /* parado, os dois contatos lidos errado por um quadro */
        sim_contato[REF_KNOB[2][0]] = sim_contato[REF_KNOB[2][1]] = 1;
        quadros(1);
        sim_contato[REF_KNOB[2][0]] = sim_contato[REF_KNOB[2][1]] = 0;
        quadros(12);
    }
    quadros(250);
    ok("... e leitura errada com o knob parado não vira clique", fm1_enc_take(2) == 0);

    for (i = 0, bom = 1; i < 16u; i++) {
        int32_t e;
        esvazia();
        pad(i, 800);
        giros(5);
        e = smk_fila_pega();
        bom &= e >= 0 && (uint32_t)e >> 8 == SMK_QUEM_PAD + i && (e & 0xFF) && smk_fila_pega() < 0;
        pad(i, 40);
        giros(5);
        bom &= smk_fila_pega() == (int32_t)((SMK_QUEM_PAD + i) << 8) && smk_pads_pega(&smk_pad_tocado) == 1u << i;
    }
    ok("cada um dos 16 pads na fila, em ordem de leitura: aperta e solta", (int)bom && !fm1_in.notes);
    for (i = 0, a = 0, bom = 1; i < 3u; i++) {
        static const uint16_t V[3] = {560, 760, 940};
        esvazia();
        pad(3, V[i]);
        giros(5);
        b = (uint32_t)smk_fila_pega() & 0xFFu;
        bom &= b > a;
        a = b;
        pad(3, 40);
        giros(60);
    }
    ok("pad mais forte = força maior", (int)bom);
    esvazia();
    giros(400);
    ok("pads em repouso por 1 s: nenhum toque fantasma", smk_fila_pega() < 0);
    for (i = 0, n = 0; i < 24u; i++) {              /* rufo: um toque a cada 72 ms */
        pad(4, 800), giros(15), pad(4, 40), giros(15);
        while ((e_ = smk_fila_pega()) >= 0) n += (e_ & 0xFF) != 0;
    }
    ok("rufo a 14 toques por segundo: os 24 toques, sem repetir", n == 24u);
    for (i = 0, n = 0; i < 4000u; i++) {            /* ruído de +-12 no repouso, 10 s, nos 16 pads */
        for (j = 0; j < 16u; j++) sim_ana[j >> 3][j & 7u] = (uint16_t)(28u + (i * 7919u + j * 104729u) % 25u);
        giros(1);
        while (smk_fila_pega() >= 0) n++;
    }
    ok("ruído no repouso por 10 s: nenhum toque", !n);
    for (i = 0; i < 16u; i++) pad(i, 40);
    giros(60);
    for (i = 0, n = 0; i < 1200u; i++) {            /* o repouso sobe devagar, 40 a 160 em 3 s */
        pad(1, 40u + i / 10u), giros(1);
        while (smk_fila_pega() >= 0) n++;
    }
    ok("repouso que sobe devagar: nenhum toque", !n);
    pad(1, 40), giros(400), esvazia();
    for (i = 0, a = b = 0; i < 400u; i++) {         /* o problema 13 do SLOOP PRO: um pad que dispara sozinho, picos curtos e fracos */
        pad(1, 86), giros(2), pad(1, 40), giros(48);
        while ((e_ = smk_fila_pega()) >= 0) if (e_ & 0xFF) { if (i < 40u) a++; else b++; }
    }
    printf("  pad com defeito: %u disparos nos primeiros 40 picos, %u nos 360 seguintes\n", a, b);
    ok("pad que dispara sozinho: o limiar só dele sobe e ele para", a > 0u && b == 0u && !fm1_in.pad_ruido[0] && fm1_in.pad_ruido[1]);
    pad(1, 800), giros(5);
    ok("... e continua tocando com o dedo", smk_fila_pega() > 0);
    pad(1, 40), giros(60), esvazia();
    for (i = 0, n = 0; i < 40u; i++) {              /* a vibração do vizinho: 28 de um golpe de 860 */
        pad(6, 900), pad(5, 68u), giros(6), pad(6, 40), pad(5, 40), giros(44);
        while ((e_ = smk_fila_pega()) >= 0) n += (uint32_t)e_ >> 8 != SMK_QUEM_PAD + 6u;
    }
    ok("golpe forte: o pad do lado não soa", !n);

    smk_pad_camadas = 1u << 15;                     /* SEQ seguro: ladrilhos na ordem de leitura */
    sim_contato[REF_BOTAO[15]] = 1;
    quadros(4);
    for (i = 0, bom = 1; i < 16u; i++) {
        esvazia();
        pad(i, 800);
        giros(5);
        bom &= fm1_in.notes == 1u << SMK_BRANCA[i] && smk_fila_pega() < 0;
        if (i == 7u) {                              /* o botão sai antes do pad: a soltura vai para quem apertou */
            sim_contato[REF_BOTAO[15]] = 0;
            quadros(8);
        }
        pad(i, 40);
        giros(5);
        bom &= !fm1_in.notes && smk_fila_pega() < 0;
        sim_contato[REF_BOTAO[15]] = 1;
        quadros(4);
    }
    sim_contato[REF_BOTAO[15]] = 0;
    quadros(8);
    ok("botão de camada seguro: cada pad é uma das 16 teclas brancas; soltar o botão antes não prende nota", (int)bom);

    smk_pad_escolhe = 1u << 13;                     /* PARA seguro */
    for (i = 0; i < 16u; i++) smk_pad_apaga[i] = (uint8_t)(i == 5u ? 0u : 1u + SMK_BRANCA[i ^ 8u]);
    sim_contato[REF_BOTAO[13]] = 1;
    quadros(4);
    for (i = 0, bom = 1; i < 16u; i++) {
        esvazia();
        pad(i, 800), giros(5);
        e_ = smk_fila_pega();
        bom &= i == 5u ? !fm1_in.notes && e_ >> 8 == (int32_t)(SMK_QUEM_PAD + 5u) : fm1_in.notes == 1u << SMK_BRANCA[i ^ 8u] && e_ < 0;
        pad(i, 40), giros(20);
        bom &= !fm1_in.notes;
    }
    ok("PARA seguro + pad: a tecla que a tela disse, ou a fila", (int)bom);
    sim_contato[REF_BOTAO[13]] = 0;
    quadros(20);
    esvazia();
    fm1_remote_btn = 1u << 20;
    quadros(6);
    ok("ENV sem contato: só pelo MIDI ou pela tela", fm1_in.buttons == 1u << 20 && fm1_input_edges(0) == 1u << 20);
    fm1_remote_btn = 0;
    quadros(20);
    ok("... e solta", !fm1_in.buttons);
    esvazia();

    for (i = 0, bom = 1; i < 4u; i++) {             /* endereço j -> slider REF_MP[j] */
        static const uint16_t V[4] = {0, 1023, 512, 260};
        for (j = 0; j < 4u; j++) sim_ana[2][j] = V[(REF_MP[j] + i) & 3u];
        giros(60);
        for (j = 0; j < 4u; j++) {
            int32_t d = (int32_t)fm1_in.slider[j] - V[(j + i) & 3u] / 8;
            if (d < -2 || d > 2) printf("  slider %u = %u, pedido %u\n", j, fm1_in.slider[j], V[(j + i) & 3u] / 8u);
            bom &= d >= -2 && d <= 2;
        }
        bom &= fm1_in.slider[(4u - i) & 3u] == 0u && fm1_in.slider[(5u - i) & 3u] == 127u;
    }
    ok("cada slider no seu lugar, e chega a 0 e a 127", (int)bom);
    for (i = 0, a = fm1_in.slider[2], bom = 1; i < 400u; i++) { sim_ana[2][1] = (uint16_t)(508u + i % 9u); giros(1); n = fm1_in.slider[2]; if (i <= 60u) a = n; bom &= n + 1u >= a && n <= a + 1u; }
    ok("slider tremendo: no máximo 1 de 127", (int)bom);

    sim_ana[2][4] = 450, sim_ana[2][5] = 630, sim_ana[2][6] = 1000, sim_ana[2][7] = 610;
    giros(80);
    ok("rodas, pedal e bateria cada um no seu lugar", fm1_in.roda[0] >= 446 && fm1_in.roda[0] <= 454 && fm1_in.roda[1] >= 626 &&
       fm1_in.roda[1] <= 634 && fm1_in.pedal == 1000 && fm1_adc_read(FM1_ADC_BATT) == 610);
    ok("o ADC responde a toda vez; nada perdido", fm1_in.adc_falta == 0 && fm1_in.adc_ok > 1000);
    sim_adc_lento = 1;
    tique();
    n = fm1_in.adc_ok;
    giros(10);
    ok("ADC que não responde: só conta a falta, sem travar", fm1_in.adc_ok == n && fm1_in.adc_falta > 200);
    sim_adc_lento = 0;
    giros(4);

    for (i = 0, bom = 1; i < 19u; i++) {            /* cada luz sozinha, e os endereços do seletor não a fazem piscar */
        memset(fm1_led, 0, sizeof fm1_led);
        fm1_led[i] = 1;
        quadros(4);
        for (j = 0; j < 64u; j++) {
            tique();
            for (a = 0; a < 2u; a++)
                for (b = 0; b < 16u; b++)
                    if (b < 3u || b > 5u)
                        bom &= sim_comum_g != a || sim_luz[a][b] == ((a << 4 | b) == SMK_LUZ[i]);
        }
    }
    ok("cada uma das 19 luzes acende sozinha", (int)bom);

    {   /* a calibração de fábrica */
        uint8_t r[0x22C];
        memset(r, 0, sizeof r);
        for (i = 0; i < 53u; i++)
            for (j = 0; j < 5u; j++)
                r[8u + i * 10u + 2u * j] = (uint8_t)(10u + 20u * j + i), r[9u + i * 10u + 2u * j] = (uint8_t)(j > 2u ? 2 : 0);
        ok("calibração sem a marca: recusada", !smk_trim_le(r) && smk_trim_tecla[0][1] == 640);
        memcpy(r + 0x224, "trimdat", 8);
        ok("calibração com a marca: usada, pads e teclas nos lugares", smk_trim_le(r) && smk_trim_pad[3][1] == 33 && smk_trim_tecla[2][0] == 28);
        r[8 + 12] = 0;
        smk_trim_padrao();
        ok("uma curva que desce: recusada inteira", !smk_trim_le(r) && smk_trim_pad[1][0] == 50);
    }
    printf("%s\n", ruim ? "ENTRADA DO SMK-37: FALHOU" : "entrada do SMK-37: tudo certo");
    return ruim != 0;
}
