// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Catálogo e migrações do teste da migração pela composição (NL-3.1d, passo 8a, ordem seção 2.3). Banco real
// notalivre_teste_migracao, com três migrações embutidas (SQL literal, checksum pelo mesmo caminho do produto) e o catálogo
// do produto na versão 2 ou 3. Nenhum nome de tabela entra em SQL montado em execução (NF-34 c).
#ifndef NL_TESTE_BANCO_CATALOGO_MIGRACAO_BANCO_H
#define NL_TESTE_BANCO_CATALOGO_MIGRACAO_BANCO_H

// QString antes dos cabeçalhos da Foundation: o GCC acusa sfinae-incomplete quando o QChar vem depois (copia_catalogo.h).
#include <QString>
#include <QByteArray>
#include <QByteArrayView>

#include <nl/foundation/sql/consulta.h>
#include <nl/foundation/sql/copia_catalogo.h>
#include <nl/foundation/sql/migracao.h>
#include <nl/foundation/sql/migrador.h>
#include <nl/mid/persistencia/catalogo_copia_produto.h>

#include <array>
#include <cstddef>
#include <iterator>
#include <span>
#include <utility>
#include <vector>

namespace sql = nl::foundation::sql;
namespace mid = nl::mid::persistencia;

namespace {

constexpr QByteArrayView kBancoDeTeste = "notalivre_teste_migracao";
constexpr int kVersaoAberta = 2147483647;

// Migração 1: a tabela de notas, com valores em centavos (NF-19) e colunas de cada tipo da lista fechada.
constexpr sql::MigracaoEmbutida kV0001{
    "V0001__cria_notas.sql",
    sql::Ddl::de("CREATE TABLE nl_teste_mig_notas (id BIGINT NOT NULL PRIMARY KEY, valor_centavos BIGINT NOT NULL, "
                 "texto VARCHAR(200) NOT NULL, bytes VARBINARY(64) NULL) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 "
                 "COLLATE=utf8mb4_bin")};
constexpr sql::MigracaoEmbutida kV0002{
    "V0002__cria_novos.sql",
    sql::Ddl::de("CREATE TABLE nl_teste_mig_novos (id BIGINT NOT NULL PRIMARY KEY) ENGINE=InnoDB")};
constexpr sql::MigracaoEmbutida kV0003{
    "V0003__cria_terceira.sql",
    sql::Ddl::de("CREATE TABLE nl_teste_mig_terceira (id BIGINT NOT NULL PRIMARY KEY) ENGINE=InnoDB")};
// Migração 2 que falha no temporário: a coluna texto já existe na tabela de notas (erro 1060), nunca no banco real.
constexpr sql::MigracaoEmbutida kV0002QueFalha{
    "V0002__altera_notas.sql",
    sql::Ddl::de("ALTER TABLE nl_teste_mig_notas ADD COLUMN texto VARCHAR(10) NOT NULL")};

constexpr std::array<sql::MigracaoEmbutida, 3> kMigracoesDeTeste{{kV0001, kV0002, kV0003}};
constexpr std::array<sql::MigracaoEmbutida, 2> kMigracoesQueFalham{{kV0001, kV0002QueFalha}};

// As k primeiras migrações embutidas de teste (k = 1, 2 ou 3).
std::span<const sql::MigracaoEmbutida> migracoesDaVersao(int versao)
{
    return std::span<const sql::MigracaoEmbutida>(kMigracoesDeTeste).first(static_cast<std::size_t>(versao));
}

// Migrações da versão 2 que falham na troca de dados: o catálogo que falha no temporário, antes da troca.
std::span<const sql::MigracaoEmbutida> migracoesQueFalham()
{
    return std::span<const sql::MigracaoEmbutida>(kMigracoesQueFalham);
}

constexpr QByteArrayView kChaveId[] = {"id"};

const sql::ColunaCatalogo kColunasNotas[] = {
    {"id", sql::TipoColunaCopia::Inteiro},
    {"valor_centavos", sql::TipoColunaCopia::Inteiro},
    {"texto", sql::TipoColunaCopia::Texto},
    {"bytes", sql::TipoColunaCopia::Bytes},
};
const sql::ColunaCatalogo kColunasNovos[] = {{"id", sql::TipoColunaCopia::Inteiro}};
const sql::ColunaCatalogo kColunasTerceira[] = {{"id", sql::TipoColunaCopia::Inteiro}};

const sql::EntradaCatalogo kEntradaNotas{
    "nl_teste_mig_notas",
    kColunasNotas,
    kChaveId,
    sql::Consulta::de("SELECT id, valor_centavos, texto, bytes FROM nl_teste_mig_notas ORDER BY id LIMIT 500"),
    sql::Consulta::de("SELECT id, valor_centavos, texto, bytes FROM nl_teste_mig_notas WHERE id > ? ORDER BY id LIMIT 500"),
    sql::Consulta::de("INSERT INTO nl_teste_mig_notas (id, valor_centavos, texto, bytes) VALUES (?, ?, ?, ?)"),
    1,
    kVersaoAberta,
};
const sql::EntradaCatalogo kEntradaNovos{
    "nl_teste_mig_novos",
    kColunasNovos,
    kChaveId,
    sql::Consulta::de("SELECT id FROM nl_teste_mig_novos ORDER BY id LIMIT 500"),
    sql::Consulta::de("SELECT id FROM nl_teste_mig_novos WHERE id > ? ORDER BY id LIMIT 500"),
    sql::Consulta::de("INSERT INTO nl_teste_mig_novos (id) VALUES (?)"),
    2,
    kVersaoAberta,
};
const sql::EntradaCatalogo kEntradaTerceira{
    "nl_teste_mig_terceira",
    kColunasTerceira,
    kChaveId,
    sql::Consulta::de("SELECT id FROM nl_teste_mig_terceira ORDER BY id LIMIT 500"),
    sql::Consulta::de("SELECT id FROM nl_teste_mig_terceira WHERE id > ? ORDER BY id LIMIT 500"),
    sql::Consulta::de("INSERT INTO nl_teste_mig_terceira (id) VALUES (?)"),
    3,
    kVersaoAberta,
};

// Literais de RENAME da troca, na ordem que conferirLiteraisDaTroca exige: tabelas de cada versão anterior com o prefixo do
// lugar, depois as tabelas da versão nova do banco de trabalho, depois a marca. Quatro por par: lugar e banco.
const sql::Ddl kTrocaUmDois[] = {
    sql::Ddl::de("RENAME TABLE nl_migracao TO nl_ant_nl_migracao, nl_teste_mig_notas TO nl_ant_nl_teste_mig_notas, "
                 "notalivre_restauro.nl_migracao TO nl_migracao, notalivre_restauro.nl_teste_mig_notas TO nl_teste_mig_notas, "
                 "notalivre_restauro.nl_teste_mig_novos TO nl_teste_mig_novos, notalivre_restauro.nl_restauro_marca TO nl_ant_marca"),
    sql::Ddl::de("RENAME TABLE nl_migracao TO nl_ant_nl_migracao, nl_teste_mig_notas TO nl_ant_nl_teste_mig_notas, "
                 "notalivre_restauro2.nl_migracao TO nl_migracao, notalivre_restauro2.nl_teste_mig_notas TO nl_teste_mig_notas, "
                 "notalivre_restauro2.nl_teste_mig_novos TO nl_teste_mig_novos, notalivre_restauro2.nl_restauro_marca TO nl_ant_marca"),
    sql::Ddl::de("RENAME TABLE nl_migracao TO nl_ant2_nl_migracao, nl_teste_mig_notas TO nl_ant2_nl_teste_mig_notas, "
                 "notalivre_restauro.nl_migracao TO nl_migracao, notalivre_restauro.nl_teste_mig_notas TO nl_teste_mig_notas, "
                 "notalivre_restauro.nl_teste_mig_novos TO nl_teste_mig_novos, notalivre_restauro.nl_restauro_marca TO nl_ant2_marca"),
    sql::Ddl::de("RENAME TABLE nl_migracao TO nl_ant2_nl_migracao, nl_teste_mig_notas TO nl_ant2_nl_teste_mig_notas, "
                 "notalivre_restauro2.nl_migracao TO nl_migracao, notalivre_restauro2.nl_teste_mig_notas TO nl_teste_mig_notas, "
                 "notalivre_restauro2.nl_teste_mig_novos TO nl_teste_mig_novos, notalivre_restauro2.nl_restauro_marca TO nl_ant2_marca"),
};
const sql::Ddl kTrocaDoisTres[] = {
    sql::Ddl::de("RENAME TABLE nl_migracao TO nl_ant_nl_migracao, nl_teste_mig_notas TO nl_ant_nl_teste_mig_notas, "
                 "nl_teste_mig_novos TO nl_ant_nl_teste_mig_novos, notalivre_restauro.nl_migracao TO nl_migracao, "
                 "notalivre_restauro.nl_teste_mig_notas TO nl_teste_mig_notas, notalivre_restauro.nl_teste_mig_novos TO nl_teste_mig_novos, "
                 "notalivre_restauro.nl_teste_mig_terceira TO nl_teste_mig_terceira, notalivre_restauro.nl_restauro_marca TO nl_ant_marca"),
    sql::Ddl::de("RENAME TABLE nl_migracao TO nl_ant_nl_migracao, nl_teste_mig_notas TO nl_ant_nl_teste_mig_notas, "
                 "nl_teste_mig_novos TO nl_ant_nl_teste_mig_novos, notalivre_restauro2.nl_migracao TO nl_migracao, "
                 "notalivre_restauro2.nl_teste_mig_notas TO nl_teste_mig_notas, notalivre_restauro2.nl_teste_mig_novos TO nl_teste_mig_novos, "
                 "notalivre_restauro2.nl_teste_mig_terceira TO nl_teste_mig_terceira, notalivre_restauro2.nl_restauro_marca TO nl_ant_marca"),
    sql::Ddl::de("RENAME TABLE nl_migracao TO nl_ant2_nl_migracao, nl_teste_mig_notas TO nl_ant2_nl_teste_mig_notas, "
                 "nl_teste_mig_novos TO nl_ant2_nl_teste_mig_novos, notalivre_restauro.nl_migracao TO nl_migracao, "
                 "notalivre_restauro.nl_teste_mig_notas TO nl_teste_mig_notas, notalivre_restauro.nl_teste_mig_novos TO nl_teste_mig_novos, "
                 "notalivre_restauro.nl_teste_mig_terceira TO nl_teste_mig_terceira, notalivre_restauro.nl_restauro_marca TO nl_ant2_marca"),
    sql::Ddl::de("RENAME TABLE nl_migracao TO nl_ant2_nl_migracao, nl_teste_mig_notas TO nl_ant2_nl_teste_mig_notas, "
                 "nl_teste_mig_novos TO nl_ant2_nl_teste_mig_novos, notalivre_restauro2.nl_migracao TO nl_migracao, "
                 "notalivre_restauro2.nl_teste_mig_notas TO nl_teste_mig_notas, notalivre_restauro2.nl_teste_mig_novos TO nl_teste_mig_novos, "
                 "notalivre_restauro2.nl_teste_mig_terceira TO nl_teste_mig_terceira, notalivre_restauro2.nl_restauro_marca TO nl_ant2_marca"),
};

// DROP TABLE do anterior, por lugar: as tabelas da versão k primeiro e a marca por último (DA-3.1d.8 e .9).
const sql::Ddl kApagarUmPrimeiro[] = {sql::Ddl::de("DROP TABLE nl_ant_nl_migracao"),
                                      sql::Ddl::de("DROP TABLE nl_ant_nl_teste_mig_notas"),
                                      sql::Ddl::de("DROP TABLE nl_ant_marca")};
const sql::Ddl kApagarUmSegundo[] = {sql::Ddl::de("DROP TABLE nl_ant2_nl_migracao"),
                                     sql::Ddl::de("DROP TABLE nl_ant2_nl_teste_mig_notas"),
                                     sql::Ddl::de("DROP TABLE nl_ant2_marca")};
const sql::Ddl kApagarDoisPrimeiro[] = {sql::Ddl::de("DROP TABLE nl_ant_nl_migracao"),
                                        sql::Ddl::de("DROP TABLE nl_ant_nl_teste_mig_notas"),
                                        sql::Ddl::de("DROP TABLE nl_ant_nl_teste_mig_novos"),
                                        sql::Ddl::de("DROP TABLE nl_ant_marca")};
const sql::Ddl kApagarDoisSegundo[] = {sql::Ddl::de("DROP TABLE nl_ant2_nl_migracao"),
                                       sql::Ddl::de("DROP TABLE nl_ant2_nl_teste_mig_notas"),
                                       sql::Ddl::de("DROP TABLE nl_ant2_nl_teste_mig_novos"),
                                       sql::Ddl::de("DROP TABLE nl_ant2_marca")};

// Páginas do anterior, um registro por tabela e lugar: só a tabela trocada pelo nome do anterior, texto igual ao da entrada.
const mid::PaginasDoAnterior kPaginasNotas[] = {
    {"nl_teste_mig_notas", sql::LugarAnterior::Primeiro, "nl_ant_nl_teste_mig_notas",
     sql::Consulta::de("SELECT id, valor_centavos, texto, bytes FROM nl_ant_nl_teste_mig_notas ORDER BY id LIMIT 500"),
     sql::Consulta::de("SELECT id, valor_centavos, texto, bytes FROM nl_ant_nl_teste_mig_notas WHERE id > ? ORDER BY id LIMIT 500")},
    {"nl_teste_mig_notas", sql::LugarAnterior::Segundo, "nl_ant2_nl_teste_mig_notas",
     sql::Consulta::de("SELECT id, valor_centavos, texto, bytes FROM nl_ant2_nl_teste_mig_notas ORDER BY id LIMIT 500"),
     sql::Consulta::de("SELECT id, valor_centavos, texto, bytes FROM nl_ant2_nl_teste_mig_notas WHERE id > ? ORDER BY id LIMIT 500")},
};
const mid::PaginasDoAnterior kPaginasNovos[] = {
    {"nl_teste_mig_novos", sql::LugarAnterior::Primeiro, "nl_ant_nl_teste_mig_novos",
     sql::Consulta::de("SELECT id FROM nl_ant_nl_teste_mig_novos ORDER BY id LIMIT 500"),
     sql::Consulta::de("SELECT id FROM nl_ant_nl_teste_mig_novos WHERE id > ? ORDER BY id LIMIT 500")},
    {"nl_teste_mig_novos", sql::LugarAnterior::Segundo, "nl_ant2_nl_teste_mig_novos",
     sql::Consulta::de("SELECT id FROM nl_ant2_nl_teste_mig_novos ORDER BY id LIMIT 500"),
     sql::Consulta::de("SELECT id FROM nl_ant2_nl_teste_mig_novos WHERE id > ? ORDER BY id LIMIT 500")},
};
const mid::PaginasDoAnterior kPaginasTerceira[] = {
    {"nl_teste_mig_terceira", sql::LugarAnterior::Primeiro, "nl_ant_nl_teste_mig_terceira",
     sql::Consulta::de("SELECT id FROM nl_ant_nl_teste_mig_terceira ORDER BY id LIMIT 500"),
     sql::Consulta::de("SELECT id FROM nl_ant_nl_teste_mig_terceira WHERE id > ? ORDER BY id LIMIT 500")},
    {"nl_teste_mig_terceira", sql::LugarAnterior::Segundo, "nl_ant2_nl_teste_mig_terceira",
     sql::Consulta::de("SELECT id FROM nl_ant2_nl_teste_mig_terceira ORDER BY id LIMIT 500"),
     sql::Consulta::de("SELECT id FROM nl_ant2_nl_teste_mig_terceira WHERE id > ? ORDER BY id LIMIT 500")},
};

// Um par (anterior, anterior + 1): quatro literais de troca e os dois registros de DROP do anterior.
template <std::size_t Primeiros, std::size_t Segundos>
void acrescentaPar(mid::CatalogoDeCopia& catalogo, int anterior, const sql::Ddl (&troca)[4],
                   const sql::Ddl (&apagarPrimeiro)[Primeiros], const sql::Ddl (&apagarSegundo)[Segundos])
{
    const sql::ParVersoes par{anterior, anterior + 1};
    catalogo.trocas.push_back(sql::LiteralDaTroca{par, sql::LugarAnterior::Primeiro, sql::BancoDeTrabalho::Primeiro, troca[0]});
    catalogo.trocas.push_back(sql::LiteralDaTroca{par, sql::LugarAnterior::Primeiro, sql::BancoDeTrabalho::Segundo, troca[1]});
    catalogo.trocas.push_back(sql::LiteralDaTroca{par, sql::LugarAnterior::Segundo, sql::BancoDeTrabalho::Primeiro, troca[2]});
    catalogo.trocas.push_back(sql::LiteralDaTroca{par, sql::LugarAnterior::Segundo, sql::BancoDeTrabalho::Segundo, troca[3]});
    catalogo.dropsDoAnterior.push_back(sql::LiteraisDoAnterior{anterior, sql::LugarAnterior::Primeiro, apagarPrimeiro});
    catalogo.dropsDoAnterior.push_back(sql::LiteraisDoAnterior{anterior, sql::LugarAnterior::Segundo, apagarSegundo});
}

std::vector<sql::ArquivoMigracao> arquivosDe(std::span<const sql::MigracaoEmbutida> embutidas)
{
    std::vector<sql::ArquivoMigracao> arquivos;
    for (const sql::MigracaoEmbutida& migracao : embutidas) {
        arquivos.push_back(sql::ArquivoMigracao{QString::fromUtf8(migracao.nome), migracao.ddl.texto().toByteArray()});
    }
    return arquivos;
}

// Catálogo do produto na versão dada (2 ou 3), com as migrações embutidas dela. Versão 2: tabelas de notas e novos, par (1,2).
// Versão 3: acrescenta a terceira tabela e o par (2,3). Entradas, páginas e literais entram só quando a versão os pede.
mid::CatalogoDeCopia catalogoDaVersao(int versao, std::span<const sql::MigracaoEmbutida> embutidas)
{
    mid::CatalogoDeCopia catalogo = mid::catalogoDoProduto(QByteArray("teste"));
    catalogo.tabelas.push_back(mid::EntradaDeCopia{
        kEntradaNotas, sql::Consulta::de("SELECT COUNT(*) FROM nl_teste_mig_notas"), false,
        sql::Ddl::de("DROP TABLE notalivre_restauro.nl_teste_mig_notas"),
        sql::Ddl::de("DROP TABLE notalivre_restauro2.nl_teste_mig_notas")});
    catalogo.paginasDoAnterior.insert(catalogo.paginasDoAnterior.end(), std::begin(kPaginasNotas), std::end(kPaginasNotas));
    if (versao >= 2) {
        catalogo.tabelas.push_back(mid::EntradaDeCopia{
            kEntradaNovos, sql::Consulta::de("SELECT COUNT(*) FROM nl_teste_mig_novos"), false,
            sql::Ddl::de("DROP TABLE notalivre_restauro.nl_teste_mig_novos"),
            sql::Ddl::de("DROP TABLE notalivre_restauro2.nl_teste_mig_novos")});
        catalogo.paginasDoAnterior.insert(catalogo.paginasDoAnterior.end(), std::begin(kPaginasNovos), std::end(kPaginasNovos));
        acrescentaPar(catalogo, 1, kTrocaUmDois, kApagarUmPrimeiro, kApagarUmSegundo);
    }
    if (versao >= 3) {
        catalogo.tabelas.push_back(mid::EntradaDeCopia{
            kEntradaTerceira, sql::Consulta::de("SELECT COUNT(*) FROM nl_teste_mig_terceira"), false,
            sql::Ddl::de("DROP TABLE notalivre_restauro.nl_teste_mig_terceira"),
            sql::Ddl::de("DROP TABLE notalivre_restauro2.nl_teste_mig_terceira")});
        catalogo.paginasDoAnterior.insert(catalogo.paginasDoAnterior.end(), std::begin(kPaginasTerceira), std::end(kPaginasTerceira));
        acrescentaPar(catalogo, 2, kTrocaDoisTres, kApagarDoisPrimeiro, kApagarDoisSegundo);
    }
    catalogo.tabelasDoDescarte = catalogo.tabelas;   // cópia explícita: o descarte vê as mesmas tabelas (6b1)
    if (auto lista = sql::catalogoDe(arquivosDe(embutidas)); lista) {
        catalogo.migracoes = std::move(*lista);
    }
    return catalogo;
}

// Catálogo da versão 2 cuja migração 2 falha no temporário (a troca nunca chega a acontecer).
mid::CatalogoDeCopia catalogoQueFalhaNaVersao2()
{
    return catalogoDaVersao(2, migracoesQueFalham());
}

} // namespace

#endif // NL_TESTE_BANCO_CATALOGO_MIGRACAO_BANCO_H
