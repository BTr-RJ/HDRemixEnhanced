#!/usr/bin/env bash
# Joga online pelo EOS neste Linux: sem codigo, IP, porta, Dev Auth Tool ou SSH.
# Opcoes repassadas a tools/online.py: --config <JSON EOS> (lembrado), --route auto|relay|direct.
set -euo pipefail
HERE="$(dirname "$(readlink -f "$0")")"
. "$HERE/ambiente.sh"
export SSF2T_INPUT_DELAY="${SSF2T_INPUT_DELAY:-1}"  # quadros: 0 ou 1; vale so para este PC
mkdir -p "$DATA"
# Telemetria do Wi-Fi (so leitura): economia de energia no inicio e eventos, ex. varredura de redes, com hora epoch.
W="$DATA/wifi-events.log"
if command -v iw >/dev/null; then
  for i in $(iw dev | awk '$1=="Interface"{print $2}'); do echo "$(date +%s.%N): inicio $i $(iw dev "$i" get power_save)"; done >> "$W"
  stdbuf -oL iw event -t >> "$W" 2>&1 &
  trap "kill $! 2>/dev/null || true" EXIT
fi
python3 -I "$HERE/tools/online.py" --exe "$HERE/jogo/ssf2t_hd_remix" --game-data "$HERE/jogo/game" \
  --bridge "$HERE/ponte/ssf2t_eos_bridge" --facts "$HERE/build-facts.json" --home "$DATA" "$@"
