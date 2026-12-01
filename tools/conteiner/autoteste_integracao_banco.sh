#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
# Autoteste do harness de integração com banco (NL-3.1h, V-a; L-35, L-36). Cada caso exige o trecho específico da PARADA
# (ou da linha de resultado) que o harness precisa dar, e o rc. Um caso só passa com a saída e o rc que o harness deve dar.
# Não sobe contêiner: o docker é um de mentira no PATH. O de mentira lê a entrada do exec -i (como o docker real) e
# responde ao que o harness pede: portão de funções, servidor, prontidão, conta, plugin, versão, sonda e executor.
# Casos (46; os 40 a 44 são da revisão de segurança do passo 11 (vermelhos no R); os 29 a 38 são do passo 11 da NL-3.1d, vermelhos no R e verdes no G: medida da cópia, linha de medida, fixture
# realista, migração medida, lista da fixture, fase sem testes e diretório preso; o 39 é o corpo do executor com --rotulos
# (ctest falso, sem contêiner), além dos dez da ordem; o 16b é o GRANT da conta do produto nas duas
# famílias, NL-3.1c passo 1; os 26, 27 e 28 são do H-R do NL-3.1a, vermelhos até o H-G): servidor ausente; zero testes banco; build sem NL_TESTES_BANCO; junitxml do par anterior; junitxml com
# skipped; limpeza em falha; docker run sem o vetor da cota; par fora da matriz; arquivo de banco/ executado direto;
# portão de funções sem linha; portão de funções com faltam; só três linhas NL-TLS; volume do Qt ausente; classe disco
# sem PEM; controle verde; todos com dois pares; GRANT da conta de teste; só três linhas NL-CONECTOR; ruído e reimpressão
# sem número não contam; sem NL-PIDS; NL-PIDS sem número; NL-PIDS com eventos_max; corpo do executor; teto 256 do executor;
# resumo curto do ctest (manjaro: "100% tests passed out of 4", sem ", 0 tests failed"; NL-3.1h, v3.21).
# As linhas do executor no stub são as do log real do par (fedora45/mysql97 em 7f0986d, 19/11/2026), com o prefixo do
# ctest --verbose e do QTest (NL-3.1h, v3.19).
# Uso: autoteste_integracao_banco.sh
set -u

RAIZ="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
CONTEINER="$RAIZ/tools/conteiner"
BASE="$(mktemp -d "${TMPDIR:-/var/tmp}/notalivre-autoteste-banco.XXXXXX")" || exit 1
trap 'rm -rf -- "$BASE"' EXIT
FALHAS=0
TOTAL=0
SHA_FIXO=0000000000000000000000000000000000000000
GRANT_ESPERADO="GRANT SELECT, INSERT, UPDATE, DELETE, CREATE, CREATE TEMPORARY TABLES, DROP, ALTER, INDEX ON \`notalivre\\_%\`.* TO 'notalivre_teste'@'%';"

ok() { echo "[VERDE] $1"; }
falha() { echo "[VERMELHO] $1"; FALHAS=$((FALHAS + 1)); }

