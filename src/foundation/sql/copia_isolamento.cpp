// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Isolamento da leitura da cópia (NL-3.1c, passo 2; DA-3.1c.19): a decisão sobre o valor lido é pura. Fixar o nível por SQL
// continua fora (o SET não está na lista de preparáveis do MySQL 8.4, e as opções de sessão moram só em opcoes_sessao.cpp).

#include "nl/foundation/sql/copia_catalogo.h"
#include "nl/foundation/sql/copia_formato.h"

#include <cstddef>
#include <expected>
#include <string_view>

namespace nl::foundation::sql {

std::expected<void, nl::base::Erro> conferirIsolamento(QByteArrayView valor)
{
    const std::string_view lido(valor.data(), static_cast<std::size_t>(valor.size()));
    if (lido == "REPEATABLE-READ" || lido == "SERIALIZABLE") {
        return {};
    }
    return std::unexpected(detalhe::erroCopia("copia.isolamento_inadequado",
                                              "isolamento da leitura da cópia fora do aceito"));
}

Consulta consultaIsolamentoSessao()
{
    return Consulta::de("SELECT @@SESSION.transaction_isolation");
}

Consulta consultaIsolamentoLegado()
{
    return Consulta::de("SELECT @@SESSION.tx_isolation");
}

} // namespace nl::foundation::sql
