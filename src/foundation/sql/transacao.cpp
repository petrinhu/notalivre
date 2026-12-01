// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Transação (NL-3.1d, passo 5c): conduzirTransacao, a decisão pura sobre SessaoDaTransacao. No R5c é um esboço que
// devolve sql.nao_implementado sem chamar a sessão; o corpo entra no G5c.

#include "nl/foundation/sql/transacao.h"

#include <optional>

namespace nl::foundation::sql::detalhe {

std::expected<void, nl::base::Erro> conduzirTransacao(SessaoDaTransacao&, bool&, const std::function<std::expected<void, nl::base::Erro>()>&)
{
    return std::unexpected(nl::base::Erro("sql.nao_implementado", std::nullopt, "não implementado"));
}

} // namespace nl::foundation::sql::detalhe
