#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
# Parte SMK-37: Copyright (C) 2026 M. Geisler (genkigenki/makkuro); reduzida para o chuvaFM
"""chuvaFM: instala o pacote do SMK-37 por USB-MIDI. É o fm1_install.py com outras travas:

  smk37_instala.py --info              só diz o que está ligado (não grava nada)
  smk37_instala.py PACOTE.fwsc         instala, depois de perguntar

Recusa, antes de mandar qualquer coisa: pacote que não é do SMK-37 (pelo conteúdo, não pelo nome), aparelho que não é um
SMK-37 do mesmo modelo (Pro, Elite, MKE-P37), e arquivo com TESTE-NAO-INSTALAR no nome."""
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import fm1_install as I  # noqa: E402
import fm1pkg_make as M  # noqa: E402

I.PORT_RE = re.compile(r"smk|elite|mke-p37|starry|felucca|sloop|snoop|chuva|ota|composite|sinco|usb-midi", re.I)
CARREGADOR = re.compile(r"ota-(SMK-37 Pro|SMK-37 Elite|MKE-P37)_9\d\d", re.I)
MODELOS = {"SMK-37 Pro", "SMK-37 Elite", "MKE-P37"}


def identidade(pkt):                    # (a do oficial pode trazer lixo depois do zero)
    if len(pkt) < 3 or pkt[0] != 0xF0 or pkt[-1] != 0xF7:
        return None
    d = I.unpack7(pkt[1:-1])
    if len(d) != 34 or d[:3] != b"\x00\x59\x11":
        return None
    txt = d[6:33].split(b"\0")[0].decode("latin-1")
    m = re.fullmatch(r"([^_]+)_(\d+)", txt)
    return I.Identity(txt, m[1], int(m[2])) if m else None


def placa_do_pacote(image):
    """"smk37", "fm1" ou None, lido de flash.bin: o tamanho e a tabela de regiões (0x4060..)"""
    n = int.from_bytes(I._dec(image[:0x40])[8:10], "little")
    for i in range(min(n, 8)):
        e = I._dec(image[0x40 + i * 0x50:0x90 + i * 0x50])
        if int.from_bytes(e[0:2], "little"):
            continue
        off, tam = int.from_bytes(e[8:12], "little"), int.from_bytes(e[12:16], "little")
        area = bytearray(image[off + 0x4000:off + 0x4400])
        M.sfc(area, 0, len(area), 0, M.KEY)
        reg = {}
        for k in range(3, 9):
            r = area[k * 32:k * 32 + 32]
            reg[bytes(r[16:32]).split(b"\0")[0].decode("latin-1")] = int.from_bytes(r[4:8], "little")
        for nome, (tamanho, _) in M.PLACAS.items():
            if tam == tamanho and all(reg.get(str(x[5])[:3] if isinstance(x[5], str) else x[5].split(b"\0")[0].decode("latin-1")) == x[0]
                                      for x in M.REGIOES[nome]):
                return nome
    return None


carrega_base = I.load_package


def carrega(path, force):
    if "NAO-INSTALAR" in Path(path).name.upper():
        raise I.InstallError("badpkg", f"{path}: este arquivo é de teste e ainda não foi liberado para instalar")
    product, image = carrega_base(path, False)
    if I.model_of(product) not in MODELOS or placa_do_pacote(image) != "smk37":
        raise I.InstallError("model", f"{path}: não é um pacote do SMK-37 ({product}). Nada foi enviado")
    return product, image


class Instala(I.Updater):
    def install(self, dev, image, product, step=lambda *a: None):
        if I.model_of(dev.id.text) != I.model_of(product):
            dev.link.close()
            raise I.InstallError("model", f"o aparelho é {dev.id.text} e o pacote é de {product}. Nada foi enviado")
        if dev.id.loader and not CARREGADOR.fullmatch(dev.id.text):
            dev.link.close()
            raise I.InstallError("foreign", f"o aparelho está no meio da atualização de outro firmware ({dev.id.text}): termine com o programa dele")
        ota = dev if dev.id.loader else self.check(dev, image, step)
        if not CARREGADOR.fullmatch(ota.id.text) or I.model_of(ota.id.text) != I.model_of(product):
            ota.link.close()
            raise I.InstallError("foreign", f"apareceu outro carregador ({ota.id.text}): nada foi gravado")
        self.write(ota, image, step)
        return self.verify(product, step)


I.parse_identity, I.load_package, I.Updater = identidade, carrega, Instala

if __name__ == "__main__":
    I.__doc__ = __doc__
    sys.exit(I.main())
