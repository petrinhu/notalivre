// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Esboço R (NL-3.1c, passo 4): cada função devolve copia.nao_implementado até o corpo entrar no passo G.

#include "nl/mid/persistencia/copia_seguranca.h"

namespace nl::mid::persistencia {
namespace {

nl::base::Erro naoImplementado()
{
    return nl::base::Erro{"copia.nao_implementado", std::nullopt, "operação de cópia ainda não implementada"};
}

} // namespace

Resultado<CopiaGerada> gerarCopia(OperacoesCopia&, const CatalogoDeCopia&)
{
    return std::unexpected(naoImplementado());
}

Resultado<BancoDeTrabalho> restaurar(OperacoesCopia&, const CatalogoDeCopia&, const CopiaGerada&)
{
    return std::unexpected(naoImplementado());
}

Resultado<void> conferir(const BancoDeTrabalho&, const CatalogoDeCopia&, const CopiaGerada&)
{
    return std::unexpected(naoImplementado());
}

Resultado<void> descartar(BancoDeTrabalho&&)
{
    return std::unexpected(naoImplementado());
}

Resultado<void> provarRestauracao(OperacoesCopia&, const CatalogoDeCopia&, const CopiaGerada&)
{
    return std::unexpected(naoImplementado());
}

} // namespace nl::mid::persistencia
