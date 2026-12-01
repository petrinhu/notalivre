# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
# Diretório preso do banco (NL-3.1d, passo 11): deixa, como root do servidor do par, um diretório com o nome de um banco de
# trabalho, fora do dicionário, para a rodada do preso medir se o servidor o mostra como banco. Carregado por ponto.
if [ "${BASH_SOURCE[0]}" = "$0" ]; then
    echo "PARADA: arquivo de banco/ é carregado por ponto, não executável"
    exit 1
fi

# nl_banco_preparar_preso CONTEINER FAMILIA FASE: FASE é primeiro (notalivre_restauro) ou os_dois (notalivre_restauro2). Os dois
# nomes são literais daqui; nunca vêm de teste nem de log. Faz DROP DATABASE IF EXISTS pelo stdin, lê @@datadir, cria o
# diretório com docker exec como root e dono mysql, e imprime sim ou nao: se o banco aparece em SHOW DATABASES como root.
# Cada passo tem o seu rc, e a falha de cliente não vira resposta (revisão de segurança, 5d): 1 DROP, 2 @@datadir,
# 3 diretório, 4 SHOW DATABASES. O sim vem só do SHOW, nunca da falha do cliente.
nl_banco_preparar_preso() {
    local cont="$1" fam="$2" fase="$3" nome datadir mostrados
    case "$fase" in
        primeiro) nome=notalivre_restauro ;;
        os_dois) nome=notalivre_restauro2 ;;
        *) return 1 ;;
    esac
    printf 'DROP DATABASE IF EXISTS %s;\n' "$nome" | nl_banco_cliente "$cont" "$fam" >/dev/null || return 1
    datadir="$(printf 'SELECT @@datadir;\n' | nl_banco_cliente "$cont" "$fam" -N)" || return 2
    datadir="${datadir%/}"
    [ -n "$datadir" ] || return 2
    docker exec -u 0 "$cont" sh -c 'mkdir -- "$1" && chown mysql:mysql -- "$1"' sh "$datadir/$nome" >/dev/null || return 3
    mostrados="$(printf 'SHOW DATABASES;\n' | nl_banco_cliente "$cont" "$fam" -N)" || return 4
    if printf '%s\n' "$mostrados" | /usr/bin/grep -Fxq "$nome"; then
        echo sim
    else
        echo nao
    fi
}
