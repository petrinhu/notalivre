// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// SCHEMATA, inserção, atualização da nl_migracao e trava nomeada da cópia (NL-3.1c, passo 5b1, DA-3.1c.58). R: esboços
// que devolvem copia.nao_implementado; o corpo entra no G.

#include "nl/foundation/sql/copia_banco.h"

#include "nl/foundation/sql/copia_formato.h"

namespace nl::foundation::sql {
namespace {

nl::base::Erro naoImplementado()
{
    return detalhe::erroCopia("copia.nao_implementado", "a restauração da cópia no banco ainda não foi implementada");
}

} // namespace

std::expected<std::optional<SchemataBanco>, nl::base::Erro> lerSchemata(Executor& executor, QByteArrayView nome)
{
    static_cast<void>(executor);
    static_cast<void>(nome);
    return std::unexpected(naoImplementado());
}

std::expected<void, nl::base::Erro> inserirPagina(Executor& executor, const EntradaCatalogo& entrada, const Linhas& linhas)
{
    static_cast<void>(executor);
    static_cast<void>(entrada);
    static_cast<void>(linhas);
    return std::unexpected(naoImplementado());
}

std::expected<qint64, nl::base::Erro> atualizarMigracao(Executor& executor, const AtualizacaoMigracao& atualizacao)
{
    static_cast<void>(executor);
    static_cast<void>(atualizacao);
    return std::unexpected(naoImplementado());
}

std::expected<void, nl::base::Erro> tomarTravaNomeada(Executor& executor, QByteArrayView nome)
{
    static_cast<void>(executor);
    static_cast<void>(nome);
    return std::unexpected(naoImplementado());
}

std::expected<void, nl::base::Erro> soltarTravaNomeada(Executor& executor, QByteArrayView nome)
{
    static_cast<void>(executor);
    static_cast<void>(nome);
    return std::unexpected(naoImplementado());
}

} // namespace nl::foundation::sql
