#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
# Autoteste do portão de histórico (NL-3.E, L-36: portão só conta depois de visto reprovar).
# Os repositórios são criados na hora, em TMPDIR; nenhuma chave ou fixture de segredo fica versionada.
# Controles:
#   H1 .git-arquivo pendurado (o defeito medido: gitleaks com rc 0 e "0 commits scanned") reprova por piso;
#   H2 repositório sem commit (zero commits lidos) reprova por piso;
#   H3 repositório com 1 commit limpo passa e informa commits_lidos=1;
#   H4 chave privada commitada reprova e o rc 1 do gitleaks chega ao veredito;
#   H5 clone raso (--depth 1) com commits reprova: o piso não pega histórico incompleto (NL-3.E, revisão);
#   H6 segredo só em HEAD destacado (nenhum branch nem tag aponta para ele) reprova (NL-3.E, revisão r2);
#   H7 segredo só em tag, com branches limpos, reprova (NL-3.E, revisão r2);
#   H8 a secret that only the merge commit has (written while resolving a conflict) fails;
#   H9 a history that git cannot read to the end fails, although gitleaks exits 0 with commits read.
# Uso: autoteste_historico.sh   (sem argumentos; roda no contêiner de higiene)
set -u

DIR="$(cd "$(dirname "$0")" && pwd)"
PORTAO="$DIR/higiene_historico.sh"
TMP="$(mktemp -d "${TMPDIR:-/var/tmp}/historico-autoteste.XXXXXX")" || exit 1
trap 'rm -rf -- "$TMP"' EXIT
FALHAS=0
CFG='[extend]
useDefault = true'

# controle NOME RC_ESPERADO REGEX RAIZ: roda o portão e exige rc EXATO e a linha esperada.
controle() {
    local nome="$1" rc_esp="$2" regex="$3" raiz="$4" saida rc
    saida="$TMP/$nome.out"
    sh "$PORTAO" "$raiz" > "$saida" 2>&1
    rc=$?
    if [ "$rc" -eq "$rc_esp" ] && grep -qE "$regex" "$saida"; then
        echo "[VERDE] $nome: rc=$rc (esperado $rc_esp)"
    else
        echo "[VERMELHO] $nome: rc=$rc (esperado $rc_esp), saída:"
        sed 's/^/   | /' "$saida"
        FALHAS=$((FALHAS + 1))
    fi
}

# H1: .git-arquivo apontando para fora da árvore (o que a cópia de worktree deixava para o gitleaks).
H1="$TMP/h1"; mkdir -p "$H1"
printf 'gitdir: /nao/existe/.git/worktrees/x\n' > "$H1/.git"
printf '%s\n' "$CFG" > "$H1/.gitleaks.toml"
echo x > "$H1/a.txt"
controle h1-gitfile-pendurado 1 'REPROVA: piso de varredura' "$H1"

# H2: repositório sem nenhum commit.
H2="$TMP/h2"; git init -q "$H2"
printf '%s\n' "$CFG" > "$H2/.gitleaks.toml"
controle h2-zero-commits 1 'REPROVA: piso de varredura' "$H2"

# H3: repositório com 1 commit limpo.
H3="$TMP/h3"; git init -q "$H3"
printf '%s\n' "$CFG" > "$H3/.gitleaks.toml"
echo limpo > "$H3/a.txt"
git -C "$H3" add a.txt .gitleaks.toml
git -C "$H3" -c user.name=autoteste -c user.email=autoteste@invalid -c core.hooksPath=/dev/null \
    commit -q -m "test: fixture limpa" || { echo "ABORTA: commit da fixture H3"; exit 1; }
controle h3-commit-limpo 0 '^commits_lidos=1 gitleaks_rc=0$' "$H3"

# H4: chave privada commitada. O cabeçalho é montado na hora, para o texto do autoteste não casar o próprio gitleaks.
H4="$TMP/h4"; git init -q "$H4"
printf '%s\n' "$CFG" > "$H4/.gitleaks.toml"
{
    printf '%s\n' "-----BEGIN RSA ""PRIVATE KEY-----"
    printf '%s\n' "MIIBOgIBAAJBAKj34GkxFhD90vcNLYLInFEX6Ppy1tPf9Cnzj4p4WGeKLs1Pt8Qu"
    printf '%s\n' "-----END RSA ""PRIVATE KEY-----"
} > "$H4/chave.txt"
git -C "$H4" add chave.txt .gitleaks.toml
git -C "$H4" -c user.name=autoteste -c user.email=autoteste@invalid -c core.hooksPath=/dev/null \
    commit -q -m "test: fixture com chave" || { echo "ABORTA: commit da fixture H4"; exit 1; }
controle h4-chave-commitada 1 'REPROVA: gitleaks rc=1' "$H4"

# H5: clone raso (--depth 1) com commits. O piso (>= 1 commit) não pega: o histórico é incompleto e o portão tem de reprovar.
H5O="$TMP/h5-origem"; git init -q "$H5O"
echo um > "$H5O/a.txt"; git -C "$H5O" add a.txt
git -C "$H5O" -c user.name=autoteste -c user.email=autoteste@invalid -c core.hooksPath=/dev/null commit -q -m "test: origem 1" || { echo "ABORTA: commit 1 da origem H5"; exit 1; }
echo dois > "$H5O/a.txt"; git -C "$H5O" add a.txt
git -C "$H5O" -c user.name=autoteste -c user.email=autoteste@invalid -c core.hooksPath=/dev/null commit -q -m "test: origem 2" || { echo "ABORTA: commit 2 da origem H5"; exit 1; }
H5="$TMP/h5"; git clone -q --depth 1 "file://$H5O" "$H5" || { echo "ABORTA: clone raso da fixture H5"; exit 1; }
printf '%s\n' "$CFG" > "$H5/.gitleaks.toml"
controle h5-clone-raso 1 'REPROVA: repositório raso' "$H5"

