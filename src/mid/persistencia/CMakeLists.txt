# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
# Mid/persistencia (NL-3.1a, bloco M-R): política de conexão por família de servidor. Alvo próprio, um átomo, uma razão.
# Depende da Foundation sql (DadosConexao) e do SenhaSegura da pkcs12, para baixo. O cabeçalho público fica em src/mid/include.
add_library(nl_mid_persistencia STATIC
    politica_conexao.cpp
    pasta_copias.cpp
    arquivo_copia.cpp
    banco_temporario.cpp
    copia_seguranca.cpp
    catalogo_copia_produto.cpp
    operacoes_copia_temporario.cpp
    fonte_de_tempo.cpp
    operacoes_copia_banco.cpp
    arquivos_da_copia.cpp
    retencao.cpp
    retencao_nome.cpp
    estado_migracao.cpp
    lugar_da_troca.cpp
    escrita_no_banco.cpp
    escrita_no_banco_sql.cpp
    entrada_do_estado.cpp
    estado_do_real_sql.cpp
    migracao_banco.cpp
    operacoes_migracao_banco.cpp
    conferencia_ao_vivo.cpp
    preservacao_do_temporario.cpp
    comparacao_de_linhas.cpp
    pre_troca.cpp
    troca_do_banco.cpp
    registro_da_migracao.cpp
    retencao_abertura.cpp
    leitura_do_estado.cpp
    trava_da_migracao.cpp)
target_include_directories(nl_mid_persistencia PUBLIC ${CMAKE_SOURCE_DIR}/src/mid/include)
target_link_libraries(nl_mid_persistencia PUBLIC nl_foundation_base nl_foundation_sql nl_foundation_pkcs12)
target_link_libraries(nl_mid_persistencia PRIVATE nl_foundation_log)
target_link_libraries(nl_mid_persistencia PRIVATE nl_warnings)
