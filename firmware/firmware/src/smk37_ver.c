/* SPDX-License-Identifier: GPL-3.0-only */
/* SMK-37 PRO: a conferência pelo cabo USB (tools/smk37_confere.py), pedido 100 do editor (incluído por editor.c).
 *   0              a saúde: uma lista de números de 32 bits, na ordem de ver_num
 *   1 linha (2)    uma linha da tela: 240 pontos, dois por byte (o número da cor, tela.c)
 *   2 máscara (5)  segura estes botões (bit = o botão de smk37_input.h); 0 solta. Sem outro pedido em 3 s, solta sozinho
 *   3 pad força    toca o pad (0 solta), como o dedo
 *   4 knob passos  gira o knob físico (64 = parado)
 * Não lê nem grava a memória do aparelho. */
#define ED_SMK 100u
static uint32_t lowram_state(void), stack_free_main(void), stack_free_sup(void);      /* main.c */
UI_SMALL static void ver_num(uint32_t v) { ed_bk_u32(v); }
UI_SMALL __attribute__((noinline)) static void ver_smk(const uint8_t *a, uint32_t na)
{
    uint32_t op = na ? a[0] : 0u, i;
    ed_b(op);
    if (op == 0u) {
        ver_num(1u);                                           /* o formato desta lista */
        ver_num(fm1_ms), ver_num(felucca_dbg.boots), ver_num(flash_ok), ver_num(st_dono_visto), ver_num(lowram_state()), ver_num(smk_trim_usada);
        ver_num(stack_free_main()), ver_num(stack_free_sup());
        ver_num(song.cpu_q8 * 100u / 256u), ver_num(felucca_dbg.max_us), ver_num(shed_count), ver_num(voice_kills);
#if FELUCCA_CPU1
        ver_num(cpu1_state), ver_num(cpu1_timeouts), ver_num(cpu1_stack_free());
#else
        ver_num(0), ver_num(0), ver_num(0);
#endif
        ver_num(fm1_crash.magic == FM1_CRASH_MAGIC ? fm1_crash.count : 0u);
        ver_num(fm1_in.frames), ver_num(fm1_in.adc_ok), ver_num(fm1_in.adc_falta), ver_num(ui.page), ver_num(fm1_in.buttons);
        ver_num(fm1_in.roda[0]), ver_num(fm1_in.roda[1]), ver_num(fm1_in.pedal), ver_num(fm1_in.bateria);
        for (i = 0; i < 4u; i++)
            ver_num(fm1_in.slider[i]);
        for (i = 0; i < SMK_NPAD; i++)
            ver_num((uint32_t)fm1_in.pad_raw[i] | (uint32_t)fm1_in.pad_base[i] << 10 | (uint32_t)fm1_in.pad_ruido[i] << 20);
    } else if (op == 1u && na >= 3u) {
        uint32_t y = a[1] | (uint32_t)a[2] << 7;
        uint8_t l[120];
        if (y >= 240u)
            return;
        for (i = 0; i < 120u; i++)
            l[i] = (uint8_t)(tl_v(tl + y * 240u + 2u * i) | tl_v(tl + y * 240u + 2u * i + 1u) << 4);
        ed_b(a[1]), ed_b(a[2]);
        ed_pack7(l, sizeof l);
    } else if (op == 2u && na >= 6u) {
        ver_btn = ed_bk_r32(a + 1) & 0x3FFFFFu, ver_btn_ms = fm1_ms;
    } else if (op == 3u && na >= 3u && a[1] < SMK_NPAD) {
        fm1_irq_off();
        smk__pad_toque(a[1], a[2]);
        fm1_irq_on();
    } else if (op == 4u && na >= 3u && a[1] < FM1_NENC) {
        fm1_irq_off();
        fm1_in.enc_steps[a[1]] = (int16_t)(fm1_in.enc_steps[a[1]] + (int32_t)a[2] - 64);
        fm1_irq_on();
    }
}
