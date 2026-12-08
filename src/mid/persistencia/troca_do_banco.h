// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Troca e pós-troca (NL-3.1d, 6c3, passos 12 a 14): privada do Mid. O único DDL no banco real é o RENAME do catálogo, conferido
// antes pela conferenciaDeAntesDoRename. Nenhum DROP no real nesta parte.

#ifndef NL_MID_PERSISTENCIA_TROCA_DO_BANCO_H
#define NL_MID_PERSISTENCIA_TROCA_DO_BANCO_H

#include <nl/mid/persistencia/migracao_banco.h>

#include "pre_troca.h"
#include "preservacao_do_temporario.h"
#include "restauracao.h"

namespace nl::mid::persistencia {

/// Passo 13 (P7): conferência pós-troca das páginas do anterior contra o banco em uso (N). Divergência da preservação vira Retido.
[[nodiscard]] Resultado<ResultadoPosTroca> conferenciaPosTroca(LeituraDaOrigem& origem, const PlanoDaMigracao& plano,
                                                                                      const CatalogoDeCopia& produto);

/// Passo 14: grava o resultado na marca do anterior. Sem resultado não grava nada.
[[nodiscard]] Resultado<ResultadoDaMigracao> registrarResultadoPosTroca(TrocaNoReal& frente, nl::foundation::sql::LugarAnterior lugar,
                                                                       ResultadoPosTroca resultado);

/// Passos 12 a 14 (NL-3.1d, 6c3): troca, conferência de que ela aconteceu, pós-troca e gravação do resultado. Chama, nesta
/// ordem, trocar, conferirTrocaFeita, conferenciaPosTroca e registrarResultadoPosTroca. O sucesso devolve o resultado da migração.
[[nodiscard]] Resultado<ResultadoDaMigracao> trocaEPosTroca(BancoDeTrabalho& banco, OperacoesDaMigracao& operacoes,
                                                           const PlanoDaMigracao& plano, const DadosDoPasso2& passo2,
                                                           const CatalogoDeCopia& produto, ObservadorDaMigracao& observador);

} // namespace nl::mid::persistencia

#endif // NL_MID_PERSISTENCIA_TROCA_DO_BANCO_H
