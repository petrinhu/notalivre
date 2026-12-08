// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Preservação do temporário (NL-3.1d, passos 9 e 10, ordem 6b2). Privado do Mid: a migração do temporário para N, a
// conferência da estrutura de N e a preservação das linhas do real (DA-3.1d.6). Nenhum DDL no banco real sai daqui.

#ifndef NL_MID_PERSISTENCIA_PRESERVACAO_DO_TEMPORARIO_H
#define NL_MID_PERSISTENCIA_PRESERVACAO_DO_TEMPORARIO_H

#include "nl/foundation/sql/copia_preservacao.h"
#include "nl/mid/persistencia/copia_seguranca.h"
#include "restauracao.h"

#include <cstddef>
#include <vector>

namespace nl::mid::persistencia {

/// Plano de preservação do par (k, N), calculado no passo 5c antes de qualquer cópia. Leva as regras por tabela e as duas
/// versões do catálogo: a leitura do real pede a EntradaDeCopia de cat(k), e a do temporário pede a de cat(N). O plano
/// carrega as duas porque BancoDeTrabalho guarda só a união das tabelas (NL-3.1d, 6b2).
struct PlanoDaMigracao {
    nl::foundation::sql::ParVersoes par;
    std::vector<nl::foundation::sql::PreservacaoDaTabela> regras;
    CatalogoDeCopia catalogoK;
    CatalogoDeCopia catalogoN;
};

/// Passo 9: abre a sessão de escrita do reservado, confere o nome dela e migra o temporário para as n primeiras migrações.
Resultado<void> migrarTemporarioParaN(BancoDeTrabalho& banco, DdlDoTemporario& ddl, std::size_t n);

/// Passo 10: confere a estrutura de N e preserva as linhas do real numa leitura consistente nova, só de leitura.
Resultado<void> conferirPreservacao(BancoDeTrabalho& banco, LeituraDaOrigem& origem, ConsultaDoTemporario& consulta,
                                    const PlanoDaMigracao& plano);

} // namespace nl::mid::persistencia

#endif // NL_MID_PERSISTENCIA_PRESERVACAO_DO_TEMPORARIO_H
