#!/usr/bin/env bash
# Confere a ponte, os arquivos do jogo e a partida local (abre o jogo por alguns segundos, sem EOS).
set -euo pipefail
HERE="$(dirname "$(readlink -f "$0")")"
. "$HERE/ambiente.sh"
echo "== Ponte EOS (teste local, sem rede)"
"$HERE/ponte/ssf2t_eos_bridge" --self-test
echo "== Jogo: arquivos base e TU, parametros da partida"
python3 -I "$HERE/tools/eos-casual-direct.py" validate --facts "$HERE/build-facts.json" \
  --exe "$HERE/jogo/ssf2t_hd_remix" --game-data "$HERE/jogo/game" --out "$DATA/resultados/verificar-$(date +%Y%m%d-%H%M%S)-$$"
echo
echo "PRONTO para a partida."
