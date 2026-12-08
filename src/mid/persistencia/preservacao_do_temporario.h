// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Preservação do temporário (NL-3.1d, passos 9 e 10, ordem 6b2). Privado do Mid. Esboço do R6b2: as assinaturas são as da
// ordem; o corpo só devolve migracao.nao_implementado, sem chamar frente nenhuma. O G6b2 põe a lógica.

#ifndef NL_MID_PERSISTENCIA_PRESERVACAO_DO_TEMPORARIO_H
#define NL_MID_PERSISTENCIA_PRESERVACAO_DO_TEMPORARIO_H

#include "nl/mid/persistencia/copia_seguranca.h"
#include "restauracao.h"

#include <cstddef>

namespace nl::mid::persistencia {

/// Plano de preservação do par (k, N), calculado no passo 5c. Definido no G6b2; aqui só se declara.
struct PlanoDaMigracao;

/// Passo 9: abre a sessão de escrita do reservado, confere o nome dela e migra o temporário para N primeiras migrações.
Resultado<void> migrarTemporarioParaN(BancoDeTrabalho& banco, DdlDoTemporario& ddl, std::size_t n);

/// Passo 10: confere a estrutura de N e preserva as linhas do real, numa leitura consistente nova.
Resultado<void> conferirPreservacao(BancoDeTrabalho& banco, LeituraDaOrigem& origem, ConsultaDoTemporario& consulta,
                                    const PlanoDaMigracao& plano);

} // namespace nl::mid::persistencia

#endif // NL_MID_PERSISTENCIA_PRESERVACAO_DO_TEMPORARIO_H
