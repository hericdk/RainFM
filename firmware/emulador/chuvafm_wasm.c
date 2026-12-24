/* SPDX-License-Identifier: GPL-3.0-only
 *
 * chuvaFM, a página: o firmware SLOOP 2.8.5 (isod89, sobre o Felucca de Leo Kuroshita / Hügelton Instruments) inteiro,
 * compilado para wasm32, com uma camada de navegador no lugar do hardware do FM-1. Nenhum arquivo do firmware é mudado:
 * tudo o que é do navegador está aqui.
 *
 * Esta cola segue a dos nossos simuladores anteriores (GPL-3.0-only): a camada abaixo faz o papel dos cabeçalhos
 * fm1_*.h e depois inclui as mesmas fontes de felucca.c, na mesma ordem.
 *
 *   som       emu_render(n): mix_block num buffer float (o AudioWorklet puxa)
 *   tela      um painel ST7789 atrás de lcd.c: 240x240 RGB565
 *   entrada   emu_input(teclas, botões) / emu_enc(knob, passos)
 *   partida   emu_init (logo) e emu_start; emu_frame() ~60/s (o laço de main.c)
 *   leitura   emu_tp / emu_gp / emu_le: os valores que o firmware guarda, para os roteiros e os testes
 *   preparo   emu_tp_set / emu_passo / emu_bateria...: a música de fundo dos roteiros
 *
 * Ficam de fora, porque precisam do aparelho: USB, MIDI TRS, atualização, editor web, segundo núcleo, calibração.
 */
#include <stdint.h>
#define CHUVA_EMU 1                                     /* (telas_motor.c: o que só o emulador tem) */
#define FM1_XIP(off) ((uintptr_t)(emu_flash + ((uint32_t)(off) - EMU_FLASH_BASE)))      /* a janela da flash: a nossa cópia em RAM */

#define WASM_EXPORT(n) __attribute__((export_name(n), used))

/* ------------------------------------------------------------- tempo --- */
#define FM1_TICKS_PER_US 24u
static uint64_t emu_samples;                   /* quadros de áudio já feitos: o relógio de tudo */
static uint32_t fm1_ticks(void) { return (uint32_t)(emu_samples * 544u); } /* ~24 MHz */
static void fm1_delay_ms(uint32_t ms) { (void)ms; }
static void fm1_wdt_feed(void) {}

/* --------------------------------------------------------------- irq --- */
static uint32_t irq_save(void) { return 0; }
static void irq_restore(uint32_t f) { (void)f; }
static void fm1_irq_off(void) {}
static void fm1_irq_on(void) {}

/* ----------------------------------------------------------- entrada --- */
#if BOARD_SMK37
#include "smk37_emu.h"
static void smk_e_espera(void);                /* CALIBRAR espera num laço: aqui o tempo e as rodas andam nele (smk37_porta.c) */
#define SMK_ESPERA() smk_e_espera()
#else
/* como hal/fm1_input.h, sem a varredura da matriz: o JS escreve o estado já firme */
#define FM1_NCOL 11u
#define FM1_NKEY 41u              /* 0..13 botões, 14..40 teclas */
#define FM1_NENC 7u
enum { FM1_BTN_OCT_DOWN = 0, FM1_BTN_OCT_UP = 1 };

static const int8_t FM1_KEYMAP[6][FM1_NCOL] = {
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    { 5, 11,  4, 10,  3,  9,  2,  8, -1, -1, -1},
    {34, 35, 36, 37, 38, 40, 39, 13,  7,  6, 12},
    {23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33},
    { 0,  1, 15, 14, 17, 16, 19, 18, 20, 21, 22},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
};

static volatile struct {
    uint32_t notes;              /* bit n = tecla n (0 = F3 .. 26 = G5) */
    uint32_t buttons;            /* bit i = botão i da matriz (0..13) */
    uint32_t pressed, released;
    uint32_t notes_pressed;
    uint8_t raw[FM1_NCOL];
    uint8_t cnt[FM1_NKEY];
    uint8_t enc_prev[FM1_NENC], enc_last[FM1_NENC];
    uint8_t enc_rest[FM1_NENC];
    uint16_t enc_still[FM1_NENC];
    int8_t enc_sub[FM1_NENC];
    int16_t enc_steps[FM1_NENC];
    uint32_t frames;
} fm1_in;

static uint8_t fm1_led[FM1_NCOL];
static uint8_t fm1_led_dim[FM1_NCOL];
static uint8_t fm1_led_bg[FM1_NCOL];
static volatile uint32_t fm1_remote_btn;       /* GLO > MIDI 3 > REMOTE: botões segurados por MIDI */
char _etext[1]; uint32_t _data_start[1], _data_end[1], _bss_start[1], _bss_end[1], _pool_start[1], _pool_end[1], _rt_start[1], _rt_end[1];   /* (do ligador: a página ABOUT lê) */
static volatile uint16_t fm1_led_bg_ns;

