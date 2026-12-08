// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Preservação do temporário (NL-3.1d, passos 9 e 10, ordem 6b2). Esboço do R6b2: devolve migracao.nao_implementado e não
// chama frente nenhuma (o G6b2 põe a lógica).

#include "preservacao_do_temporario.h"

#include "nl/base/erro.h"

#include <expected>

namespace nl::mid::persistencia {

namespace {

nl::base::Erro naoImplementado()
{
    return nl::base::Erro{"migracao.nao_implementado", std::nullopt, "não implementado"};
}

} // namespace

Resultado<void> migrarTemporarioParaN(BancoDeTrabalho&, DdlDoTemporario&, std::size_t)
{
    return std::unexpected(naoImplementado());
}

Resultado<void> conferirPreservacao(BancoDeTrabalho&, LeituraDaOrigem&, ConsultaDoTemporario&, const PlanoDaMigracao&)
{
    return std::unexpected(naoImplementado());
}

} // namespace nl::mid::persistencia
