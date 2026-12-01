// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Leitura do nome do arquivo da cópia (NL-3.1d, passo 3, assunto: nome). Esboço do R: nenhum nome é lido, então todo nome
// cai no caminho "fora do padrão". O G implementa o formato da seção 2.2 da ordem.

#include "retencao.h"

namespace nl::mid::persistencia {

std::optional<NomeDaCopiaLido> lerNomeDaCopia(QByteArrayView nome)
{
    static_cast<void>(nome);
    return std::nullopt;
}

} // namespace nl::mid::persistencia
