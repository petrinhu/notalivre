// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Lugar da próxima troca (NL-3.1d, passo 3, assunto: lugar, P1). Esboço do R: recusa sempre, sem instante. O G implementa
// as regras da seção 2.5 da ordem.

#include "estado_migracao.h"

namespace nl::mid::persistencia {

std::expected<nl::foundation::sql::LugarAnterior, LugaresOcupados> lugarDaProximaTroca(const LugarOcupado& primeiro,
                                                                                       const LugarOcupado& segundo)
{
    static_cast<void>(primeiro);
    static_cast<void>(segundo);
    return std::unexpected(LugaresOcupados{
        nl::base::Erro{"migracao.nao_implementado", std::nullopt, "função ainda não implementada"}, std::nullopt});
}

} // namespace nl::mid::persistencia
