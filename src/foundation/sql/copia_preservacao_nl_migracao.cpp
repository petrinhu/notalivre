// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Regra própria da nl_migracao na preservação (NL-3.1d, passo 2, DA-3.1d.6). Esboço do R: devolve migracao.nao_implementado.

#include "nl/foundation/sql/copia_preservacao.h"

#include <expected>
#include <span>

namespace nl::foundation::sql {
namespace {

nl::base::Erro naoImplementado()
{
    return detalhe::erroCopia("migracao.nao_implementado", "preservação da cópia ainda não implementada");
}

} // namespace

std::expected<void, nl::base::Erro> conferirNlMigracaoPreservada(
    ParVersoes par, std::span<const Migracao> catalogo, const Linhas& real, const Linhas& temporario)
{
    static_cast<void>(par);
    static_cast<void>(catalogo);
    static_cast<void>(real);
    static_cast<void>(temporario);
    return std::unexpected(naoImplementado());
}

} // namespace nl::foundation::sql
