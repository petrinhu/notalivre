// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Comparação de linhas da cópia (NL-3.1d, passo 6a4, emenda 5.5 item 1): a mesma regra para a prova da restauração e para a
// conferência ao vivo. Privado do Mid.

#ifndef NL_MID_PERSISTENCIA_COMPARACAO_DE_LINHAS_H
#define NL_MID_PERSISTENCIA_COMPARACAO_DE_LINHAS_H

#include "nl/foundation/sql/parametro.h"

namespace nl::mid::persistencia {

/// Dois valores são iguais se têm o mesmo tipo e o mesmo conteúdo; dois nulos são iguais.
bool valoresIguais(const nl::foundation::sql::Valor& esquerda, const nl::foundation::sql::Valor& direita);

/// Duas linhas são iguais se têm o mesmo número de colunas e cada valor é igual ao da mesma posição.
bool linhasIguais(const nl::foundation::sql::Linha& esquerda, const nl::foundation::sql::Linha& direita);

} // namespace nl::mid::persistencia

#endif // NL_MID_PERSISTENCIA_COMPARACAO_DE_LINHAS_H