mkdir -p "$BASE/bin"
# Sem trava aqui: nenhum caso mede a fila, e o ~/.claude/bin/pesado não existe no CI (L-11).
export NL_TRAVA_DETIDA=1
# Marca do autoteste (revisão de segurança, passo 11): só o autoteste aceita NL_BANCO_FIXTURE_LISTA; fora dele o harness dá PARADA.
export NL_AUTOTESTE_BANCO=1
cat > "$BASE/bin/docker" <<'STUB'
#!/bin/sh
# Docker de mentira (V-a, NL-3.1h): responde ao que o harness pede e grava a linha de comando no log.
echo "docker $*" >> "${STUB_LOG:-/dev/null}"
stub_plugin_padrao() {
    case "$1" in
        *mariadb*) echo mysql_native_password ;;
        *) echo caching_sha2_password ;;
    esac
}
case "$1" in
    image)
        [ -n "${STUB_SERVIDOR_AUSENTE:-}" ] && exit 1
        exit 0 ;;
    volume)
        [ -n "${STUB_VOLUME_AUSENTE:-}" ] && exit 1
        exit 0 ;;
    inspect) echo "none {}"; exit 0 ;;
    logs|stop|rm) exit 0 ;;
    exec)
        entrada=""
        case " $* " in *" -i "*) entrada="$(cat)" ;; esac
        # Passo 11: só estas linhas de SQL do stdin vão ao log (a senha da conta nunca entra no log), já normalizadas.
        if [ -n "$entrada" ]; then
            printf '%s\n' "$entrada" | sed -n \
                -e 's/^DROP DATABASE IF EXISTS \(notalivre_restauro2\{0,1\}\).*$/sql DROP \1;/p' \
                -e 's/^SELECT @@datadir.*$/sql SELECT @@datadir;/p' \
                -e 's/^SHOW DATABASES.*$/sql SHOW DATABASES;/p' >> "${STUB_LOG:-/dev/null}"
        fi
        case "$entrada" in
            *"SELECT plugin"*) echo "${STUB_PLUGIN:-$(stub_plugin_padrao "$*")}"; exit 0 ;;
            *"SELECT @@datadir"*) echo /var/lib/mysql/; exit 0 ;;
            *"SHOW DATABASES"*)
                if [ -n "${STUB_SHOW_FALHA:-}" ]; then exit 1; fi
                echo information_schema
                echo notalivre_teste
                # Visibilidade separada (revisão de segurança, 6): STUB_PRESO_VISIVEL mostra só notalivre_restauro, e
                # STUB_VISIVEL_RESTAURO2 mostra notalivre_restauro2 (STUB_PRESO_OS_DOIS é o contador de rótulo, não serve aqui).
                if [ -n "${STUB_PRESO_VISIVEL:-}" ]; then echo notalivre_restauro; fi
                if [ -n "${STUB_VISIVEL_RESTAURO2:-}" ]; then echo notalivre_restauro2; fi
                exit 0 ;;
        esac
        case "$*" in
            *"SELECT VERSION"*) echo 9.7.4; exit 0 ;;
            *ssl_cert*) printf 'ssl_cert\t\n'; exit 0 ;;
            *server-cert.pem*)
                if [ -z "${STUB_PEM_VAZIO:-}" ]; then
                    if [ -n "${STUB_PEM:-}" ]; then echo "$STUB_PEM"; else
                        printf '%s\n' '-----BEGIN CERTIFICATE-----' 'MIIB' '-----END CERTIFICATE-----'
                    fi
                fi
                exit 0 ;;
        esac
        # Entrada de SQL com GRANT: só as linhas GRANT vão a grant.log (a senha da conta nunca entra no arquivo).
        if [ -n "$entrada" ]; then
            printf '%s\n' "$entrada" | grep '^GRANT' >> "$(dirname "${STUB_LOG:-/dev/null}")/grant.log" 2>/dev/null
        fi
        exit 0 ;;
    run)
        case "$*" in
            *funcoes_no_ctest*)
                [ -n "${STUB_FUNCOES_AUSENTE:-}" ] && exit 0
                faltam=0
                [ -n "${STUB_FUNCOES_FALTA:-}" ] && faltam=1
                echo "funcoes_no_ctest: ctest=520 por_funcao=445 declaradas=454 registradas=445 faltam=$faltam sobram=0 encontrados=34 analisados=34 falharam=0"
                exit 0 ;;
            *impressao_servidor_banco*)
                classe=""
                while [ $# -gt 0 ]; do
                    case "$1" in *impressao_servidor_banco.sh) classe="$2"; break ;; esac
                    shift
                done
                case "$classe" in
                    disco) echo "NL-IMPRESSAO certificado=disco disco=AB sonda=AB usada=AB" ;;
                    memoria) echo "NL-IMPRESSAO certificado=memoria disco=nd sonda=AB usada=AB" ;;
                    nenhum) echo "NL-IMPRESSAO certificado=nenhum disco=nd sonda=sem_tls usada=nenhuma" ;;
                esac
                exit 0 ;;
            *--network*container:*)
                # O executor real grava o junitxml na pasta de build que o -v do executor monta (a da distro do par).
                jd="$STUB_JUNIT_DIR"
                for a in "$@"; do
                    case "$a" in *:/var/tmp/notalivre-build:z) jd="${a%%:*}/${NL_PRESET_BANCO:-banco}/junit" ;; esac
                done
                # Passo 11: rodada da fase presa (rótulo banco_preso_primeiro ou banco_preso_os_dois) escreve um junitxml,
                # uma linha NL-TLS, uma NL-CONECTOR e uma NL-PIDS, e não repete a linha de rótulos (só a rodada normal a imprime).
                fase=normal
                case "$*" in
                    *banco_preso_primeiro*) fase=primeiro ;;
                    *banco_preso_os_dois*) fase=os_dois ;;
                esac
                if [ "$fase" != normal ]; then
                    case "$fase" in primeiro) nome=presoPrimeiro ;; *) nome=presoOsDois ;; esac
                    if [ -z "${STUB_SEM_JUNIT:-}" ]; then
                        printf '%s\n' "<testsuite tests=\"1\"><testcase classname=\"integracao.banco\" name=\"$nome\"/></testsuite>" > "$jd/integracao.banco.$nome.xml"
                    fi
                    echo "521: QINFO  : TesteConexaoBanco::$nome() NL-TLS conexao=$nome resultado=tls cliente=TLS_AES_128_GCM_SHA256 servidor=TLS_AES_128_GCM_SHA256 versao=TLSv1.3 status=1 msg=nenhuma erro=0"
                    echo "521: QINFO  : TesteConexaoBanco::initTestCase() NL-CONECTOR cabecalho=3.4.11 execucao=3.4.11 biblioteca=/usr/local/lib/mariadb/libmariadb.so.3 prefixo=/usr/local"
                    echo "521: PASS   : TesteConexaoBanco::$nome()"
                    echo "100% tests passed, 0 tests failed out of 1"
                    if [ -z "${STUB_SEM_PIDS:-}" ]; then echo "${STUB_PIDS_LINHA:-NL-PIDS max=256 peak=12 eventos_max=0}"; fi
                    exit "${STUB_EXEC_RC:-0}"
                fi
                # Passo 11: a rodada normal imprime a linha de rótulos (fixture, presos) antes do ctest.
                echo "NL-BANCO-ROTULOS fixture=${STUB_FIXTURE:-0} preso_primeiro=${STUB_PRESO_PRIMEIRO:-0} preso_os_dois=${STUB_PRESO_OS_DOIS:-0}"
                if [ -z "${STUB_SEM_JUNIT:-}" ]; then
                    for slot in sessaoPadrao modoAberto modoFixadoImpressaoCerta modoFixadoImpressaoTrocada; do
                        x="$jd/integracao.banco.$slot.xml"
                        if [ "$slot" = sessaoPadrao ] && [ -n "${STUB_JUNIT_XML:-}" ]; then
                            printf '%s\n' "$STUB_JUNIT_XML" > "$x"
                        else
                            printf '%s\n' "<testsuite tests=\"1\"><testcase classname=\"integracao.banco\" name=\"$slot\"/></testsuite>" > "$x"
                        fi
                    done
                fi
                # Linhas reais do log do par (fedora45/mysql97, 7f0986d): o ctest --verbose prefixa "NNN: ", e o QTest
                # prefixa "QINFO  : Classe::slot() " (dois espaços antes do dois-pontos).
                i=0
                while [ "$i" -lt 4 ]; do
                    case "$i" in
                        0) n=517; slot=sessaoPadrao; tls='resultado=tls cliente=TLS_AES_128_GCM_SHA256 servidor=TLS_AES_128_GCM_SHA256 versao=TLSv1.3 status=1 msg=nenhuma erro=0' ;;
                        1) n=518; slot=modoAberto; tls='resultado=sem_tls cliente=nulo servidor=vazio versao=vazio status=0 msg=nenhuma erro=0' ;;
                        2) n=519; slot=modoFixadoImpressaoCerta; tls='resultado=tls cliente=TLS_AES_128_GCM_SHA256 servidor=TLS_AES_128_GCM_SHA256 versao=TLSv1.3 status=1 msg=nenhuma erro=0' ;;
                        *) n=520; slot=modoFixadoImpressaoTrocada; tls='resultado=recusa cliente=nulo servidor=vazio versao=vazio status=5 msg=impressao erro=2026' ;;
                    esac
                    echo "$n: Test command: /var/tmp/notalivre-build/banco/tests/integracao/banco/tst_conexao_banco \"-o\" \"-,txt\" \"-o\" \"/var/tmp/notalivre-build/banco/junit/integracao.banco.$slot.xml,junitxml\" \"$slot\""
                    [ "$i" -ge "${STUB_LINHAS_CONECTOR:-4}" ] || echo "$n: QINFO  : TesteConexaoBanco::initTestCase() NL-CONECTOR cabecalho=3.4.11 execucao=3.4.11 biblioteca=/usr/local/lib/mariadb/libmariadb.so.3 prefixo=/usr/local"
                    [ "$i" -ne 3 ] || echo "$n: QINFO  : TesteConexaoBanco::$slot() NL-TLS-MSG conexao=$slot mensagem=TLS/SSL error: Fingerprint validation of peer certificate failed"
                    [ "$i" -ge "${STUB_LINHAS_TLS:-4}" ] || echo "$n: QINFO  : TesteConexaoBanco::$slot() NL-TLS conexao=$slot $tls"
                    echo "$n: PASS   : TesteConexaoBanco::$slot()"
                    i=$((i + 1))
                done
                # Revisão de segurança (5c): com STUB_MEDIDAS_ILEGIVEL, o resumo das medidas vira uma pasta, e a leitura falha.
                if [ -n "${STUB_MEDIDAS_ILEGIVEL:-}" ]; then
                    for a in "$@"; do
                        case "$a" in *:/run/nl:ro*) mkdir -p "${a%%:*}/medidas.txt" ;; esac
                    done
                fi
                # Passo 11: medidas da cópia (uma por par, prefixo do ctest e do QTest; com linha de dados no slot, se pedido) e da
                # migração (só se pedida). Os botões de defeito são STUB_SEM_COPIA_MEDIDA, STUB_MEDIDA_FORA e STUB_MIGRACAO.
                if [ -z "${STUB_SEM_COPIA_MEDIDA:-}" ]; then
                    if [ -n "${STUB_MEDIDA_FORA:-}" ]; then
                        echo "517: QINFO  : TesteCopiaBanco::copiaCompleta() NL-COPIA-MEDIDA tempo_ms=12 bytes=4096 pico_kib=2048 caminho=/x"
                    elif [ -n "${STUB_MEDIDA_COM_LINHA:-}" ]; then
                        echo "517: QINFO  : TesteCopiaBanco::copiaCompleta(tamanhoPequeno) NL-COPIA-MEDIDA tempo_ms=12 bytes=4096 pico_kib=2048"
                    else
                        echo "517: QINFO  : TesteCopiaBanco::copiaCompleta() NL-COPIA-MEDIDA tempo_ms=12 bytes=4096 pico_kib=2048"
                    fi
                fi
                if [ -n "${STUB_MIGRACAO:-}" ]; then
                    echo "518: QINFO  : TesteMigracaoBanco::migracaoCompleta() NL-MIGRACAO-MEDIDA tempo_ms=34 bytes=8192 pico_kib=4096"
                fi
                if [ -n "${STUB_RUIDO:-}" ]; then
                    # Reimpressão sem número (a do --output-on-failure), linhas sem prefixo e ecos do harness: nada disso conta.
                    echo "QINFO  : TesteConexaoBanco::initTestCase() NL-CONECTOR cabecalho=3.4.11 execucao=3.4.11 biblioteca=/usr/local/lib/mariadb/libmariadb.so.3 prefixo=/usr/local"
                    echo "QINFO  : TesteConexaoBanco::sessaoPadrao() NL-TLS conexao=sessaoPadrao resultado=tls cliente=X servidor=X versao=TLSv1.3 status=1 msg=nenhuma erro=0"
                    echo "NL-TLS conexao=sessaoPadrao resultado=tls cliente=X servidor=X versao=TLSv1.3 status=1 msg=nenhuma erro=0"
                    echo "NL-CONECTOR cabecalho=3.4.11 execucao=3.4.11 biblioteca=/usr/local/lib/mariadb/libmariadb.so.3 prefixo=/usr/local"
                    echo "PARADA: linhas NL-TLS (par fedora45/mysql97: 0, esperadas 4)"
                    echo "NL-BANCO-TLS par=fedora45/mysql97 NL-TLS conexao=sessaoPadrao resultado=tls"
                fi
                # O ctest do manjaro omite ", 0 tests failed" (log real do par manjaro/mysql84 em 8d7dc5c, linha 92).
                if [ -z "${STUB_SEM_RESUMO:-}" ] && [ -n "${STUB_RESUMO_CURTO:-}" ]; then
                    echo "100% tests passed out of 4"
                elif [ -z "${STUB_SEM_RESUMO:-}" ]; then
                    echo "100% tests passed, 0 tests failed out of 4"
                fi
                # A linha NL-PIDS só existe quando o executor roda o corpo ctest_banco_no_conteiner.sh (v3.19).
                case "$*" in
                    *ctest_banco_no_conteiner.sh*)
                        [ -n "${STUB_SEM_PIDS:-}" ] || echo "${STUB_PIDS_LINHA:-NL-PIDS max=256 peak=12 eventos_max=0}" ;;
                esac
                exit "${STUB_EXEC_RC:-0}" ;;
            *--name*) exit "${STUB_SRV_RC:-0}" ;;
        esac
        exit 0 ;;
