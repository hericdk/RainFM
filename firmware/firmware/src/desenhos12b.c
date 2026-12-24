/* RainFM, etapa 12, B: as ondas do sino. Cada nota solta as dela, do lado em que bateu, uma batida por meia volta */
MT_FN void d12_ondas_sino(int32_t vao, int32_t az)
{
    int32_t i, j, k, r;
    for (i = 0; i < (int32_t)mt.nn * 6; i++) {                 /* três batidas por nota, duas ondas por batida (o KNOB 2 as afasta) */
        uint32_t q = (uint32_t)i / 6u;
        int32_t meia = clamp(1500 - mt.n[q].n * 9, 500, 1250) / 4, d = (int32_t)mt.n[q].id - meia * (2 * (i / 2 % 3) + 1);     /* nasce quando o badalo chega à borda */
        k = i / 2 % 3 & 1 ? -D12_LADO(q) : D12_LADO(q);
        d = d / 9 - (i & 1) * (14 + (vao >> 4));
        if (d < 0 || d > 70)
            continue;
        r = 52 + d;
        for (j = -r * 5 / 8; j <= r * 5 / 8; j++) {
            int32_t x = 120 + k * tl_meia(r, r, j);
            tl_hd(x - 1, x + 1 + (d < 30), 100 + j, mt.n[q].on || az ? T_A : T_B, clamp(mt.n[q].am >> 2, 9, 16) - d / 6);
        }
    }
}
