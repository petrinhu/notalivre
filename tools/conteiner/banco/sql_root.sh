# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
# SQL que o root roda no servidor do par (NL-3.1h): cliente, conta de teste, método e privilégios. Carregado por ponto.
if [ "${BASH_SOURCE[0]}" = "$0" ]; then
    echo "PARADA: arquivo de banco/ é carregado por ponto, não executável"
    exit 1
fi

# nl_banco_cliente CONTEINER FAMILIA [args]: cliente da família com o arquivo de opções do root, por TCP em 127.0.0.1.
nl_banco_cliente() {
    local cont="$1" fam="$2" cli
    case "$fam" in
        mysql) cli=mysql ;;
        mariadb) cli=mariadb ;;
        *) return 1 ;;
    esac
    shift 2
    docker exec -i "$cont" "$cli" --defaults-extra-file=/run/nl/root.cnf --protocol=TCP -h 127.0.0.1 "$@"
}

# nl_banco_criar_conta_teste CONTEINER FAMILIA METODO DIR: banco notalivre_teste e conta com o método e 8 privilégios.
# O SQL vai para um arquivo 0600 dentro de DIR e entra pelo stdin; a senha só passa pelo arquivo, nunca por argv.
nl_banco_criar_conta_teste() {
    local cont="$1" fam="$2" metodo="$3" dir="$4" sql senha
    sql="$dir/conta.sql"
    senha="$(cat "$dir/senha_app")"
    umask 077
    printf 'CREATE DATABASE IF NOT EXISTS notalivre_teste;\n' > "$sql"
    if [ "$fam" = mysql ]; then
        printf "CREATE USER IF NOT EXISTS 'notalivre_teste'@'%%' IDENTIFIED WITH %s BY '%s';\n" "$metodo" "$senha" >> "$sql"
    else
        printf "CREATE USER IF NOT EXISTS 'notalivre_teste'@'%%' IDENTIFIED VIA %s USING PASSWORD('%s');\n" "$metodo" "$senha" >> "$sql"
    fi
    printf "GRANT SELECT, INSERT, UPDATE, DELETE, CREATE, CREATE TEMPORARY TABLES, DROP, ALTER, INDEX ON \`notalivre\\_%%\`.* TO 'notalivre_teste'@'%%';\n" >> "$sql"
    printf 'FLUSH PRIVILEGES;\n' >> "$sql"
    nl_banco_cliente "$cont" "$fam" < "$sql"
}

# nl_banco_criar_conta_produto CONTEINER FAMILIA METODO DIR: conta notalivre_produto com exatamente os 8 privilégios que o
# script da NL-3.6 vai conceder (NL-3.1c, passo 1; plano da fatia, seção 5.3, DA-3.1c.15). A lista vem do m2 de
# docs/pesquisa/onda3_nl-i182.md:68, cada um exigido por pelo menos uma operação da cópia. Sem CREATE TEMPORARY TABLES e
# sem privilégio global. Não cria banco: o prefixo notalivre\_% cobre os que os slots criarem. A senha vem de DIR/senha_produto
# por arquivo 0600 e entra pelo stdin, como na conta de teste.
nl_banco_criar_conta_produto() {
    local cont="$1" fam="$2" metodo="$3" dir="$4" sql senha
    sql="$dir/conta_produto.sql"
    senha="$(cat "$dir/senha_produto")"
    umask 077
    if [ "$fam" = mysql ]; then
        printf "CREATE USER IF NOT EXISTS 'notalivre_produto'@'%%' IDENTIFIED WITH %s BY '%s';\n" "$metodo" "$senha" > "$sql"
    else
        printf "CREATE USER IF NOT EXISTS 'notalivre_produto'@'%%' IDENTIFIED VIA %s USING PASSWORD('%s');\n" "$metodo" "$senha" > "$sql"
    fi
    printf "GRANT SELECT, INSERT, UPDATE, DELETE, CREATE, DROP, ALTER, INDEX ON \`notalivre\\_%%\`.* TO 'notalivre_produto'@'%%';\n" >> "$sql"
    printf 'FLUSH PRIVILEGES;\n' >> "$sql"
    nl_banco_cliente "$cont" "$fam" < "$sql"
}

# nl_banco_ler_metodo CONTEINER FAMILIA: imprime o plugin da conta de teste, lido pelo root.
nl_banco_ler_metodo() {
    printf "SELECT plugin FROM mysql.user WHERE user='notalivre_teste' AND host='%%';\n" | nl_banco_cliente "$1" "$2" -N
}

# nl_banco_ler_ssl_cert CONTEINER FAMILIA: imprime a linha de ssl_cert (nome TAB valor), lida pelo root. Valor vazio é
# o esperado quando o certificado está em memória (classe memoria, NL-3.1h, seção 1.3).
nl_banco_ler_ssl_cert() {
    printf "SHOW GLOBAL VARIABLES LIKE 'ssl_cert';\n" | nl_banco_cliente "$1" "$2" -N
}
