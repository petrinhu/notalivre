# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
# Linhas de medida do banco (NL-3.1d, passo 11): extrai NL-COPIA-MEDIDA e NL-MIGRACAO-MEDIDA do log do par, confere o formato
# (só números) e conta. Carregado por ponto.
if [ "${BASH_SOURCE[0]}" = "$0" ]; then
    echo "PARADA: arquivo de banco/ é carregado por ponto, não executável"
    exit 1
fi

# nl_banco_medidas LOG PAR RESUMO: imprime "NL-BANCO-MEDIDA par=PAR <linha>" só para as linhas que casam inteiras com o formato
# (lista branca de campos, só dígitos, sem caminho nem valor). Grava em RESUMO "copia migracao ruim". Uma linha fora do formato
# conta em ruim e não sai ao log público. Um awk só (L-11).
nl_banco_medidas() {
    awk -v par="$2" -v res="$3" '
        $0 ~ /^[0-9]+: QINFO  : [A-Za-z_][A-Za-z0-9_]*::[A-Za-z_][A-Za-z0-9_]*[(][A-Za-z0-9_]*[)] NL-(COPIA|MIGRACAO)-MEDIDA / {
            linha = $0
            sub(/^.*[)] /, "", linha)
            if (linha ~ /^NL-COPIA-MEDIDA tempo_ms=[0-9]+ bytes=[0-9]+ pico_kib=[0-9]+$/) {
                copia++; print "NL-BANCO-MEDIDA par=" par " " linha
            } else if (linha ~ /^NL-MIGRACAO-MEDIDA tempo_ms=[0-9]+ bytes=[0-9]+ pico_kib=[0-9]+$/) {
                migracao++; print "NL-BANCO-MEDIDA par=" par " " linha
            } else {
                ruim++
            }
        }
        END { print copia + 0, migracao + 0, ruim + 0 > res }
    ' "$1"
}