static void fm1_input_init(void) {}

static int32_t fm1_enc_take(uint32_t e)
{
    int32_t s = fm1_in.enc_steps[e];
    fm1_in.enc_steps[e] = 0;
    return s;
}

static uint32_t fm1_input_edges(uint32_t *released)
{
    uint32_t p = fm1_in.pressed;
    if (released)
        *released = fm1_in.released;
    fm1_in.pressed = fm1_in.released = 0;
    return p;
}

static uint32_t fm1_input_note_edges(void)
{
    uint32_t p = fm1_in.notes_pressed;
    fm1_in.notes_pressed = 0;
    return p;
}

static void fm1_led_key(uint32_t id, int on)
{
    uint32_t p, r;
    for (p = 0; p < FM1_NCOL; p++)
        for (r = 1; r < 5u; r++)
            if (FM1_KEYMAP[r][p] == (int8_t)id) {
                if (on)
                    fm1_led[p] |= (uint8_t)(1u << r);
                else
                    fm1_led[p] &= (uint8_t)~(1u << r);
            }
}

/* --------------------------------------------------------------- adc --- */
enum { FM1_ADC_BATT = 3, FM1_ADC_MASTER = 4 };
static volatile int32_t emu_adc_v[8] = {0, 0, 0, 800, 820, 0, 0, 0};
static int32_t fm1_adc_read(uint32_t ch) { return emu_adc_v[ch & 7u]; }
static void fm1_adc_init(void) {}
#endif

/* ---------------------------------------------------- tela (um ST7789) */
static uint16_t emu_fb[240 * 240];
static uint32_t emu_px;                        /* pontos mandados à tela (no FM-1: 16 bits cada, a 12 MHz) */
static uint32_t emu_jan;                       /* janelas abertas na tela: cada uma são 11 bytes de comando, mais o trabalho de abrir */
static volatile uint32_t emu_fb_gen;           /* sobe a cada escrita de pixels */
static uint32_t fm1_lcd_timeouts;
static uint8_t st_cmd;
static uint32_t st_argn;
static uint8_t st_arg[4];
static uint16_t st_x0, st_x1 = 239, st_y0, st_y1 = 239, st_cx, st_cy;

static void fm1_lcd_hw_init(void) {}
static void fm1_lcd_baud(uint32_t b) { (void)b; }
static void fm1_lcd_wait(void) {}
static void fm1_lcd_deselect(void) {}

static void fm1_lcd_send_cmd(uint8_t c)
{
    st_cmd = c;
    st_argn = 0;
    if (c == 0x2Cu) {
        emu_jan++;
        st_cx = st_x0;
        st_cy = st_y0;
    }
}

static void fm1_lcd_send_data(const void *p, uint32_t n)
{
    const uint8_t *b = p;
    if (st_cmd == 0x2Au || st_cmd == 0x2Bu) {
        while (n-- && st_argn < 4u)
            st_arg[st_argn++] = *b++;
        if (st_argn == 4u) {
            uint16_t a = (uint16_t)(st_arg[0] << 8 | st_arg[1]);
            uint16_t e = (uint16_t)(st_arg[2] << 8 | st_arg[3]);
            if (st_cmd == 0x2Au) {
                st_x0 = a;
                st_x1 = e;
            } else {
                st_y0 = a;
                st_y1 = e;
            }
        }
        return;
    }
    if (st_cmd != 0x2Cu && st_cmd != 0x3Cu)
        return;
    emu_px += n / 2u;
    for (; n >= 2u; n -= 2u, b += 2u) {
        if (st_cx < 240u && st_cy < 240u)
            emu_fb[st_cy * 240u + st_cx] = (uint16_t)(b[0] << 8 | b[1]);
        if (++st_cx > st_x1) {
            st_cx = st_x0;
            if (++st_cy > st_y1)
                st_cy = st_y0;
        }
    }
    emu_fb_gen++;
}

/* --------------------------------------------------------------- som --- */
#define FM1_AUDIO_HALF 0x80u
static void fm1_audio_init(int32_t *b, uint32_t n, void (*i)(void), uint32_t p)
{
    (void)b; (void)n; (void)i; (void)p;
}
static uint8_t fm1_audio_pending(void) { return 0; }
static void fm1_audio_ack_aux(uint8_t p) { (void)p; }
static uint32_t fm1_audio_free_half(void) { return 0; }
static void fm1_audio_ack_half(void) {}
static void fm1_audio_stop(void) {}
void isr_alnk0(void) {}

/* ----------------------------------------------------------- sistema --- */
static void fm1_reboot(void) {}
static void fm1_enter_uboot(void) {}

/* ------------------------------------------------ fontes do firmware --- */
#include "felucca_tables.h"
#include "libc.c"
#include "lcd.c"
#include "gfx.c"
#include "core.h"
#define FELUCCA_CPU1 0                                  /* sem segundo núcleo: tudo é feito aqui (o som é o mesmo, bit a bit) */
#include "cpu1.h"
static int cpu1_run(cpu1_job_t fn, uint32_t arg) { (void)fn; (void)arg; return 0; }
static int cpu1_wait(void) { return 0; }
static int cpu1_on(void) { return 0; }
static uint32_t cpu1_ticks(void) { return 0; }

