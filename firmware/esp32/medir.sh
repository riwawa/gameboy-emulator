#!/bin/zsh
# Compila, grava e le a serial do ESP32 (idf.py monitor exige TTY; aqui lemos com pyserial).
#   PROF=1 firmware/esp32/medir.sh [SEGUNDOS]
# PROF=0 (padrao): sem sondas de ccount (GB_PROFILE). PROF=1: com sondas (so proporcao vale).
# As opcoes (-O2, assert off, flash 80 MHz...) vem de firmware/esp32/sdkconfig.defaults.
# O build e o sdkconfig vao para /tmp/gbbuild_p$PROF: nada de firmware/esp32/build.
cd "$(dirname "$0")"
. "$HOME/.espressif/tools/activate_idf_v6.1.sh" >/dev/null 2>&1 || true
PORT=${PORT:-/dev/cu.usbserial-0001}
PROF=${PROF:-0}
B=/tmp/gbbuild_p${PROF}_i${IRAM:-0}_m${MIX:-0}
NOPROF=1; [ "$PROF" = 1 ] && NOPROF=0
ARGS=(-B $B -DSDKCONFIG=$B/sdkconfig -DGB_NOPROF=$NOPROF -DGB_IRAM=${IRAM:-0} -DGB_MIX_EMIT=${MIX:-0})
[ -f $B/sdkconfig ] || echo "(sdkconfig novo, gerado de sdkconfig.defaults)"
idf.py $ARGS build 2>&1 | grep -E "rror|warning: |Project build|Bootloader binary size" | grep -v "error.c.obj" | head -20
idf.py $ARGS -p "$PORT" flash 2>&1 | grep -E "Hash of data verified|rror" | head -3
"$HOME/.espressif/tools/python/v6.1/venv/bin/python" - "$PORT" "${1:-14}" <<'PY'
import sys, time, serial
s = serial.Serial(sys.argv[1], 115200, timeout=0.5)
s.setDTR(False); s.setRTS(True); time.sleep(0.1); s.setRTS(False)     # pulso em EN: reinicia a placa
t = time.time() + float(sys.argv[2])
buf = b""
while time.time() < t:
    buf += s.read(4096)
for l in buf.decode(errors="replace").splitlines():
    if l.startswith(("quadro", "sonda", "us/quadro", "Jogo", "emu_", "CPU", "Guru", "abort", "perf", "prof")) or "rror" in l:
        print(l)
PY
