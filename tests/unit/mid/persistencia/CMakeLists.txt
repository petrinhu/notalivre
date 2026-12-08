# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
# Testes de unidade da política de conexão do Mid (NL-3.1a, bloco M-R): sem servidor.
add_executable(tst_politica_conexao tst_politica_conexao.cpp)
target_link_libraries(tst_politica_conexao PRIVATE Qt6::Test nl_mid_persistencia nl_foundation_pkcs12 nl_warnings)
nl_registra_teste_qt(NAME tst_politica_conexao COMMAND tst_politica_conexao)

# Pasta e arquivo de cópia (NL-3.1c, passo 3): sem servidor. Um teste no CTest por slot (mid.persistencia.<pasta|arquivo>.<slot>),
# sem vírgula no nome (L-45). Os nomes dos slots são os de DA-3.1c.7 e de 5.2 do plano da fatia.
add_executable(tst_pasta_copias tst_pasta_copias.cpp)
target_link_libraries(tst_pasta_copias PRIVATE Qt6::Core Qt6::Test nl_mid_persistencia nl_warnings)

foreach(nome IN ITEMS
    pastaPeloXdgDataHome
    pastaPadraoSemXdg
    xdgDataHomeRelativoIgnorado
    pastaNasceSoDoDono
    pastaLargaFicaSoDoDono
    pastaQueELinkSimbolicoRecusada)
    nl_registra_teste_qt(NAME mid.persistencia.pasta.${nome} COMMAND tst_pasta_copias ${nome})
    set_tests_properties(mid.persistencia.pasta.${nome} PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL!")
endforeach()

add_executable(tst_arquivo_copia tst_arquivo_copia.cpp)
target_link_libraries(tst_arquivo_copia PRIVATE Qt6::Core Qt6::Test nl_mid_persistencia nl_foundation_sql nl_warnings)

foreach(nome IN ITEMS
    arquivoNasceSoDoDono
    copiaAnteriorNuncaSobrescrita
    falhaNaGravacaoNaoDeixaArquivo
    semEspacoDevolveCodigoProprio
    nomeSemDadoPessoal
    erroSemCaminho
    fallbackGravaComoDono0600ConteudoExato
    fallbackNuncaSobrescreve
    falhaNoFallbackNaoDeixaTemporario
    fallbackNaoRemoveArquivoAlheio
    outroErroDeAberturaNaoVaiAoFallback
    arquivoRecebeCadaParteNaHora
    aberturaDeLeituraRecusaLinkSimbolico
    aberturaDeLeituraRecusaArquivoNaoRegular
    aberturaDeLeituraDeCopiaAusente
    listagemTrazOsNomesDaPasta
    renomeacaoComRNuncaSobrescreve
    conferenciaDaCopiaNaoMudaNada
    remocaoNaoSegueLinkSimbolico
    remocaoSoDeArquivoRegularDoDono
    integridadeDaCopiaListadaPeloRodape)
    nl_registra_teste_qt(NAME mid.persistencia.arquivo.${nome} COMMAND tst_arquivo_copia ${nome})
    # TIMEOUT: a FIFO sem O_NONBLOCK bloquearia o slot até outra ponta abrir (fifo(7)); o teto é a rede de segurança.
    set_tests_properties(mid.persistencia.arquivo.${nome} PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL!" TIMEOUT 120)
endforeach()

# Prova de restauração (NL-3.1c, passo 4, plano 5.2 e DA-3.1c.45): sem servidor, com a falsa das seis frentes. Um teste
# no CTest por slot (mid.persistencia.prova.<slot>), sem vírgula no nome (L-45). Os cabeçalhos privados do Mid (restauracao.h,
# banco_temporario.h) entram pelo diretório de src/mid/persistencia, como em tests/unit/mid/composicao.
add_executable(tst_prova_restauracao tst_prova_restauracao.cpp)
target_include_directories(tst_prova_restauracao PRIVATE ${CMAKE_SOURCE_DIR}/src/mid/persistencia)
target_link_libraries(tst_prova_restauracao PRIVATE Qt6::Core Qt6::Test nl_mid_persistencia nl_foundation_sql nl_warnings)

foreach(nome IN ITEMS
    nomeReservadoRecusadoAntesDeQualquerDdl
    arquivoTrocadoRecusadoAntesDoTemporario
    restoVazioReaproveitado
    restoVazioComOpcaoDiferenteRecusado
    restoComMarcaApagado
    restoAlheioRecusadoSemApagar
    sessaoForaDoTemporarioNaoEscreve
    linhaDivergenteReprova
    falhaEmCadaPassoDescartaOTemporario
    geracaoEntregaCadaPaginaAntesDaSeguinte
    restauracaoInserePorPaginaSemGuardarAsAnteriores
    arquivoTrocadoEntrePassadasRecusado
    colunasDaSecaoDivergentesRecusadasAntesDeInserir
    escopoDoBancoDeTrabalhoSempreDescarta
    secoesDiferentesDoCatalogoRecusadas
    limpezaQueFalhaDevolveOErroPrimario
    literaisDoTemporarioSaoOsDaConferencia
    arquivoTrocadoComCabecalhoRuimRecusadoPelaIdentidade
    sessaoDeLeituraForaDoTemporarioRecusada
    mensagensSemCaminhoNomeOuValor
    conferenciaComLinhaAMaisOuAMenosReprova
    marcaQueFalhaNoReaproveitamentoNaoApaga
    descarteSemDropDatabase
    descarteApagaAMarcaPorUltimo
    restoComMarcaEParteDoCatalogoApagadoPorTabela
    excecaoLimpaComoOErro
    restoNoSegundoNomeRecolhido
    segundoNomeNasGuardasDoReservado
    segundoNomeSoComOPrimeiroPreso
    descarteSemPreparoConfereOsLiterais
    descarteLevaAsTabelasDeOutraVersao)
    nl_registra_teste_qt(NAME mid.persistencia.prova.${nome} COMMAND tst_prova_restauracao ${nome})
    set_tests_properties(mid.persistencia.prova.${nome} PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL!")
endforeach()

# Prazos de retenção (NL-3.1d, passo 3, DA-3.1d.9, .10 e .18): sem servidor, com relógio injetado. Um teste no CTest por
# slot (mid.persistencia.retencao.<slot>), sem vírgula no nome (L-45).
add_executable(tst_retencao tst_retencao.cpp)
target_include_directories(tst_retencao PRIVATE ${CMAKE_SOURCE_DIR}/src/mid/persistencia)
target_link_libraries(tst_retencao PRIVATE Qt6::Core Qt6::Test nl_mid_persistencia nl_warnings)

foreach(nome IN ITEMS
    anteriorGuardado48hComRelogioInjetado
    copiaGuardada30DiasDepoisDoAnterior
    anteriorRetidoNuncaSai
    copiaSemAnteriorGuardada48hMais30Dias
    relogioAtrasadoNaoRemove
    limpezaBloqueadaComCofreAtrasado
    copiaCitadaPelaMarcaNuncaSai
    nomeForaDoPadraoNuncaSai)
    nl_registra_teste_qt(NAME mid.persistencia.retencao.${nome} COMMAND tst_retencao ${nome})
    set_tests_properties(mid.persistencia.retencao.${nome} PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL!")
endforeach()

# Estado do banco e lugar da próxima troca (NL-3.1d, passo 3, DA-3.1d.7, .11 e .16, seção 2 do plano): sem servidor. Um teste
# no CTest por slot (mid.persistencia.estado.<slot>), sem vírgula no nome (L-45).
add_executable(tst_estado_migracao tst_estado_migracao.cpp)
target_include_directories(tst_estado_migracao PRIVATE ${CMAKE_SOURCE_DIR}/src/mid/persistencia)
target_link_libraries(tst_estado_migracao PRIVATE Qt6::Core Qt6::Test nl_mid_persistencia nl_foundation_sql nl_warnings)

foreach(nome IN ITEMS
    estadoPelaVersaoEPelaMarca
    anteriorAlheioRecusadoSemApagar
    estadoInconsistenteRecusadoSemApagar
    segundoAnteriorNoSegundoLugar)
    nl_registra_teste_qt(NAME mid.persistencia.estado.${nome} COMMAND tst_estado_migracao ${nome})
    set_tests_properties(mid.persistencia.estado.${nome} PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL!")
endforeach()

# Adaptadores puros da cópia (NL-3.1c, passo 5, plano 5.2): semTextoDoServidor, ehDdlDoTemporario, primeirasEmbutidas e a
# fonte de tempo. Um teste no CTest por slot (mid.persistencia.adaptadores.<slot>), sem vírgula no nome (L-45).
add_executable(tst_adaptadores_copia tst_adaptadores_copia.cpp)
target_include_directories(tst_adaptadores_copia PRIVATE ${CMAKE_SOURCE_DIR}/src/mid/persistencia)
target_link_libraries(tst_adaptadores_copia PRIVATE Qt6::Core Qt6::Test nl_mid_persistencia nl_foundation_sql nl_foundation_log nl_warnings)

foreach(nome IN ITEMS
    semTextoDoServidorTrocaOTexto
    semTextoDoServidorEmTodoCodigoDoBanco
    ehDdlDoTemporarioAceitaSoOsLiterais
    ehDdlDoRealAceitaSoOsLiterais
    primeirasEmbutidasRecusaAlemDoSchema
    marcaDoLeitorSoAceitaDezesseisBytes
    fonteDeTempoDevolve16Bytes
    valoresDaChaveTiradosDaLinha
    familiaPelaVersao
    dadosDaTrocaComInstanteDoServidor
    trocaSoComOLiteralDoPar
    esperaDoRenameViraTrocaOcupada
    resultadoRegravadoComOMesmoValorConfere
    camposDoEventoSoDaAllowlist
    frentesDoRegistroNaoLancam
    codigoForaDoFormatoNaoVaiAoLog
    dropDoAnteriorSoComOLiteralDaVersao
    esperaDoDropViraLimpezaOcupada
    camposDaLimpezaSoDaAllowlist
    relogioDaMigracaoDoSistemaAnda)
    nl_registra_teste_qt(NAME mid.persistencia.adaptadores.${nome} COMMAND tst_adaptadores_copia ${nome})
    set_tests_properties(mid.persistencia.adaptadores.${nome} PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL!")
endforeach()

# Retenção na abertura (NL-3.1d, passo 7b, ordem seção 3.3): sem servidor, com as frentes falsas. Um teste no CTest por slot
# (mid.persistencia.abertura.<slot>), sem vírgula no nome (L-45).
add_executable(tst_retencao_abertura tst_retencao_abertura.cpp)
target_include_directories(tst_retencao_abertura PRIVATE ${CMAKE_SOURCE_DIR}/src/mid/persistencia)
target_link_libraries(tst_retencao_abertura PRIVATE Qt6::Core Qt6::Test nl_mid_persistencia nl_foundation_sql nl_foundation_log nl_warnings)

foreach(nome IN ITEMS
    limpezaNaOrdemDadosArquivoMarca
    morteNaLimpezaRefazComRConservador
    posTrocaSemResultadoRefeitaNaAbertura
    prazoDoAnteriorNaAbertura
    limpezaSoNaAbertura
    prazoDaCopiaNaAbertura
    limpezaDeixaTrilhaNoLog)
    nl_registra_teste_qt(NAME mid.persistencia.abertura.${nome} COMMAND tst_retencao_abertura ${nome})
    set_tests_properties(mid.persistencia.abertura.${nome} PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL!")
endforeach()

# Porta de escrita (NL-3.1d, passo 5b, DA-3.1d.3): sem servidor, com a frente falsa. Um teste no CTest por slot (mid.persistencia.escrita.<slot>), sem vírgula no nome (L-45).
add_executable(tst_escrita_no_banco tst_escrita_no_banco.cpp)
target_link_libraries(tst_escrita_no_banco PRIVATE Qt6::Core Qt6::Test nl_mid_persistencia nl_foundation_sql nl_warnings)

foreach(nome IN ITEMS
    escritaDuranteMigracaoRecusada
    escritaComSchemaDiferenteRecusada
    escritaSoltaATravaEmTodoCaminho
    excecaoDoCorpoFazRollbackESoltaATrava)
    nl_registra_teste_qt(NAME mid.persistencia.escrita.${nome} COMMAND tst_escrita_no_banco ${nome})
    set_tests_properties(mid.persistencia.escrita.${nome} PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL!")
endforeach()

# Migração do banco (NL-3.1d, passo 6a3, ordem seção 4.4): sem servidor, com as frentes falsas. Um teste no CTest por slot,
# sem vírgula no nome (L-45).
add_executable(tst_migracao_banco tst_migracao_banco.cpp)
target_include_directories(tst_migracao_banco PRIVATE ${CMAKE_SOURCE_DIR}/src/mid/persistencia)
target_link_libraries(tst_migracao_banco PRIVATE Qt6::Core Qt6::Test nl_mid_persistencia nl_foundation_sql nl_foundation_log nl_warnings)

foreach(nome IN ITEMS
    semConfirmacaoNaoMigra
    nomeReservadoRecusadoSemTravar
    catalogoDoProdutoValidadoAntesDeTudo
    trocaSemLiteralDoParRecusaAntesDaCopia
    catalogoDeCopiaDaVersao
    marcaLidaPorForma
    instanteDoServidorPorForma
    cifradaSaiPeloCatalogo
    estadoDeAntesDecideAntesDaCopia
    falhaEmCadaPassoDeixaOOriginal
    travasNaOrdemESoltasNoInverso
    copiaApagadaAntesDaTrocaNaoTroca
    copiaTrocadaAntesDaTrocaNaoTroca
    travaPerdidaAntesDaTrocaNaoTroca
    marcaDiferenteAntesDaTrocaNaoTroca
    bancoRealTrocadoAntesDaTrocaNaoTroca
    dadosDaTrocaGravadosNaMarca
    trocaUsaOLiteralDoPar
    trocaDivergenteNaoApaga
    conferenciaPosTrocaDivergenteRetemOAnterior
    conferenciaPosTrocaAprovadaGravaOResultado
    leituraDoPosTrocaFalhaSemResultado
    erroNaTrocaReleOEstado
    descarteFalhaDepoisDaTrocaMantemOResultado
    geracaoUsaOCatalogoDoNDoBanco
    anteriorConhecidoForaDaCopia
    conferenciaAoVivoDivergenteNaoTroca
    conferenciaAoVivoForaDoRepeatableReadRecusada
    conferenciaAoVivoIgualSegueAoPasso9
    descarteDaVersaoLevaAUniao
    migracaoPreservaIdDeLinha
    preservacaoDivergenteNaoTroca
    preservacaoLeORealNumaTransacaoNova
    estruturaDeNConferida
    eventosSemCaminhoNomeOuValor)
    nl_registra_teste_qt(NAME mid.persistencia.migracao.${nome} COMMAND tst_migracao_banco ${nome})
    set_tests_properties(mid.persistencia.migracao.${nome} PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL!")
endforeach()
