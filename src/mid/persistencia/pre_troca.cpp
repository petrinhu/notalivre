// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Pré-troca (NL-3.1d, 6c2, passo 11): esboço do R6c2. Devolve sucesso sem conferir nem chamar frente; o G6c2 põe a lógica.

#include "pre_troca.h"

namespace nl::mid::persistencia {

Resultado<void> preTroca(OperacoesDaMigracao&, const BancoDeTrabalho&, const CopiaGerada&, const PlanoDaMigracao&,
                         const QByteArray&, const CatalogoDeCopia&)
{
    return {};
}

} // namespace nl::mid::persistencia