esac
exit 0
STUB
chmod +x "$BASE/bin/docker"

# Prepara um caso novo: pasta própria, builds das duas distros com a opção ligada e junitxml vazio. Nada é apagado aqui.
# Todo botão STUB_* é exportado (o docker de mentira é processo filho) e zerado antes de cada caso.
novo_caso() {
    CASO="$BASE/casos/$1"
    mkdir -p "$CASO/tmp" || return 1
    NL_TMP_BASE="$CASO/tmp"
    mkdir -p "$NL_TMP_BASE/notalivre-src-$SHA_FIXO-NL-3.1h" || return 1
    local d
    for d in fedora45 ubuntu26.04; do
        mkdir -p "$NL_TMP_BASE/notalivre-build-$d-NL-3.1h/banco/junit" || return 1
        printf 'NL_TESTES_BANCO:BOOL=ON\n' > "$NL_TMP_BASE/notalivre-build-$d-NL-3.1h/banco/CMakeCache.txt"
    done
    BUILD="$NL_TMP_BASE/notalivre-build-fedora45-NL-3.1h/banco"
    STUB_JUNIT_DIR="$BUILD/junit"
    STUB_LOG="$CASO/docker.log"
    export NL_TMP_BASE STUB_LOG STUB_JUNIT_DIR TMPDIR="$CASO/tmp" NL_FATIA=NL-3.1h NL_SHA="$SHA_FIXO"
    unset STUB_SERVIDOR_AUSENTE STUB_VOLUME_AUSENTE STUB_JUNIT_XML STUB_SEM_JUNIT STUB_SEM_RESUMO STUB_LINHAS_TLS STUB_LINHAS_CONECTOR \
        STUB_RUIDO STUB_SEM_PIDS STUB_PIDS_LINHA STUB_RESUMO_CURTO \
        STUB_EXEC_RC STUB_SRV_RC STUB_FUNCOES_AUSENTE STUB_FUNCOES_FALTA STUB_PLUGIN STUB_PEM STUB_PEM_VAZIO \
        STUB_SEM_COPIA_MEDIDA STUB_MEDIDA_COM_LINHA STUB_MEDIDA_FORA STUB_MIGRACAO STUB_FIXTURE \
        STUB_PRESO_PRIMEIRO STUB_PRESO_OS_DOIS STUB_PRESO_VISIVEL STUB_MEDIDAS_ILEGIVEL STUB_SHOW_FALHA STUB_VISIVEL_RESTAURO2
    unset NL_PRESET_BANCO
    case ":$PATH:" in *":$BASE/bin:"*) ;; *) export PATH="$BASE/bin:$PATH" ;; esac
}

# Roda o comando e exige rc diferente de 0 e o trecho na saída (o harness precisa dar PARADA com a mensagem certa).
executar_caso() {
    local nome="$1" trecho="$2" saida rc
    shift 2
    TOTAL=$((TOTAL + 1))
    saida="$("$@" 2>&1)"; rc=$?
    if [ "$rc" -ne 0 ] && [[ "$saida" == *"$trecho"* ]]; then
        ok "$nome (rc=$rc)"
    else
        falha "$nome: rc=$rc, esperado rc diferente de 0 e '$trecho' na saída"
    fi
}

# Roda o comando e exige rc 0 e os dois trechos na saída (controle verde: par certo).
executar_verde() {
    local nome="$1" trecho_a="$2" trecho_b="$3" saida rc
    shift 3
    TOTAL=$((TOTAL + 1))
    saida="$("$@" 2>&1)"; rc=$?
    if [ "$rc" -eq 0 ] && [[ "$saida" == *"$trecho_a"* ]] && [[ "$saida" == *"$trecho_b"* ]]; then
        ok "$nome (rc=$rc)"
    else
        falha "$nome: rc=$rc, esperado rc 0 e '$trecho_a' e '$trecho_b' na saída"
    fi
}

# Passo 11: auxiliares dos casos 29 a 38. Comparação por texto literal (index), nunca regex; a ordem sai dos números de linha.
# nth_linha TEXTO N ARQUIVO: número da N-ésima linha que contém TEXTO (vazio se não existe).
nth_linha() { awk -v p="$1" -v n="$2" 'index($0, p) { k++; if (k == n) { print NR; exit } }' "$3"; }
# conta_linhas TEXTO ARQUIVO: quantas linhas contêm TEXTO.
conta_linhas() { awk -v p="$1" 'index($0, p) { n++ } END { print n + 0 }' "$2"; }
# seq_crescente N1 N2 ...: sai 0 só se todos existem e são estritamente crescentes.
seq_crescente() {
    local prev=0 v
    for v in "$@"; do
        [ -n "$v" ] && [ "$v" -gt "$prev" ] || return 1
        prev=$v
    done
}
# registrar NOME CONDICAO MOTIVO: um caso de checagem própria (CONDICAO 1 é verde; senão, vermelho com o motivo).
registrar() {
    TOTAL=$((TOTAL + 1))
    if [ "$2" = 1 ]; then ok "$1"; else falha "$1: $3"; fi
}

