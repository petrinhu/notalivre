// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Esboço R (NL-3.1c, passo 4): a decisão e o DDL do temporário devolvem copia.nao_implementado até o corpo entrar no G.

#include "nl/mid/persistencia/banco_temporario.h"

namespace nl::mid::persistencia {

bool ehNomeReservado(QByteArrayView nome)
{
    return QByteArray(nome).toLower() == kNomeDoTemporario;
}

DecisaoDoResto decidirResto(const std::optional<TemporarioLido>&, const std::vector<QByteArray>&)
{
    return DecisaoDoResto::Recusar;
}

const nl::foundation::sql::Ddl& ddlCriarTemporario()
{
    static const nl::foundation::sql::Ddl ddl = nl::foundation::sql::Ddl::de("SELECT 1");
    return ddl;
}

const nl::foundation::sql::Ddl& ddlApagarTemporario()
{
    static const nl::foundation::sql::Ddl ddl = nl::foundation::sql::Ddl::de("SELECT 1");
    return ddl;
}

const nl::foundation::sql::Ddl& ddlTabelaDaMarca()
{
    static const nl::foundation::sql::Ddl ddl = nl::foundation::sql::Ddl::de("SELECT 1");
    return ddl;
}

const nl::foundation::sql::Consulta& consultaGravarMarca()
{
    static const nl::foundation::sql::Consulta consulta = nl::foundation::sql::Consulta::de("SELECT 1");
    return consulta;
}

std::expected<void, nl::base::Erro> prepararTemporario(OperacoesCopia&, const std::vector<QByteArray>&)
{
    return std::unexpected(nl::base::Erro{"copia.nao_implementado", std::nullopt, "operação de cópia ainda não implementada"});
}

std::expected<void, nl::base::Erro> apagarTemporarioConferido(OperacoesCopia&)
{
    return std::unexpected(nl::base::Erro{"copia.nao_implementado", std::nullopt, "operação de cópia ainda não implementada"});
}

} // namespace nl::mid::persistencia
