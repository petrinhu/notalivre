// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Travas da migração (NL-3.1d, 7b, E1): tomada e soltura da base e da migração em curso, com a soltura na exceção (T3).

#ifndef NL_MID_PERSISTENCIA_TRAVA_DA_MIGRACAO_H
#define NL_MID_PERSISTENCIA_TRAVA_DA_MIGRACAO_H

#include "nl/mid/persistencia/migracao_banco.h"

namespace nl::mid::persistencia {

/// Soltura de uma trava com exceção em curso (T3): a exceção secundária é engolida; a primária segue no chamador.
void soltarTravaNaExcecao(ConexaoDoBancoReal& conexao, Trava trava);
/// Tomada da migração em curso; se o travar lançar, a base sai antes da exceção seguir.
[[nodiscard]] Resultado<void> travarMigracao(OperacoesDaMigracao& operacoes);
/// Soltura das duas travas na ordem inversa da tomada; a primeira falha devolvida é a de migrando.
[[nodiscard]] Resultado<void> soltarTravas(OperacoesDaMigracao& operacoes);
/// Caminho de exceção: cada soltura no seu próprio try; a exceção primária segue como veio.
void soltarTravasNaExcecao(OperacoesDaMigracao& operacoes);

} // namespace nl::mid::persistencia

#endif // NL_MID_PERSISTENCIA_TRAVA_DA_MIGRACAO_H
