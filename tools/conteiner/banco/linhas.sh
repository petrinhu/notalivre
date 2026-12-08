# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
# Linhas de saída do harness do banco (NL-3.1h): só imprimem. Carregado por ponto.
if [ "${BASH_SOURCE[0]}" = "$0" ]; then
    echo "PARADA: arquivo de banco/ é carregado por ponto, não executável"
    exit 1
fi

# nl_banco_linha_par DISTRO NOME VERSAO METODO TLS CONTAGEM RC
# TLS é "ver_NL-BANCO-TLS": a verificação do TLS está na linha NL-BANCO-TLS do próprio par, não é constante.
nl_banco_linha_par() {
    echo "NL-BANCO par=$1/$2 versao=$3 metodo=$4 tls=$5 $6 rc=$7"
}

# nl_banco_linha_resumo ESPERADOS EXECUTADOS VERDES VERMELHOS N_POR_PAR (N_POR_PAR é o número de linhas NL-TLS por par, ou divergente)
nl_banco_linha_resumo() {
    echo "NL-BANCO-RESUMO pares_esperados=$1 executados=$2 verdes=$3 vermelhos=$4 n_por_par=$5"
}

# nl_banco_linha_rotulos DISTRO NOME FIXTURE PRESO_PRIMEIRO PRESO_OS_DOIS: a contagem de rótulos do par (NL-3.1d, passo 11).
nl_banco_linha_rotulos() {
    echo "NL-BANCO-ROTULOS par=$1/$2 fixture=$3 preso_primeiro=$4 preso_os_dois=$5"
}

# nl_banco_linha_fase DISTRO NOME FASE TESTES: rodada de fase presa sem testes (não sobe contêiner).
nl_banco_linha_fase() {
    echo "NL-BANCO-FASE par=$1/$2 fase=$3 testes=$4"
}

# nl_banco_linha_preso DISTRO NOME FASE VISIVEL: rodada de fase presa com testes; VISIVEL é sim ou nao (SHOW DATABASES como root).
nl_banco_linha_preso() {
    echo "NL-BANCO-PRESO par=$1/$2 fase=$3 visivel_como_banco=$4"
}