# Caso 1: servidor ausente reprova (a imagem do servidor não está no host).
novo_caso servidor_ausente || { echo "ABORTA: caso 1"; exit 1; }
export STUB_SERVIDOR_AUSENTE=1
executar_caso "servidor ausente reprova" "PARADA: servidor mysql97 ausente" bash "$CONTEINER/integracao_banco.sh" fedora45 mysql97

# Caso 2: zero testes banco reprova (nenhum junitxml de integracao.banco.*, nenhum resumo do executor e nenhuma linha NL-TLS).
novo_caso zero_testes || { echo "ABORTA: caso 2"; exit 1; }
export STUB_SEM_JUNIT=1 STUB_SEM_RESUMO=1 STUB_LINHAS_TLS=0 STUB_LINHAS_CONECTOR=0
executar_caso "label banco com zero testes reprova" "encontrados=0 analisados=0" bash "$CONTEINER/integracao_banco.sh" fedora45 mysql97

# Caso 3: build sem NL_TESTES_BANCO:BOOL=ON reprova (mutante 25).
novo_caso build_sem_opcao || { echo "ABORTA: caso 3"; exit 1; }
printf 'NL_TESTES_BANCO:BOOL=OFF\n' > "$BUILD/CMakeCache.txt"
executar_caso "build sem NL_TESTES_BANCO reprova" "PARADA: build banco sem NL_TESTES_BANCO" bash "$CONTEINER/integracao_banco.sh" fedora45 mysql97

# Caso 4: junitxml do par anterior não conta como resultado do par atual (mutante 28).
novo_caso junit_do_par_anterior || { echo "ABORTA: caso 4"; exit 1; }
export STUB_SEM_JUNIT=1
printf '<testsuite tests="1"><testcase classname="integracao.banco" name="conexaoBasica"/></testsuite>\n' \
    > "$BUILD/junit/integracao.banco.mysql97.xml"
executar_caso "junitxml do par anterior não conta" "encontrados=4 analisados=0" bash "$CONTEINER/integracao_banco.sh" fedora45 mysql97

# Caso 5: junitxml com skipped reprova (veto da v3.1: nenhum teste do banco pulado).
novo_caso junit_com_skipped || { echo "ABORTA: caso 5"; exit 1; }
export STUB_JUNIT_XML='<testsuite tests="1"><testcase classname="integracao.banco" name="conexaoBasica"><skipped/></testcase></testsuite>'
executar_caso "junitxml com skipped reprova" "pulados=1" bash "$CONTEINER/integracao_banco.sh" fedora45 mysql97

# Caso 6: a limpeza roda em falha. Com o executor vermelho (rc 1), o harness tem de chamar docker stop ou docker rm.
novo_caso limpeza_em_falha || { echo "ABORTA: caso 6"; exit 1; }
export STUB_EXEC_RC=1
TOTAL=$((TOTAL + 1))
bash "$CONTEINER/integracao_banco.sh" fedora45 mysql97 >/dev/null 2>&1; rc=$?
if [ "$rc" -ne 0 ] && grep -Eq 'docker (stop|rm)' "$CASO/docker.log" 2>/dev/null; then
    ok "limpeza roda em falha (rc=$rc)"
else
    falha "limpeza roda em falha: rc=$rc, sem docker stop ou docker rm no log"
fi

