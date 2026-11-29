// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Fonte de tempo da cópia (NL-3.1c, passo 5, DA-3.1c.56). O aleatório da tabela-marca vem do getrandom(2), a fonte
// segura do kernel, porque o CISO pediu fonte segura para a marca. O QRandomGenerator::system() seria a mesma fonte,
// mas o portão de camadas casa system( como chamada de processo (tools/portoes/camadas.py:45-48), e por isso não entra.
// O nome da cópia só precisa ser único, então aleatorio64 segue no gerador global do Qt.

#include "adaptadores_copia.h"

#include <QByteArray>
#include <QRandomGenerator>

#include <sys/random.h>

#include <chrono>
#include <cstddef>

namespace nl::mid::persistencia {
namespace {

constexpr std::size_t kBytesDaMarcaDoSistema = 16;

} // namespace

std::chrono::system_clock::time_point FonteDeTempoDoSistema::agora()
{
    return std::chrono::system_clock::now();
}

std::uint64_t FonteDeTempoDoSistema::aleatorio64()
{
    return QRandomGenerator::global()->generate64();
}

// Sem bytes suficientes (interrupção ou erro do kernel), devolve vazio: a orquestração recusa com copia.marca_invalida
// (DA-3.1c.48), e não há marca com tamanho diferente do contrato.
QByteArray FonteDeTempoDoSistema::aleatorio16()
{
    QByteArray bytes(static_cast<qsizetype>(kBytesDaMarcaDoSistema), Qt::Uninitialized);
    const ssize_t lidos = ::getrandom(bytes.data(), kBytesDaMarcaDoSistema, 0);
    if (lidos != static_cast<ssize_t>(kBytesDaMarcaDoSistema)) {
        return QByteArray();
    }
    return bytes;
}

} // namespace nl::mid::persistencia
