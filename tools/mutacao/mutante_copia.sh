#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
# Mutantes da cópia do banco (NL-3.1c, passo 6b; plano DA-3.1c.12, .34, .45, .50, .51, .63 e .64; NF-12, NF-33, L-27, L-35,
# L-36). Os 17 mutantes da seção 4.4 do plano, M1 a M17, aprovados pelo líder em 28/11/2026, em 19 pares: o M10 e o M12
# rodam também em limpezaQueFalhaDevolveOErroPrimario e arquivoTrocadoComCabecalhoRuimRecusadoPelaIdentidade (DA-3.1c.67).
# Nenhum mutante além deles.
# Roda no job nativo ubuntu26.04, a cada PR ou push, e só quando o diff toca a cópia (passo `caminhos_copia` do ci.yml;
# fail-secure: sem base confiável, roda). Pelo mesmo molde de mutante_log_4xx.sh e mutante_catalogo.sh.
#
# Sabota só uma CÓPIA extraída do SHA (git archive), fora do workspace. Cada par tem o seu arquivo de fonte (ARQS_REL): a
# sabotagem é a troca de um trecho de UMA linha, com contagem exata de 1 antes da troca. O executável do alvo tem de mudar de
# sha256 antes de contar a morte. Erro de compilação do mutante é PARADA, nunca morte (o nl_warnings põe -Werror).
#
# Morte: o slot falha (rc diferente de 0) E a saída traz a linha FAIL! do slot, com o texto exato da asserção esperada e a
# linha Loc: dela logo abaixo (até quatro linhas depois). Asserção QVERIFY sem mensagem sai como "returned FALSE."; asserção
# QCOMPARE sai como "Compared values are not the same", com o Loc: da própria asserção. Falha sem isso (ambiente, timeout,
# queda, outra asserção) é PARADA. Com rc 0, é VIVO: o mutante sobreviveu.
#
# Dois modos de execução do slot. Modo ctest: pelo nome no CTest, para os slots que têm entrada própria
# (mid.persistencia.pasta, .arquivo e .prova). Modo exe: o executável inteiro com o nome do slot como argumento, para
# tst_copia_formato e tst_copia_catalogo, que não têm entrada por slot no CTest (tests/unit/foundation/sql/CMakeLists.txt).
#
# Ordem por par (cada passo exige o anterior):
#   a. restaura todos os fontes da cópia ao pristino e confere o sha256 de cada um;
#   b. recompila o alvo do par (sem sabotagem) e grava o sha256 do executável de base;
#   c. LINHA DE BASE: o slot passa na cópia (rc 0). Sem isso, PARADA: não há o que matar;
#   d. confere a troca antes (1 ocorrência do trecho antigo, 0 do novo) e troca pelo trecho do mutante; confere depois
#      (o antigo fica 0 vezes, ou 1 vez no par de inserção; o novo fica 1 vez) e imprime o sha256 do fonte antes e depois;
#   e. recompila o alvo mutado: erro de compilação é PARADA; o executável tem de mudar (sha256 diferente da base);
#   f. morte: o slot falha E a linha FAIL! esperada tem o Loc: dela; senão, PARADA (ou VIVO com rc 0);
#   g. a linha FAIL! e o Loc: saem na saída padrão deste script (o log do contêiner os leva);
#   h. restaura todos os fontes ao pristino e confere o sha256 de cada um.
#
# Escolha dos mutantes (um por par, salvo M10 e M12, que têm dois pares; cada troca escrita para não deixar função, variável ou parâmetro sem uso, com -Werror):
#   M1  PASTA_LARGA: a pasta não é reduzida a 0700 (fchmod com o modo que ela já tem). pasta_copias.cpp.
#   M2  PASTA_SEGUE_LINK: a pasta é aberta sem O_NOFOLLOW. pasta_copias.cpp.
#   M3  ARQUIVO_0644: o arquivo nasce com 0644. arquivo_copia.cpp.
#   M4  SOBRESCREVE_COPIA: a publicação por linkat apaga antes o nome que já existe. arquivo_copia.cpp.
#   M5  SEM_CONFERENCIA_DO_HASH: conferirArquivoCopia compara o SHA-256 do corpo com ele mesmo. copia_leitura.cpp.
#   M6  PARSE_ANTES_DO_HASH: conferirArquivoCopia recusa o corpo indefinido (0x9f) antes de conferir o SHA-256. copia_leitura.cpp.
#   M7  COMPRIMENTO_SEM_LIMITE: lerBytes aceita comprimento além do resto do corpo (DA-3.1c.34). copia_leitura.cpp.
#   M8  SEM_GUARDA_DO_NOME: a restauração deixa de recusar o nome reservado antes de qualquer DDL. copia_seguranca.cpp.
#   M9  APAGA_RESTO_ALHEIO: a regra do resto apaga sem olhar a tabela-marca. banco_temporario.cpp.
#   M10 SEM_DESCARTE_NA_FALHA: o caminho de falha de Restauracao::executar solta a trava e não descarta (DA-3.1c.50).
#       copia_seguranca.cpp.
#   M11 SEM_CONFERENCIA_LINHA_A_LINHA: a comparação de linhas sempre aprova. copia_seguranca.cpp.
#   M12 SEM_SHA_ESPERADO: a passada não compara o SHA-256 com o da geração. copia_seguranca.cpp.
#   M13 SEM_COMPLETUDE: tabela fora do catálogo é pulada em vez de recusada (a recusa sobra só para catálogo vazio).
#       copia_catalogo.cpp.
#   M14 SCHEMA_MAIS_NOVO_ACEITO: a guarda de N maior que o catálogo sai (DA-3.1c.46). copia_migracoes.cpp.
#   M15 SEM_CONFERENCIA_DO_BANCO_DA_SESSAO: a sessão de escrita deixa de conferir o banco (DA-3.1c.51 e .63).
#       copia_seguranca.cpp.
#   M16 SEM_CONFERENCIA_DE_ESTRUTURA: a comparação de estrutura sempre aprova (DA-3.1c.24). copia_estrutura.cpp.
#   M17 RESTO_COM_TABELA_ALHEIA_APAGADO: a regra do resto aceita a marca com tabela fora do catálogo. banco_temporario.cpp.
#
# Contagem: encontradas (número de pares, 19), aplicadas, mortas, sobreviventes. Sai por trap EXIT em todo caminho,
# inclusive zero. Saídas: 0 com os 19 pares mortos; 1 com sobrevivente ou par não aplicado; 2 com PARADA.
#
# Uso: mutante_copia.sh REPO SHA TRABALHO
#   REPO       repositório git de onde sai o SHA
#   SHA        commit (40 hex)
#   TRABALHO   pasta NOVA fora do workspace (ex.: $RUNNER_TEMP/mutante-copia)
# Variáveis (do job): QT_PREFIXO ou CMAKE_PREFIX_PATH (Qt 6.12), NL_XSD_ZIP_CACHE (diretório com o ZIP do XSD),
# NL_TMP_BASE (TMPDIR da cópia, como o preset). Exige CMake com ctest --no-tests=error (3.22 ou mais novo).
set -u

