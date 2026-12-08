// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Troca e pós-troca (NL-3.1d, 6c3). Esboço do R: nenhuma frente é chamada; o resultado é o código de não implementado.

#include "troca_do_banco.h"

#include <optional>
#include <utility>

namespace nl::mid::persistencia {

Resultado<ResultadoDaMigracao> trocaEPosTroca(BancoDeTrabalho&, OperacoesDaMigracao&, const PlanoDaMigracao&,
                                              const DadosDoPasso2&, const CatalogoDeCopia&, ObservadorDaMigracao&)
{
    return std::unexpected(nl::base::Erro{"migracao.nao_implementado", std::nullopt, "a troca ainda não foi implementada"});
}

std::optional<nl::base::Erro> avisoDaMigracao(ResultadoDaMigracao)
{
    return std::nullopt;
}

} // namespace nl::mid::persistencia
