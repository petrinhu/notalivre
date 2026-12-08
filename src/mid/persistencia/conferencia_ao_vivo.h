// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Conferência ao vivo (NL-3.1d, passo 8 da seção 1 do plano; ordem 5.2, DA-3.1d.5). Privado do Mid. No R6a4 é esboço:
// o corpo de contrato entra no G6a4.

#ifndef NL_MID_PERSISTENCIA_CONFERENCIA_AO_VIVO_H
#define NL_MID_PERSISTENCIA_CONFERENCIA_AO_VIVO_H

#include "nl/mid/persistencia/copia_seguranca.h"

namespace nl::mid::persistencia {

/// Confere o real em uso contra a cópia já restaurada no temporário, tudo dentro de uma leitura consistente.
/// Erros: "migracao.conferencia_ao_vivo_divergente" (D1) e os do isolamento (D2).
Resultado<void> conferirAoVivo(BancoDeTrabalho& banco, LeituraDaOrigem& origem, ConexaoDoBancoReal& conexao,
                               ConsultaDoTemporario& consulta, const CatalogoDeCopia& catalogoK);

} // namespace nl::mid::persistencia

#endif // NL_MID_PERSISTENCIA_CONFERENCIA_AO_VIVO_H
