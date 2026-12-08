// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Fonte de tempo da cópia (NL-3.1c, passo 5, DA-3.1c.56, e passo 5a-c, DA-3.1c.57). O aleatório da tabela-marca vem do
// getrandom(2), a fonte segura do kernel, porque o CISO pediu fonte segura para a marca. O QRandomGenerator::system()
// seria a mesma fonte, mas o portão de camadas casa system( como chamada de processo (tools/portoes/camadas.py:45-48), e
// por isso não entra. O nome da cópia só precisa ser único, então aleatorio64 segue no gerador global do Qt.

#include "adaptadores_copia.h"
#include "fonte_de_tempo.h"

#include <QByteArray>
#include <QRandomGenerator>

#include <sys/random.h>
#include <sys/types.h>

#include <cerrno>
#include <chrono>
#include <cstddef>

namespace nl::mid::persistencia {
namespace {

constexpr std::size_t kBytesDaMarcaDoSistema = 16;
constexpr int kTentativasDoLeitor = 3;

} // namespace

// Só o retorno com os 16 bytes vale. A interrupção (EINTR) repete a chamada, até kTentativasDoLeitor no total. Qualquer
// outro retorno, o curto inclusive, e o EINTR da última chamada devolvem vazio: a orquestração recusa com
// copia.marca_invalida (DA-3.1c.48), e não há marca com tamanho diferente do contrato.
QByteArray marcaDoLeitor(LeitorDeBytes leitor)
{
    QByteArray bytes(static_cast<qsizetype>(kBytesDaMarcaDoSistema), Qt::Uninitialized);
    for (int tentativa = 0; tentativa < kTentativasDoLeitor; ++tentativa) {
        const ssize_t lidos = leitor(bytes.data(), kBytesDaMarcaDoSistema, 0);
        if (lidos == static_cast<ssize_t>(kBytesDaMarcaDoSistema)) {
            return bytes;
        }
        if (lidos != -1 || errno != EINTR) {
            return QByteArray();
        }
    }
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

// Relógio da duração da migração (NL-3.1d, passo 8a): o monotônico do sistema, em milissegundos. Não volta no tempo.
std::int64_t RelogioDaMigracaoDoSistema::agoraMs() noexcept
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

} // namespace nl::mid::persistencia
