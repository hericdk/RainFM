/* RainFM, etapa 14: o mar do OCEAN (D14_MAR) e o vento do VENTO (D14_VENTO). Entra em telas_desenhos.c. Só leitura dos ajustes do som.
 * Para pesar pouco na tela, o que anda anda de ponto em ponto: entre um ponto e outro o quadro é igual, e tl_manda() não manda nada */
#if D14_MAR || D14_VENTO
MT_FN uint32_t d14_anda(int32_t v)                              /* o caminho andado, a v por ms: girar o knob muda o passo, nunca o lugar */
{
    static uint32_t s[2] __attribute__((section(".lowram")));
    uint32_t dt = mt.t - s[1];
    s[1] = mt.t;
    return s[0] += (dt < 100u ? dt : 100u) * (uint32_t)v;
}
#endif
