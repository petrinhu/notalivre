// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Retenção na abertura (NL-3.1d, passo 7b). Esboço do R7b: devolve migracao.nao_implementado sem tocar frente.

#include "nl/mid/persistencia/migracao_banco.h"

#include <nl/base/erro.h>

#include <expected>

namespace nl::mid::persistencia {

std::expected<ResumoDaRetencao, nl::base::Erro> retencaoNaAbertura(OperacoesDaMigracao&, const CatalogoDeCopia&,
                                                                   ObservadorDaMigracao&)
{
    return std::unexpected(nl::base::Erro{"migracao.nao_implementado", std::nullopt, "retenção na abertura ainda não implementada"});
}

} // namespace nl::mid::persistencia
