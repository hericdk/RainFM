/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* SLOOP (based on FELUCCA): one compilation unit (the HAL is header-only). Order matters. */
#include <stdint.h>
#include "fm1_time.h"
#include "fm1_sys.h"
#include "fm1_irq.h"
#include "fm1_guard.h"
#if BOARD_SMK37
#include "smk37_input.h"         /* teclas, botões, knobs, pads, sliders, rodas, bateria */
#else
#include "fm1_input.h"
#endif
#include "fm1_timer.h"
#include "fm1_audio.h"
#if !BOARD_SMK37
#include "fm1_adc.h"
#endif
#if BOARD_SMK37
#include "smk37_lcd_hw.h"
#else
#include "fm1_lcd_hw.h"
#endif
#include "fm1_cpu1.h"      /* the second core (X0X): started in main.c, used by the render later */
#include "felucca_tables.h"

#include "libc.c"
#include "lcd.c"
#include "gfx.c"
#include "core.h"
#include "cpu1.h"           /* the second core's job API (defined in cpu1.c; the host tests have their own) */
#include "engines.c"
#include "drums.c"
#include "params.c"
#include "voice.c"
#include "slicer.c"          /* per-track SLICER insert, used by fx.c */
#if BOARD_SMK37
#include "smk37_ctl.h"       /* o que cada controle faz (a HOME CONTROLES) */
#endif
#include "fx.c"
#ifndef FELUCCA_OTA
#define FELUCCA_OTA 1            /* M-UPGRADE update entry; needs FELUCCA_FLASH */
#endif
#ifndef FELUCCA_OTA_DRYRUN
#define FELUCCA_OTA_DRYRUN 0     /* 1 = stage, ask "success", then undo: no record, no reset */
#endif
#ifndef FELUCCA_CPU1
#define FELUCCA_CPU1 1          /* the second core (cpu1.c); 0: one core, as SLOOP 2.5 */
#endif
#ifndef FELUCCA_ID
#define FELUCCA_ID "FM-1_900"    /* package identity (build.py: the .fwsc marker string) */
#endif
#ifndef FELUCCA_CDC
#define FELUCCA_CDC 0            /* USB CDC-ACM serial console, a developer's tool (menu USB SERIAL). 2.7: out of the FM-1
                                  * build (its 6-8 KB: the flash is full); FELUCCA_CDC=1 builds it back */
#endif
#ifndef FELUCCA_UAC                      /* (before usb.c: it defaults to 0) */
#define FELUCCA_UAC 1            /* USB audio input: the master output, 16-bit stereo 44.1 kHz (usb.c, after Felucca 1.0) */
#endif
#ifndef FELUCCA_UAC_TONE
#define FELUCCA_UAC_TONE 0       /* bench: the USB input sends test triangles instead of the music */
#endif
#include "usb.c"
#ifndef FELUCCA_UART
#if BOARD_SMK37
#define FELUCCA_UART 0           /* PH8, o RX do FM-1, aqui é linha da matriz; a tomada é SAÍDA e fica desligada (PC7) */
#else
#define FELUCCA_UART 1           /* TRS MIDI IN on UART1 (3.5 mm jack) */
#endif
#endif
#if BOARD_SMK37 && FELUCCA_UART
#error "SMK-37: midi_uart.c usa PH8, uma linha da matriz"
#endif
#if FELUCCA_UART
#include "midi_uart.c"
#endif
#define FELUCCA_ARRANGER 1
#include "arranger.c"
#define FELUCCA_CRIADOR 1           /* chuvaFM: o criador de músicas (criador.c) */
#include "seq.c"
#include "audio.c"
#include "cpu1.c"           /* the second core: boot, self-test, state (ABOUT, console) */
#include "panel.c"
#include "ui.c"
#include "criador.c"         /* o criador de músicas: escreve passos comuns nas quatro faixas */
#include "ui_song.c"
#include "ui_studio.c"
#include "icons.c"           /* parameter icons (FELUCCA_ICONS), used by ui_draw.c */
#include "ui_draw.c"
#include "ui_vis.c"           /* the full-screen visualiser (HOME on HOME, 2.4) */
#include "ui_layers.c"       /* hold a function button: what the keys and knobs do (TE style) */
#include "ui_menu.c"
#include "tela.c"           /* chuvaFM: a folha das telas novas e elas */
#include "ui_chuva.c"
#if BOARD_SMK37
#include "smk37_ui.c"
#endif
#include "ui_input.c"
#ifndef FELUCCA_FLASH
#define FELUCCA_FLASH 1          /* flash driver + storage.c */
#endif
#if FELUCCA_OTA && !FELUCCA_FLASH
#error "FELUCCA_OTA needs FELUCCA_FLASH"
#endif
#if FELUCCA_FLASH
#include "fm1_flash.h"
static uint8_t flash_ok;                 /* JEDEC id matched at boot (persist_boot) */
static int st_read(uint32_t off, void *dst, uint32_t n)   /* 256-byte IRQ-off windows: audio keeps up */
{
    uint8_t *d = dst;
    while (n) {
        uint32_t k = n > 256u ? 256u : n, f = irq_save();
        int rc = FL_FAR(fl_read_ram)(off, d, k);
        irq_restore(f);
        if (rc)
            return rc;
        off += k;
        d += k;
        n -= k;
    }
    return 0;
}
static void audio_silence(void)                 /* IRQs off: the DMA would loop stale audio (buzz) */
{
    uint32_t i;
    for (i = 0; i < sizeof abuf / sizeof abuf[0]; i++)
        abuf[i] = 0;
}
/* a sector erase with the audio silenced inside the same interrupts-off window (silenced before it, the
 * audio interrupt could render a fresh half that the DMA then loops for the whole erase: a buzz) */
