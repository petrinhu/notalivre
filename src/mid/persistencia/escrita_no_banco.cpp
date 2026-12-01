// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa

// Porta de escrita (NL-3.1d, passo 5b, DA-3.1d.3). Esboço do R: devolve migracao.nao_implementado sem chamar a frente.

#include <nl/mid/persistencia/escrita_no_banco.h>

#include <optional>

namespace nl::mid::persistencia {

std::expected<void, nl::base::Erro> comEscritaNoBanco(ConexaoDaEscrita& /*conexao*/, int /*versaoDoBinario*/,
                                                      const std::function<std::expected<void, nl::base::Erro>()>& /*corpo*/)
{
    return std::unexpected(nl::base::Erro{"migracao.nao_implementado", std::nullopt, "não implementado"});
}

} // namespace nl::mid::persistencia
