// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Fonte de tempo da cópia (NL-3.1c, passo 5, DA-3.1c.56). O aleatório da tabela-marca vem do getrandom(2), a fonte
// segura do kernel, porque o CISO pediu fonte segura para a marca. O QRandomGenerator::system() seria a mesma fonte,
// mas o portão de camadas casa system( como chamada de processo (tools/portoes/camadas.py:45-48), e por isso não entra.
// O nome da cópia só precisa ser único, então aleatorio64 segue no gerador global do Qt.

#include "adaptadores_copia.h"
#include "fonte_de_tempo.h"

#include <QByteArray>
#include <QRandomGenerator>

#include <sys/random.h>

#include <chrono>

namespace nl::mid::persistencia {

// Esboço R (NL-3.1c, passo 5a-c, DA-3.1c.57): ainda não lê nenhum byte; a regra de 16 bytes entra no G'.
QByteArray marcaDoLeitor(LeitorDeBytes leitor)
{
    static_cast<void>(leitor);
    return QByteArray();
}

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
    return marcaDoLeitor(&::getrandom);
}

} // namespace nl::mid::persistencia
