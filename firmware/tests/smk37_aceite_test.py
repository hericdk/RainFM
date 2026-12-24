#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""RainFM no SMK-37 PRO: o pacote passa em cada condição que o firmware já instalado (SLOOP PRO 2.8.4) confere antes de aceitar?
As condições são as de ota_ufw, ota_stage e ota_board_check do ota.c dele, reescritas aqui.
  smk37_aceite_test.py PACOTE.fwsc [PACOTE_INSTALADO.fwsc]
Com o segundo pacote (o que está no aparelho), confere também que os dois usam a mesma cabeça, a mesma chave de chip e a mesma tabela."""
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import fm1_install as I  # noqa: E402

ruim = 0


def ok(c, t):
    global ruim
    print(f"aceite: {t:<86} {'ok' if c else 'FALHOU'}")
    ruim += not c


def crc(b):
    c = 0
    for x in b:
        c ^= x << 8
        for _ in range(8):
            c = ((c << 1) ^ 0x1021 if c & 0x8000 else c << 1) & 0xFFFF
    return c


def abre(nome):
    raw = Path(nome).read_bytes()
    img = I.logical_image(raw)
    img = bytes(img[0] if isinstance(img, tuple) else img)
    h = I._dec(img[:0x40])
    n = struct.unpack_from("<H", h, 8)[0]
    ents = {}
    for i in range(min(n, 11)):
        e = I._dec(img[0x40 + i * 0x50:0x90 + i * 0x50])
        ents[struct.unpack_from("<H", e)[0]] = (struct.unpack_from("<H", e, 4)[0], *struct.unpack_from("<II", e, 8))
    return raw, img, h, n, ents


raw, img, h, n, ents = abre(sys.argv[1])
u16 = lambda b, o: struct.unpack_from("<H", b, o)[0]  # noqa: E731
u32 = lambda b, o: struct.unpack_from("<I", b, o)[0]  # noqa: E731
ok(crc(h[2:0x40]) == u16(h, 0) and 0 < n <= 11 and crc(img[0x40:0x40 + n * 0x50]) == u16(h, 2), f"cabeçalho e lista com soma certa, {n} entradas (senão -2)")
ok(0 in ents and 100 in ents and ents[0][1] and ents[100][1], "tem o firmware e o carregador (senão -3)")
fc, fo, fl = ents[0]
_, oo, ol = ents[100]
ok(fl == 0x9D000, f"o firmware tem 0x9D000 bytes (senão -15): {fl:#x}")
ok(crc(img[fo:fo + fl]) == fc, "a soma do firmware é a que o pacote diz")
b = img[oo:oo + ol]
ln = u32(b, 8)
ok(crc(b[2:32]) == u16(b, 0) and u32(b, 4) == 0x20 and b[12] == 0x41 and ol == ln + 0x20, "carregador: cabeça de fora certa (senão -7)")
ok(ln <= 0x4E00 and crc(b[0x22:0x40]) == u16(b, 0x20) and u32(b, 0x28) == 0x01C0A800, f"carregador: {ln} de 19968 B, no endereço 0x1c0a800 (senão -7)")
p = b.find(b"FELUCCA-LOADER-1", 0x48, 0x48 + 63 + 16)
ok(p >= 0 and u32(b, 0x24) <= 0x14000, f"carregador: a assinatura no byte {p:#x} e {u32(b, 0x24)} de 81920 B aberto (senão -7)")
ok(crc(b[0x20:0x20 + ln]) == u16(b, 2), "carregador: a soma do corpo (senão -11)")
ok(50 not in ents, "nenhum recurso de fábrica no pacote")
ok(I.product_of(raw) == "SMK-37 Pro_900", f"identidade {I.product_of(raw)}")
if len(sys.argv) > 2:
    _, i2, _, _, e2 = abre(sys.argv[2])
    a, c = img[fo:fo + fl], i2[e2[0][1]:e2[0][1] + e2[0][2]]
    ok(len(a) == len(c), "o instalado tem o mesmo tamanho")
    ok(a[:0x4000] == c[:0x4000], "a cabeça (0x0 a 0x3fff) é a mesma do instalado, byte a byte")
    ok(a[0x4060:0x4120] == c[0x4060:0x4120], "a mesma tabela de regiões cifrada: mesma chave de chip")
print("ACEITE: FALHOU" if ruim else "ACEITE: tudo certo")
sys.exit(1 if ruim else 0)
