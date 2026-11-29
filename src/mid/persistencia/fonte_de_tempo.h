// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Ponto de injeção da marca da cópia (NL-3.1c, passo 5a-c, DA-3.1c.57): o leitor de bytes no molde do getrandom(2), para
// que o caminho de falha seja testado sem o kernel. Privado do Mid: só fonte_de_tempo.cpp e o teste de unidade usam.

#ifndef NL_MID_PERSISTENCIA_FONTE_DE_TEMPO_H
#define NL_MID_PERSISTENCIA_FONTE_DE_TEMPO_H

#include <QByteArray>

#include <sys/types.h>

#include <cstddef>

namespace nl::mid::persistencia {

/// Molde do getrandom(2): lê até o tamanho em destino, com as flags, e devolve os bytes lidos ou -1 com errno.
using LeitorDeBytes = ssize_t (*)(void*, std::size_t, unsigned int);

/// Pede 16 bytes ao leitor com flags 0 e repete a chamada em EINTR, até 3 chamadas no total. Só o retorno 16 devolve os
/// bytes; qualquer outro retorno, o curto inclusive, e o EINTR da última chamada devolvem vazio.
[[nodiscard]] QByteArray marcaDoLeitor(LeitorDeBytes leitor);

} // namespace nl::mid::persistencia

#endif // NL_MID_PERSISTENCIA_FONTE_DE_TEMPO_H
