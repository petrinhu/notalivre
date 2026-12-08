// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Preservação do temporário (NL-3.1d, passos 9 e 10, ordem 6b2). Privado do Mid: a migração do temporário para N, a
// conferência da estrutura de N e a preservação das linhas do real (DA-3.1d.6). Nenhum DDL no banco real sai daqui.

#ifndef NL_MID_PERSISTENCIA_PRESERVACAO_DO_TEMPORARIO_H
#define NL_MID_PERSISTENCIA_PRESERVACAO_DO_TEMPORARIO_H

#include "nl/foundation/sql/copia_preservacao.h"
#include "nl/mid/persistencia/copia_seguranca.h"
#include "restauracao.h"

#include <cstddef>
#include <functional>
#include <optional>
#include <span>
#include <vector>

namespace nl::mid::persistencia {

/// Plano de preservação do par (k, N), calculado no passo 5c antes de qualquer cópia. Leva as regras por tabela e as duas
/// versões do catálogo: a leitura do real pede a EntradaDeCopia de cat(k), e a do temporário pede a de cat(N). O plano
/// carrega as duas porque BancoDeTrabalho guarda só a união das tabelas (NL-3.1d, 6b2).
struct PlanoDaMigracao {
    nl::foundation::sql::ParVersoes par;
    std::vector<nl::foundation::sql::PreservacaoDaTabela> regras;
    CatalogoDeCopia catalogoK;
    CatalogoDeCopia catalogoN;
    /// Lugar do anterior que a próxima troca ocupa (NL-3.1d, 6c1, C4): o primeiro quando o lugar está livre.
    nl::foundation::sql::LugarAnterior lugar = nl::foundation::sql::LugarAnterior::Primeiro;
    /// RENAME do par com o banco de trabalho do primeiro par de bancos e com o do segundo (NL-3.1d, 6c1, C5). Opcionais
    /// porque Ddl não tem construtor padrão; o literal vem do catálogo, nunca de texto montado.
    std::optional<nl::foundation::sql::Ddl> renomearNoPrimeiro;
    std::optional<nl::foundation::sql::Ddl> renomearNoSegundo;
};

/// Passo 9: abre a sessão de escrita do reservado, confere o nome dela e migra o temporário para as n primeiras migrações.
Resultado<void> migrarTemporarioParaN(BancoDeTrabalho& banco, DdlDoTemporario& ddl, std::size_t n);

/// Passo 10: confere a estrutura de N e preserva as linhas do real numa leitura consistente nova, só de leitura.
Resultado<void> conferirPreservacao(BancoDeTrabalho& banco, LeituraDaOrigem& origem, ConsultaDoTemporario& consulta,
                                    const PlanoDaMigracao& plano);

/// Leitor de páginas de uma tabela, do real (LeituraDaOrigem) ou do temporário (SessaoDeLeitura), pela entrada dada (NL-3.1d,
/// 6c3, decisão 8). A pós-troca usa os mesmos átomos com os dois leitores no real.
using LerPagina = std::function<Resultado<nl::foundation::sql::Linhas>(const EntradaDeCopia&,
                                                                       const std::optional<nl::foundation::sql::Linha>&)>;

/// Entrada de uma tabela numa versão: a de cat(k), a de cat(N) ou, na pós-troca, a do anterior de k (NL-3.1d, 6c3).
using EntradaDaVersao = std::function<Resultado<EntradaDeCopia>(const QByteArray& nome)>;

/// Entrada da tabela de nome dado no catálogo de uma versão. Sem entrada, a divergência da Foundation (copia.* ou preservação).
[[nodiscard]] Resultado<EntradaDeCopia> entradaDaVersao(const CatalogoDeCopia& catalogo, const QByteArray& nome);

/// Tabela inteira pela leitura de páginas, página a página pela chave (NL-3.1d, 6c3: junta lerTodaOrigem e lerTodaTemp).
[[nodiscard]] Resultado<nl::foundation::sql::Linhas> lerToda(const LerPagina& ler, const EntradaDeCopia& entrada);

/// Uma tabela que existe nas duas versões: página a página, a de k pelo lerK e a de N pelo lerN, até as duas acabarem juntas.
[[nodiscard]] Resultado<void> preservarTabelaEmKEEmN(const LerPagina& lerK, const LerPagina& lerN, const EntradaDeCopia& entradaK,
                                                     const EntradaDeCopia& entradaN, const nl::foundation::sql::PreservacaoDaTabela& regra);

/// Tabela só de N: a primeira página lida pelo lerN tem de bater com nenhuma linha.
[[nodiscard]] Resultado<void> preservarTabelaSoEmN(const LerPagina& lerN, const EntradaDeCopia& entradaN,
                                                   const nl::foundation::sql::PreservacaoDaTabela& regra);

/// Uma regra do plano: a tabela de N tem a entrada de N, e a de k só quando a regra compara as duas versões.
[[nodiscard]] Resultado<void> preservarTabela(const LerPagina& lerK, const LerPagina& lerN, const EntradaDaVersao& entradaK,
                                              const EntradaDaVersao& entradaN, const nl::foundation::sql::PreservacaoDaTabela& regra);

/// A nl_migracao tem regra própria: as linhas 1 a k do lado de k e as k+1 a N do lado de N, por par e migrações de N.
[[nodiscard]] Resultado<void> preservarNlMigracao(const LerPagina& lerK, const LerPagina& lerN, const EntradaDaVersao& entradaK,
                                                  const EntradaDaVersao& entradaN, nl::foundation::sql::ParVersoes par,
                                                  std::span<const nl::foundation::sql::Migracao> migracoesN);

} // namespace nl::mid::persistencia

#endif // NL_MID_PERSISTENCIA_PRESERVACAO_DO_TEMPORARIO_H
