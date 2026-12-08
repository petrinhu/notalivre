// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Pré-troca (NL-3.1d, 6c2, passo 11 da ordem): privada do Mid. Confere o arquivo, a posse das travas, a marca e o real como
// no passo 2, e grava os dados da troca na marca. Nenhum DDL no banco real nesta parte.

#ifndef NL_MID_PERSISTENCIA_PRE_TROCA_H
#define NL_MID_PERSISTENCIA_PRE_TROCA_H

#include <nl/mid/persistencia/migracao_banco.h>

#include "preservacao_do_temporario.h"
#include "restauracao.h"

namespace nl::mid::persistencia {

/// Passo 11 (esboço do R6c2): ainda não confere nem grava nada. O G6c2 põe as cinco conferências na ordem do plano.
Resultado<void> preTroca(OperacoesDaMigracao& operacoes, const BancoDeTrabalho& banco, const CopiaGerada& copia,
                         const PlanoDaMigracao& plano, const QByteArray& bancoDoPasso2, const CatalogoDeCopia& produto);

} // namespace nl::mid::persistencia

#endif // NL_MID_PERSISTENCIA_PRE_TROCA_H
