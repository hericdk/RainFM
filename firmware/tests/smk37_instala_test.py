#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""chuvaFM: quem instala em quem, com aparelhos de mentira (nenhum MIDI de verdade é aberto).
  smk37_instala_test.py PACOTE_SMK37.fwsc PACOTE_FM1.fwsc"""
import io
import queue
import shutil
import subprocess
import sys
import tempfile
import threading
from pathlib import Path

R = Path(__file__).resolve().parents[1]
smk, fm1 = Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve()
QUEM = sys.argv[3] if len(sys.argv) > 3 else None
sys.path.insert(0, str(R / "tools"))
if QUEM is None:                                   # os dois instaladores não cabem no mesmo processo: um de cada vez
    r = [subprocess.run([sys.executable, __file__, str(smk), str(fm1), q]).returncode for q in ("smk37", "fm1")]
    print("INSTALADOR: FALHOU" if any(r) else "instalador: tudo certo")
    sys.exit(any(r))
if QUEM == "smk37":
    import smk37_instala  # noqa: F401
import fm1_install as I  # noqa: E402

I.DELAY.update(open=0, start=0.01, reply=0, loader=0.01, reboot=0.01, retry=0.02, poll=0.05, hs=0.1, idle_check=0.4, idle_write=0.4,
               wait_loader=1, wait_reboot=1)
falhou = 0


def ok(o, v):
    global falhou
    print(f"  {o:<78} {'ok' if v else 'FALHOU'}")
    falhou += not v


class Elo:
    lost = False

    def __init__(self, ap):
        self.ap, self.q = ap, queue.Queue()

    def send(self, pkt):
        self.ap.recebe(self, bytes(pkt))
        return True

    def read(self, t):
        try:
            return self.q.get(timeout=max(t, 0))
        except queue.Empty:
            return None

    def drain(self):
        pass

    def close(self):
        pass


class Aparelho:                                    # responde a identidade; conta os pedidos de atualização
    def __init__(self, ident, porta, carregador=None, depois=None):
        self.ident, self.porta, self.carregador, self.depois, self.pedidos, self.fila, self.lido = ident, porta, carregador, depois, 0, [], 0

    def input_names(self):
        return [self.porta]

    output_names = input_names

    def open(self, a, b):
        return Elo(self)

    def recebe(self, elo, d):
        if d == I.HS_QUERY:
            t = self.ident.encode() + b"\0lixo" if "_016" in self.ident else self.ident.encode()
            elo.q.put(b"\xF0" + I.pack7(bytes([0, 0x59, 0x11, 0, 0, 0]) + t + bytes(28 - len(t))) + b"\xF7")
            return
        if d == I.UPGRADE:
            self.pedidos += 1
            self.fila = [(k * 512, 512) for k in range(8)] + [(I.FINISH_WRITE if self.ident.startswith("ota-") else I.FINISH_CHECK, 8)]
        elif not self.fila:
            return
        else:
            a = self.fila.pop(0)
            self.lido += 1
            if not self.fila:
                threading.Timer(0.02, self.vira, (a[0],)).start()
                return
        a, n = self.fila[0]
        u = bytearray([0, 0x59, 0x30, 0, 0, 0, 0]) + a.to_bytes(4, "little") + bytes([n & 0xFF, n >> 8, 0])
        u.append(~sum(u[6:14]) & 0xFF)
        elo.q.put(b"\xF0" + I.pack7(u) + b"\xF7")

    def vira(self, fim):
        self.ident = self.carregador if fim == I.FINISH_CHECK else self.depois


TMP = Path(tempfile.mkdtemp(prefix="smk37-"))
liberado = TMP / "chuvafm-smk37-pro.fwsc"
shutil.copy(smk, liberado)
travado = TMP / "rainfm-smk37-TESTE-NAO-INSTALAR.fwsc"
shutil.copy(smk, travado)


def cli(pac, ap, *mais):
    err, velho = io.StringIO(), sys.stderr
    sys.stderr = err
    try:
        rc = I.main([str(pac), *mais] if pac else [*mais], backend=ap, out=io.StringIO(), ask=lambda _p: True)
    finally:
        sys.stderr = velho
    return rc, err.getvalue()


def recusa(o, pac, ident, porta, *mais):
    ap = Aparelho(ident, porta)
    rc, err = cli(pac, ap, "--yes", *mais)
    ok(o, rc not in (0, 1) and ap.pedidos == 0)


if QUEM == "smk37":
    ok("o conteúdo diz de quem é cada pacote", smk37_instala.placa_do_pacote(I.logical_image(smk.read_bytes())) == "smk37" and
       smk37_instala.placa_do_pacote(I.logical_image(fm1.read_bytes())) == "fm1")
    for de in ("SMK-37 Pro_016", "SMK-37 Pro_928", "SMK-37 Pro_000", "ota-SMK-37 Pro_900"):
        ap = Aparelho(de, "SMK-37 Pro Midi", "ota-SMK-37 Pro_900", "SMK-37 Pro_900")
        rc, err = cli(liberado, ap, "--yes")
        ok(f"instala num SMK-37 Pro que diz {de}", rc == 0 and ap.lido >= 9)
        if rc:
            print("   ", err.strip())
    recusa("arquivo com TESTE-NAO-INSTALAR no nome: recusado", travado, "SMK-37 Pro_016", "SMK-37 Pro Midi")
    recusa("... também com --force", travado, "SMK-37 Pro_016", "SMK-37 Pro Midi", "--force")
    recusa("pacote do FM-1 num SMK-37: recusado, nada enviado", fm1, "SMK-37 Pro_016", "SMK-37 Pro Midi")
    recusa("pacote do SMK-37 num FM-1: recusado, nada enviado", liberado, "FM-1_900", "Felucca")
    recusa("pacote do FM-1 num FM-1, por este instalador: recusado", fm1, "FM-1_900", "Felucca")
    recusa("pacote do Pro num Elite: recusado (há um por nome)", liberado, "SMK-37 Elite_016", "SMK-37 Elite Midi")
    recusa("atualização de outro firmware pela metade: recusado", liberado, "ota-SMK-37 Pro_016", "SMK-37 Pro Midi")
    ap = Aparelho("SMK-37 Pro_016", "SMK-37 Pro Midi", "ota-FM-1_900", "FM-1_900")
    ok("se aparecer o carregador errado, para antes de gravar", cli(liberado, ap, "--yes")[0] not in (0, 1) and ap.pedidos == 1)
    ok("--info só lê", cli(None, ap := Aparelho("SMK-37 Pro_016", "SMK-37 Pro Midi"), "--info")[0] == 0 and ap.pedidos == 0)
else:
    recusa("instalador do FM-1: pacote do SMK-37 num FM-1, recusado", liberado, "FM-1_900", "Felucca")
    recusa("instalador do FM-1: pacote do FM-1 num SMK-37, recusado", fm1, "SMK-37 Pro_900", "Felucca")
    recusa("instalador do FM-1: pacote do SMK-37 num SMK-37, recusado (usa o outro)", liberado, "ota-SMK-37 Pro_900", "Felucca Update")
shutil.rmtree(TMP, ignore_errors=True)
sys.exit(bool(falhou))
