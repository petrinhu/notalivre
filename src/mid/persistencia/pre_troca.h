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

/// Dados do passo 2 que a pré-troca confere (NL-3.1d, 6c2; privado do Mid, nunca no cabeçalho público): o catálogo do produto
/// (N) e o nome do banco que o passo 2 viu. Vão por parâmetro desde passosDeEstado; o PlanoDaMigracao fica como está.
struct DadosDoPasso2 {
    const CatalogoDeCopia& produto;
    const QByteArray& banco;
};

/// Conferência do real contra o que o passo 2 viu (NL-3.1d, 6c2; a troca do 6c3 a repete antes do RENAME): a conexão ainda
/// está no banco do passo 2 (migracao.banco_trocado) e o banco ainda tem k migrações (migracao.versao_mudou; nl_migracao
/// vazia também é mudança de versão). Só leitura, sem transação: a leitura de origem é a de lerMigracoesOrigem.
[[nodiscard]] Resultado<void> conferirRealComoNoPasso2(OperacoesDaMigracao& operacoes, const QByteArray& bancoDoPasso2,
                                                       int versaoK, const CatalogoDeCopia& produto);

/// Conferência de antes do RENAME (NL-3.1d, 6c3, emenda E7b): compõe, nesta ordem, a posse das travas, a marca do temporário e o
/// real (conferirRealComoNoPasso2). Só leitura; o primeiro erro sai na hora. Chamadores: preTroca e trocar, uma composição só.
[[nodiscard]] Resultado<void> conferenciaDeAntesDoRename(OperacoesDaMigracao& operacoes, const BancoDeTrabalho& banco,
                                                         const DadosDoPasso2& passo2, int versaoK,
                                                         const CatalogoDeCopia& produto);

/// Passo 11 (NL-3.1d, 6c2): confere a cópia, a posse das travas, a marca e o real, nesta ordem, e grava os dados da troca na
/// marca do temporário. Nenhum DDL no banco real. O primeiro erro sai na hora.
[[nodiscard]] Resultado<void> preTroca(OperacoesDaMigracao& operacoes, const BancoDeTrabalho& banco,
                                       const CopiaGerada& copia, const PlanoDaMigracao& plano,
                                       const QByteArray& bancoDoPasso2, const CatalogoDeCopia& produto);

} // namespace nl::mid::persistencia

#endif // NL_MID_PERSISTENCIA_PRE_TROCA_H
