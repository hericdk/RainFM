#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# chuvaFM, SMK-37 PRO: os testes de mesa. Antes: ./compilar.sh  e  ./compilar.sh --placa smk37
# COPIA_SMK37=arquivo.json: devolve também uma cópia do SLOOP PRO. VOLTA_SMK37: o pacote instalado, para comparar.
# (o emulador é à parte: emulador/compila-smk37.sh e node tests/smk37_tela_test.mjs)
cd "$(dirname "$0")/.."
D=build/host; mkdir -p "$D"; P="${PYTHON:-/usr/bin/python3}"; export PYTHONDONTWRITEBYTECODE=1 AC79_SDK="${AC79_SDK:-$HOME/fw-AC79_AIoT_SDK}"
CC="cc -O1 -Wall -Wno-unused-function -Wno-empty-body -fsanitize=undefined,address -fno-sanitize-recover=undefined -DBOARD_SMK37=1"
falhou=0
roda() { echo "== $1"; shift; "$@" || falhou=1; }
PAC=build/smk37/rainfm-smk37-pro-teste.fwsc
$CC -Ifirmware/hal -Itests -o $D/ent37 tests/smk37_entrada_test.c && roda "entrada: teclas, botões, knobs, pads, sliders, rodas, pedal, luzes" $D/ent37
$CC -Ifirmware/hal -o $D/mem37 tests/smk37_memoria_test.c && roda "mapa da memória: nada fora das áreas permitidas" $D/mem37
$CC -Ifirmware/src -o $D/rodas37 tests/smk37_rodas_test.c && roda "rodas e pedal" $D/rodas37
$CC -o $D/ota37 tests/smk37_ota_test.c && roda "atualização pelo USB (lado do firmware)" $D/ota37 $PAC
for m in 1 2; do $CC -DT_MODEL=$m -o $D/ota37m tests/smk37_ota_test.c && roda "... com o nome do modelo $m (1 Elite, 2 MKE-P37)" $D/ota37m $PAC; done
# um "firmware antigo": o mesmo pacote com outro conteúdo
"$P" - <<'PY' || falhou=1
import sys
from pathlib import Path
sys.path.insert(0, "tools")
import fm1pkg_make as m
app, ota = Path("build/smk37/felucca.bin").read_bytes(), Path("build/smk37/loader/ota.bin").read_bytes()
m.SDK = None
m.escolhe_placa("smk37")
velho = app[:0x1000] + bytes(b ^ 0x5A for b in app[0x1000:0x40000])
Path("build/host/velho37.fwsc").write_bytes(m.ufw(m.flash_image(velho, m.KEY), ota, "SMK-37 Pro_901"))
PY
$CC -o $D/carga37 tests/smk37_carga_test.c && roda "carregador: só a área do firmware; pacote e aparelho trocados" $D/carga37 $D/velho37.fwsc $PAC build/chuvafm.fwsc
roda "pacote: identidade, tamanho e tabela de regiões do oficial V016" "$P" tests/smk37_pacote_test.py $PAC
VOLTA="${VOLTA_SMK37:-volta/smk37-pro/sloop-pro-2.8.4.fwsc}"; [ -f "$VOLTA" ] || VOLTA=
roda "aceite: as condições do SLOOP PRO que está no teclado${VOLTA:+, comparado com ele}" "$P" tests/smk37_aceite_test.py $PAC $VOLTA
roda "cabo: cópia, devolução, foto e botões (firmware no emulador)" "$P" tests/smk37_cabo_teste.py $COPIA_SMK37
roda "instalador: só SMK-37 recebe, nos dois sentidos" "$P" tests/smk37_instala_test.py $PAC build/chuvafm.fwsc
roda "pinos: o que o firmware compilado toca" "$P" tests/smk37_pinos_test.py
[ $falhou = 0 ] && echo "TUDO CERTO" || { echo "ALGO FALHOU"; exit 1; }