/* a flash (antes de engines.c: eng_sample.c lê as gavetas do usuário por SMP_USER_XIP) */
#define EMU_FLASH_BASE 0x90000u
#define EMU_FLASH_SIZE 0x70000u
static uint8_t emu_flash[EMU_FLASH_SIZE];
static volatile uint32_t emu_flash_gen;
#if BOARD_SMK37
/* SMK-37: sem gavetas de samples (eng_sample.c) */
#else
#define SMP_USER_XIP(k) (emu_flash + (SMP_USER_BASE - EMU_FLASH_BASE) + (k) * SMP_USER_SIZE)
#endif

#include "engines.c"
#include "drums.c"
#include "params.c"
#include "voice.c"
#include "slicer.c"
#if BOARD_SMK37
#include "smk37_ctl.h"
#endif
#include "fx.c"
#define FELUCCA_OTA 0
#define FELUCCA_CDC 0
#define FELUCCA_UAC 0
#include "usb.c"
#define FELUCCA_ARRANGER 1
#include "arranger.c"
#define FELUCCA_CRIADOR 1           /* chuvaFM: o criador de músicas (criador.c) */
#include "seq.c"
#include "audio.c"
#include "panel.c"
#include "ui.c"
#include "criador.c"         /* o criador de músicas: escreve passos comuns nas quatro faixas */
#include "ui_song.c"
#include "ui_studio.c"
#include "icons.c"
#include "ui_draw.c"
#include "ui_vis.c"
#include "ui_layers.c"
#include "ui_menu.c"
#include "tela.c"
#include "ui_chuva.c"
#if BOARD_SMK37
#include "smk37_ui.c"
#endif
#include "ui_input.c"
#define FELUCCA_FLASH 1
static uint8_t flash_ok;
#define FL_FAR(f) f
static uint32_t fl_jedec_ram(void) { return 0x856014u; }
static void fl_plain_window_init(void) {}
#include "fm1_flash_id.h"
static int emu_fl_ok(uint32_t off, uint32_t n)
{
    return off >= EMU_FLASH_BASE && n <= EMU_FLASH_SIZE && off - EMU_FLASH_BASE <= EMU_FLASH_SIZE - n;
}
static int st_read(uint32_t off, void *dst, uint32_t n)
{
    if (!emu_fl_ok(off, n))
        return -8;
    memcpy(dst, emu_flash + (off - EMU_FLASH_BASE), n);
    return 0;
}
static int st_erase(uint32_t off)
{
    if (!emu_fl_ok(off, 4096u))
        return -8;
#if BOARD_SMK37
    if (!FL_STORE_OK(off, 4096u))
        return emu_fora++, -8;
#endif
    memset(emu_flash + (off - EMU_FLASH_BASE), 0xFF, 4096u);
    emu_flash_gen++;
    return 0;
}
static int st_prog(uint32_t off, const void *src, uint32_t n)
{
    if (!emu_fl_ok(off, n))
        return -8;
#if BOARD_SMK37
    if (!FL_STORE_OK(off, n))
        return emu_fora++, -8;
#endif
    memcpy(emu_flash + (off - EMU_FLASH_BASE), src, n);
    emu_flash_gen++;
    return 0;
}
#define ST_XIP_PTR(off) ((const uint8_t *)(emu_flash + ((uint32_t)(off) - EMU_FLASH_BASE)))
#include "storage.c"
#include "upreset.c"
#if BOARD_SMK37
#include "smk37_partida.c"
#endif
#include "project.c"
#if BOARD_SMK37
#include "smk37_editor.c"
#else
static int ed_smp_erase(uint32_t k, uint32_t all) { (void)k; (void)all; return 0; }      /* (editor.c fica de fora) */
static int ed_sng_erase(uint32_t sid) { (void)sid; return 0; }
#endif
#include "splash.c"

#include "chuvafm_porta.c"                              /* o que o JS chama */
#if BOARD_SMK37
#include "smk37_porta.c"
#endif
/* CANTAR: a ficha que o número sorteou (o índice do estilo) e os dois jeitos dela */
WASM_EXPORT("emu_cri_base") int32_t emu_cri_base(void) { return cri_estado.ligado ? (int32_t)(cri.f - CRI_F) : -1; }
WASM_EXPORT("emu_cri_jeito") int32_t emu_cri_jeito(void) { return cri.jeito; }
WASM_EXPORT("emu_cri_azul") int32_t emu_cri_azul(uint32_t t, uint32_t i, uint32_t nota) { return cri_estado.ligado && tc_dela(t, i, nota); }
WASM_EXPORT("emu_cri_passo") int32_t emu_cri_passo(void) { return cri_estado.passo; }