static int fl_erase4k_quiet(uint32_t off, uint32_t *took)
{
    uint32_t f = irq_save();
    int rc;
    audio_silence();
    rc = FL_FAR(fl_erase4k_ram)(off, took);
    irq_restore(f);
    return rc;
}
static int st_erase(uint32_t off)
{
    uint32_t took;
    if (!FL_STORE_OK(off, 0x1000u))
        return -8;
    return fl_erase4k_quiet(off, &took);
}
static int st_prog(uint32_t off, const void *src, uint32_t n)
{
    if (!FL_STORE_OK(off, n))
        return -8;
    return fl_write(off, src, n);
}
#define ST_XIP_PTR(off) fm1_xip_ptr(off)   /* sloop-lab: storage.c st_xip, an object read where it is (fm1_xip.h) */
#if BOARD_SMK37
#define SMK_ALIMENTA() fm1_wdt_feed()
#endif
#include "storage.c"
#endif
#include "upreset.c"          /* user presets (read in the XIP window; the host test keeps a RAM mirror) */
#if BOARD_SMK37
#include "smk37_partida.c"
#endif
#include "project.c"
#if FELUCCA_OTA
static uint8_t recovery_active;
#if BOARD_SMK37
#ifndef SMK_MODELO
#define SMK_MODELO "SMK-37 Pro"
#endif
#define OTA_IDENTITY (recovery_active ? SMK_MODELO "_000" : FELUCCA_ID)
#else
#define OTA_IDENTITY (recovery_active ? "FM-1_000" : FELUCCA_ID)
#endif
/* 2.7 beta: the update (ota.c) keeps its own buffers, as in 2.6: the update path never shares RAM */
#include "ota.c"
static void recovery_poll(void);
static uint32_t ota_now_ms(void) { return fm1_ms; }
static void ota_idle(void)
{
    fm1_wdt_feed();
    if (recovery_active) recovery_poll();
}
static int ota_in_area(uint32_t off, uint32_t n) { return FL_IN(off, n, OTA_AREA, OTA_AREA + OTA_AREA_LEN); }
static int ota_erase(uint32_t off)
{
    uint32_t took;
    if (!ota_in_area(off, 0x1000u) || (off & 0xFFFu))
        return -8;
    return fl_erase4k_quiet(off, &took);
}
static int ota_prog(uint32_t off, const void *p, uint32_t n)
{
    if (!ota_in_area(off, n))
        return -8;
    return fl_write(off, p, n);
}
static int ota_fread(uint32_t off, void *p, uint32_t n) { return st_read(off, p, n); }
/* chuvaFM: instalar (tela 89). O guarda-chuva enche a cada etapa. A última fica na tela enquanto o carregador, que não
 * desenha, grava a memória: por isso ela diz quanto esperar */
POR_NOTA static void ota_show(uint32_t step, int32_t code)
{
    static const char *const ETAPA[] = {"", "LENDO", "CONFERINDO", "PREPARANDO", "CONFIRMANDO", "GRAVANDO"};
    int32_t j, w, f = step < 6u ? (int32_t)step * 14 : 0;
    char b[6];
    if (recovery_active) return;             /* keep polled USB alive during OTA */
    tl_limpa();
    tl_tudo();
    for (j = 0; j < 70; j++) {                           /* a cúpula, 150 de largura, e os três gomos da barra */
        w = tl_meia(75, 70, 70 - j);
        tl_rd(120 - w, 40 + j, 2 * w, 1, j >= 70 - f ? T_A : T_B, j >= 70 - f ? 16 : 3);
    }
    for (j = -2; j <= 2; j++)
        tl_elipse(120 + (int32_t)j * 30, 112, 14, 7, T_P, 16);
    tl_r(119, 32, 2, 8, T_B);
    tl_r(119, 100, 2, 46, T_B);
    tl_r(107, 146, 14, 2, T_B);
    tl_r(107, 140, 2, 6, T_B);
    if (step < 9u) {
        tl_g(ETAPA[step < 6u ? step : 0], 121, 166, T_B, 3, 1);
        tl_alto("NÃO DESLIGUE", 121, 200, T_B, 1);
        if (step == 5u)
            tl_alto("ATÉ 2 MINUTOS: LIGA SOZINHO", 121, 220, T_B, 1);
    } else {
        tl_g(code == 1 ? "TESTE OK" : "NÃO DEU", 121, 166, T_B, 3, 1);
        if (code != 1) {
            fmt_int(b, code);
            tl_alto("NADA FOI MUDADO. ERRO", 110, 200, T_B, 1);
            tl_alto(b, 190, 200, T_B, 0);
        }
    }
    tl_manda();
    lcd_sync();
    ch_nova = 1;
    if (step >= 9u)
        fm1_delay_ms(2500);
}
static void ota_commit(const uint8_t *parm)
{
    bootguard_clear(&bootguard);                        /* intentional update reset */
    usb_detach();
    fm1_delay_ms(30);
    fm1_enter_update(parm);                             /* record into RAM, core reset (fm1_sys.h) */
}
#endif
#if FELUCCA_OTA
#include "editor.c"          /* web editor SysEx (needs the OTA SysEx plumbing) */
#endif
#if FELUCCA_CDC
#include "console.c"
#endif
#if FELUCCA_OTA
#include "recovery.c"        /* early, polled USB updater; no synth or settings */
#endif
#include "splash.c"          /* SLOOP boot logo (build/gen/sloop_logo.h) */
#include "main.c"
