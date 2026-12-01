// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Lugar da próxima troca (NL-3.1d, passo 3, assunto: lugar; P1, DA-3.1d.7, seção 2.5 da ordem). Função pura. Com os dois
// lugares ocupados, o instante informado é o menor vencimento entre os que têm prazo (decisão do CTO, item 11.2 da ordem);
// sem nenhum prazo (cofre segurando os dois), sai sem instante (ressalva f do Narciso).

#include "estado_migracao.h"

namespace nl::mid::persistencia {

namespace sql = nl::foundation::sql;

std::expected<sql::LugarAnterior, LugaresOcupados> lugarDaProximaTroca(const LugarOcupado& primeiro,
                                                                       const LugarOcupado& segundo)
{
    // Primeiro livre: o de prefixo menor.
    if (primeiro.situacao == SituacaoDoLugar::Livre) {
        return sql::LugarAnterior::Primeiro;
    }
    // Primeiro ocupado e segundo livre: o segundo.
    if (segundo.situacao == SituacaoDoLugar::Livre) {
        return sql::LugarAnterior::Segundo;
    }
    // Os dois ocupados: o menor vencimento que existe; sem nenhum, sem instante.
    std::optional<InstanteDoServidor> venceEm;
    for (const LugarOcupado* lugar : {&primeiro, &segundo}) {
        if (lugar->vencimento && (!venceEm || *lugar->vencimento < *venceEm)) {
            venceEm = lugar->vencimento;
        }
    }
    return std::unexpected(LugaresOcupados{
        nl::base::Erro{"migracao.lugares_ocupados", std::nullopt, "os dois lugares do original anterior estão ocupados"},
        venceEm});
}

} // namespace nl::mid::persistencia
