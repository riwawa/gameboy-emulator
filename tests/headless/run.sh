#!/bin/sh
# Compila o harness contra um diretorio de core e roda a bateria de ROMs.
#   tests/headless/run.sh [DIR_RAIZ_DO_CORE] [SAIDA.txt]
# DIR_RAIZ_DO_CORE tem src/ e include/ (padrao: a raiz deste repositorio).
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../.." && pwd)
CORE=$(cd "${1:-$ROOT}" && pwd)
OUT=${2:-/dev/stdout}
BIN=$(mktemp -d)/harness
T=$ROOT/tests/roms/external/gb-test-roms
J=${GB_ROMS:-$HOME/gb-jogos}
CFLAGS=${HARNESS_CFLAGS:--O2}

# harness.c inclui ../../src/cpu.c: copiamos o harness para dentro do core testado.
mkdir -p "$CORE/tests/headless"
[ "$HERE" = "$CORE/tests/headless" ] || cp "$HERE/harness.c" "$CORE/tests/headless/harness.c"
SRCS=$(ls "$CORE"/src/*.c | grep -v '/cpu.c$')
clang $CFLAGS -w -I"$CORE/include" $SRCS "$CORE/tests/headless/harness.c" -o "$BIN"

run() { # nome rom quadros [extra...]
    n=$1; r=$2; q=$3; shift 3
    echo "== $n"
    "$BIN" "$r" "$q" "$@" | sed 's/^/   /'
}
{
run blargg_cpu_instrs      "$T/blargg/cpu_instrs.gb"        4500
run blargg_instr_timing    "$T/blargg/instr_timing.gb"      600
run blargg_mem_timing      "$T/blargg/mem_timing.gb"        900
for f in "$T"/blargg/individual/*.gb; do run "blargg_$(basename "$f" .gb)" "$f" 2000; done
for f in "$T"/mooneye_timer/*.gb "$T"/mooneye_misc/*.gb "$T"/mooneye_mbc1/*.gb; do
    run "mooneye_$(basename "$f" .gb)" "$f" 600
done
run dmg_acid2              "$T/acid2/dmg-acid2.gb"          60 -p /tmp/acid2.pgm
run tetris                 "$J/Tetris (World) (Rev 1).gb"   1200 -k "$HERE/tetris.keys" -p /tmp/tetris.pgm
run pokemon_blue           "$J/Pokemon - Blue Version (USA, Europe) (SGB Enhanced).gb" 1800 -k "$HERE/pokemon.keys" -p /tmp/pokemon.pgm
run mario_land             "$J/Super Mario Land (World).gb" 1200 -k "$HERE/tetris.keys"
run dr_mario               "$J/Dr. Mario (World).gb"        1200 -k "$HERE/tetris.keys"
run zelda_links_awakening  "$J/Legend of Zelda, The - Link's Awakening (USA, Europe).gb" 1500 -k "$HERE/tetris.keys"
} > "$OUT" 2>&1
