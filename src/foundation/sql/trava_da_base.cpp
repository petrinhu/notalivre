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

// Trava da migração em curso (DA-3.1d.3): o prefixo de 12 caracteres e 52 dígitos do SHA-256 da base somam os 64 que o
// MySQL aceita como nome de trava.
constexpr QByteArrayView kPrefixoDaMigracaoEmCurso = "nl_migrando_";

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
        Consulta::de("SELECT IF(DATABASE() IS NULL, NULL, RELEASE_LOCK(CONCAT(?, LEFT(SHA2(DATABASE(), 256), 56))))"),
        parametros);
    if (!linhas) {
        return std::unexpected(linhas.error());
    }
    return respostaDaSoltura(*linhas);
}

std::expected<bool, nl::base::Erro> posseDaTravaDaBase(Executor& executor)
{
    const std::array parametros{Parametro::texto(kPrefixoDaTravaDaBase)};
    const auto linhas = executor.consultar(
        Consulta::de("SELECT IF(DATABASE() IS NULL, NULL, IS_USED_LOCK(CONCAT(?, LEFT(SHA2(DATABASE(), 256), 56))) = CONNECTION_ID())"), parametros);
    if (!linhas) {
        return std::unexpected(linhas.error());
    }
    return respostaDaPosse(*linhas);
}

std::expected<void, nl::base::Erro> tomarTravaDaMigracaoEmCurso(Executor& executor)
{
    const std::array parametros{Parametro::texto(kPrefixoDaMigracaoEmCurso), Parametro::inteiro(kEsperaDaTravaSegundos)};
    const auto linhas = executor.consultar(
        Consulta::de("SELECT GET_LOCK(CONCAT(?, LEFT(SHA2(DATABASE(), 256), 52)), ?)"), parametros);
    if (!linhas) {
        return std::unexpected(linhas.error());
    }
    return respostaDaTrava(*linhas);
}

std::expected<void, nl::base::Erro> soltarTravaDaMigracaoEmCurso(Executor& executor)
{
    const std::array parametros{Parametro::texto(kPrefixoDaMigracaoEmCurso)};
    const auto linhas = executor.consultar(
        Consulta::de("SELECT IF(DATABASE() IS NULL, NULL, RELEASE_LOCK(CONCAT(?, LEFT(SHA2(DATABASE(), 256), 52))))"),
        parametros);
    if (!linhas) {
        return std::unexpected(linhas.error());
    }
    return respostaDaSoltura(*linhas);
}

std::expected<bool, nl::base::Erro> migracaoEmCurso(Executor& executor)
{
    const std::array parametros{Parametro::texto(kPrefixoDaMigracaoEmCurso)};
    const auto linhas = executor.consultar(
        Consulta::de("SELECT IF(DATABASE() IS NULL, NULL, IS_USED_LOCK(CONCAT(?, LEFT(SHA2(DATABASE(), 256), 52))) IS NOT NULL)"), parametros);
    if (!linhas) {
        return std::unexpected(linhas.error());
    }
    return respostaDoUso(*linhas);
}

} // namespace nl::foundation::sql::detalhe