# Caso 7: docker run sem o vetor da cota reprova. Varredura: todo docker run do harness e de banco/ leva o vetor sem
# --pids-limit (NL_COTAS_DOCKER_SEM_PIDS, NL-3.1h v3.11) e o próprio --pids-limit literal, nunca acima de 400 (teto duro; v3.16).
# Piso (L-36): zero docker run encontrado é varredura quebrada, e reprova.
TOTAL=$((TOTAL + 1))
total_run=$(grep -hF 'docker run' "$CONTEINER/integracao_banco.sh" "$CONTEINER"/banco/*.sh 2>/dev/null | wc -l)
sem_vetor=$(grep -hF 'docker run' "$CONTEINER/integracao_banco.sh" "$CONTEINER"/banco/*.sh 2>/dev/null \
    | grep -vF 'NL_COTAS_DOCKER_SEM_PIDS[@]' | wc -l)
acima_400=$(grep -hF 'docker run' "$CONTEINER/integracao_banco.sh" "$CONTEINER"/banco/*.sh 2>/dev/null \
    | grep -oE -- '--pids-limit[ =][0-9]+' | grep -oE '[0-9]+$' | awk '$1 > 400' | wc -l)
echo "docker_run_sem_vetor: docker_run=$total_run sem_vetor=$sem_vetor pids_acima_400=$acima_400"
if [ "$total_run" -gt 0 ] && [ "$sem_vetor" -eq 0 ] && [ "$acima_400" -eq 0 ]; then
    ok "docker run do harness leva o vetor da cota sem --pids-limit, e nenhum --pids-limit acima de 400 ($total_run chamadas)"
else
    falha "docker run do harness sem o vetor, acima de 400, ou varredura vazia (docker_run=$total_run sem_vetor=$sem_vetor pids_acima_400=$acima_400)"
fi

# Caso 8: par fora da matriz reprova (ubuntu26.04 tem só mysql84 e mariadb118 em matriz_banco.txt).
novo_caso par_fora_da_matriz || { echo "ABORTA: caso 8"; exit 1; }
executar_caso "par fora da matriz reprova" "PARADA: par ubuntu26.04/mysql97 fora" bash "$CONTEINER/integracao_banco.sh" ubuntu26.04 mysql97

# Caso 9: arquivo de banco/ executado direto sai com rc diferente de 0 (são carregados por ponto).
novo_caso banco_direto || { echo "ABORTA: caso 9"; exit 1; }
executar_caso "arquivo de banco/ executado direto reprova" "PARADA" bash "$CONTEINER/banco/listas.sh"

# Caso 10a: portão de funções sem linha reprova (o achado A1: a linha ausente não pode passar em silêncio).
novo_caso portao_sem_linha || { echo "ABORTA: caso 10a"; exit 1; }
export STUB_FUNCOES_AUSENTE=1
executar_caso "portão de funções sem linha reprova" "PARADA: portão de funções" bash "$CONTEINER/integracao_banco.sh" fedora45 mysql97

# Caso 10b: portão de funções com faltam=1 reprova.
novo_caso portao_com_faltam || { echo "ABORTA: caso 10b"; exit 1; }
export STUB_FUNCOES_FALTA=1
executar_caso "portão de funções com faltam reprova" "PARADA: portão de funções" bash "$CONTEINER/integracao_banco.sh" fedora45 mysql97

# Caso 11: só três linhas NL-TLS reprovam (as quatro conexões do C4' são obrigatórias).
novo_caso tres_linhas_tls || { echo "ABORTA: caso 11"; exit 1; }
export STUB_LINHAS_TLS=3
executar_caso "só três linhas NL-TLS reprovam" "PARADA: linhas NL-TLS (par fedora45/mysql97: 3, esperadas 4)" bash "$CONTEINER/integracao_banco.sh" fedora45 mysql97

# Caso 18: só três linhas NL-CONECTOR reprovam (a G-R do CISO: uma por processo do teste, NL-3.1h v3.18).
novo_caso tres_linhas_conector || { echo "ABORTA: caso 18"; exit 1; }
export STUB_LINHAS_CONECTOR=3
executar_caso "só três linhas NL-CONECTOR reprovam" "PARADA: linhas NL-CONECTOR (par fedora45/mysql97: 3, esperadas 4)" bash "$CONTEINER/integracao_banco.sh" fedora45 mysql97

# Caso 19: ruído e reimpressão sem número não contam (NL-3.1h v3.19): com 6 linhas a mais que citam NL-TLS ou NL-CONECTOR,
# o par segue verde e com exatamente 4 linhas de cada.
novo_caso ruido_nao_conta || { echo "ABORTA: caso 19"; exit 1; }
export STUB_RUIDO=1
executar_verde "ruído e reimpressão sem número não contam duas vezes" \
    "NL-BANCO-RESUMO pares_esperados=1 executados=1 verdes=1 vermelhos=0 n_por_par=4" "NL-BANCO-PIDS par=fedora45/mysql97" \
    bash "$CONTEINER/integracao_banco.sh" fedora45 mysql97

# Caso 20: sem a linha NL-PIDS do executor, o par reprova (o pico do uid 1000 é obrigatório; pedido da coordenação, v3.19).
novo_caso sem_pids || { echo "ABORTA: caso 20"; exit 1; }
export STUB_SEM_PIDS=1
executar_caso "sem NL-PIDS reprova" "PARADA: linha NL-PIDS (par fedora45/mysql97: ausente ou repetida)" \
    bash "$CONTEINER/integracao_banco.sh" fedora45 mysql97

# Caso 21: NL-PIDS com pico que não é número reprova (cgroup ilegível vira "ausente", nunca zero).
novo_caso pids_sem_numero || { echo "ABORTA: caso 21"; exit 1; }
export STUB_PIDS_LINHA='NL-PIDS max=256 peak=ausente eventos_max=0'
executar_caso "NL-PIDS sem número reprova" "PARADA: linha NL-PIDS (par fedora45/mysql97: peak=ausente, sem número)" \
    bash "$CONTEINER/integracao_banco.sh" fedora45 mysql97

# Caso 22: NL-PIDS com eventos_max acima de zero reprova (o executor bateu no teto).
novo_caso pids_eventos || { echo "ABORTA: caso 22"; exit 1; }
export STUB_PIDS_LINHA='NL-PIDS max=256 peak=256 eventos_max=3'
executar_caso "NL-PIDS com eventos_max reprova" "PARADA: linha NL-PIDS (par fedora45/mysql97: eventos_max=3, o executor bateu no teto)" \
    bash "$CONTEINER/integracao_banco.sh" fedora45 mysql97

# Caso 23: o corpo do executor imprime a NL-PIDS por último, também com o ctest vermelho, e devolve o rc do ctest.
novo_caso corpo_executor || { echo "ABORTA: caso 23"; exit 1; }
TOTAL=$((TOTAL + 1))
mkdir -p "$CASO/ctest_bin" "$CASO/cg"
printf '#!/bin/sh\ncase " $* " in *" -N "*) echo "Total Tests: 0"; exit 0 ;; esac\necho "517: QINFO  : TesteConexaoBanco::sessaoPadrao() NL-TLS conexao=sessaoPadrao"\nexit 7\n' > "$CASO/ctest_bin/ctest"
chmod +x "$CASO/ctest_bin/ctest"
printf '256\n' > "$CASO/cg/pids.max"
printf '31\n' > "$CASO/cg/pids.peak"
printf 'max 0\n' > "$CASO/cg/pids.events"
saida="$(cd "$RAIZ" && PATH="$CASO/ctest_bin:$PATH" HOME="$CASO/home" NL_ARQ_CGROUP="$CASO/cg" bash "$CONTEINER/ctest_banco_no_conteiner.sh" 2>&1)"; rc=$?
ultima="$(printf '%s\n' "$saida" | tail -n 1)"
if [ "$rc" -eq 7 ] && [ "$ultima" = 'NL-PIDS max=256 peak=31 eventos_max=0' ] && [ -d "$CASO/home" ]; then
    ok "corpo do executor: NL-PIDS por último com o ctest vermelho, e o rc 7 preservado"
else
    falha "corpo do executor: rc=$rc (esperado 7), última linha '$ultima' (esperada 'NL-PIDS max=256 peak=31 eventos_max=0')"
fi

# Caso 24: o executor roda o corpo com bash e tem o teto de 256 do envelope da coordenação (v3.19).
TOTAL=$((TOTAL + 1))
n_teto="$(/usr/bin/grep -c -- '--pids-limit 256 --ulimit core=1' "$CONTEINER/banco/executor.sh" || true)"
n_corpo="$(/usr/bin/grep -c 'bash /src/tools/conteiner/ctest_banco_no_conteiner.sh' "$CONTEINER/banco/executor.sh" || true)"
if [ "$n_teto" = 1 ] && [ "$n_corpo" = 1 ]; then
    ok "executor com --pids-limit 256 e o corpo ctest_banco_no_conteiner.sh (teto=$n_teto corpo=$n_corpo)"
else
    falha "executor: teto 256=$n_teto e corpo=$n_corpo, esperados 1 e 1"
fi

# Caso 25: o resumo curto do ctest do manjaro conta os 4 testes (NL-3.1h v3.21: sem ", 0 tests failed", o harness lia 0).
novo_caso resumo_curto || { echo "ABORTA: caso 25"; exit 1; }
export STUB_RESUMO_CURTO=1
executar_verde "resumo curto do ctest do manjaro conta 4" \
    "NL-BANCO-RESUMO pares_esperados=1 executados=1 verdes=1 vermelhos=0 n_por_par=4" "encontrados=4 analisados=4 pulados=0 falharam=0 rc=0" \
    bash "$CONTEINER/integracao_banco.sh" fedora45 mysql97

# Caso 12: volume do Qt ausente reprova antes de qualquer par (docker run -v nome: criaria volume vazio).
novo_caso volume_qt_ausente || { echo "ABORTA: caso 12"; exit 1; }
export STUB_VOLUME_AUSENTE=1
executar_caso "volume do Qt ausente reprova" "PARADA: volume do Qt ausente" bash "$CONTEINER/integracao_banco.sh" fedora45 mysql97

# Caso 13: classe disco sem o certificado no disco reprova (a sonda e o disco têm de bater).
novo_caso classe_disco_sem_pem || { echo "ABORTA: caso 13"; exit 1; }
export STUB_PEM_VAZIO=1
executar_caso "classe disco sem PEM reprova" "PARADA: classe do servidor" bash "$CONTEINER/integracao_banco.sh" fedora45 mysql97

# Caso 14: controle verde: par certo dá rc 0, com o resumo de 1 par verde e a linha NL-BANCO-TLS.
novo_caso controle_verde || { echo "ABORTA: caso 14"; exit 1; }
executar_verde "controle verde: par certo fica verde" \
    "NL-BANCO-RESUMO pares_esperados=1 executados=1 verdes=1 vermelhos=0 n_por_par=4" "NL-BANCO-PIDS par=fedora45/mysql97 max=256 peak=12 eventos_max=0" \
    bash "$CONTEINER/integracao_banco.sh" fedora45 mysql97

# Caso 15: todos na distro ubuntu26.04 (dois pares em matriz_banco.txt): os dois pares rodam e ficam verdes (achado A5).
novo_caso todos_dois_pares || { echo "ABORTA: caso 15"; exit 1; }
executar_verde "todos com dois pares, os dois rodam" \
    "NL-BANCO-RESUMO pares_esperados=2 executados=2 verdes=2 vermelhos=0 n_por_par=4" "NL-BANCO-TLS par=ubuntu26.04/mariadb118 NL-TLS conexao=sessaoPadrao resultado=tls" \
    bash "$CONTEINER/integracao_banco.sh" ubuntu26.04 todos

# Caso 16: a conta de teste recebe exatamente o GRANT esperado, com a crase escapada, e o shell não executa nada.
novo_caso grant_conta_teste || { echo "ABORTA: caso 16"; exit 1; }
TOTAL=$((TOTAL + 1))
saida="$(bash "$CONTEINER/integracao_banco.sh" fedora45 mysql97 2>&1)"; rc=$?
n_grant="$(/usr/bin/grep -cF -- "$GRANT_ESPERADO" "$CASO/grant.log" 2>/dev/null || true)"
if [ "$rc" -eq 0 ] && [ "$n_grant" = 1 ] && [[ "$saida" != *"command not found"* ]]; then
    ok "GRANT da conta de teste com crase escapada (rc=$rc, grant=$n_grant)"
else
    falha "GRANT da conta de teste: rc=$rc, grant_esperado_em_grant_log=$n_grant, 'command not found' na saída"
fi

# Caso 16b (NL-3.1c, passo 1): a conta do produto recebe exatamente os 8 privilégios no prefixo, sem privilégio global nem
# CREATE TEMPORARY TABLES, e a conta de teste continua com os 9 do caso 16. Roda nas duas famílias: mysql97 e mariadb118.
GRANT_PRODUTO="GRANT SELECT, INSERT, UPDATE, DELETE, CREATE, DROP, ALTER, INDEX ON \`notalivre\\_%\`.* TO 'notalivre_produto'@'%';"
for par_produto in "fedora45 mysql97 mysql" "ubuntu26.04 mariadb118 mariadb"; do
    set -- $par_produto
    novo_caso "grant_conta_produto_$3" || { echo "ABORTA: caso 16b ($3)"; exit 1; }
    TOTAL=$((TOTAL + 1))
    saida="$(bash "$CONTEINER/integracao_banco.sh" "$1" "$2" 2>&1)"; rc=$?
    n_produto="$(/usr/bin/grep -cxF -- "$GRANT_PRODUTO" "$CASO/grant.log" 2>/dev/null || true)"
    n_teste="$(/usr/bin/grep -cxF -- "$GRANT_ESPERADO" "$CASO/grant.log" 2>/dev/null || true)"
    n_linhas="$(/usr/bin/grep -c '^GRANT' "$CASO/grant.log" 2>/dev/null || true)"
    if [ "$rc" -eq 0 ] && [ "$n_produto" = 1 ] && [ "$n_teste" = 1 ] && [ "$n_linhas" = 2 ] \
        && [[ "$saida" != *"command not found"* ]]; then
        ok "GRANT da conta do produto, 8 privilégios, família $3 (rc=$rc, produto=$n_produto, teste=$n_teste, linhas=$n_linhas)"
    else
        falha "GRANT da conta do produto, família $3: rc=$rc, produto_exato=$n_produto, teste_exato=$n_teste, linhas_GRANT=$n_linhas (esperado 1, 1 e 2)"
    fi
done
set --

# Caso 26 (H-R, NL-3.1a): NL_PRESET_BANCO fora de banco e banco-asan é PARADA, antes de qualquer par.
novo_caso preset_fora_da_lista || { echo "ABORTA: caso 26"; exit 1; }
export NL_PRESET_BANCO=outro
executar_caso "NL_PRESET_BANCO fora de banco e banco-asan reprova" "PARADA: NL_PRESET_BANCO" \
    bash "$CONTEINER/integracao_banco.sh" fedora45 mysql97

# Caso 27 (H-R, NL-3.1a): com banco-asan, o harness lê o CMakeCache do próprio preset, e não o do banco (que está ON aqui).
# O build do banco-asan fica ao lado de banco/, na raiz da distro: $(dirname "$BUILD")/banco-asan.
novo_caso cache_banco_asan || { echo "ABORTA: caso 27"; exit 1; }
mkdir -p "$(dirname "$BUILD")/banco-asan" || { echo "ABORTA: caso 27 (pasta)"; exit 1; }
printf 'NL_TESTES_BANCO:BOOL=OFF\n' > "$(dirname "$BUILD")/banco-asan/CMakeCache.txt"
export NL_PRESET_BANCO=banco-asan
executar_caso "banco-asan lê o próprio cache: sem NL_TESTES_BANCO reprova" "PARADA: build banco sem NL_TESTES_BANCO" \
    bash "$CONTEINER/integracao_banco.sh" fedora45 mysql97

# Caso 28 (H-R, NL-3.1a; v1g): com banco-asan, a chamada do executor leva só o nome do preset, e nenhum ajuste de ambiente
# de sanitizer. O ambiente do sanitizer vem do test preset, pelo ctest --preset (o caso não cita as variáveis).
novo_caso preset_no_executor || { echo "ABORTA: caso 28"; exit 1; }
mkdir -p "$(dirname "$BUILD")/banco-asan/junit" || { echo "ABORTA: caso 28 (pasta)"; exit 1; }
printf 'NL_TESTES_BANCO:BOOL=ON\n' > "$(dirname "$BUILD")/banco-asan/CMakeCache.txt"
export NL_PRESET_BANCO=banco-asan
TOTAL=$((TOTAL + 1))
saida="$(bash "$CONTEINER/integracao_banco.sh" fedora45 mysql97 2>&1)"; rc=$?
linha_executor="$(/usr/bin/grep -F 'ctest_banco_no_conteiner.sh' "$CASO/docker.log" 2>/dev/null | head -n 1)"
n_ajustes="$(printf '%s\n' "$linha_executor" | /usr/bin/grep -c '_OPTIONS=' || true)"
if [ "$rc" -eq 0 ] && [[ "$linha_executor" == *"-e NL_PRESET_BANCO=banco-asan"* ]] && [ "$n_ajustes" = 0 ]; then
    ok "chamada do executor com banco-asan leva só o preset, sem ajuste de ambiente (rc=$rc)"
else
    falha "chamada do executor com banco-asan: rc=$rc, sem '-e NL_PRESET_BANCO=banco-asan' ou com ajuste de ambiente ($n_ajustes)"
fi

# Casos 29 a 38 (passo 11 da NL-3.1d; os 10 itens da ordem, com a numeração do autoteste). Todos vermelhos no R: o harness
# atual não produz o que cada um exige. O R não muda o harness (integracao_banco.sh e banco/*.sh) nem a lista da fixture.

# Caso 29 (item 1): medida da cópia ausente reprova (o par sem NL-COPIA-MEDIDA, par <d>/<s>).
novo_caso medida_copia_ausente || { echo "ABORTA: caso 29"; exit 1; }
export STUB_SEM_COPIA_MEDIDA=1
executar_caso "29 medida da cópia ausente reprova" "PARADA: medida da cópia ausente (par fedora45/mysql97)" \
    bash "$CONTEINER/integracao_banco.sh" fedora45 mysql97

# Caso 30 (item 2): medida de slot com linha de dados chega ao log como NL-BANCO-MEDIDA, com o formato da linha intacto.
novo_caso medida_com_linha_de_dados || { echo "ABORTA: caso 30"; exit 1; }
export STUB_MEDIDA_COM_LINHA=1
executar_verde "30 medida de slot com linha de dados chega ao log" \
    "NL-BANCO-MEDIDA par=fedora45/mysql97 NL-COPIA-MEDIDA tempo_ms=12 bytes=4096 pico_kib=2048" \
    "NL-BANCO-RESUMO pares_esperados=1 executados=1 verdes=1 vermelhos=0 n_por_par=4" \
    bash "$CONTEINER/integracao_banco.sh" fedora45 mysql97

# Caso 31 (item 3): medida fora do formato reprova, e o texto do campo extra não aparece na saída.
novo_caso medida_fora_do_formato || { echo "ABORTA: caso 31"; exit 1; }
export STUB_MEDIDA_FORA=1
saida="$(bash "$CONTEINER/integracao_banco.sh" fedora45 mysql97 2>&1)"; rc=$?
cond=0
if [ "$rc" -ne 0 ] && [[ "$saida" == *"PARADA: linha de medida fora do formato (par fedora45/mysql97)"* ]] \
    && [[ "$saida" != *"caminho=/x"* ]]; then cond=1; fi
registrar "31 medida fora do formato reprova e não vai ao log" "$cond" \
    "rc=$rc; esperado rc diferente de 0, a PARADA de formato e 'caminho=/x' fora da saída"

# Caso 32 (item 4): o par fora da lista leva a exclusão de banco_fixture_realista na rodada normal; o par da lista não leva.
novo_caso par_fora_da_lista_exclui_fixture || { echo "ABORTA: caso 32"; exit 1; }
bash "$CONTEINER/integracao_banco.sh" fedora45 mysql97 >/dev/null 2>&1; rc_fora=$?
STUB_LOG="$CASO/docker_ubuntu.log" bash "$CONTEINER/integracao_banco.sh" ubuntu26.04 mysql84 >/dev/null 2>&1; rc_dentro=$?
n_fora="$(awk 'index($0, "ctest_banco_no_conteiner.sh") && index($0, "banco_fixture_realista") { n++ } END { print n + 0 }' "$CASO/docker.log")"
n_dentro="$(awk 'index($0, "ctest_banco_no_conteiner.sh") && index($0, "banco_fixture_realista") { n++ } END { print n + 0 }' "$CASO/docker_ubuntu.log")"
cond=0
if [ "$rc_fora" -eq 0 ] && [ "$rc_dentro" -eq 0 ] && [ "$n_fora" = 1 ] && [ "$n_dentro" = 0 ]; then cond=1; fi
registrar "32 par fora da lista exclui a fixture, par da lista não exclui" "$cond" \
    "rc=$rc_fora/$rc_dentro, exclusão fedora45/mysql97=$n_fora (esperado 1), ubuntu26.04/mysql84=$n_dentro (esperado 0)"

# Caso 33 (item 5): migração medida em par fora da lista reprova.
novo_caso migracao_fora_da_lista || { echo "ABORTA: caso 33"; exit 1; }
export STUB_MIGRACAO=1
executar_caso "33 migração medida fora da lista reprova" \
    "PARADA: NL-MIGRACAO-MEDIDA fora da fixture (par fedora45/mysql97)" \
    bash "$CONTEINER/integracao_banco.sh" fedora45 mysql97

# Caso 34 (item 6): lista da fixture com par fora de matriz_banco.txt reprova (a lista entra por variável do autoteste).
novo_caso lista_par_fora_da_matriz || { echo "ABORTA: caso 34"; exit 1; }
printf 'ubuntu26.04 mysql97\n' > "$CASO/lista_fora.txt"
executar_caso "34 lista com par fora da matriz reprova" \
    "PARADA: lista da fixture: par ubuntu26.04/mysql97 fora de matriz_banco.txt" \
    env NL_BANCO_FIXTURE_LISTA="$CASO/lista_fora.txt" bash "$CONTEINER/integracao_banco.sh" ubuntu26.04 todos

# Caso 35 (item 7): lista da fixture que deixa só parte dos pares de uma distro reprova.
novo_caso lista_divide_distro || { echo "ABORTA: caso 35"; exit 1; }
printf 'ubuntu26.04 mysql84\n' > "$CASO/lista_divide.txt"
executar_caso "35 lista que divide uma distro reprova" \
    "PARADA: lista da fixture divide a distro ubuntu26.04 (1 de 2 pares)" \
    env NL_BANCO_FIXTURE_LISTA="$CASO/lista_divide.txt" bash "$CONTEINER/integracao_banco.sh" ubuntu26.04 todos

# Caso 36 (item 8): fase sem testes sai verde, com as duas linhas NL-BANCO-FASE de testes=0 e sem docker exec -u 0 no log.
novo_caso fase_sem_testes || { echo "ABORTA: caso 36"; exit 1; }
saida="$(bash "$CONTEINER/integracao_banco.sh" fedora45 mysql97 2>&1)"; rc=$?
n_root="$(awk 'index($0, "docker exec -u 0") { n++ } END { print n + 0 }' "$CASO/docker.log")"
cond=0
if [ "$rc" -eq 0 ] && [ "$n_root" = 0 ] \
    && [[ "$saida" == *"NL-BANCO-FASE par=fedora45/mysql97 fase=primeiro testes=0"* ]] \
    && [[ "$saida" == *"NL-BANCO-FASE par=fedora45/mysql97 fase=os_dois testes=0"* ]]; then cond=1; fi
registrar "36 fase sem testes não cria diretório e sai verde" "$cond" \
    "rc=$rc, docker exec -u 0 no log=$n_root (esperado 0), NL-BANCO-FASE testes=0 ausente"

# Caso 37 (item 9): preso_primeiro=1, a rodada do preso vem depois da normal: DROP, mkdir como root e o ctest do filtro.
novo_caso preso_primeiro || { echo "ABORTA: caso 37"; exit 1; }
export STUB_PRESO_PRIMEIRO=1 STUB_PRESO_VISIVEL=sim
saida="$(bash "$CONTEINER/integracao_banco.sh" fedora45 mysql97 2>&1)"; rc=$?
L="$CASO/docker.log"
a="$(nth_linha "ctest_banco_no_conteiner.sh" 1 "$L")"
b="$(nth_linha "sql DROP notalivre_restauro;" 1 "$L")"
c="$(nth_linha "docker exec -u 0" 1 "$L")"
d="$(nth_linha "banco_preso_primeiro" 1 "$L")"
cond=0
if [ "$rc" -eq 0 ] && seq_crescente "$a" "$b" "$c" "$d" \
    && [[ "$saida" == *"NL-BANCO-PRESO par=fedora45/mysql97 fase=primeiro visivel_como_banco=sim"* ]] \
    && [[ "$saida" == *"encontrados=5 analisados=5 pulados=0 falharam=0"* ]]; then cond=1; fi
registrar "37 fase do preso roda depois da normal, com a soma de encontrados" "$cond" \
    "rc=$rc, ordem normal/DROP/exec -u 0/filtro=$a/$b/$c/$d, NL-BANCO-PRESO ou encontrados=5 ausente"

# Caso 38 (item 10): os dois presos: o segundo DROP e mkdir só depois do primeiro diretório, e o ctest do filtro os_dois por último.
novo_caso preso_os_dois || { echo "ABORTA: caso 38"; exit 1; }
export STUB_PRESO_PRIMEIRO=1 STUB_PRESO_OS_DOIS=1 STUB_PRESO_VISIVEL=sim STUB_VISIVEL_RESTAURO2=sim
saida="$(bash "$CONTEINER/integracao_banco.sh" fedora45 mysql97 2>&1)"; rc=$?
L="$CASO/docker.log"
a="$(nth_linha "ctest_banco_no_conteiner.sh" 1 "$L")"
b1="$(nth_linha "sql DROP notalivre_restauro;" 1 "$L")"
c1="$(nth_linha "docker exec -u 0" 1 "$L")"
d1="$(nth_linha "banco_preso_primeiro" 1 "$L")"
b2="$(nth_linha "sql DROP notalivre_restauro2;" 1 "$L")"
c2="$(nth_linha "docker exec -u 0" 2 "$L")"
d2="$(nth_linha "banco_preso_os_dois" 1 "$L")"
cond=0
if [ "$rc" -eq 0 ] && seq_crescente "$a" "$b1" "$c1" "$d1" "$b2" "$c2" "$d2" \
    && [[ "$saida" == *"NL-BANCO-PRESO par=fedora45/mysql97 fase=os_dois visivel_como_banco=sim"* ]] \
    && [[ "$saida" == *"encontrados=6 analisados=6 pulados=0 falharam=0"* ]]; then cond=1; fi
registrar "38 os dois presos: o segundo diretório depois do primeiro" "$cond" \
    "rc=$rc, ordem=$a/$b1/$c1/$d1/$b2/$c2/$d2, NL-BANCO-PRESO os_dois ou encontrados=6 ausente"

# Caso 39 (além dos dez itens da ordem, NL-3.1d passo 11, lacuna que o R apontou): o corpo do executor de verdade, com o ctest
# falso. A linha de rótulos sai da contagem por ctest -N -L de cada rótulo, e a rodada normal recebe o filtro -LE como argumento.
novo_caso corpo_executor_rotulos || { echo "ABORTA: caso 39"; exit 1; }
mkdir -p "$CASO/ctest_bin" "$CASO/cg" "$CASO/home"
cat > "$CASO/ctest_bin/ctest" <<'FAKE'
#!/bin/sh
case " $* " in
    *" -N "*)
        case "$*" in
            *banco_fixture_realista*) n=2 ;;
            *banco_preso_primeiro*) n=1 ;;
            *banco_preso_os_dois*) n=3 ;;
            *) n=0 ;;
        esac
        echo "Total Tests: $n"; exit 0 ;;
esac
echo "$*" >> "$ARGS_LOG"
echo "100% tests passed, 0 tests failed out of 4"
exit 0
FAKE
chmod +x "$CASO/ctest_bin/ctest"
printf '256\n' > "$CASO/cg/pids.max"
printf '31\n' > "$CASO/cg/pids.peak"
printf 'max 0\n' > "$CASO/cg/pids.events"
TOTAL=$((TOTAL + 1))
saida="$(cd "$RAIZ" && ARGS_LOG="$CASO/ctest_args.log" PATH="$CASO/ctest_bin:$PATH" HOME="$CASO/home" NL_ARQ_CGROUP="$CASO/cg" \
    bash "$CONTEINER/ctest_banco_no_conteiner.sh" --rotulos -LE '^banco_preso_|^banco_fixture_realista$' 2>&1)"; rc=$?
args_ok=0
if [ -f "$CASO/ctest_args.log" ] && [ "$(awk 'index($0, "-LE ^banco_preso_|^banco_fixture_realista$") { n++ } END { print n + 0 }' "$CASO/ctest_args.log")" = 1 ]; then args_ok=1; fi
if [ "$rc" -eq 0 ] && [ "$args_ok" = 1 ] && [[ "$saida" == *"NL-BANCO-ROTULOS fixture=2 preso_primeiro=1 preso_os_dois=3"* ]]; then
    ok "corpo do executor com --rotulos: rótulos contados por ctest -N e filtro -LE repassado (rc=$rc)"
else
    falha "corpo do executor com --rotulos: rc=$rc, filtro -LE no ctest=$args_ok, linha NL-BANCO-ROTULOS esperada 'fixture=2 preso_primeiro=1 preso_os_dois=3'"
fi

# Casos 40 a 44 (revisão de segurança do passo 11, um por ponto: fail-open que passava calado). Todos vermelhos no R.

# Caso 40 (5a): linha da lista com campo a mais (ou comentário no fim) dá PARADA, em vez de passar calada.
novo_caso lista_linha_malformada || { echo "ABORTA: caso 40"; exit 1; }
printf 'ubuntu26.04 mysql84 mariadb118\n' > "$CASO/lista_malformada.txt"
executar_caso "40 lista com linha de campo a mais reprova" "PARADA: lista da fixture: linha malformada" \
    env NL_BANCO_FIXTURE_LISTA="$CASO/lista_malformada.txt" bash "$CONTEINER/integracao_banco.sh" ubuntu26.04 todos

# Caso 41 (5b): NL_BANCO_FIXTURE_LISTA fora do autoteste (sem a marca NL_AUTOTESTE_BANCO) dá PARADA.
novo_caso lista_sem_marca_autoteste || { echo "ABORTA: caso 41"; exit 1; }
printf 'ubuntu26.04 mysql84\nubuntu26.04 mariadb118\n' > "$CASO/lista_ok.txt"
executar_caso "41 lista da fixture fora do autoteste reprova" "PARADA: NL_BANCO_FIXTURE_LISTA só vale no autoteste" \
    env -u NL_AUTOTESTE_BANCO NL_BANCO_FIXTURE_LISTA="$CASO/lista_ok.txt" bash "$CONTEINER/integracao_banco.sh" ubuntu26.04 todos

# Caso 42 (5c): resumo das medidas que não pode ser lido dá PARADA (o stub troca medidas.txt por uma pasta).
novo_caso medidas_ilegiveis || { echo "ABORTA: caso 42"; exit 1; }
export STUB_MEDIDAS_ILEGIVEL=1
executar_caso "42 resumo de medidas ilegível reprova" "PARADA: resumo das medidas ilegível (par fedora45/mysql97)" \
    bash "$CONTEINER/integracao_banco.sh" fedora45 mysql97

# Caso 43 (5d): SHOW DATABASES que falha como root dá PARADA, e não vira "visivel_como_banco=nao" com rc 0.
novo_caso show_databases_falha || { echo "ABORTA: caso 43"; exit 1; }
export STUB_PRESO_PRIMEIRO=1 STUB_SHOW_FALHA=1
executar_caso "43 SHOW DATABASES que falha reprova" "PARADA: SHOW DATABASES falhou na fase primeiro (par fedora45/mysql97)" \
    bash "$CONTEINER/integracao_banco.sh" fedora45 mysql97

# Caso 44 (6): notalivre_restauro2 não pode aparecer como visível só porque notalivre_restauro está visível. Na fase os_dois, o
# SHOW do stub tem de dar nao (a variável própria da segunda visibilidade, STUB_VISIVEL_RESTAURO2, não está setada).
novo_caso visivel_so_restauro || { echo "ABORTA: caso 44"; exit 1; }
export STUB_PRESO_PRIMEIRO=1 STUB_PRESO_OS_DOIS=1 STUB_PRESO_VISIVEL=sim
saida="$(bash "$CONTEINER/integracao_banco.sh" fedora45 mysql97 2>&1)"; rc=$?
cond=0
if [ "$rc" -eq 0 ] \
    && [[ "$saida" == *"NL-BANCO-PRESO par=fedora45/mysql97 fase=primeiro visivel_como_banco=sim"* ]] \
    && [[ "$saida" == *"NL-BANCO-PRESO par=fedora45/mysql97 fase=os_dois visivel_como_banco=nao"* ]]; then cond=1; fi
registrar "44 restauro2 não fica visível só por causa do restauro" "$cond" \
    "rc=$rc; esperado primeiro=sim e os_dois=nao na saída"

echo "casos=$TOTAL falharam=$FALHAS"
if [ "$TOTAL" -ne 46 ]; then
    echo "AUTOTESTE INTEGRACAO BANCO: contagem de casos diferente de 46"
    exit 1
fi
if [ "$FALHAS" -eq 0 ]; then
    echo "AUTOTESTE INTEGRACAO BANCO: todos os casos verdes"
    exit 0
fi
echo "AUTOTESTE INTEGRACAO BANCO: REPROVADO"
exit 1
