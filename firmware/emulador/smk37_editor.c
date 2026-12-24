/* SPDX-License-Identifier: GPL-3.0-only */
/* RainFM: o editor do firmware (editor.c) dentro do emulador do SMK-37 PRO, para provar a cópia e a conferência pelo cabo sem aparelho.
 * O JS põe uma mensagem em ed_ent (o que vai entre F0 e F7), chama smk_ed, e lê as respostas em ed_sai. */
static uint8_t ed_ent[1024], ed_sai[8192];
static uint32_t ed_ent_n, ed_sai_n;
static int ota_frame_get(const uint8_t **p, uint32_t *n) { *p = ed_ent; *n = ed_ent_n; return ed_ent_n != 0; }
static void ota_frame_done(void) { ed_ent_n = 0; }
static int ota_wire_send(const uint8_t *d, uint32_t n)
{
    if (ed_sai_n + n <= sizeof ed_sai)
        memcpy(ed_sai + ed_sai_n, d, n), ed_sai_n += n;
    return 0;
}
static int fl_erase4k_quiet(uint32_t off, uint32_t *t) { *t = 0; return st_erase(off); }
static int fl_write(uint32_t off, const void *s, uint32_t n) { return st_prog(off, s, n); }
static void fl_inval(uint32_t off, uint32_t n) { (void)off; (void)n; }
static uint32_t so_w, so_r;
#define SXQ 64u
static uint32_t lowram_state(void) { return 1; }
static uint32_t stack_free_main(void) { return 9999; }
static uint32_t stack_free_sup(void) { return 9999; }
static struct { uint32_t magic, count; } fm1_crash;
#define FM1_CRASH_MAGIC 1u
#include "editor.c"
WASM_EXPORT("smk_ed_ent") uint32_t smk_ed_ent(void) { return (uint32_t)(uintptr_t)ed_ent; }
WASM_EXPORT("smk_ed_sai") uint32_t smk_ed_sai(void) { return (uint32_t)(uintptr_t)ed_sai; }
WASM_EXPORT("smk_ed") uint32_t smk_ed(uint32_t n)
{
    ed_sai_n = 0, ed_ent_n = n;
    ed_service();
    return ed_sai_n;
}