# Chave falsa para os controles de escopo de refs: montada na hora, para o texto do autoteste não casar o próprio gitleaks.
grava_chave() {
    {
        printf '%s\n' "-----BEGIN RSA ""PRIVATE KEY-----"
        printf '%s\n' "MIIBOgIBAAJBAKj34GkxFhD90vcNLYLInFEX6Ppy1tPf9Cnzj4p4WGeKLs1Pt8Qu"
        printf '%s\n' "-----END RSA ""PRIVATE KEY-----"
    } > "$1"
}
GIT_AUT=(-c user.name=autoteste -c user.email=autoteste@invalid -c core.hooksPath=/dev/null)

# H6: commit só em HEAD destacado (main aponta para o commit limpo; nenhum branch nem tag aponta para o commit com segredo).
# Uma cópia que não lê o HEAD dá verde falso sobre o commit que vai ao CI.
H6="$TMP/h6"; git init -q -b main "$H6"
printf '%s\n' "$CFG" > "$H6/.gitleaks.toml"
echo limpo > "$H6/a.txt"; git -C "$H6" add a.txt
git -C "$H6" "${GIT_AUT[@]}" commit -q -m "test: limpo em main" || { echo "ABORTA: commit limpo H6"; exit 1; }
git -C "$H6" checkout -q --detach
grava_chave "$H6/chave.txt"; git -C "$H6" add chave.txt
git -C "$H6" "${GIT_AUT[@]}" commit -q -m "test: segredo em HEAD destacado" || { echo "ABORTA: commit com segredo H6"; exit 1; }
controle h6-so-em-head-destacado 1 'REPROVA: gitleaks rc=1' "$H6"

# H7: segredo só em tag, com branches presentes (main limpo; a tag v1 aponta para o commit com segredo).
H7="$TMP/h7"; git init -q -b main "$H7"
printf '%s\n' "$CFG" > "$H7/.gitleaks.toml"
echo limpo > "$H7/a.txt"; git -C "$H7" add a.txt
git -C "$H7" "${GIT_AUT[@]}" commit -q -m "test: limpo em main" || { echo "ABORTA: commit limpo H7"; exit 1; }
git -C "$H7" checkout -q --detach
grava_chave "$H7/chave.txt"; git -C "$H7" add chave.txt
git -C "$H7" "${GIT_AUT[@]}" commit -q -m "test: segredo na tag" || { echo "ABORTA: commit com segredo H7"; exit 1; }
git -C "$H7" tag v1
git -C "$H7" checkout -q main
controle h7-so-em-tag 1 'REPROVA: gitleaks rc=1' "$H7"

# H8: neither parent has the secret; without `remerge`, git shows nothing of a merge commit.
H8="$TMP/h8"; git init -q -b main "$H8"
printf '%s\n' "$CFG" > "$H8/.gitleaks.toml"
echo limpo > "$H8/a.txt"; git -C "$H8" add a.txt
git -C "$H8" "${GIT_AUT[@]}" commit -q -m "test: pai 1" || { echo "ABORTA: pai 1 H8"; exit 1; }
PAI2="$(git -C "$H8" "${GIT_AUT[@]}" commit-tree -p HEAD -m "test: pai 2" "HEAD^{tree}")" || { echo "ABORTA: pai 2 H8"; exit 1; }
grava_chave "$H8/chave.txt"; git -C "$H8" add chave.txt
MESCLA="$(git -C "$H8" "${GIT_AUT[@]}" commit-tree -p HEAD -p "$PAI2" -m "test: segredo na mescla" "$(git -C "$H8" write-tree)")" || { echo "ABORTA: mescla H8"; exit 1; }
git -C "$H8" update-ref refs/heads/main "$MESCLA"
controle h8-so-no-commit-de-mescla 1 'REPROVA: gitleaks rc=1' "$H8"

# H9: the blob of the oldest of 200 commits is missing. git fails only at the end, after gitleaks read the others.
H9="$TMP/h9"; git init -q -b main "$H9"
printf '%s\n' "$CFG" > "$H9/.gitleaks.toml"
echo primeiro > "$H9/a0.txt"; git -C "$H9" add a0.txt
git -C "$H9" "${GIT_AUT[@]}" commit -q -m "test: 0" || { echo "ABORTA: commit 0 H9"; exit 1; }
for i in $(seq 1 200); do
    printf 'commit refs/heads/main\ncommitter t <t@invalid> %s +0000\ndata 1\nx\n' "$((4000000000 + i))"
    if [ "$i" -eq 1 ]; then echo "from refs/heads/main^0"; fi
    printf 'M 100644 inline a%s.txt\ndata <<FIM\n%s\nFIM\n\n' "$i" "$(seq 1 3000)"
done | git -C "$H9" fast-import --quiet || { echo "ABORTA: historico H9"; exit 1; }
BLOB="$(git -C "$H9" rev-parse main:a0.txt)"
rm -f -- "$H9/.git/objects/${BLOB:0:2}/${BLOB:2}"
controle h9-git-falha-no-meio 1 'REPROVA: o git falhou no meio' "$H9"

echo "FALHAS=$FALHAS"
[ "$FALHAS" -eq 0 ] || { echo "AUTOTESTE HISTORICO: REPROVADO"; exit 1; }
echo "AUTOTESTE HISTORICO: todos os controles conferem"
exit 0
