# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
# Foundation/sql (NL-3.1a, bloco U-R): executor SQL só com parâmetros vinculados (CONTRACT 12.1). Motor agnóstico:
# não conhece família de servidor, emissor nem nota. O Connector/C é PRIVATE: nenhum tipo dele sai dos cabeçalhos públicos.
# Esta fase traz os cabeçalhos públicos e stubs que devolvem sql.nao_implementado; o corpo entra no U-G e no I-G.
include("${CMAKE_SOURCE_DIR}/src/foundation/sql/nl_conector_mariadb.cmake")
add_library(nl_foundation_sql STATIC
    parametro.cpp
    validacao.cpp
    opcoes_sessao.cpp
    modo_aberto.cpp
    modo_fixado.cpp
    conexao.cpp
    vinculos.cpp
    preparado.cpp
    leitura.cpp
    transacao.cpp
    transacao_mysql.cpp
    erros.cpp
    executor.cpp
    migracao_catalogo.cpp
    migracao_plano.cpp
    migracao_aplicacao.cpp
    trava_migracao.cpp
    trava_da_base.cpp
    copia_escrita.cpp
    copia_leitura.cpp
    copia_catalogo.cpp
    copia_versoes.cpp
    copia_troca.cpp
    copia_anterior.cpp
    copia_migracoes.cpp
    copia_isolamento.cpp
    copia_estrutura.cpp
    copia_geracao_banco.cpp
    copia_restauracao_banco.cpp
    copia_preservacao.cpp
    copia_preservacao_nl_migracao.cpp)
target_include_directories(nl_foundation_sql PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_include_directories(nl_foundation_sql PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/privado ${NL_MARIADB_INCLUDE_DIR})
target_link_libraries(nl_foundation_sql PUBLIC nl_foundation_base Qt6::Core)
target_link_libraries(nl_foundation_sql PRIVATE ${NL_MARIADB_LIB} nl_warnings)
# Costura de teste (v1j, decisao 2): só os testes linkam este alvo; o produto não o linka.
add_library(nl_foundation_sql_costura STATIC costura.cpp)
target_include_directories(nl_foundation_sql_costura PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/privado ${NL_MARIADB_INCLUDE_DIR})
target_link_libraries(nl_foundation_sql_costura PUBLIC nl_foundation_sql)
target_link_libraries(nl_foundation_sql_costura PRIVATE nl_warnings)
