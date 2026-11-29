// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Catálogo de cópia (NL-3.1c, passo 2): descrição de tabela e entrada fixa por tabela, com os SQL literais do binário (D4).
// Toda função aqui é pura: recebe descrições já lidas do banco e devolve a decisão. Quem lê o information_schema, o
// SELECT de conferência e a trava são do passo 5; nada neste arquivo executa SQL.

#ifndef NL_FOUNDATION_SQL_COPIA_CATALOGO_H
#define NL_FOUNDATION_SQL_COPIA_CATALOGO_H

// QString antes do <string> do erro.h: o GCC 16 acusa sfinae-incomplete quando o QChar vem depois.
#include <QString>
#include <QByteArray>
#include <QByteArrayView>

#include "nl/base/erro.h"
#include "nl/foundation/sql/consulta.h"
#include "nl/foundation/sql/copia_formato.h"
#include "nl/foundation/sql/migracao.h"

#include <cstddef>
#include <expected>
#include <optional>
#include <span>
#include <vector>

namespace nl::foundation::sql {

/// Coluna esperada pelo catálogo, na ordem da tabela. O nome é literal do binário.
struct ColunaCatalogo {
    QByteArrayView nome;
    TipoColunaCopia tipo;
};

/// Entrada fixa de uma tabela. Os SQL são literais (Consulta::de, conferidos na compilação, D4): a primeira página, a
/// seguinte (que recebe o valor da chave da última linha, com um ? por coluna da chave) e o INSERT (um ? por coluna).
struct EntradaCatalogo {
    QByteArrayView tabela;
    std::span<const ColunaCatalogo> colunas;
    std::span<const QByteArrayView> chavePrimaria;
    Consulta primeiraPagina;
    Consulta proximaPagina;
    Consulta insercao;
};

/// Coluna como o information_schema do banco real a descreve (lida pelo passo 5; aqui só o dado).
struct ColunaBanco {
    QByteArray nome;
    QByteArray tipoSql;       // COLUMN_TYPE, por exemplo "int(11)", "varchar(255)", "datetime(6)"
    bool anulavel = false;
    std::optional<QByteArray> padrao;   // nulo quando a coluna não tem padrão; vazio é o padrão de texto vazio
    QByteArray charset;       // vazio quando não é texto
    QByteArray collation;
};

struct IndiceBanco {
    QByteArray nome;
    std::vector<QByteArray> colunas;
    bool unico = false;
    bool primario = false;
};

struct TabelaBanco {
    QByteArray nome;
    bool visao = false;
    bool chaveEstrangeira = false;
    bool autoIncremento = false;
    std::vector<ColunaBanco> colunas;
    std::vector<IndiceBanco> indices;
};

/// Banco real como a cópia o vê. Gatilhos, rotinas e eventos são contagens do banco inteiro.
struct BancoDescrito {
    std::vector<TabelaBanco> tabelas;
    int gatilhos = 0;
    int rotinas = 0;
    int eventos = 0;
};

/// Linha da nl_migracao do banco real (aplicadas e sucesso).
struct LinhaMigracaoBanco {
    int versao = 0;
    QByteArray checksum;
    int sucesso = 0;
};

/// Entrada do catálogo da nl_migracao (copia_migracoes.cpp). A restauração dela confere versão e checksum e grava
/// descricao e aplicada_em da cópia (plano 2.1, passo h).
[[nodiscard]] const EntradaCatalogo& entradaMigracoes();

/// Tipo da cópia de uma coluna do banco. Lista fechada (DA-3.1c.5): inteiro com sinal (TINYINT, SMALLINT, MEDIUMINT, INT, BIGINT), texto utf8mb4 com
/// utf8mb4_bin (VARCHAR e TEXT), bytes (BINARY, VARBINARY, BLOB), DATE e DATETIME(6).
/// Erros: "copia.tipo_nao_suportado".
[[nodiscard]] std::expected<TipoColunaCopia, nl::base::Erro> tipoDaColuna(const ColunaBanco& coluna);

/// Completude exata (DA-3.1c.4 e DA-3.1c.46): recusa o que a cópia não sabe levar e, nas tabelas que sabe, confere colunas
/// (nome, ordem e tipo) e a chave primária. Cada entrada do catálogo tem de ter tabela no banco: a ausente recusa, porque
/// a geração não grava cópia sem a seção de uma tabela que o schema diz ter. Devolve as posições no catálogo das tabelas
/// do banco, em ordem de catálogo (a ordem da restauração).
/// Erros: "copia.objeto_nao_suportado" (visão, gatilho, rotina, evento, chave estrangeira, AUTO_INCREMENT, tabela sem
/// chave primária), "copia.tabela_fora_do_catalogo", "copia.coluna_divergente", "copia.tipo_nao_suportado",
/// "copia.estrutura_divergente" (entrada do catálogo ausente no banco).
[[nodiscard]] std::expected<std::vector<std::size_t>, nl::base::Erro> conferirCompletude(
    std::span<const EntradaCatalogo> catalogo, const BancoDescrito& banco);

/// Schema do banco real a partir da nl_migracao: sem linhas recusa, linha com sucesso 0 recusa, e a sequência e os
/// checksums passam pela mesma regra de conferirSchemaDaCopia.
/// Erros: "copia.banco_sem_schema", "copia.migracao_interrompida", e os de conferirSchemaDaCopia.
[[nodiscard]] std::expected<std::vector<MigracaoCopia>, nl::base::Erro> migracoesDoBanco(
    const std::vector<LinhaMigracaoBanco>& linhas, const std::vector<Migracao>& catalogo);

/// Schema da cópia contra o catálogo do binário: N versões de 1 a N, cada checksum igual ao do catálogo. Devolve as N
/// primeiras migrações do catálogo, que são as que a restauração aplica.
/// Erros: "copia.banco_sem_schema" (N igual a 0), "copia.schema_mais_novo" (N maior que o catálogo),
/// "copia.catalogo_divergente" (versão fora da sequência ou checksum diferente).
[[nodiscard]] std::expected<std::vector<Migracao>, nl::base::Erro> conferirSchemaDaCopia(
    const std::vector<MigracaoCopia>& copia, const std::vector<Migracao>& catalogo);

/// Decisão pura sobre o valor lido de @@SESSION.transaction_isolation (ou tx_isolation). Só REPEATABLE-READ e
/// SERIALIZABLE passam (DA-3.1c.19). Erros: "copia.isolamento_inadequado".
[[nodiscard]] std::expected<void, nl::base::Erro> conferirIsolamento(QByteArrayView valor);

/// Consultas que o passo 5 executa para ler o isolamento: a variável nova e a antiga (MariaDB 10.11 e anteriores).
[[nodiscard]] Consulta consultaIsolamentoSessao();
[[nodiscard]] Consulta consultaIsolamentoLegado();

/// Comparação de estrutura (DA-3.1c.24): tabelas (nome e tipo), colunas (nome, tipo, nulidade, padrão, charset, collation e
/// ordem) e índices (nome, colunas, unicidade e chave primária). A tabela de nome igual a tabelaMarca, no temporário, fica
/// fora da comparação. Erros: "copia.estrutura_divergente".
[[nodiscard]] std::expected<void, nl::base::Erro> compararEstrutura(const std::vector<TabelaBanco>& real,
                                                                    const std::vector<TabelaBanco>& temporario,
                                                                    const QByteArray& tabelaMarca);

} // namespace nl::foundation::sql

#endif // NL_FOUNDATION_SQL_COPIA_CATALOGO_H
