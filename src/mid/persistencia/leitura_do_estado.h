// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Leitura do estado de antes e plano da migração (NL-3.1d, 7b, E1): privada do Mid. Movida de migracao_banco.cpp sem mudar corpo.

#ifndef NL_MID_PERSISTENCIA_LEITURA_DO_ESTADO_H
#define NL_MID_PERSISTENCIA_LEITURA_DO_ESTADO_H

#include "estado_migracao.h"
#include "preservacao_do_temporario.h"
#include "nl/mid/persistencia/migracao_banco.h"

#include <expected>
#include <optional>
#include <vector>

namespace nl::mid::persistencia {

/// Resultado de passo com recusa (a recusa carrega o instante de espera quando houver).
template <typename T>
using Passo = std::expected<T, RecusaDaMigracao>;

// Estado de antes, lido nos passos 4 e 4a: o que a decisão precisa, sem a cópia.
struct EstadoDeAntes {
    EstadoDoBanco estado;
    int versaoDoReal = 0;
    std::vector<QByteArray> tabelasDoReal;
    std::optional<MarcaDoAnterior> marcaPrimeiro;
    std::optional<MarcaDoAnterior> marcaSegundo;
};

/// Recusa sem instante de espera.
[[nodiscard]] RecusaDaMigracao recusaDe(const nl::base::Erro& erro);

/// Estado de antes, na ordem do plano: migrações e tabelas, marcas, resto do trabalho e, por último, a decisão do estado.
[[nodiscard]] Passo<EstadoDeAntes> lerEstadoDeAntes(OperacoesDaMigracao& operacoes, const CatalogoDeCopia& produto,
                                                    const QByteArray& banco, EventoDaMigracao& evento);

/// Plano de preservação do par (k, N) e o literal do RENAME do par nos dois bancos de trabalho (passo 5c).
[[nodiscard]] Passo<PlanoDaMigracao> planoDaMigracao(const CatalogoDeCopia& produto, int versaoK, const CatalogoDeCopia& catalogoK,
                                                     nl::foundation::sql::LugarAnterior lugar);

// Marcas dos dois lugares, cada uma só quando a tabela-marca existe no banco real.
struct MarcasDosLugares {
    std::optional<MarcaDoAnterior> primeiro;
    std::optional<MarcaDoAnterior> segundo;
};

/// Relê as marcas depois de uma limpeza (ordem 3.9, item 1): relê a lista de tabelas e só então lê as marcas, com a lista nova.
[[nodiscard]] Passo<MarcasDosLugares> relerMarcasDosLugares(OperacoesDaMigracao& operacoes, const CatalogoDeCopia& produto);

} // namespace nl::mid::persistencia

#endif // NL_MID_PERSISTENCIA_LEITURA_DO_ESTADO_H
