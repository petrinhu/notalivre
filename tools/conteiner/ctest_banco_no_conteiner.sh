#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
# Corpo do executor do banco (NL-3.1h, v3.19), DENTRO do contêiner que banco/executor.sh sobe: o ctest do preset banco e,
# sempre, a linha NL-PIDS do próprio contêiner, o pico do uid 1000. Ela é lida de dentro porque o --rm apaga o cgroup antes
# de o host conseguir ler. A linha sai também com o ctest vermelho, e o trap EXIT não muda o rc (molde:
# executar_no_conteiner.sh). Roda com bash, nunca sh (no Ubuntu e no Mint, sh é dash).
# NL-3.1d, passo 11: aceita --rotulos (imprime NL-BANCO-ROTULOS, contada por ctest -N -L) e um filtro -L ou -LE com a expressão
# de rótulo. Sem argumento, roda o ctest inteiro, como antes.
# Uso: bash /src/tools/conteiner/ctest_banco_no_conteiner.sh [--rotulos] [-L|-LE EXPRESSAO]     (cwd: /src)
set -u
. "$(dirname "${BASH_SOURCE[0]}")/medir_pids_conteiner.sh"
trap 'nl_pids_linha' EXIT
mkdir -p "$HOME" || exit 2
# NL-3.1a (H-G): o preset vem de NL_PRESET_BANCO (banco, padrão, ou banco-asan), passado pelo executor.
PRESET="${NL_PRESET_BANCO:-banco}"
rotulos=0
modo=""
filtro=""
while [ "$#" -gt 0 ]; do
    case "$1" in
        --rotulos) rotulos=1; shift ;;
        -L|-LE) [ "$#" -ge 2 ] || { echo "PARADA: filtro $1 sem expressão"; exit 2; }; modo="$1"; filtro="$2"; shift 2 ;;
        *) echo "PARADA: argumento desconhecido do corpo do executor: $1"; exit 2 ;;
    esac
done

# nl_contar_rotulo EXPRESSAO: quantos testes tem o rótulo, pelo ctest -N (lista sem rodar). Sai 1 se a contagem não é número.
nl_contar_rotulo() {
    local n
    n="$(ctest --preset "$PRESET" -N -L "$1" | awk '/Total Tests:/ { print $NF + 0 }')"
    case "$n" in
        ''|*[!0-9]*) return 1 ;;
    esac
    printf '%s\n' "$n"
}

if [ "$rotulos" = 1 ]; then
    fixture="$(nl_contar_rotulo '^banco_fixture_realista$')" || { echo "PARADA: contagem de rótulos (fixture)"; exit 2; }
    preso_primeiro="$(nl_contar_rotulo '^banco_preso_primeiro$')" || { echo "PARADA: contagem de rótulos (preso primeiro)"; exit 2; }
    preso_os_dois="$(nl_contar_rotulo '^banco_preso_os_dois$')" || { echo "PARADA: contagem de rótulos (preso os dois)"; exit 2; }
    echo "NL-BANCO-ROTULOS fixture=$fixture preso_primeiro=$preso_primeiro preso_os_dois=$preso_os_dois"
fi

if [ -n "$modo" ]; then
    ctest --preset "$PRESET" --no-tests=error --output-on-failure --verbose "$modo" "$filtro"
else
    ctest --preset "$PRESET" --no-tests=error --output-on-failure --verbose
fi
