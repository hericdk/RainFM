#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# RainFM: o firmware do SMK-37 PRO em WebAssembly, com a placa de mentira.   emulador/compila-smk37.sh [--idioma en] [saida.wasm]
set -e
cd "$(dirname "$0")/.."
R=$(pwd); export PYTHONDONTWRITEBYTECODE=1
mkdir -p build/smk37
if [ "$1" = "--idioma" ]; then
    I="$2"; S="${3:-$R/build/smk37/rainfm-smk37-$I.wasm}"
    "${PYTHON:-/usr/bin/python3}" tools/idioma.py "$I"
    exec sh "build/$I/firmware/emulador/compila-smk37.sh" "$S"
fi
SAI="${1:-$R/build/smk37/rainfm-smk37.wasm}"
"${PYTHON:-/usr/bin/python3}" tools/gen_tables.py build/gen/felucca_tables.h > /dev/null
"${PYTHON:-/usr/bin/python3}" tools/gen_ajuda.py build/gen/ajuda_texto.h --smk37 > /dev/null
"${PYTHON:-/usr/bin/python3}" -m ziglang cc --target=wasm32-freestanding -O2 -s -fno-builtin -ffreestanding -nostdlib -w -DUI_SMALL= -DBOARD_SMK37=1 \
  -I build/gen -I firmware/src -I firmware/hal -I emulador -I tests -Wl,--no-entry -Wl,--export-memory -Wl,-z,stack-size=1048576 -Wl,--global-base=1048576 -o "$SAI" emulador/chuvafm_wasm.c
ls -la "$SAI" | awk '{print $5, $9}'
