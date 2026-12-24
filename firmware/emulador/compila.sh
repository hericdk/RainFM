#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# chuvaFM: o firmware inteiro em WebAssembly, para ver e ouvir sem o aparelho.   emulador/compila.sh [saida.wasm]
# precisa de /usr/bin/python3 com ziglang, e de build/gen (feito por compilar.sh)
set -e
cd "$(dirname "$0")/.."
R=$(pwd); SAI="${1:-$R/build/chuvafm.wasm}"; export PYTHONDONTWRITEBYTECODE=1
python3 tools/gen_ajuda.py build/gen/ajuda_texto.h > /dev/null
"${PYTHON:-/usr/bin/python3}" -m ziglang cc --target=wasm32-freestanding -O2 -s -fno-builtin -ffreestanding -nostdlib -w -DUI_SMALL= \
  -I build/gen -I firmware/src -I firmware/hal -I emulador -Wl,--no-entry -Wl,--export-memory -Wl,-z,stack-size=1048576 -Wl,--global-base=1048576 -o "$SAI" emulador/chuvafm_wasm.c
ls -la "$SAI" | awk '{print $5, $9}'
