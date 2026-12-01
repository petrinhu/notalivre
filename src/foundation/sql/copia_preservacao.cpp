// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Plano por tabela e conferência de página da preservação (NL-3.1d, passo 2). Esboço do R: devolve migracao.nao_implementado.

#include "nl/foundation/sql/copia_preservacao.h"

#include <expected>
#include <span>
#include <vector>

namespace nl::foundation::sql {
namespace {

nl::base::Erro naoImplementado()
{
    return detalhe::erroCopia("migracao.nao_implementado", "preservação da cópia ainda não implementada");
}

} // namespace

std::expected<std::vector<PreservacaoDaTabela>, nl::base::Erro> planoDePreservacao(
    std::span<const EntradaCatalogo> catalogo, ParVersoes par, std::span<const PadraoDaColunaNova> padroes)
{
    static_cast<void>(catalogo);
    static_cast<void>(par);
    static_cast<void>(padroes);
    return std::unexpected(naoImplementado());
}

std::expected<void, nl::base::Erro> conferirPaginaPreservada(
    const PreservacaoDaTabela& regra, const Linhas& real, const Linhas& temporario)
{
    static_cast<void>(regra);
    static_cast<void>(real);
    static_cast<void>(temporario);
    return std::unexpected(naoImplementado());
}

} // namespace nl::foundation::sql
