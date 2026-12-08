// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Cópia no banco (NL-3.1c, passo 5b1, DA-3.1c.58 e DA-3.1c.59): as leituras do banco real, as escritas no temporário e as
// travas que a geração e a restauração usam. Todo SQL é literal (Consulta::de ou Ddl::de), com nome e valor só por
// parâmetro vinculado (NF-34 (c)). Nenhuma função recebe senha, chave ou segredo (DA-3.1c.2). Os erros do Executor
// ("sql.*" e "migracao.*") voltam como vieram; quem os limpa para o usuário é o Mid (passo 5b2).

#ifndef NL_FOUNDATION_SQL_COPIA_BANCO_H
#define NL_FOUNDATION_SQL_COPIA_BANCO_H

// QString antes do <string> do erro.h: o GCC 16 acusa sfinae-incomplete quando o QChar vem depois.
#include <QString>
#include <QByteArray>
#include <QByteArrayView>

#include "nl/base/erro.h"
#include "nl/foundation/sql/consulta.h"
#include "nl/foundation/sql/copia_catalogo.h"
#include "nl/foundation/sql/executor.h"
#include "nl/foundation/sql/parametro.h"

#include <expected>
#include <optional>
#include <vector>

namespace nl::foundation::sql {

/// Charset e collation do SCHEMATA de um banco.
struct SchemataBanco {
    QByteArray charset;
    QByteArray collation;
};

/// Atualização de uma linha da nl_migracao pela restauração: a linha é a de versão e checksum iguais; a descrição e o
/// instante (texto AAAA-MM-DD HH:MM:SS.ffffff) vêm da cópia.
struct AtualizacaoMigracao {
    int versao = 0;
    QByteArray checksum;
    QByteArray descricao;
    QByteArray aplicadaEm;
};

namespace detalhe {

/// Valor de uma linha como vínculo de uma coluna da cópia, pelo TipoColunaCopia (DA-3.1c.59). Nulo vira nulo; valor de
/// outro tipo recusa com "copia.formato_invalido". Quem recusa nulo em chave é a leitura da página.
[[nodiscard]] std::expected<Parametro, nl::base::Erro> parametroDoValor(const Valor& valor, TipoColunaCopia tipo);

} // namespace detalhe

// Sessão. Nulo do servidor em DATABASE() vira nullopt, nunca texto vazio.
[[nodiscard]] std::expected<std::optional<QByteArray>, nl::base::Erro> bancoDaSessao(Executor& executor);
[[nodiscard]] std::expected<QByteArray, nl::base::Erro> versaoDoServidor(Executor& executor);
[[nodiscard]] std::expected<QByteArray, nl::base::Erro> lerIsolamento(Executor& executor);

// Leituras do banco real (a geração). Só SELECT; o nome do banco vai por parâmetro.
[[nodiscard]] std::expected<BancoDescrito, nl::base::Erro> descreverBanco(Executor& executor, QByteArrayView nome);
[[nodiscard]] std::expected<std::vector<LinhaMigracaoBanco>, nl::base::Erro> lerMigracoes(Executor& executor);
[[nodiscard]] std::expected<qint64, nl::base::Erro> contarLinhas(Executor& executor, const Consulta& contagem);
[[nodiscard]] std::expected<Linhas, nl::base::Erro> lerPagina(Executor& executor, const EntradaCatalogo& entrada,
                                                              const std::optional<Linha>& aposChave);

// Leitura e escritas no temporário (a restauração).
[[nodiscard]] std::expected<std::optional<SchemataBanco>, nl::base::Erro> lerSchemata(Executor& executor,
                                                                                    QByteArrayView nome);
[[nodiscard]] std::expected<void, nl::base::Erro> inserirPagina(Executor& executor, const EntradaCatalogo& entrada,
                                                                const Linhas& linhas);
[[nodiscard]] std::expected<qint64, nl::base::Erro> atualizarMigracao(Executor& executor,
                                                                     const AtualizacaoMigracao& atualizacao);

// Travas (DA-3.1c.58). A da base é a do migrador, com o mesmo nome e a mesma espera (kEsperaDaTravaSegundos, migrador.h).
// A nomeada usa GET_LOCK(?, ?) e RELEASE_LOCK(?), com o nome por parâmetro. Respostas: "migracao.trava_ocupada" (0) e
// "migracao.trava_falhou" (fora da forma). Do RELEASE_LOCK, só a resposta 1 é soltura; as outras viram "migracao.trava_falhou".
[[nodiscard]] std::expected<void, nl::base::Erro> tomarTravaDaBase(Executor& executor);
[[nodiscard]] std::expected<void, nl::base::Erro> soltarTravaDaBase(Executor& executor);
[[nodiscard]] std::expected<void, nl::base::Erro> tomarTravaNomeada(Executor& executor, QByteArrayView nome);
[[nodiscard]] std::expected<void, nl::base::Erro> soltarTravaNomeada(Executor& executor, QByteArrayView nome);
// A posse pergunta ao servidor se esta sessão segura a trava (DA-3.1d.2); a trava da migração em curso é a segunda trava
// da DA-3.1d.3, com o nome `nl_migrando_` e 52 dígitos do hash da base. Contrato para o 6a (DA-3.1d.3, decisão 5): quem
// migra toma a trava da base e depois a da migração em curso, e solta na ordem inversa.
[[nodiscard]] std::expected<bool, nl::base::Erro> posseDaTravaDaBase(Executor& executor);
[[nodiscard]] std::expected<bool, nl::base::Erro> posseDaTravaNomeada(Executor& executor, QByteArrayView nome);
[[nodiscard]] std::expected<void, nl::base::Erro> tomarTravaDaMigracaoEmCurso(Executor& executor);
[[nodiscard]] std::expected<void, nl::base::Erro> soltarTravaDaMigracaoEmCurso(Executor& executor);
[[nodiscard]] std::expected<bool, nl::base::Erro> migracaoEmCurso(Executor& executor);

} // namespace nl::foundation::sql

#endif // NL_FOUNDATION_SQL_COPIA_BANCO_H