REPO="${1:?uso: mutante_copia.sh REPO SHA TRABALHO}"
SHA="${2:?uso: mutante_copia.sh REPO SHA TRABALHO}"
TRAB="${3:?uso: mutante_copia.sh REPO SHA TRABALHO}"
QT="${QT_PREFIXO:-${CMAKE_PREFIX_PATH:?defina QT_PREFIXO ou CMAKE_PREFIX_PATH}}"
ZIP_CACHE="${NL_XSD_ZIP_CACHE:?defina NL_XSD_ZIP_CACHE (diretório com o ZIP do XSD)}"
export TMPDIR="${NL_TMP_BASE:-/var/tmp}"

# Vetores paralelos: o índice i descreve o par i. Os trechos ANTIGO e NOVO são de UMA linha cada (grep -c conta linhas).
MUTANTES=(
    PASTA_LARGA PASTA_SEGUE_LINK ARQUIVO_0644 SOBRESCREVE_COPIA
    SEM_CONFERENCIA_DO_HASH PARSE_ANTES_DO_HASH COMPRIMENTO_SEM_LIMITE
    SEM_GUARDA_DO_NOME APAGA_RESTO_ALHEIO SEM_DESCARTE_NA_FALHA SEM_CONFERENCIA_LINHA_A_LINHA SEM_SHA_ESPERADO
    SEM_COMPLETUDE SCHEMA_MAIS_NOVO_ACEITO SEM_CONFERENCIA_DO_BANCO_DA_SESSAO SEM_CONFERENCIA_DE_ESTRUTURA
    RESTO_COM_TABELA_ALHEIA_APAGADO
    SEM_DESCARTE_NA_FALHA SEM_SHA_ESPERADO
)
ARQS_REL=(
    src/mid/persistencia/pasta_copias.cpp
    src/mid/persistencia/pasta_copias.cpp
    src/mid/persistencia/arquivo_copia.cpp
    src/mid/persistencia/arquivo_copia.cpp
    src/foundation/sql/copia_leitura.cpp
    src/foundation/sql/copia_leitura.cpp
    src/foundation/sql/copia_leitura.cpp
    src/mid/persistencia/copia_seguranca.cpp
    src/mid/persistencia/banco_temporario.cpp
    src/mid/persistencia/copia_seguranca.cpp
    src/mid/persistencia/copia_seguranca.cpp
    src/mid/persistencia/copia_seguranca.cpp
    src/foundation/sql/copia_catalogo.cpp
    src/foundation/sql/copia_migracoes.cpp
    src/mid/persistencia/copia_seguranca.cpp
    src/foundation/sql/copia_estrutura.cpp
    src/mid/persistencia/banco_temporario.cpp
    src/mid/persistencia/copia_seguranca.cpp
    src/mid/persistencia/copia_seguranca.cpp
)
ANTIGOS=(
    '::fchmod(descritor, modoPastaPrivada) != 0'
    'O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC'
    'constexpr mode_t modoArquivoPrivado = 0600;'
    'if (::linkat(AT_FDCWD, origem.c_str(), e.descritorDaPasta_, destino.c_str(), AT_SYMLINK_FOLLOW) != 0) {'
    '!iguais(corpoHash.result(), cauda)'
    'const qint64 corpoTamanho = tamanho - kTamanhoRodapeCopia;'
    'if (quantidade < 0 || quantidade > corpoTamanho_ - consumido_) {'
    'if (ehNomeReservado(*real)) {'
    'if (!temTabelaDaMarca(*lido) || !soTabelasDaCopiaMaisAMarca(*lido, tabelasDaCopia)) {'
    'static_cast<void>(descartarNosso(ops_.consulta, ops_.ddl, ops_.conexao, alvo_));'
    'if (!daCopia->has_value() || !linhasIguais(daTemp, **daCopia)) {'
    'if (conferido->sha256() != copia.sha256) {'
    'return std::unexpected(tabelaForaDoCatalogo());'
    'if (copia.size() > catalogo.size()) {'
    'if (QByteArrayView(*banco) != nomeDoBanco(alvo_.banco)) {'
    '!tabelasIguais(tabelaReal, **encontrada)'
    'return QByteArrayView(tabela.nome) == kNomeDaMigracao'
    'static_cast<void>(descartarNosso(ops_.consulta, ops_.ddl, ops_.conexao, alvo_));'
    'if (conferido->sha256() != copia.sha256) {'
)
NOVOS=(
    '::fchmod(descritor, estado.st_mode & 07777) != 0'
    'O_RDONLY | O_DIRECTORY | O_CLOEXEC'
    'constexpr mode_t modoArquivoPrivado = 0644;'
    'static_cast<void>(::unlinkat(e.descritorDaPasta_, destino.c_str(), 0)); if (::linkat(AT_FDCWD, origem.c_str(), e.descritorDaPasta_, destino.c_str(), AT_SYMLINK_FOLLOW) != 0) {'
    '!iguais(cauda, cauda)'
    'const qint64 corpoTamanho = tamanho - kTamanhoRodapeCopia; if (corpoTamanho > 0 && static_cast<unsigned char>(arquivo.peek(1).at(0)) == 0x9f) { return std::unexpected(formatoInvalido()); }'
    'if (quantidade < 0) {'
    'if (ehNomeReservado(*real) && false) {'
    'if (temTabelaDaMarca(*lido) && !soTabelasDaCopiaMaisAMarca(*lido, tabelasDaCopia)) {'
    'static_cast<void>(ops_.conexao.destravar(Trava::RestauroDoTemporario)); /* mutante: sem descarte na falha */'
    'if (!daCopia->has_value() || !linhasIguais(daTemp, daTemp)) {'
    'if (conferido->sha256() != copia.sha256 && false) {'
    'if (catalogo.empty()) { return std::unexpected(tabelaForaDoCatalogo()); } continue;'
    'if (copia.size() > catalogo.size() && false) {'
    'if (QByteArrayView(*banco) != nomeDoBanco(alvo_.banco) && false) {'
    '!tabelasIguais(tabelaReal, tabelaReal)'
    'return true || QByteArrayView(tabela.nome) == kNomeDaMigracao'
    'static_cast<void>(ops_.conexao.destravar(Trava::RestauroDoTemporario)); /* mutante: sem descarte na falha */'
    'if (conferido->sha256() != copia.sha256 && false) {'
)
ALVOS=(
    tst_pasta_copias tst_pasta_copias tst_arquivo_copia tst_arquivo_copia
    tst_copia_formato tst_copia_formato tst_copia_formato
    tst_prova_restauracao tst_prova_restauracao tst_prova_restauracao tst_prova_restauracao tst_prova_restauracao
    tst_copia_catalogo tst_copia_catalogo tst_prova_restauracao tst_copia_catalogo tst_prova_restauracao
    tst_prova_restauracao tst_prova_restauracao
)
# Modo do slot: ctest (pelo nome no CTest) ou exe (executável inteiro com o nome do slot como argumento).
MODOS=(
    ctest ctest ctest ctest
    exe exe exe
    ctest ctest ctest ctest ctest
    exe exe ctest exe ctest
    ctest ctest
)
# Nome do teste no CTest (modo ctest) ou do executável que o registra (modo exe, sem entrada por slot).
CTEST_NOMES=(
    mid.persistencia.pasta.pastaLargaFicaSoDoDono
    mid.persistencia.pasta.pastaQueELinkSimbolicoRecusada
    mid.persistencia.arquivo.arquivoNasceSoDoDono
    mid.persistencia.arquivo.copiaAnteriorNuncaSobrescrita
    tst_copia_formato
    tst_copia_formato
    tst_copia_formato
    mid.persistencia.prova.nomeReservadoRecusadoAntesDeQualquerDdl
    mid.persistencia.prova.restoAlheioRecusadoSemApagar
    mid.persistencia.prova.falhaEmCadaPassoDescartaOTemporario
    mid.persistencia.prova.linhaDivergenteReprova
    mid.persistencia.prova.arquivoTrocadoRecusadoAntesDoTemporario
    tst_copia_catalogo
    tst_copia_catalogo
    mid.persistencia.prova.sessaoForaDoTemporarioNaoEscreve
    tst_copia_catalogo
    mid.persistencia.prova.restoAlheioRecusadoSemApagar
    mid.persistencia.prova.limpezaQueFalhaDevolveOErroPrimario
    mid.persistencia.prova.arquivoTrocadoComCabecalhoRuimRecusadoPelaIdentidade
)
# Nome do slot no QTest (é o argumento do executável no modo exe, e o nome do teste no CTest no modo ctest).
SLOTS=(
    pastaLargaFicaSoDoDono
    pastaQueELinkSimbolicoRecusada
    arquivoNasceSoDoDono
    copiaAnteriorNuncaSobrescrita
    hashErradoRecusadoAntesDoParse
    hashErradoEMalformadoRecusadoPeloHash
    comprimentoMaiorQueOArquivoRecusado
    nomeReservadoRecusadoAntesDeQualquerDdl
    restoAlheioRecusadoSemApagar
    falhaEmCadaPassoDescartaOTemporario
    linhaDivergenteReprova
    arquivoTrocadoRecusadoAntesDoTemporario
    tabelaForaDoCatalogoRecusada
    schemaMaisNovoQueOCatalogoRecusado
    sessaoForaDoTemporarioNaoEscreve
    estruturaDivergenteRecusada
    restoAlheioRecusadoSemApagar
    limpezaQueFalhaDevolveOErroPrimario
    arquivoTrocadoComCabecalhoRuimRecusadoPelaIdentidade
)
# Linha FAIL! esperada, com a linha de dados (o nome da linha do _data) quando há. Substring exata, sem regex.
FAILS=(
    'FAIL!  : TstPastaCopias::pastaLargaFicaSoDoDono() Compared values are not the same'
    'FAIL!  : TstPastaCopias::pastaQueELinkSimbolicoRecusada() Compared values are not the same'
    'FAIL!  : TstArquivoCopia::arquivoNasceSoDoDono() Compared values are not the same'
    'FAIL!  : TstArquivoCopia::copiaAnteriorNuncaSobrescrita() Compared values are not the same'
    'FAIL!  : TstCopiaFormato::hashErradoRecusadoAntesDoParse() Compared values are not the same'
    'FAIL!  : TstCopiaFormato::hashErradoEMalformadoRecusadoPeloHash() Compared values are not the same'
    'FAIL!  : TstCopiaFormato::comprimentoMaiorQueOArquivoRecusado() Compared values are not the same'
    'FAIL!  : TstProvaRestauracao::nomeReservadoRecusadoAntesDeQualquerDdl(nome igual ao reservado) Compared values are not the same'
    'FAIL!  : TstProvaRestauracao::restoAlheioRecusadoSemApagar(so tabelas da copia sem a marca) Compared values are not the same'
    'FAIL!  : TstProvaRestauracao::falhaEmCadaPassoDescartaOTemporario(abrir a sessao) Compared values are not the same'
    'FAIL!  : TstProvaRestauracao::linhaDivergenteReprova() Compared values are not the same'
    'FAIL!  : TstProvaRestauracao::arquivoTrocadoRecusadoAntesDoTemporario() Compared values are not the same'
    'FAIL!  : TstCopiaCatalogo::tabelaForaDoCatalogoRecusada() Compared values are not the same'
    "FAIL!  : TstCopiaCatalogo::schemaMaisNovoQueOCatalogoRecusado() '!copia.has_value()' returned FALSE."
    'FAIL!  : TstProvaRestauracao::sessaoForaDoTemporarioNaoEscreve() Compared values are not the same'
    'FAIL!  : TstCopiaCatalogo::estruturaDivergenteRecusada(tipo) Compared values are not the same'
    'FAIL!  : TstProvaRestauracao::restoAlheioRecusadoSemApagar(marca com tabela fora do catalogo) Compared values are not the same'
    "FAIL!  : TstProvaRestauracao::limpezaQueFalhaDevolveOErroPrimario(DROP que falha) 'contagemDe(mundo.ops.diario, QStringLiteral(\"ddl:DROP TABLE notalivre_restauro.\")) > 0' returned FALSE."
    'FAIL!  : TstProvaRestauracao::arquivoTrocadoComCabecalhoRuimRecusadoPelaIdentidade() Compared values are not the same'
)

