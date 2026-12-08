# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
# Testes de integração com servidor de banco (NL-3.1h, D-1 opção A). Só entram com NL_TESTES_BANCO=ON (preset banco), e
# nunca no build Flatpak (tests/CMakeLists.txt). Slots integracao.banco.<nome>, um por função, com o rótulo banco.
# Sem o cabeçalho ou a biblioteca do Connector/C a configuração para com mensagem: é erro de ambiente, não pulo.
# NL-3.1h (v3.17): o Connector/C do teste é o do prefixo declarado da distro (tools/conteiner/prefixo_mariadb.txt). A guarda
# está em src/foundation/sql/nl_conector_mariadb.cmake (NL-3.1a, v1f), a mesma do motor sql: o host passa NL_MARIADB_PREFIX ao contêiner.
include("${CMAKE_SOURCE_DIR}/src/foundation/sql/nl_conector_mariadb.cmake")

add_executable(tst_conexao_banco tst_conexao_banco.cpp)
target_include_directories(tst_conexao_banco PRIVATE ${NL_MARIADB_INCLUDE_DIR})
# G-R do CISO (NL-3.1h, v3.18): o teste afirma, na execução, que o libmariadb carregado mora neste prefixo.
target_compile_definitions(tst_conexao_banco PRIVATE "NL_MARIADB_PREFIXO_DO_BUILD=\"${NL_MARIADB_PREFIX}\"")
target_link_libraries(tst_conexao_banco PRIVATE Qt6::Core Qt6::Test ${NL_MARIADB_LIB} nl_warnings)

# Quatro conexões do critério 4 de TLS (C4', NL-3.1h): k = 4 slots, um por comportamento (sessão padrão, modo aberto,
# modo fixado com a impressão certa e modo fixado com a impressão trocada).
foreach(slot IN ITEMS sessaoPadrao modoAberto modoFixadoImpressaoCerta modoFixadoImpressaoTrocada)
  nl_registra_teste_qt(NAME integracao.banco.${slot} COMMAND tst_conexao_banco ${slot})
  set_tests_properties(integracao.banco.${slot} PROPERTIES
                       LABELS banco
                       TIMEOUT 120)  # teto explícito: um servidor travado não segura o par por 1500 s
endforeach()

# Executor SQL da Foundation sql (NL-3.1a, bloco I-R; 30 slots desde o NL-3.1d, passo 6a1): 30 slots, um por comportamento, no mesmo label banco. Os quatro slots
# acima são os do critério 4 de TLS; estes 30 são os do executor. Cada slot é um processo, com uma linha NL-CONECTOR e uma NL-TLS.
add_executable(tst_executor_banco tst_executor_banco.cpp)
target_include_directories(tst_executor_banco PRIVATE ${NL_MARIADB_INCLUDE_DIR} ${CMAKE_SOURCE_DIR}/src/foundation/sql/privado)
target_compile_definitions(tst_executor_banco PRIVATE "NL_MARIADB_PREFIXO_DO_BUILD=\"${NL_MARIADB_PREFIX}\"")
target_link_libraries(tst_executor_banco PRIVATE Qt6::Core Qt6::Test nl_foundation_sql nl_foundation_sql_costura ${NL_MARIADB_LIB} nl_warnings)
foreach(slot IN ITEMS
        conexaoNoModoDaFamilia conexaoLocalSemTls modoFixadoImpressaoCertaAbre modoFixadoImpressaoTrocadaRecusa
        impressaoTrocadaComVariavelDeAmbienteRecusa metodoForaDaListaRecusado modoFixadoAutenticaComCacheVazio
        parametroComAspasNaoInjeta blobTodosOsBytesIdaEVolta valorDoTamanhoDoBufferNaoMudaComALinhaSeguinte
        textoComNulNoMeioIdaEVolta textoComTamanhoExatoDoBuffer
        textoMaiorQueOBufferVoltaInteiro utf8mb4QuatroBytesIdaEVolta valorLongoRecusadoNoModoEstrito
        quantidadeDeParametrosDiferenteRecusada rePrepareSemNovoVinculoRecusado multiStatementsDesligado
        localInfileDesligado arquivoDeOpcoesIgnorado quedaDeConexaoViraErro transacaoComFalhaDesfaz
        transacaoComSucessoGrava transacaoComExcecaoDesfazERepropaga rollbackFalhoFechaASessao ddlEmTransacaoRecusado transacaoAninhadaRecusada senhaNaoApareceEmErroNemLog
        dataNaoMudaComFusoDaSessao senhaDoConectorZeradaDepoisDeConectar)
  nl_registra_teste_qt(NAME integracao.banco.executor.${slot} COMMAND tst_executor_banco ${slot})
  set_tests_properties(integracao.banco.executor.${slot} PROPERTIES
                       LABELS banco
                       TIMEOUT 120)  # teto explícito, como nos quatro slots de TLS
