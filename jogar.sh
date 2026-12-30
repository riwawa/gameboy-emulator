#!/bin/bash
# Lista as ROMs de uma pasta e roda a escolhida. Uso: jogar [pasta]
# Funciona de qualquer pasta, inclusive por link simbolico (ln -s).
src="$0"
while [ -L "$src" ]; do
    d="$(cd "$(dirname "$src")" && pwd)"
    src="$(readlink "$src")"
    case "$src" in /*) ;; *) src="$d/$src" ;; esac
done
here="$(cd "$(dirname "$src")" && pwd)"
bin="$here/build/gameboy"
dir="${1:-$HOME/gb-jogos}"

[ -x "$bin" ] || { echo "jogar: $bin nao existe (rode make no repo)" >&2; exit 1; }
[ -d "$dir" ] || { echo "jogar: $dir nao e uma pasta" >&2; exit 1; }

shopt -s nullglob nocaseglob
roms=("$dir"/*.gb "$dir"/*.gbc)
[ ${#roms[@]} -gt 0 ] || { echo "jogar: nenhuma ROM em $dir" >&2; exit 1; }

PS3="Numero do jogo (q sai): "
select rom in "${roms[@]##*/}"; do
    case "$REPLY" in q|Q) exit 0 ;; esac
    [ -n "$rom" ] && exec "$bin" "$dir/$rom"
    echo "opcao invalida"
done
