#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# chuvaFM: o firmware inteiro em WebAssembly, para ver e ouvir sem o aparelho.   emulador/compila.sh [saida.wasm]
# precisa de /usr/bin/python3 com ziglang, e de build/gen (feito por compilar.sh)
#   emulador/compila.sh --idioma en [saida.wasm]     as telas em outro idioma (depois de compilar.sh --idioma en); sai em build/chuvafm-en.wasm
#   emulador/compila.sh --sonda en [saida.wasm]      e anota cada texto escrito (tests/idioma_telas.mjs); pt também; sai em build/sonda-en.wasm
set -e
DE=$(pwd)
cd "$(dirname "$0")/.."
R=$(pwd); export PYTHONDONTWRITEBYTECODE=1
case "$1" in --idioma|--sonda)
    I="$2"; [ "$1" = "--sonda" ] && { N="sonda-$I"; X="--sonda"; D="$I-sonda"; } || { N="chuvafm-$I"; X=""; D="$I"; }
    S="${3:-$R/build/$N.wasm}"; case "$S" in /*) ;; *) S="$DE/$S" ;; esac      # caminho a partir de onde o comando foi dado
    "${PYTHON:-/usr/bin/python3}" tools/idioma.py "$I" $X
    if [ ! -d "build/$D/firmware/build/gen" ] && [ "$X" ]; then G="build/$I/firmware/build/gen"; [ "$I" = pt ] && G=build/gen; cp -R "$G" "build/$D/firmware/build/gen"; fi
    exec "build/$D/firmware/emulador/compila.sh" "$S" ;;
esac
SAI="${1:-$R/build/chuvafm.wasm}"
python3 tools/gen_tables.py build/gen/felucca_tables.h > /dev/null
python3 tools/gen_ajuda.py build/gen/ajuda_texto.h > /dev/null
"${PYTHON:-/usr/bin/python3}" -m ziglang cc --target=wasm32-freestanding -O2 -s -fno-builtin -ffreestanding -nostdlib -w -DUI_SMALL= \
  -I build/gen -I firmware/src -I firmware/hal -I emulador -Wl,--no-entry -Wl,--export-memory -Wl,-z,stack-size=1048576 -Wl,--global-base=1048576 -o "$SAI" emulador/chuvafm_wasm.c
ls -la "$SAI" | awk '{print $5, $9}'
