// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Trava da base (NL-3.1c, passo 5, plano 2.2): o GET_LOCK e o RELEASE_LOCK do migrador, com o mesmo SQL e a mesma espera.

#include "nl/foundation/sql/trava_da_base.h"

#include "nl/foundation/sql/migrador.h"
#include "nl/foundation/sql/parametro.h"
#include "nl/foundation/sql/trava_migracao.h"

#include <array>

namespace nl::foundation::sql::detalhe {
namespace {

// Nome da trava por base: o prefixo e 56 dígitos do SHA-256 do nome da base cabem nos 64 caracteres do GET_LOCK, e duas
// bases no mesmo servidor não disputam a mesma trava.
constexpr QByteArrayView kPrefixoDaTravaDaBase = "nl_mig_";

} // namespace

std::expected<void, nl::base::Erro> tomarTravaDaBase(Executor& executor)
{
    const std::array parametros{Parametro::texto(kPrefixoDaTravaDaBase), Parametro::inteiro(kEsperaDaTravaSegundos)};
    const auto linhas = executor.consultar(
        Consulta::de("SELECT GET_LOCK(CONCAT(?, LEFT(SHA2(DATABASE(), 256), 56)), ?)"), parametros);
    if (!linhas) {
        return std::unexpected(linhas.error());
    }
    return respostaDaTrava(*linhas);
}

std::expected<void, nl::base::Erro> soltarTravaDaBase(Executor& executor)
{
    const std::array parametros{Parametro::texto(kPrefixoDaTravaDaBase)};
    const auto linhas = executor.consultar(
        Consulta::de("SELECT RELEASE_LOCK(CONCAT(?, LEFT(SHA2(DATABASE(), 256), 56)))"), parametros);
    if (!linhas) {
        return std::unexpected(linhas.error());
    }
    return {};
}

std::expected<bool, nl::base::Erro> posseDaTravaDaBase(Executor& /*executor*/)
{
    return std::unexpected(nl::base::Erro{"migracao.nao_implementado", std::nullopt, "não implementado"});
}

std::expected<void, nl::base::Erro> tomarTravaDaMigracaoEmCurso(Executor& /*executor*/)
{
    return std::unexpected(nl::base::Erro{"migracao.nao_implementado", std::nullopt, "não implementado"});
}

std::expected<void, nl::base::Erro> soltarTravaDaMigracaoEmCurso(Executor& /*executor*/)
{
    return std::unexpected(nl::base::Erro{"migracao.nao_implementado", std::nullopt, "não implementado"});
}

std::expected<bool, nl::base::Erro> migracaoEmCurso(Executor& /*executor*/)
{
    return std::unexpected(nl::base::Erro{"migracao.nao_implementado", std::nullopt, "não implementado"});
}

} // namespace nl::foundation::sql::detalhe