encontradas=${#MUTANTES[@]}
aplicadas=0
mortas=0
sobreviventes=0
contagem=""

imprime_contagem() {
    sobreviventes=$((aplicadas - mortas))
    contagem="encontradas=$encontradas aplicadas=$aplicadas mortas=$mortas sobreviventes=$sobreviventes"
    echo "mutantes copia (17 mutantes em 19 pares): $contagem"
    if [ -n "${GITHUB_STEP_SUMMARY:-}" ]; then
        printf '%s\n' "- Mutantes da cópia do banco (NL-3.1c, 17 mutantes em 19 pares): $contagem" >> "$GITHUB_STEP_SUMMARY"
    fi
}
trap imprime_contagem EXIT

# Troca o trecho ANTIGO pelo NOVO no arquivo, só se ele aparecer exatamente uma vez. Rc 1 se a contagem for outra.
trocar_trecho() {
    ANTIGO="$2" NOVO="$3" python3 -I -c '
import os, sys
caminho = sys.argv[1]
texto = open(caminho, encoding="utf-8").read()
antigo = os.environ["ANTIGO"]
novo = os.environ["NOVO"]
contagem = texto.count(antigo)
if contagem != 1:
    print("ocorrencias=%d" % contagem)
    sys.exit(1)
open(caminho, "w", encoding="utf-8").write(texto.replace(antigo, novo, 1))
' "$1"
}

# Conta as linhas FAIL! do slot que trazem o texto esperado e um Loc: até quatro linhas depois (QCOMPARE e QVERIFY).
# O texto vai pela variável de ambiente, sem interpretação de regex nem de shell.
contar_mortes() {
    FAIL_ESPERADO="$2" awk '
        BEGIN { alvo = ENVIRON["FAIL_ESPERADO"]; n = 0; ativo = 0; k = 0 }
        {
            if (ativo && $0 ~ /Loc: \[/) { n++; ativo = 0 }
            else if (ativo) { k++; if (k > 4) ativo = 0 }
            if (index($0, alvo) > 0) { ativo = 1; k = 0 }
        }
        END { print n + 0 }' "$1"
}

# Roda o slot do par i na cópia e grava a saída em $1. $2 é o índice; $3 é o executável do alvo (modo exe).
rodar_slot() {
    local saida="$1" i="$2" exe_do_par="$3"
    if [ "${MODOS[$i]}" = "ctest" ]; then
        local nome_escapado regex
        nome_escapado=$(printf '%s' "${CTEST_NOMES[$i]}" | sed 's/\./[.]/g')
        regex="^${nome_escapado}\$"
        ctest --test-dir "$TRAB/build" --no-tests=error -R "$regex" --output-on-failure > "$saida" 2>&1
    else
        "$exe_do_par" "${SLOTS[$i]}" > "$saida" 2>&1
    fi
}

if [ -e "$TRAB" ]; then
    echo "PARADA: o trabalho já existe ($TRAB); o mutante precisa de pasta nova"
    exit 2
fi
mkdir -p "$TRAB/src" || exit 2
git -C "$REPO" archive "$SHA" | tar -x -C "$TRAB/src" || { echo "PARADA: git archive de $SHA falhou"; exit 2; }

# Configura a cópia com os mesmos parâmetros do preset debug (Ninja, Debug, banco de comandos exportado, TMPDIR do preset).
echo "cmake: $(cmake --version | head -n 1)"
cmake -S "$TRAB/src" -B "$TRAB/build" -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_EXPORT_COMPILE_COMMANDS=ON \
    -DCMAKE_PREFIX_PATH="$QT" -DNL_XSD_ZIP_CACHE="$ZIP_CACHE" > "$TRAB/configure.log" 2>&1
rc_cfg=$?
if [ "$rc_cfg" -ne 0 ]; then
    echo "PARADA: configure da cópia falhou (rc=$rc_cfg); ver $TRAB/configure.log"
    exit 2
fi

# Pristino e sha256 de cada fonte que algum par sabota. Tirados antes de qualquer sabotagem.
PRISTINOS=()
SHAS_PRISTINOS=()
for i in "${!MUTANTES[@]}"; do
    arq="$TRAB/src/${ARQS_REL[$i]}"
    pristino="$TRAB/pristino-$i.cpp"
    cp -- "$arq" "$pristino" || { echo "PARADA: cópia pristina de ${ARQS_REL[$i]} falhou"; exit 2; }
    PRISTINOS+=("$pristino")
    sha_p=$(sha256sum "$arq" | cut -d' ' -f1)
    SHAS_PRISTINOS+=("$sha_p")
    echo "fonte pristino: ${ARQS_REL[$i]} sha256=$sha_p (par $((i + 1)))"
done

# Caminho do executável de um alvo dentro da árvore de build da cópia.
executavel_do_alvo() {
    find "$TRAB/build" -type f -name "$1" -perm -100 2>/dev/null | head -n 1
}

# Restaura TODOS os fontes da cópia ao pristino e confere o sha256 de cada um. Qualquer diferença é PARADA (exit 2).
# Variáveis locais: o laço de restauração não pode sobrescrever as variáveis do par (ver o mutante do log, mesma regra).
restaurar_todos() {
    local j arq_j sha_volta_j
    for j in "${!MUTANTES[@]}"; do
        arq_j="$TRAB/src/${ARQS_REL[$j]}"
        cp -- "${PRISTINOS[$j]}" "$arq_j" || { echo "PARADA: restauração de ${ARQS_REL[$j]} falhou"; exit 2; }
        sha_volta_j=$(sha256sum "$arq_j" | cut -d' ' -f1)
        if [ "$sha_volta_j" != "${SHAS_PRISTINOS[$j]}" ]; then
            echo "PARADA: ${ARQS_REL[$j]} não voltou ao pristino (sha256 $sha_volta_j)"
            exit 2
        fi
    done
}

for i in "${!MUTANTES[@]}"; do
    mutante="${MUTANTES[$i]}"
    arq_rel="${ARQS_REL[$i]}"
    alvo="${ALVOS[$i]}"
    slot="${SLOTS[$i]}"
    ctest_nome="${CTEST_NOMES[$i]}"
    fail_esperado="${FAILS[$i]}"
    echo "--- par $((i + 1))/$encontradas: mutante=$mutante arquivo=$arq_rel alvo=$alvo modo=${MODOS[$i]} teste=$ctest_nome slot=$slot"
    echo "linha FAIL! esperada: $fail_esperado"

    # a. restaura todos os fontes ao pristino antes de cada par e confere o sha256 de cada um.
    restaurar_todos
    # O arquivo deste par, por índice explícito, e a conferência de que ele é o pristino DAQUELE arquivo.
    arq="$TRAB/src/${ARQS_REL[$i]}"
    sha_do_par=$(sha256sum "$arq" | cut -d' ' -f1)
    echo "par $((i + 1)): arquivo=${ARQS_REL[$i]} sha256 pristino=${SHAS_PRISTINOS[$i]} sha256 atual=$sha_do_par"
    if [ "$sha_do_par" != "${SHAS_PRISTINOS[$i]}" ]; then
        echo "PARADA: o arquivo do par $((i + 1)) (${ARQS_REL[$i]}) não é o pristino dele antes da sabotagem"
        exit 2
    fi

    # b. recompila o alvo sem sabotagem e grava o sha256 do executável de base.
    cmake --build "$TRAB/build" --target "$alvo" -j 4 > "$TRAB/build-base-$i.log" 2>&1
    rc_bld=$?
    if [ "$rc_bld" -ne 0 ]; then
        echo "PARADA: build de base do alvo $alvo na cópia falhou (rc=$rc_bld); ver $TRAB/build-base-$i.log"
        exit 2
    fi
    exe=$(executavel_do_alvo "$alvo")
    if [ -z "$exe" ]; then
        echo "PARADA: executável $alvo não achado na árvore de build da cópia"
        exit 2
    fi
    sha_exe_base=$(sha256sum "$exe" | cut -d' ' -f1)

    # c. linha de base: o slot passa na cópia sem sabotagem.
    rodar_slot "$TRAB/base-$i.log" "$i" "$exe"
    rc_base=$?
    if [ "$rc_base" -ne 0 ]; then
        echo "PARADA: a linha de base de $ctest_nome/$slot não passa na cópia (rc=$rc_base); sem base não há mutante a matar ($TRAB/base-$i.log)"
        exit 2
    fi
    echo "linha de base: $ctest_nome/$slot passa na cópia (rc 0)"

    # d. sabotagem: só o trecho escolhido, no fonte do par, na cópia (nunca o arquivo rastreado do workspace).
    antigo="${ANTIGOS[$i]}"
    novo="${NOVOS[$i]}"
    # Num par de inserção, o trecho novo contém o antigo: o antigo tem de continuar 1 vez depois da troca.
    if [[ "$novo" == *"$antigo"* ]]; then
        antigo_esperado_depois=1
    else
        antigo_esperado_depois=0
    fi
    antes=$(grep -c -F -- "$antigo" "$arq" || true)
    novo_antes=$(grep -c -F -- "$novo" "$arq" || true)
    if [ "$antes" != 1 ] || [ "$novo_antes" != 0 ]; then
        echo "PARADA: o trecho antigo não existia 1 vez antes da sabotagem (antigo=$antes novo=$novo_antes)"
        exit 1
    fi
    sha_antes=$(sha256sum "$arq" | cut -d' ' -f1)
    if ! trocar_trecho "$arq" "$antigo" "$novo"; then
        echo "PARADA: a troca do mutante $mutante não aplicou exatamente uma vez"
        exit 1
    fi
    antigo_depois=$(grep -c -F -- "$antigo" "$arq" || true)
    novo_depois=$(grep -c -F -- "$novo" "$arq" || true)
    sha_depois=$(sha256sum "$arq" | cut -d' ' -f1)
    echo "fonte: trecho antigo antes=$antes depois=$antigo_depois; trecho do $mutante depois=$novo_depois; sha256 antes=$sha_antes depois=$sha_depois"
    if [ "$antigo_depois" != "$antigo_esperado_depois" ] || [ "$novo_depois" != 1 ] || [ "$sha_antes" = "$sha_depois" ]; then
        echo "PARADA: a sabotagem não chegou ao fonte da cópia (antigo depois=$antigo_depois, novo depois=$novo_depois)"
        exit 1
    fi
    aplicadas=$((aplicadas + 1))

    # e. recompila o alvo mutado: erro de compilação é PARADA, e o executável tem de mudar.
    cmake --build "$TRAB/build" --target "$alvo" -j 4 > "$TRAB/build-mutante-$i.log" 2>&1
    rc_bld=$?
    if [ "$rc_bld" -ne 0 ]; then
        echo "PARADA: o mutante $mutante não compila o alvo $alvo (rc=$rc_bld); não é morte ($TRAB/build-mutante-$i.log)"
        exit 2
    fi
    sha_exe_mutante=$(sha256sum "$exe" | cut -d' ' -f1)
    echo "executável $alvo: sha256 base=$sha_exe_base mutante=$sha_exe_mutante"
    if [ "$sha_exe_base" = "$sha_exe_mutante" ]; then
        echo "PARADA: o executável $alvo não mudou com o mutante $mutante (o mutante não entrou no binário)"
        exit 2
    fi

    # f. morte: o slot falha E a linha FAIL! esperada tem o Loc: dela. Falha sem isso é PARADA; rc 0 é VIVO.
    rodar_slot "$TRAB/ctest-$i.log" "$i" "$exe"
    rc=$?
    casos=$(contar_mortes "$TRAB/ctest-$i.log" "$fail_esperado")
    # g. a linha FAIL! e o Loc: vão para a saída padrão deste script (o log do contêiner os leva).
    grep -F -A4 -- "$fail_esperado" "$TRAB/ctest-$i.log" | sed 's/^/linha FAIL: /' || true
    if [ "$rc" -eq 0 ]; then
        echo "mutante=$mutante slot=$slot rc=0 veredito=VIVO (o slot passou com o mutante: a sabotagem não o pegou) sha=$SHA"
    elif [ "$casos" -lt 1 ]; then
        echo "mutante=$mutante slot=$slot rc=$rc veredito=NAO-MORTO (falha sem a linha FAIL! esperada: ambiente, timeout, crash ou outra asserção) sha=$SHA"
        echo "PARADA: falha que não é a morte esperada ($TRAB/ctest-$i.log)"
        exit 2
    else
        mortas=$((mortas + 1))
        echo "mutante=$mutante slot=$slot rc=$rc veredito=MORTO (linha FAIL! do slot, com Loc) sha=$SHA"
    fi

    # h. restaura todos os fontes ao pristino e confere o sha256 de cada um.
    restaurar_todos
done

if [ "$aplicadas" -ne "$encontradas" ] || [ "$mortas" -ne "$encontradas" ]; then
    exit 1
fi
exit 0
