// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Estado do banco (NL-3.1d, passo 3, assunto: estado). Esboço do R: toda entrada recusa com "não implementado", para que
// as linhas que esperam "<ok>" ou um código próprio caiam em vermelho. O G implementa as regras da seção 2.4 da ordem.

#include "estado_migracao.h"

namespace nl::mid::persistencia {

std::expected<EstadoDoBanco, nl::base::Erro> estadoDoBanco(const EntradaDoEstado& entrada)
{
    static_cast<void>(entrada);
    return std::unexpected(nl::base::Erro{"migracao.nao_implementado", std::nullopt, "função ainda não implementada"});
}

} // namespace nl::mid::persistencia
