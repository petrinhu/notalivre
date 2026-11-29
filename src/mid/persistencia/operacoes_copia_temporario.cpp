// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Esboço R (NL-3.1c, passo 5a): os três adaptadores puros do passo 5a ainda não fazem a regra. semTextoDoServidor devolve
// o erro sem mudar, ehDdlDoTemporario aceita tudo e primeirasEmbutidas recusa com copia.nao_implementado.

#include "adaptadores_copia.h"

namespace nl::mid::persistencia {

nl::base::Erro semTextoDoServidor(const nl::base::Erro& erro)
{
    return erro;
}

bool ehDdlDoTemporario(const nl::foundation::sql::Ddl& ddl)
{
    static_cast<void>(ddl);
    return true;
}

std::expected<std::span<const nl::foundation::sql::MigracaoEmbutida>, nl::base::Erro>
primeirasEmbutidas(std::span<const nl::foundation::sql::MigracaoEmbutida> embutidas, std::size_t quantidade)
{
    static_cast<void>(embutidas);
    static_cast<void>(quantidade);
    return std::unexpected(nl::base::Erro{"copia.nao_implementado", std::nullopt, "operação de cópia ainda não implementada"});
}

} // namespace nl::mid::persistencia
