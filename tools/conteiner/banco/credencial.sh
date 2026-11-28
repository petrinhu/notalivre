# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
# Credencial de um par (NL-3.1h; NL-3.1c, passo 1): senhas aleatórias e root.cnf, sempre em pasta 0700. Carregado por ponto.
if [ "${BASH_SOURCE[0]}" = "$0" ]; then
    echo "PARADA: arquivo de banco/ é carregado por ponto, não executável"
    exit 1
fi

# nl_banco_credencial_nova DIR: cria DIR (0700), senha_root, senha_app, senha_produto e root.cnf (0600). Nenhuma senha vai a argv.
# senha_produto é a da conta notalivre_produto (8 privilégios, NL-3.1c passo 1).
nl_banco_credencial_nova() {
    umask 077
    mkdir -- "$1" || return 1
    od -An -tx1 -N24 /dev/urandom | tr -d ' \n' > "$1/senha_root" || return 1
    od -An -tx1 -N24 /dev/urandom | tr -d ' \n' > "$1/senha_app" || return 1
    od -An -tx1 -N24 /dev/urandom | tr -d ' \n' > "$1/senha_produto" || return 1
    { printf '[client]\nuser=root\npassword='; cat "$1/senha_root"; printf '\n'; } > "$1/root.cnf" || return 1
}

# nl_banco_conferir_senha_fora DIR LOG...: rc 0 só se nenhuma das três senhas aparece nos logs. Arquivo de senha ausente
# ou vazio é PARADA (rc 1): sem ele, o grep -f não acharia nada e a conferência passaria em falso.
nl_banco_conferir_senha_fora() {
    local dir="$1" nome
    shift
    for nome in senha_root senha_app senha_produto; do
        [ -s "$dir/$nome" ] || return 1
        if /usr/bin/grep -qF -f "$dir/$nome" "$@" 2>/dev/null; then return 1; fi
    done
    return 0
}

# nl_banco_apagar_credencial DIR: só apaga pasta com o prefixo de credencial do NL-3.1h (L-53: ls antes do rm).
nl_banco_apagar_credencial() {
    case "$1" in
        /var/tmp/notalivre-nl31h-cred-*) ;;
        *) echo "PARADA: caminho de credencial fora do padrão: $1"; return 1 ;;
    esac
    ls -d -- "$1" >/dev/null || return 1
    rm -rf -- "$1"
}
