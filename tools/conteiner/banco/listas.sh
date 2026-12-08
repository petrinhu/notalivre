# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
# Leitura das listas do banco (NL-3.1h): servidores e pares. Carregado por ponto. Exige NL_BANCO_DIR (tools/conteiner).
if [ "${BASH_SOURCE[0]}" = "$0" ]; then
    echo "PARADA: arquivo de banco/ é carregado por ponto, não executável"
    exit 1
fi

# nl_banco_servidor_de NOME: imprime "nome familia imagem metodo tls certificado" do servidor (6 colunas, servidores_banco.txt);
# rc 1 se o nome não existe.
nl_banco_servidor_de() {
    awk -v n="$1" '$0 !~ /^#/ && $1 == n { print; achou = 1 } END { exit !achou }' "$NL_BANCO_DIR/servidores_banco.txt"
}

# nl_banco_pares_de DISTRO: imprime o nome de cada servidor do par da distro, um por linha.
nl_banco_pares_de() {
    awk -v d="$1" '$0 !~ /^#/ && $1 == d { print $2 }' "$NL_BANCO_DIR/matriz_banco.txt"
}

# nl_banco_lista_fixture: caminho da lista da fixture realista. NL_BANCO_FIXTURE_LISTA só vale com a marca do autoteste
# (NL_AUTOTESTE_BANCO=1, exportada pelo autoteste); sem ela, o ambiente não troca a lista (revisão de segurança, 5b).
nl_banco_lista_fixture() {
    if [ "${NL_AUTOTESTE_BANCO:-}" = 1 ] && [ -n "${NL_BANCO_FIXTURE_LISTA:-}" ]; then
        printf '%s\n' "$NL_BANCO_FIXTURE_LISTA"
    else
        printf '%s\n' "$NL_BANCO_DIR/pares_fixture_realista.txt"
    fi
}

# nl_banco_na_fixture DISTRO NOME: sai 0 só se o par está na lista da fixture.
nl_banco_na_fixture() {
    awk -v d="$1" -v n="$2" '$0 !~ /^#/ && $1 == d && $2 == n { achou = 1 } END { exit !achou }' "$(nl_banco_lista_fixture)"
}

# nl_banco_conferir_fixture: antes do primeiro par. PARADA (rc 1) se a lista tem par fora de matriz_banco.txt, ou se deixa
# só parte dos pares de uma distro (o slots: do ci.yml é um número por distro, e n_por_par tem de bater dentro dela).
nl_banco_conferir_fixture() {
    local lista d n n_l n_m ruins
    if [ -n "${NL_BANCO_FIXTURE_LISTA:-}" ] && [ "${NL_AUTOTESTE_BANCO:-}" != 1 ]; then
        echo "PARADA: NL_BANCO_FIXTURE_LISTA só vale no autoteste (NL_AUTOTESTE_BANCO)"; return 1
    fi
    lista="$(nl_banco_lista_fixture)"
    [ -r "$lista" ] || { echo "PARADA: lista da fixture ilegível ($lista)"; return 1; }
    # Revisão de segurança (5a): cada linha útil tem exatamente dois campos (distro e nome). Campo a mais, ou comentário no
    # fim da linha, dá PARADA; antes, passava calado, porque o read só pegava dois campos.
    ruins="$(awk '$0 !~ /^#/ && NF && NF != 2 { n++ } END { print n + 0 }' "$lista")"
    if [ "$ruins" != 0 ]; then
        echo "PARADA: lista da fixture: linha malformada ($ruins linha(s) com campo a mais ou a menos de 2)"; return 1
    fi
    while read -r d n; do
        [ -n "$d" ] || continue
        awk -v d="$d" -v n="$n" '$0 !~ /^#/ && $1 == d && $2 == n { achou = 1 } END { exit !achou }' "$NL_BANCO_DIR/matriz_banco.txt" \
            || { echo "PARADA: lista da fixture: par $d/$n fora de matriz_banco.txt"; return 1; }
    done < <(awk '$0 !~ /^#/ && NF { print $1, $2 }' "$lista")
    for d in $(awk '$0 !~ /^#/ && NF { print $1 }' "$lista" | sort -u); do
        n_l="$(awk -v d="$d" '$0 !~ /^#/ && NF && $1 == d { n++ } END { print n + 0 }' "$lista")"
        n_m="$(awk -v d="$d" '$0 !~ /^#/ && NF && $1 == d { n++ } END { print n + 0 }' "$NL_BANCO_DIR/matriz_banco.txt")"
        if [ "$n_l" != "$n_m" ]; then
            echo "PARADA: lista da fixture divide a distro $d ($n_l de $n_m pares)"; return 1
        fi
    done
    return 0
}
