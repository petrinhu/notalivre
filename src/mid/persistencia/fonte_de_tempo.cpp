// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Esboço R (NL-3.1c, passo 5a): o relógio é o do sistema, mas o aleatório da marca ainda não sai (devolve vazio).

#include "adaptadores_copia.h"

#include <QRandomGenerator>

namespace nl::mid::persistencia {

std::chrono::system_clock::time_point FonteDeTempoDoSistema::agora()
{
    return std::chrono::system_clock::now();
}

std::uint64_t FonteDeTempoDoSistema::aleatorio64()
{
    return QRandomGenerator::global()->generate64();
}

QByteArray FonteDeTempoDoSistema::aleatorio16()
{
    return QByteArray();
}

} // namespace nl::mid::persistencia
