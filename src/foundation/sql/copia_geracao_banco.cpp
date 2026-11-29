// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Leituras do banco real e trava da base da cópia (NL-3.1c, passo 5b1, DA-3.1c.58). R: esboços que devolvem
// copia.nao_implementado; o corpo entra no G.

#include "nl/foundation/sql/copia_banco.h"

#include "nl/foundation/sql/copia_formato.h"

namespace nl::foundation::sql {
namespace {

nl::base::Erro naoImplementado()
{
    return detalhe::erroCopia("copia.nao_implementado", "a leitura da cópia no banco ainda não foi implementada");
}

} // namespace

std::expected<std::optional<QByteArray>, nl::base::Erro> bancoDaSessao(Executor& executor)
{
    static_cast<void>(executor);
    return std::unexpected(naoImplementado());
}

std::expected<QByteArray, nl::base::Erro> versaoDoServidor(Executor& executor)
{
    static_cast<void>(executor);
    return std::unexpected(naoImplementado());
}

std::expected<QByteArray, nl::base::Erro> lerIsolamento(Executor& executor)
{
    static_cast<void>(executor);
    return std::unexpected(naoImplementado());
}

std::expected<BancoDescrito, nl::base::Erro> descreverBanco(Executor& executor, QByteArrayView nome)
{
    static_cast<void>(executor);
    static_cast<void>(nome);
    return std::unexpected(naoImplementado());
}

std::expected<std::vector<LinhaMigracaoBanco>, nl::base::Erro> lerMigracoes(Executor& executor)
{
    static_cast<void>(executor);
    return std::unexpected(naoImplementado());
}

std::expected<qint64, nl::base::Erro> contarLinhas(Executor& executor, const Consulta& contagem)
{
    static_cast<void>(executor);
    static_cast<void>(contagem);
    return std::unexpected(naoImplementado());
}

std::expected<Linhas, nl::base::Erro> lerPagina(Executor& executor, const EntradaCatalogo& entrada,
                                                const std::optional<Linha>& aposChave)
{
    static_cast<void>(executor);
    static_cast<void>(entrada);
    static_cast<void>(aposChave);
    return std::unexpected(naoImplementado());
}

std::expected<void, nl::base::Erro> tomarTravaDaBase(Executor& executor)
{
    static_cast<void>(executor);
    return std::unexpected(naoImplementado());
}

std::expected<void, nl::base::Erro> soltarTravaDaBase(Executor& executor)
{
    static_cast<void>(executor);
    return std::unexpected(naoImplementado());
}

} // namespace nl::foundation::sql
