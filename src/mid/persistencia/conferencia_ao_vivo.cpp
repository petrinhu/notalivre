// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Esboço do R6a4 (NL-3.1d): não lê nada e devolve migracao.nao_implementado. O corpo de contrato entra no G6a4.

#include "conferencia_ao_vivo.h"

#include <expected>

namespace nl::mid::persistencia {

Resultado<void> conferirAoVivo(BancoDeTrabalho&, LeituraDaOrigem&, ConexaoDoBancoReal&, ConsultaDoTemporario&,
                               const CatalogoDeCopia&)
{
    return std::unexpected(nl::base::Erro{"migracao.nao_implementado", std::nullopt, "não implementado"});
}

} // namespace nl::mid::persistencia