endforeach()

# Migrador no banco (NL-3.1b, parte b2): 12 slots, um por comportamento, no mesmo label banco. Cada slot é um processo,
# com uma linha NL-CONECTOR e uma NL-TLS, como os do executor.
add_executable(tst_migrador_banco tst_migrador_banco.cpp)
target_include_directories(tst_migrador_banco PRIVATE ${NL_MARIADB_INCLUDE_DIR})
target_compile_definitions(tst_migrador_banco PRIVATE "NL_MARIADB_PREFIXO_DO_BUILD=\"${NL_MARIADB_PREFIX}\"")
target_link_libraries(tst_migrador_banco PRIVATE Qt6::Core Qt6::Test nl_foundation_sql ${NL_MARIADB_LIB} nl_warnings)
foreach(slot IN ITEMS
        bancoVazioAplicaTudoERegistra segundaExecucaoNaoAplicaNada versaoNovaAplicaSoAQueFalta
        bancoAFrenteRecusaSemEscrita checksumDivergenteRecusaSemEscrita ddlQueFalhaDeixaMarcaETravaAsSeguintes
        travaOcupadaRecusaSemEscrita travaLiberadaQuandoASessaoCai travaLiberadaAoSair catalogoInvalidoNaoTocaOBanco
        linhaIlegivelRecusaSemEscrita marcaQueFalhaNaoRodaODdl)
  nl_registra_teste_qt(NAME integracao.banco.migrador.${slot} COMMAND tst_migrador_banco ${slot})
  set_tests_properties(integracao.banco.migrador.${slot} PROPERTIES
                       LABELS banco
                       TIMEOUT 120)
endforeach()

# Foundation da cópia no banco (NL-3.1c, passo 5b1, DA-3.1c.58): 4 slots, um por comportamento, no label banco. Cada slot
# é um processo, com uma linha NL-CONECTOR e uma NL-TLS. Banco e nome de trava só deste executável, sem RESOURCE_LOCK.
add_executable(tst_copia_sql_banco tst_copia_sql_banco.cpp)
target_include_directories(tst_copia_sql_banco PRIVATE ${NL_MARIADB_INCLUDE_DIR})
target_compile_definitions(tst_copia_sql_banco PRIVATE "NL_MARIADB_PREFIXO_DO_BUILD=\"${NL_MARIADB_PREFIX}\"")
target_link_libraries(tst_copia_sql_banco PRIVATE Qt6::Core Qt6::Test nl_foundation_sql ${NL_MARIADB_LIB} nl_warnings)
foreach(slot IN ITEMS
        sessaoEIsolamentoLidos descricaoBateComOBancoCriado travasTomadasEsperadasESoltas
        paginasContagemEInsercaoIdaEVolta)
  nl_registra_teste_qt(NAME integracao.banco.copia_sql.${slot} COMMAND tst_copia_sql_banco ${slot})
  set_tests_properties(integracao.banco.copia_sql.${slot} PROPERTIES
                       LABELS banco
                       TIMEOUT 120)
endforeach()

# Cópia no banco (NL-3.1c, passos 5b2 e 5b3, DA-3.1c.58, .60 e .61; NL-3.1d, 6a3): 18 slots (3 da geração, 13 da restauração e da prova, 2 do estado real), um por comportamento, no label banco. Cada slot é
# um processo, com uma linha NL-CONECTOR e uma NL-TLS. Como os slots dividem o nome reservado da restauração e a trava nl_restauro
# (DA-3.1c.25), todos levam RESOURCE_LOCK notalivre_restauro. O motor cripto entra só aqui, para a fixture cifrada.
add_executable(tst_copia_banco tst_copia_banco.cpp)
target_include_directories(tst_copia_banco PRIVATE ${NL_MARIADB_INCLUDE_DIR} ${CMAKE_SOURCE_DIR}/src/mid/persistencia)
target_compile_definitions(tst_copia_banco PRIVATE "NL_MARIADB_PREFIXO_DO_BUILD=\"${NL_MARIADB_PREFIX}\"")
target_link_libraries(tst_copia_banco PRIVATE Qt6::Core Qt6::Test nl_mid_persistencia nl_foundation_sql nl_foundation_cripto ${NL_MARIADB_LIB} nl_warnings)
foreach(slot IN ITEMS
        tabelaForaDoCatalogoNaoGeraArquivo copiaEsperaATravaDaBase copiaSemTextoClaroDaFixture
        copiaERestauracaoIgualLinhaALinha restauradoDecifraComAChaveDeSempre bancoRealIntactoDepoisDaProva restoSemDropDatabase
        estruturaDivergenteRecusada restauracaoDivergenteReprova restoAlheioNaoEApagado
        restoDeTentativaAnteriorEApagado restoVazioReaproveitado restoVazioComOutraCollationRecusado
        bancoRealRecusadoAntesDeQualquerDdl provaEsperaATravaDoTemporario copiaDeSchemaMaisNovoRecusadaSemEscrita
        copiaGrandeMedida sessaoDoTemporarioConfereOBancoAoAbrir
        estadoDoRealLidoPeloServidor instanteDaTrocaLidoComoInteiro)
  nl_registra_teste_qt(NAME integracao.banco.copia.${slot} COMMAND tst_copia_banco ${slot})
  set_tests_properties(integracao.banco.copia.${slot} PROPERTIES
                       LABELS banco
                       TIMEOUT 120
                       RESOURCE_LOCK notalivre_restauro)
