#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 BitsLabs LLC
# SPDX-License-Identifier: AGPL-3.0-or-later

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT="$ROOT/web/wordpress/qtcrcrev/assets"

if ! command -v em++ >/dev/null 2>&1; then
    printf 'Emscripten is not active. Install emsdk, then run: source /path/to/emsdk/emsdk_env.sh\n' >&2
    exit 1
fi

python3 -I "$ROOT/generate_presets.py" "$ROOT/models" "$OUT/presets.js"

em++ \
    -std=c++20 -O3 -flto -fno-exceptions -fno-rtti \
    -Wl,--strip-all \
    -I"$ROOT/src" \
    "$ROOT/src/crc_reveng.cpp" \
    "$ROOT/web/wasm/crc_wasm.cpp" \
    -o "$OUT/crc-wasm.js" \
    -sWASM_BIGINT=1 \
    -sMODULARIZE=1 \
    -sEXPORT_NAME=QtCrcRevModule \
    -sENVIRONMENT=web,worker \
    -sALLOW_MEMORY_GROWTH=1 \
    -sINITIAL_MEMORY=16777216 \
    -sSTACK_SIZE=1048576 \
    -sFILESYSTEM=0 \
    -sDISABLE_EXCEPTION_CATCHING=1 \
    -sDYNAMIC_EXECUTION=0 \
    -sASSERTIONS=0 \
    -sNO_EXIT_RUNTIME=1 \
    -sERROR_ON_UNDEFINED_SYMBOLS=1 \
    -sEXPORTED_RUNTIME_METHODS='["HEAPU8","HEAPU32"]' \
    -sEXPORTED_FUNCTIONS='["_malloc","_free","_crc_compute","_crc_compute128","_crc_self_test","_crc_reverse","_crc_reverse_result_ptr","_crc_reverse_result_count","_crc_reverse_assessment","_crc_plan","_crc_reverse_with_plan","_crc_plan_poly_ptr","_crc_plan_counts_ptr","_crc_plan_poly_count","_crc_plan_need_scan","_crc_plan_complete"]'

cp "$ROOT/web/crc-worker.js" "$OUT/"
cp "$OUT"/{crc-worker.js,crc-wasm.js,crc-wasm.wasm,presets.js} "$ROOT/web/static/assets/"
cp "$ROOT/COPYING" "$ROOT/web/static/"
cp "$ROOT/COPYING" "$OUT/../"
python3 -I "$ROOT/web/package_source.py"
printf 'Built QtCrcRev static and WordPress assets.\n'
