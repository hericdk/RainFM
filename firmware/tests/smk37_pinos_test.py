#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""chuvaFM, SMK-37 PRO: lê o firmware e o carregador já pré-processados com -DBOARD_SMK37=1 e confere que nada do FM-1 que usa
pinos trocados ficou dentro, e quais portas o código toca. Sem compilar para o chip: só o texto que o compilador veria."""
import re
import subprocess
import sys
from pathlib import Path

R = Path(__file__).resolve().parents[1]
falhou = 0


def ok(o, v):
    global falhou
    print(f"  {o:<78} {'ok' if v else 'FALHOU'}")
    falhou += not v


def pre(arq, *defs):
    r = subprocess.run(["cc", "-E", *defs, "-Ifirmware/hal", "-Ifirmware/src", "-Ibuild/gen", arq], cwd=R, capture_output=True, text=True)
    if not r.stdout:
        sys.exit(r.stderr)
    de, por = "", {}
    for ln in r.stdout.splitlines():
        m = re.match(r'# \d+ "([^"]+)"', ln)
        if m:
            de = Path(m[1]).name
        else:
            por.setdefault(de, []).append(ln)
    return {k: "\n".join(v) for k, v in por.items()}


SMK = ("-DBOARD_SMK37=1", '-DSMK_MODELO="SMK-37 Pro"')
app, car, fm1 = pre("firmware/src/felucca.c", *SMK), pre("firmware/loader/loader.c", *SMK), pre("firmware/src/felucca.c")
fora = {"fm1_input.h", "fm1_adc.h", "fm1_lcd_hw.h", "midi_uart.c", "fm1_uart.h"}
ok("entrada, ADC, tela e MIDI TRS do FM-1 não entram no SMK-37", not fora & set(app) and fora - {"fm1_uart.h"} <= set(fm1))
ok("nada do SMK-37 entra no FM-1", not [f for f in fm1 if f.startswith("smk37")])
# quem escreve em portas (0x50000 + porta x 0x40): por nome FM1_PR(...) já expandido, ou por endereço
porta = re.compile(r"0x50[01][0-9A-Fa-f]{2}u|0x50000u \+")
quem = {f for f, t in app.items() if porta.search(t)}
esperado = {"fm1_gpio.h", "smk37_regs.h", "smk37_lcd_hw.h", "fm1_audio.h", "fm1_flash.h"}
ok("portas tocadas só por: " + ", ".join(sorted(quem)), quem <= esperado)
aud = app["fm1_audio.h"]
ok("o som usa na porta C só os pinos 0, 1, 2 e 6", set(re.findall(r"fm1__pc_out\((\d+),", aud)) == {"0", "1", "2", "6"} and "FM1_PC" in aud)
reg = app["smk37_regs.h"]
ok("a varredura não toca a porta B (PB1 em baixo reinicia o chip) nem PC7", "FM1_PB" not in reg and "1u << 7 | 1u << 9" in reg)
lcd = app["smk37_lcd_hw.h"]
ok("a tela só muda PB5, PB6, PB7, PC8 e PC10", set(re.findall(r"1u << (\d+)", lcd)) == {"5", "6", "7", "8", "10"})
fl = app["fm1_flash.h"]
ok("todo apagar e gravar passa pela trava dupla (FL_GUARD)", len(re.findall(r"0x000C0000u", fl)) >= 4 and fl.count("0x000FC000u") == 0)
ok("o carregador também, e não conhece as áreas do FM-1", "0x000C0000u" in car["fm1_flash.h"] and "0xFC000u" not in car["fm1_flash.h"])
ok("a calibração 0xC1000 só aparece para leitura", sum(t.count("0xC1000u") for t in app.values()) == 1 and "smk_trim_le(" in app["main.c"])
ok("nenhum endereço de sample do usuário (0xC2000) no firmware", not any(re.search(r"0x0*C2000u", t) for t in app.values()))
print("PINOS DO SMK-37: FALHOU" if falhou else "pinos do SMK-37: tudo certo")
sys.exit(bool(falhou))