endforeach()

# Travas no banco (NL-3.1d, passo 5, DA-3.1d.2 e .3): posse, reentrância e commit do DDL; a porta de escrita entra no 5b. Banco próprio, `notalivre_teste_travas`. RESOURCE_LOCK notalivre_restauro, pela regra 5.1 do plano: os slots dividem o banco e a trava dele.
add_executable(tst_travas_banco tst_travas_banco.cpp)
target_include_directories(tst_travas_banco PRIVATE ${NL_MARIADB_INCLUDE_DIR})
target_compile_definitions(tst_travas_banco PRIVATE "NL_MARIADB_PREFIXO_DO_BUILD=\"${NL_MARIADB_PREFIX}\"")
target_link_libraries(tst_travas_banco PRIVATE Qt6::Core Qt6::Test nl_foundation_sql nl_mid_persistencia ${NL_MARIADB_LIB} nl_warnings)
foreach(slot IN ITEMS
        travaDaBaseReentranteNasDuasFamilias posseDaTravaConferidaPeloServidor travaAtravessaOCommitDoDdl
        travaDaMigracaoEmCursoVistaPorOutraSessao usoSemBancoNaConexaoNaoEhLivre escritaAlheiaEsperaATrava
        solturaQueASessaoNaoSeguraRecusada travaDaMigracaoPelaConexaoDaCopia)
  nl_registra_teste_qt(NAME integracao.banco.travas.${slot} COMMAND tst_travas_banco ${slot})
  set_tests_properties(integracao.banco.travas.${slot} PROPERTIES
                       LABELS banco
                       TIMEOUT 120
                       RESOURCE_LOCK notalivre_restauro)
endforeach()

# Migração pela composição real contra o servidor (NL-3.1d, passos 8a e 8b, ordem seções 2.4 e 3.3): 13 slots, sete do 8a e seis
# do 8b (o anterior no servidor e a limpeza), um por comportamento, no label banco. Cada slot é um processo, com uma linha
# NL-CONECTOR e uma NL-TLS. Os slots dividem os bancos de teste e a trava notalivre_restauro (RESOURCE_LOCK). A troca ocupada
# espera 30 s no RENAME, por isso TIMEOUT 180 nesse slot.
add_executable(tst_migracao_sql_banco tst_migracao_sql_banco.cpp)
target_include_directories(tst_migracao_sql_banco PRIVATE ${NL_MARIADB_INCLUDE_DIR})
target_compile_definitions(tst_migracao_sql_banco PRIVATE "NL_MARIADB_PREFIXO_DO_BUILD=\"${NL_MARIADB_PREFIX}\"")
target_link_libraries(tst_migracao_sql_banco PRIVATE Qt6::Core Qt6::Test nl_mid_persistencia nl_foundation_sql nl_foundation_log nl_foundation_cripto ${NL_MARIADB_LIB} nl_warnings)
foreach(slot IN ITEMS
        migracaoTrocaEConfere trocaComAContaDe8Privilegios falhaAntesDaTrocaDeixaOOriginal
        conferenciaAoVivoPegaEscritaAlheia chaveEstrangeiraRecusadaSemDdl trocaOcupadaNaoDeixaEfeito
        marcaApagadaAntesDaTrocaNaoTroca
        anteriorNoBancoRealDepoisDaTroca limpezaDoAnteriorNaAberturaComRelogioInjetado segundaMigracaoComAnteriorGuardado
        posseCaiNaLimpezaNaoApagaMais copiaAusenteParaOLugarSemApagar copiaInseguraParaOLugarSemApagar)
  nl_registra_teste_qt(NAME integracao.banco.migracao_sql.${slot} COMMAND tst_migracao_sql_banco ${slot})
  set_tests_properties(integracao.banco.migracao_sql.${slot} PROPERTIES
                       LABELS banco
                       TIMEOUT 120
                       RESOURCE_LOCK notalivre_restauro)
endforeach()
set_tests_properties(integracao.banco.migracao_sql.trocaOcupadaNaoDeixaEfeito PROPERTIES TIMEOUT 180)
