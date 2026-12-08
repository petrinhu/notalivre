// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Orquestração da migração (NL-3.1d, passo 6a3, ordem seção 4.3). Esboço do R6a3: migrarBanco devolve o código de esboço
// sem chamar nenhuma frente. O corpo dos passos 1 a 5 entra no G6a3.

#include "nl/mid/persistencia/migracao_banco.h"

namespace nl::mid::persistencia {

std::expected<ResultadoDaMigracao, RecusaDaMigracao> migrarBanco(OperacoesDaMigracao& operacoes,
                                                                 const CatalogoDeCopia& produto,
                                                                 std::optional<ConfirmacaoDaMigracao> confirmacao,
                                                                 ObservadorDaMigracao& observador)
{
    // Esboço do R6a3: nenhuma frente é chamada, nenhuma trava é tomada, nenhum ponto é marcado.
    static_cast<void>(operacoes);
    static_cast<void>(produto);
    static_cast<void>(confirmacao);
    static_cast<void>(observador);
    return std::unexpected(RecusaDaMigracao{nl::base::Erro{"migracao.nao_implementado", std::nullopt, "não implementado"},
                                            std::nullopt});
}

} // namespace nl::mid::persistencia
