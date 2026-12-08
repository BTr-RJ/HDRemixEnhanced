#!/usr/bin/env bash
# Abre o launcher para instalar os SEUS arquivos do jogo em jogo/game e depois confere a instalacao.
set -euo pipefail
HERE="$(dirname "$(readlink -f "$0")")"
. "$HERE/ambiente.sh"
cat <<'TEXTO'
O launcher vai abrir. Instale o jogo com o seu pacote do jogo base (584108A4) e depois o Title Update (TU_...).
Quando o launcher mostrar a versao 0.0.2.3, feche-o sem clicar em Jogar. Nao instale atualizacoes do programa.
TEXTO
"$HERE/jogo/ssf2t_hd_remix" || echo "O launcher terminou com erro."
exec "$HERE/verificar.sh"
