// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Composição real da migração (NL-3.1d, passo 8a). R8a: esboço que devolve migracao.nao_implementado; o G8a põe a fiação.

#include "nl/mid/persistencia/operacoes_migracao_banco.h"

#include <exception>
#include <optional>

namespace nl::mid::persistencia {

struct OperacoesReaisDaMigracao::Interno {};

OperacoesReaisDaMigracao::OperacoesReaisDaMigracao(std::unique_ptr<Interno> interno) : interno_{std::move(interno)} {}

OperacoesReaisDaMigracao::~OperacoesReaisDaMigracao() = default;

OperacoesDaMigracao& OperacoesReaisDaMigracao::operacoes() noexcept
{
    std::terminate();
}

const CatalogoDeCopia& OperacoesReaisDaMigracao::produto() const noexcept
{
    std::terminate();
}

std::expected<std::unique_ptr<OperacoesReaisDaMigracao>, nl::base::Erro> operacoesReaisDaMigracao(
    nl::foundation::sql::Executor&, PastaCopias, AbrirConexaoPeloNome, std::span<const nl::foundation::sql::MigracaoEmbutida>,
    CatalogoDeCopia, std::ostream&, std::unique_ptr<VersoesDosCofres>)
{
    return std::unexpected(nl::base::Erro{"migracao.nao_implementado", std::nullopt, "a composição ainda não está pronta"});
}

} // namespace nl::mid::persistencia
