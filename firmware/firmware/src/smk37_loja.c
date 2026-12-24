/* SPDX-License-Identifier: GPL-3.0-only
 * Parte SMK-37: Copyright (C) 2026 M. Geisler (genkigenki/makkuro); reduzida para o chuvaFM */
/* SMK-37 PRO: onde cada objeto guardado fica (incluído por storage.c no lugar de st_sector). Tudo em 0x9D000..0xBAFFF
 * (FL_DATA), nos mesmos lugares e formatos do Snoop37 2.8.5, que é o Sloop 2.8.5: um projeto feito num abre no outro.
 *   0x9D000..0xA4FFF projetos A a D (duas cópias cada)   0xA5000..0xA8FFF sons do usuário   0xA9000/0xAA000 trabalho
 *   0xAB000/0xAC000 banco FM6   0xAD000/0xAE000 ajustes   0xAF000 dono   0xB0000 do oficial, não tocado
 *   0xB1000/0xB2000 calibração das rodas   0xB3000..0xB6FFF do Snoop37 (DAW, ajustes dele), não tocados
 *   0xB7000/0xB8000 a HOME CONTROLES: o que cada pad, knob, fader e roda faz (só nosso)
 * Fonte: genkigenki/sloop-fm1 2cfc69409d firmware/src/storage.c. */
#define OBJ_WCAL OBJ_COUNT
#define OBJ_SCTL (OBJ_COUNT + 1)
#define ST_SMK_BASE 0x9D000u
#define ST_DONO (ST_SMK_BASE + 2u * OBJ_COUNT * ST_SECTOR)
_Static_assert(OBJ_COUNT == 9, "SMK-37: objeto novo no Sloop: dar um lugar a ele aqui");
_Static_assert(ST_DONO == 0xAF000u && ST_DONO + 10u * ST_SECTOR <= 0xBB000u, "SMK-37: a loja passou de FL_DATA");
UI_SMALL static uint32_t st_sector(uint32_t obj, uint32_t copy)
{
    static const uint8_t ORDEM[OBJ_COUNT] = {
        [OBJ_PROJECT0] = 0, [OBJ_PROJECT0 + 1] = 1, [OBJ_PROJECT0 + 2] = 2, [OBJ_PROJECT0 + 3] = 3,
        [OBJ_UPRESET0] = 4, [OBJ_UPRESET0 + 1] = 5, [OBJ_AUTOSAVE] = 6, [OBJ_FM6BANK] = 7, [OBJ_SETTINGS] = 8};
    if (obj == OBJ_WCAL)
        return ST_DONO + (2u + (copy & 1u)) * ST_SECTOR;
    if (obj == OBJ_SCTL)
        return ST_DONO + (8u + (copy & 1u)) * ST_SECTOR;
    return ST_SMK_BASE + (ORDEM[obj % OBJ_COUNT] * 2u + (copy & 1u)) * ST_SECTOR;
}

/* O dono da loja. Vários firmwares do FM-1 rodam no SMK-37 e usam esta mesma área, cada um com seus formatos. O setor
 * 0xAF000 diz de quem ela é: "SMK37DATA" + família. "SLOOP" (nós e o Snoop37) ou vazio: usa como está. De outro: limpa
 * os objetos, senão um firmware leria os dados do outro. */
#ifndef SMK_ALIMENTA
#define SMK_ALIMENTA() ((void)0)
#endif
static uint8_t st_dono_visto;                                  /* o que o começo achou (smk37_ver.c) */
UI_SMALL static uint32_t st_dono_confere(void)                /* 0 nosso, 1 vazio (marcado agora), 2 de outro (limpo) */
{
    static const char NOSSO[16] = "SMK37DATASLOOP";
    uint8_t tag[16];
    uint32_t i, vazio = 1, nosso = 1;
    if (st_read(ST_DONO, tag, 16))
        return 0;
    for (i = 0; i < 16u; i++) {
        vazio &= tag[i] == 0xFFu;
        nosso &= tag[i] == (uint8_t)NOSSO[i];
    }
    if (nosso)
        return 0;
    if (!vazio)
        for (i = 0; i < 2u * OBJ_COUNT + 4u; i++) {
            st_erase(i < 2u * OBJ_COUNT ? ST_SMK_BASE + i * ST_SECTOR : st_sector(i < 2u * OBJ_COUNT + 2u ? OBJ_WCAL : OBJ_SCTL, i & 1u));
            SMK_ALIMENTA();
        }
    for (i = 0; i < 16u; i++)
        tag[i] = (uint8_t)NOSSO[i];                           /* (o driver quer a origem em RAM) */
    st_erase(ST_DONO);
    st_prog(ST_DONO, tag, 16);
    return vazio ? 1u : 2u;
}
