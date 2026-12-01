// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Testes de unidade do catálogo de cópia (NL-3.1c, passo 2): completude, tipos, schema, isolamento e comparação de
// estrutura, todos como funções puras sobre descrições de banco montadas à mão. Sem servidor e sem arquivo.

#include <nl/foundation/sql/copia_catalogo.h>
#include <nl/foundation/sql/copia_formato.h>
#include <nl/foundation/sql/migracao.h>

#include <QString>
#include <QByteArray>
#include <QString>
#include <QStringList>
#include <QtTest>

#include <nl/base/erro.h>

#include <cstddef>
#include <expected>
#include <span>
#include <utility>
#include <vector>

namespace sql = nl::foundation::sql;

namespace {

const sql::ColunaCatalogo kColunasA[] = {
    {"id", sql::TipoColunaCopia::Inteiro},
    {"nome", sql::TipoColunaCopia::Texto},
};
const QByteArrayView kChaveA[] = {"id"};

// Catálogo de teste com uma tabela, "tabela_a", de duas colunas. Os SQL são literais, como no produto.
std::vector<sql::EntradaCatalogo> catalogoDeTeste()
{
    return {sql::EntradaCatalogo{
        "tabela_a",
        kColunasA,
        kChaveA,
        sql::Consulta::de("SELECT id, nome FROM tabela_a ORDER BY id LIMIT 3"),
        sql::Consulta::de("SELECT id, nome FROM tabela_a WHERE id > ? ORDER BY id LIMIT 3"),
        sql::Consulta::de("INSERT INTO tabela_a (id, nome) VALUES (?, ?)"),
    }};
}

sql::ColunaBanco colunaBanco(const char* nome, const char* tipo, const char* charset = "", const char* collation = "")
{
    sql::ColunaBanco coluna;
    coluna.nome = QByteArray(nome);
    coluna.tipoSql = QByteArray(tipo);
    coluna.charset = QByteArray(charset);
    coluna.collation = QByteArray(collation);
    return coluna;
}

// Tabela do banco com a chave primária na primeira coluna, como o information_schema a devolveria.
sql::TabelaBanco tabelaBanco(const char* nome, std::vector<sql::ColunaBanco> colunas)
{
    sql::TabelaBanco tabela;
    tabela.nome = QByteArray(nome);
    tabela.colunas = std::move(colunas);
    tabela.indices.push_back(sql::IndiceBanco{QByteArray("PRIMARY"), {tabela.colunas.front().nome}, true, true});
    return tabela;
}

// Tabela "tabela_a" do banco, igual ao catálogo de teste.
sql::TabelaBanco tabelaABanco()
{
    return tabelaBanco("tabela_a", {colunaBanco("id", "int(11)"),
                                    colunaBanco("nome", "varchar(255)", "utf8mb4", "utf8mb4_bin")});
}

// Tabela nl_migracao do banco, igual à do DDL do produto (migracao_aplicacao.cpp).
sql::TabelaBanco migracaoBanco()
{
    return tabelaBanco("nl_migracao", {colunaBanco("versao", "int(11)"),
                                       colunaBanco("descricao", "varchar(255)", "utf8mb4", "utf8mb4_bin"),
                                       colunaBanco("checksum", "binary(32)"),
                                       colunaBanco("aplicada_em", "datetime(6)"),
                                       colunaBanco("sucesso", "tinyint(4)")});
}

sql::BancoDescrito bancoCom(std::vector<sql::TabelaBanco> tabelas)
{
    sql::BancoDescrito banco;
    banco.tabelas = std::move(tabelas);
    return banco;
}

std::vector<sql::Migracao> catalogoDeMigracoes()
{
    const auto catalogo = sql::catalogoDe({
        sql::ArquivoMigracao{QStringLiteral("V0001__emissor.sql"), QByteArray("CREATE TABLE a (b INT)")},
        sql::ArquivoMigracao{QStringLiteral("V0002__nota.sql"), QByteArray("CREATE TABLE c (d INT)")},
    });
    return catalogo.has_value() ? *catalogo : std::vector<sql::Migracao>{};
}

QByteArray checksumDoCatalogo(const std::vector<sql::Migracao>& catalogo, std::size_t indice)
{
    return catalogo.at(indice).checksum;
}

// Colunas dos catálogos de teste com faixa de versões (NL-3.1d, passo 1). Os SQL são genéricos: o R só prova a forma.
const sql::ColunaCatalogo kColunasSimples[] = {{"id", sql::TipoColunaCopia::Inteiro}};
const sql::ColunaCatalogo kColunasComNome[] = {{"id", sql::TipoColunaCopia::Inteiro},
                                               {"nome", sql::TipoColunaCopia::Texto}};
const sql::ColunaCatalogo kColunasComCifrada[] = {{"id", sql::TipoColunaCopia::Inteiro},
                                                  {"segredo", sql::TipoColunaCopia::Bytes, true}};
// Mesma coluna da cifrada, sem a marca: o caso em que a cifra sai com o cofre atrasado (DA-3.1d.10).
const sql::ColunaCatalogo kColunasSegredoSemMarca[] = {{"id", sql::TipoColunaCopia::Inteiro},
                                                       {"segredo", sql::TipoColunaCopia::Bytes}};
const QByteArrayView kChaveTeste[] = {"id"};

sql::EntradaCatalogo entradaDeTeste(QByteArrayView tabela, std::span<const sql::ColunaCatalogo> colunas, int inicio,
                                    int fim)
{
    return sql::EntradaCatalogo{tabela,
                                colunas,
                                kChaveTeste,
                                sql::Consulta::de("SELECT id FROM tabela_de_teste ORDER BY id LIMIT 3"),
                                sql::Consulta::de("SELECT id FROM tabela_de_teste WHERE id > ? ORDER BY id LIMIT 3"),
                                sql::Consulta::de("INSERT INTO tabela_de_teste (id) VALUES (?)"),
                                inicio,
                                fim};
}

// tabela_a existe de 1 a 3; tabela_b, com coluna cifrada, nasce na 2; tabela_c, sem cifra, termina na 2.
// Válido: o topo é 3, e a cifrada de tabela_b chega até ele (DA-3.1d.4 e .10). Cat(1) é a e c; cat(2), a, b e c; cat(3), a e b.
std::vector<sql::EntradaCatalogo> catalogoDeTresVersoes()
{
    return {entradaDeTeste("tabela_a", kColunasSimples, 1, 3), entradaDeTeste("tabela_b", kColunasComCifrada, 2, 3),
            entradaDeTeste("tabela_c", kColunasComNome, 1, 2)};
}

// Literais da troca do par (1, 3) do catálogo de teste (DA-3.1d.7 e .8). Os textos são literais de Ddl::de, conferidos na
// compilação: quem os escreve é o catálogo, e a Foundation só os busca e confere. Cada função de defeito parte destes e
// troca um pedaço, para que cada linha de teste recuse por uma regra só.
struct LiteraisDeTeste {
    std::vector<sql::LiteralDaTroca> trocas;   // ordem: primeiro/primeiro, primeiro/segundo, segundo/primeiro, segundo/segundo
    std::vector<sql::Ddl> apagarPrimeiro;      // DROP do lugar primeiro, versão versaoDrops
    std::vector<sql::Ddl> apagarSegundo;       // DROP do lugar segundo, versão versaoDrops
    int versaoDrops = 1;
    bool semLugarSegundo = false;

    [[nodiscard]] std::vector<sql::LiteraisDoAnterior> drops() const
    {
        std::vector<sql::LiteraisDoAnterior> lista{
            sql::LiteraisDoAnterior{versaoDrops, sql::LugarAnterior::Primeiro, apagarPrimeiro},
            sql::LiteraisDoAnterior{versaoDrops, sql::LugarAnterior::Segundo, apagarSegundo}};
        if (semLugarSegundo) {
            lista.pop_back();
        }
        return lista;
    }
};

LiteraisDeTeste literaisCorretos()
{
    LiteraisDeTeste l;
    l.trocas = {
        sql::LiteralDaTroca{sql::ParVersoes{1, 3}, sql::LugarAnterior::Primeiro, sql::BancoDeTrabalho::Primeiro,
                            sql::Ddl::de("RENAME TABLE tabela_a TO nl_ant_tabela_a, tabela_c TO nl_ant_tabela_c, "
                                         "notalivre_restauro.tabela_a TO tabela_a, notalivre_restauro.tabela_b TO tabela_b, "
                                         "notalivre_restauro.nl_restauro_marca TO nl_ant_marca")},
        sql::LiteralDaTroca{sql::ParVersoes{1, 3}, sql::LugarAnterior::Primeiro, sql::BancoDeTrabalho::Segundo,
                            sql::Ddl::de("RENAME TABLE tabela_a TO nl_ant_tabela_a, tabela_c TO nl_ant_tabela_c, "
                                         "notalivre_restauro2.tabela_a TO tabela_a, notalivre_restauro2.tabela_b TO tabela_b, "
                                         "notalivre_restauro2.nl_restauro_marca TO nl_ant_marca")},
        sql::LiteralDaTroca{sql::ParVersoes{1, 3}, sql::LugarAnterior::Segundo, sql::BancoDeTrabalho::Primeiro,
                            sql::Ddl::de("RENAME TABLE tabela_a TO nl_ant2_tabela_a, tabela_c TO nl_ant2_tabela_c, "
                                         "notalivre_restauro.tabela_a TO tabela_a, notalivre_restauro.tabela_b TO tabela_b, "
                                         "notalivre_restauro.nl_restauro_marca TO nl_ant2_marca")},
        sql::LiteralDaTroca{sql::ParVersoes{1, 3}, sql::LugarAnterior::Segundo, sql::BancoDeTrabalho::Segundo,
                            sql::Ddl::de("RENAME TABLE tabela_a TO nl_ant2_tabela_a, tabela_c TO nl_ant2_tabela_c, "
                                         "notalivre_restauro2.tabela_a TO tabela_a, notalivre_restauro2.tabela_b TO tabela_b, "
                                         "notalivre_restauro2.nl_restauro_marca TO nl_ant2_marca")},
    };
    l.apagarPrimeiro = {sql::Ddl::de("DROP TABLE nl_ant_tabela_a"), sql::Ddl::de("DROP TABLE nl_ant_tabela_c"),
                        sql::Ddl::de("DROP TABLE nl_ant_marca")};
    l.apagarSegundo = {sql::Ddl::de("DROP TABLE nl_ant2_tabela_a"), sql::Ddl::de("DROP TABLE nl_ant2_tabela_c"),
                       sql::Ddl::de("DROP TABLE nl_ant2_marca")};
    return l;
}

// Defeitos da conferência, numerados como as linhas de literalDaTrocaDoParCobreAsDuasVersoes_data. 0 é o conjunto certo.
LiteraisDeTeste literaisParaDefeito(int defeito)
{
    LiteraisDeTeste l = literaisCorretos();
    switch (defeito) {
    case 1:   // falta_tabela_de_k: sem "tabela_c TO nl_ant_tabela_c"
        l.trocas[0].renomear = sql::Ddl::de("RENAME TABLE tabela_a TO nl_ant_tabela_a, "
                                            "notalivre_restauro.tabela_a TO tabela_a, notalivre_restauro.tabela_b TO tabela_b, "
                                            "notalivre_restauro.nl_restauro_marca TO nl_ant_marca");
        break;
    case 2:   // falta_tabela_de_n: sem "notalivre_restauro.tabela_b TO tabela_b"
        l.trocas[0].renomear = sql::Ddl::de("RENAME TABLE tabela_a TO nl_ant_tabela_a, tabela_c TO nl_ant_tabela_c, "
                                            "notalivre_restauro.tabela_a TO tabela_a, "
                                            "notalivre_restauro.nl_restauro_marca TO nl_ant_marca");
        break;
    case 3:   // falta_marca: sem o último pedaço
        l.trocas[0].renomear = sql::Ddl::de("RENAME TABLE tabela_a TO nl_ant_tabela_a, tabela_c TO nl_ant_tabela_c, "
                                            "notalivre_restauro.tabela_a TO tabela_a, notalivre_restauro.tabela_b TO tabela_b");
        break;
    case 4:   // tabela_a_mais: uma tabela_z entre os pedaços de k
        l.trocas[0].renomear = sql::Ddl::de("RENAME TABLE tabela_a TO nl_ant_tabela_a, tabela_c TO nl_ant_tabela_c, "
                                            "tabela_z TO nl_ant_tabela_z, notalivre_restauro.tabela_a TO tabela_a, "
                                            "notalivre_restauro.tabela_b TO tabela_b, "
                                            "notalivre_restauro.nl_restauro_marca TO nl_ant_marca");
        break;
    case 5:   // prefixo_trocado: nl_ant2_ onde o registro de primeiro lugar pede nl_ant_
        l.trocas[0].renomear = sql::Ddl::de("RENAME TABLE tabela_a TO nl_ant2_tabela_a, tabela_c TO nl_ant2_tabela_c, "
                                            "notalivre_restauro.tabela_a TO tabela_a, notalivre_restauro.tabela_b TO tabela_b, "
                                            "notalivre_restauro.nl_restauro_marca TO nl_ant2_marca");
        break;
    case 6:   // banco_trocado: o banco segundo onde o registro de banco primeiro pede o primeiro
        l.trocas[0].renomear = sql::Ddl::de("RENAME TABLE tabela_a TO nl_ant_tabela_a, tabela_c TO nl_ant_tabela_c, "
                                            "notalivre_restauro2.tabela_a TO tabela_a, notalivre_restauro2.tabela_b TO tabela_b, "
                                            "notalivre_restauro2.nl_restauro_marca TO nl_ant_marca");
        break;
    case 7:   // n_antes_de_k: os pedaços de N antes dos de k
        l.trocas[0].renomear = sql::Ddl::de("RENAME TABLE notalivre_restauro.tabela_a TO tabela_a, "
                                            "notalivre_restauro.tabela_b TO tabela_b, tabela_a TO nl_ant_tabela_a, "
                                            "tabela_c TO nl_ant_tabela_c, notalivre_restauro.nl_restauro_marca TO nl_ant_marca");
        break;
    case 8:   // falta_combinacao: o registro (segundo, segundo) some e o (segundo, primeiro) aparece duas vezes
        l.trocas[3].banco = sql::BancoDeTrabalho::Primeiro;
        l.trocas[3].renomear = l.trocas[2].renomear;
        break;
    case 9:   // par_sem_avanco: par (3, 1), com os drops de k igual a 3 certos para cat(3)
        l.trocas = {
            sql::LiteralDaTroca{sql::ParVersoes{3, 1}, sql::LugarAnterior::Primeiro, sql::BancoDeTrabalho::Primeiro,
                                sql::Ddl::de("RENAME TABLE tabela_a TO nl_ant_tabela_a, tabela_b TO nl_ant_tabela_b, "
                                             "notalivre_restauro.tabela_a TO tabela_a, notalivre_restauro.tabela_c TO tabela_c, "
                                             "notalivre_restauro.nl_restauro_marca TO nl_ant_marca")},
            sql::LiteralDaTroca{sql::ParVersoes{3, 1}, sql::LugarAnterior::Primeiro, sql::BancoDeTrabalho::Segundo,
                                sql::Ddl::de("RENAME TABLE tabela_a TO nl_ant_tabela_a, tabela_b TO nl_ant_tabela_b, "
                                             "notalivre_restauro2.tabela_a TO tabela_a, notalivre_restauro2.tabela_c TO tabela_c, "
                                             "notalivre_restauro2.nl_restauro_marca TO nl_ant_marca")},
            sql::LiteralDaTroca{sql::ParVersoes{3, 1}, sql::LugarAnterior::Segundo, sql::BancoDeTrabalho::Primeiro,
                                sql::Ddl::de("RENAME TABLE tabela_a TO nl_ant2_tabela_a, tabela_b TO nl_ant2_tabela_b, "
                                             "notalivre_restauro.tabela_a TO tabela_a, notalivre_restauro.tabela_c TO tabela_c, "
                                             "notalivre_restauro.nl_restauro_marca TO nl_ant2_marca")},
            sql::LiteralDaTroca{sql::ParVersoes{3, 1}, sql::LugarAnterior::Segundo, sql::BancoDeTrabalho::Segundo,
                                sql::Ddl::de("RENAME TABLE tabela_a TO nl_ant2_tabela_a, tabela_b TO nl_ant2_tabela_b, "
                                             "notalivre_restauro2.tabela_a TO tabela_a, notalivre_restauro2.tabela_c TO tabela_c, "
                                             "notalivre_restauro2.nl_restauro_marca TO nl_ant2_marca")},
        };
        l.versaoDrops = 3;
        l.apagarPrimeiro = {sql::Ddl::de("DROP TABLE nl_ant_tabela_a"), sql::Ddl::de("DROP TABLE nl_ant_tabela_b"),
                            sql::Ddl::de("DROP TABLE nl_ant_marca")};
        l.apagarSegundo = {sql::Ddl::de("DROP TABLE nl_ant2_tabela_a"), sql::Ddl::de("DROP TABLE nl_ant2_tabela_b"),
                           sql::Ddl::de("DROP TABLE nl_ant2_marca")};
        break;
    case 10:  // drop_marca_antes: a marca primeiro na lista do lugar primeiro
        l.apagarPrimeiro = {sql::Ddl::de("DROP TABLE nl_ant_marca"), sql::Ddl::de("DROP TABLE nl_ant_tabela_a"),
                            sql::Ddl::de("DROP TABLE nl_ant_tabela_c")};
        break;
    case 11:  // drop_falta_tabela: sem DROP TABLE nl_ant_tabela_c
        l.apagarPrimeiro = {sql::Ddl::de("DROP TABLE nl_ant_tabela_a"), sql::Ddl::de("DROP TABLE nl_ant_marca")};
        break;
    case 12:  // drop_prefixo_trocado: nl_ant2_ no primeiro DROP do lugar primeiro
        l.apagarPrimeiro = {sql::Ddl::de("DROP TABLE nl_ant2_tabela_a"), sql::Ddl::de("DROP TABLE nl_ant_tabela_c"),
                            sql::Ddl::de("DROP TABLE nl_ant_marca")};
        break;
    case 13:  // drop_falta_lugar: sem o registro de drops do lugar segundo
        l.semLugarSegundo = true;
        break;
    default:
        break;
    }
    return l;
}

sql::NomesDoTrabalho nomesDeTeste()
{
    return sql::NomesDoTrabalho{QByteArrayView("notalivre_restauro"), QByteArrayView("notalivre_restauro2"),
                                QByteArrayView("nl_restauro_marca")};
}

QString textoDe(const sql::Ddl& ddl)
{
    const QByteArrayView texto = ddl.texto();
    return QString::fromLatin1(texto.data(), static_cast<qsizetype>(texto.size()));
}

QString codigoDe(const std::expected<void, nl::base::Erro>& resultado)
{
    return resultado.has_value() ? QStringLiteral("<ok>") : QString::fromStdString(resultado.error().codigo());
}

template <typename T>
QString codigoDeValor(const std::expected<T, nl::base::Erro>& resultado)
{
    return resultado.has_value() ? QStringLiteral("<ok>") : QString::fromStdString(resultado.error().codigo());
}

} // namespace

class TstCopiaCatalogo : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase() {}
    void cleanupTestCase() {}
    void catalogoQueCobreOBancoAceito();
    void tabelaForaDoCatalogoRecusada();
    void tabelaDoCatalogoAusenteNoBancoRecusada();
    void colunaForaDoCatalogoRecusada();
    void tipoForaDaListaRecusado();
    void tipoForaDaListaRecusado_data();
    void objetoNaoSuportadoRecusado();
    void objetoNaoSuportadoRecusado_data();
    void tabelaSemChavePrimariaRecusada();
    void migracaoInterrompidaRecusada();
    void bancoSemSchemaRecusado();
    void schemaMaisNovoQueOCatalogoRecusado();
    void checksumDaCopiaDiferenteDoCatalogoRecusado();
    void prefixoDoCatalogoPelaVersaoDaCopia();
    void isolamentoForaDoRepeatableReadRecusado();
    void isolamentoForaDoRepeatableReadRecusado_data();
    void estruturaIgualAceita();
    void estruturaDivergenteRecusada();
    void estruturaDivergenteRecusada_data();
    void tabelaMarcaForaDaComparacao();
    void catalogoDaVersaoEscolheAFaixa();
    void catalogoDaVersaoEscolheAFaixa_data();
    void versaoForaDaFaixaRecusada();
    void versaoForaDaFaixaRecusada_data();
    void faixasSobrepostasDaMesmaTabelaRecusadas();
    void literalDaTrocaDoParCobreAsDuasVersoes();
    void literalDaTrocaDoParCobreAsDuasVersoes_data();
    void colunaCifradaNaoSaiComCofreAtrasado();
    void colunaCifradaNaoSaiComCofreAtrasado_data();
    void anteriorConhecidoForaDaCompletude();
    void anteriorConhecidoForaDaCompletude_data();
    void chaveEstrangeiraRecusadaNaMigracao();
    void chaveEstrangeiraRecusadaNaMigracao_data();
};

void TstCopiaCatalogo::catalogoQueCobreOBancoAceito()
{
    // O catálogo do produto (nl_migracao) cobre a tabela do banco com as mesmas colunas, tipos e ordem.
    const std::vector<sql::EntradaCatalogo> catalogo{sql::entradaMigracoes()};
    const auto indices = sql::conferirCompletude(catalogo, bancoCom({migracaoBanco()}));
    QVERIFY(indices.has_value());
    QCOMPARE(indices->size(), std::size_t{1});
    QCOMPARE(indices->at(0), std::size_t{0});

    // Duas tabelas listadas no banco fora da ordem do catálogo: as posições saem em ordem de catálogo (a da restauração).
    const std::vector<sql::EntradaCatalogo> dois{sql::entradaMigracoes(), catalogoDeTeste().front()};
    const auto ordem = sql::conferirCompletude(dois, bancoCom({tabelaABanco(), migracaoBanco()}));
    QVERIFY(ordem.has_value());
    QCOMPARE(ordem->size(), std::size_t{2});
    QCOMPARE(ordem->at(0), std::size_t{0});
    QCOMPARE(ordem->at(1), std::size_t{1});

    // MEDIUMINT entra como inteiro com sinal (DA-3.1c.30): a coluna dele cai na cópia como Inteiro.
    const auto mediumint = sql::tipoDaColuna(colunaBanco("x", "mediumint(9)"));
    QVERIFY(mediumint.has_value());
    QVERIFY(*mediumint == sql::TipoColunaCopia::Inteiro);
}

void TstCopiaCatalogo::tabelaForaDoCatalogoRecusada()
{
    const auto catalogo = catalogoDeTeste();
    // NL-I.434 (M13): o banco leva a tabela do catálogo e a tabela_z. Assim a única saída é tabela_fora_do_catalogo, e
    // o mutante que pula a conferência morre pelo caminho desenhado, não pela ausência de tabela_a.
    const auto indices = sql::conferirCompletude(
        catalogo, bancoCom({tabelaABanco(), tabelaBanco("tabela_z", {colunaBanco("id", "int(11)")})}));
    QCOMPARE(codigoDeValor(indices), QStringLiteral("copia.tabela_fora_do_catalogo"));
}

void TstCopiaCatalogo::catalogoDaVersaoEscolheAFaixa_data()
{
    QTest::addColumn<int>("versao");
    QTest::addColumn<QStringList>("esperado");
    QTest::newRow("k1") << 1 << QStringList{"tabela_a", "tabela_c"};
    QTest::newRow("k2") << 2 << QStringList{"tabela_a", "tabela_b", "tabela_c"};
    QTest::newRow("k3") << 3 << QStringList{"tabela_a", "tabela_b"};
}

void TstCopiaCatalogo::catalogoDaVersaoEscolheAFaixa()
{
    QFETCH(int, versao);
    QFETCH(QStringList, esperado);
    const auto escolhido = sql::catalogoDaVersao(catalogoDeTresVersoes(), versao);
    QVERIFY(escolhido.has_value());
    QStringList nomes;
    for (const auto& entrada : *escolhido) {
        nomes << QString::fromLatin1(entrada.tabela.data(), static_cast<qsizetype>(entrada.tabela.size()));
    }
    QCOMPARE(nomes, esperado);
}

void TstCopiaCatalogo::versaoForaDaFaixaRecusada_data()
{
    QTest::addColumn<int>("versao");
    QTest::newRow("zero") << 0;
    QTest::newRow("negativa") << -1;
    QTest::newRow("maiorQueAUltima") << 4;
}

void TstCopiaCatalogo::versaoForaDaFaixaRecusada()
{
    QFETCH(int, versao);
    const auto escolhido = sql::catalogoDaVersao(catalogoDeTresVersoes(), versao);
    QCOMPARE(codigoDeValor(escolhido), QStringLiteral("copia.versao_fora_do_catalogo"));
}

void TstCopiaCatalogo::faixasSobrepostasDaMesmaTabelaRecusadas()
{
    const std::vector<sql::EntradaCatalogo> sobrepostas{entradaDeTeste("tabela_a", kColunasSimples, 1, 2),
                                                        entradaDeTeste("tabela_a", kColunasSimples, 2, 3)};
    QCOMPARE(codigoDe(sql::validarCatalogo(sobrepostas)), QStringLiteral("copia.catalogo_invalido"));

    const std::vector<sql::EntradaCatalogo> contiguas{entradaDeTeste("tabela_a", kColunasSimples, 1, 1),
                                                      entradaDeTeste("tabela_a", kColunasSimples, 2, 3)};
    QCOMPARE(codigoDe(sql::validarCatalogo(contiguas)), QStringLiteral("<ok>"));

    // Faixa invertida (início depois do fim) é recusa própria, antes da sobreposição (G3, item d).
    const std::vector<sql::EntradaCatalogo> invertida{entradaDeTeste("tabela_a", kColunasSimples, 3, 1)};
    QCOMPARE(codigoDe(sql::validarCatalogo(invertida)), QStringLiteral("copia.catalogo_invalido"));
}

void TstCopiaCatalogo::literalDaTrocaDoParCobreAsDuasVersoes_data()
{
    // tipo: 0 busca do RENAME da troca, 1 busca dos DROP do anterior, 2 conferência dos literais (defeito, ver literaisParaDefeito).
    QTest::addColumn<int>("tipo");
    QTest::addColumn<int>("k");
    QTest::addColumn<int>("n");
    QTest::addColumn<int>("lugar");     // 0 primeiro, 1 segundo
    QTest::addColumn<int>("banco");     // 0 primeiro, 1 segundo
    QTest::addColumn<int>("defeito");   // só tipo 2; 0 é o conjunto certo
    QTest::addColumn<QString>("esperado");
    const QString recusaPar = QStringLiteral("copia.par_fora_do_catalogo");
    const QString recusaVersao = QStringLiteral("copia.versao_fora_do_catalogo");
    const QString recusaCatalogo = QStringLiteral("copia.catalogo_invalido");
    const QString ok = QStringLiteral("<ok>");

    QTest::newRow("busca_primeiro_restauro") << 0 << 1 << 3 << 0 << 0 << 0
        << QStringLiteral("RENAME TABLE tabela_a TO nl_ant_tabela_a, tabela_c TO nl_ant_tabela_c, notalivre_restauro.tabela_a TO tabela_a, notalivre_restauro.tabela_b TO tabela_b, notalivre_restauro.nl_restauro_marca TO nl_ant_marca");
    QTest::newRow("busca_primeiro_restauro2") << 0 << 1 << 3 << 0 << 1 << 0
        << QStringLiteral("RENAME TABLE tabela_a TO nl_ant_tabela_a, tabela_c TO nl_ant_tabela_c, notalivre_restauro2.tabela_a TO tabela_a, notalivre_restauro2.tabela_b TO tabela_b, notalivre_restauro2.nl_restauro_marca TO nl_ant_marca");
    QTest::newRow("busca_segundo_restauro") << 0 << 1 << 3 << 1 << 0 << 0
        << QStringLiteral("RENAME TABLE tabela_a TO nl_ant2_tabela_a, tabela_c TO nl_ant2_tabela_c, notalivre_restauro.tabela_a TO tabela_a, notalivre_restauro.tabela_b TO tabela_b, notalivre_restauro.nl_restauro_marca TO nl_ant2_marca");
    QTest::newRow("busca_segundo_restauro2") << 0 << 1 << 3 << 1 << 1 << 0
        << QStringLiteral("RENAME TABLE tabela_a TO nl_ant2_tabela_a, tabela_c TO nl_ant2_tabela_c, notalivre_restauro2.tabela_a TO tabela_a, notalivre_restauro2.tabela_b TO tabela_b, notalivre_restauro2.nl_restauro_marca TO nl_ant2_marca");
    QTest::newRow("busca_par_nao_declarado") << 0 << 2 << 3 << 0 << 0 << 0 << recusaPar;
    QTest::newRow("drop_primeiro") << 1 << 1 << 0 << 0 << 0 << 0
        << QStringLiteral("DROP TABLE nl_ant_tabela_a\nDROP TABLE nl_ant_tabela_c\nDROP TABLE nl_ant_marca");
    QTest::newRow("drop_segundo") << 1 << 1 << 0 << 1 << 0 << 0
        << QStringLiteral("DROP TABLE nl_ant2_tabela_a\nDROP TABLE nl_ant2_tabela_c\nDROP TABLE nl_ant2_marca");
    QTest::newRow("drop_versao_nao_declarada") << 1 << 2 << 0 << 0 << 0 << 0 << recusaVersao;

    QTest::newRow("conferencia_completa") << 2 << 0 << 0 << 0 << 0 << 0 << ok;
    QTest::newRow("falta_tabela_de_k") << 2 << 0 << 0 << 0 << 0 << 1 << recusaCatalogo;
    QTest::newRow("falta_tabela_de_n") << 2 << 0 << 0 << 0 << 0 << 2 << recusaCatalogo;
    QTest::newRow("falta_marca") << 2 << 0 << 0 << 0 << 0 << 3 << recusaCatalogo;
    QTest::newRow("tabela_a_mais") << 2 << 0 << 0 << 0 << 0 << 4 << recusaCatalogo;
    QTest::newRow("prefixo_trocado") << 2 << 0 << 0 << 0 << 0 << 5 << recusaCatalogo;
    QTest::newRow("banco_trocado") << 2 << 0 << 0 << 0 << 0 << 6 << recusaCatalogo;
    QTest::newRow("n_antes_de_k") << 2 << 0 << 0 << 0 << 0 << 7 << recusaCatalogo;
    QTest::newRow("falta_combinacao") << 2 << 0 << 0 << 0 << 0 << 8 << recusaCatalogo;
    QTest::newRow("par_sem_avanco") << 2 << 0 << 0 << 0 << 0 << 9 << recusaCatalogo;
    QTest::newRow("drop_marca_antes") << 2 << 0 << 0 << 0 << 0 << 10 << recusaCatalogo;
    QTest::newRow("drop_falta_tabela") << 2 << 0 << 0 << 0 << 0 << 11 << recusaCatalogo;
    QTest::newRow("drop_prefixo_trocado") << 2 << 0 << 0 << 0 << 0 << 12 << recusaCatalogo;
    QTest::newRow("drop_falta_lugar") << 2 << 0 << 0 << 0 << 0 << 13 << recusaCatalogo;
}

void TstCopiaCatalogo::literalDaTrocaDoParCobreAsDuasVersoes()
{
    QFETCH(int, tipo);
    QFETCH(int, k);
    QFETCH(int, n);
    QFETCH(int, lugar);
    QFETCH(int, banco);
    QFETCH(int, defeito);
    QFETCH(QString, esperado);
    const auto lugarDeTeste = lugar == 0 ? sql::LugarAnterior::Primeiro : sql::LugarAnterior::Segundo;
    const auto bancoDeTeste = banco == 0 ? sql::BancoDeTrabalho::Primeiro : sql::BancoDeTrabalho::Segundo;
    QString obtido;

    if (tipo == 0) {
        const LiteraisDeTeste literais = literaisCorretos();
        const auto literal = sql::literalDaTroca(literais.trocas, sql::ParVersoes{k, n}, lugarDeTeste, bancoDeTeste);
        obtido = literal.has_value() ? textoDe(*literal) : QString::fromStdString(literal.error().codigo());
    } else if (tipo == 1) {
        const LiteraisDeTeste literais = literaisCorretos();
        const auto drops = literais.drops();
        const auto apagar = sql::literaisDoDropDoAnterior(drops, k, lugarDeTeste);
        if (apagar.has_value()) {
            QStringList linhas;
            for (const sql::Ddl& ddl : *apagar) {
                linhas << textoDe(ddl);
            }
            obtido = linhas.join(QStringLiteral("\n"));
        } else {
            obtido = QString::fromStdString(apagar.error().codigo());
        }
    } else {
        const LiteraisDeTeste literais = literaisParaDefeito(defeito);
        const auto drops = literais.drops();
        const std::vector<sql::EntradaCatalogo> catalogo = catalogoDeTresVersoes();
        obtido = codigoDe(sql::conferirLiteraisDaTroca(catalogo, literais.trocas, drops, nomesDeTeste()));
    }
    QCOMPARE(obtido, esperado);
}

void TstCopiaCatalogo::colunaCifradaNaoSaiComCofreAtrasado_data()
{
    QTest::addColumn<int>("caso");
    QTest::addColumn<QString>("esperado");
    QTest::newRow("cifradaRemovida") << 0 << QStringLiteral("copia.coluna_cifrada_removida");
    QTest::newRow("tabelaCifradaTermina") << 1 << QStringLiteral("copia.coluna_cifrada_removida");
    QTest::newRow("cifradaPerdeAMarca") << 2 << QStringLiteral("copia.coluna_cifrada_removida");
    QTest::newRow("naoCifradaRemovida") << 3 << QStringLiteral("<ok>");
    QTest::newRow("cifradaFica") << 4 << QStringLiteral("<ok>");
    QTest::newRow("cifradaAteOTopo") << 5 << QStringLiteral("<ok>");
    QTest::newRow("catalogoBaseValido") << 6 << QStringLiteral("<ok>");
}

void TstCopiaCatalogo::colunaCifradaNaoSaiComCofreAtrasado()
{
    QFETCH(int, caso);
    QFETCH(QString, esperado);
    // A tabela_ancora, só com id e de 1 a 3, fixa o topo do catálogo em 3 (DA-3.1d.10).
    const sql::EntradaCatalogo ancora = entradaDeTeste("tabela_ancora", kColunasSimples, 1, 3);
    std::vector<sql::EntradaCatalogo> catalogo;
    switch (caso) {
    case 0:   // cifradaRemovida: x com coluna cifrada de 1 a 1, e sem ela de 2 a 3
        catalogo = {entradaDeTeste("tabela_x", kColunasComCifrada, 1, 1),
                    entradaDeTeste("tabela_x", kColunasSimples, 2, 3), ancora};
        break;
    case 1:   // tabelaCifradaTermina: y com coluna cifrada de 1 a 2, e a tabela termina
        catalogo = {entradaDeTeste("tabela_y", kColunasComCifrada, 1, 2), ancora};
        break;
    case 2:   // cifradaPerdeAMarca: u com a coluna cifrada de 1 a 1, e a mesma coluna sem a marca de 2 a 3
        catalogo = {entradaDeTeste("tabela_u", kColunasComCifrada, 1, 1),
                    entradaDeTeste("tabela_u", kColunasSegredoSemMarca, 2, 3), ancora};
        break;
    case 3:   // naoCifradaRemovida: w com coluna comum de 1 a 1, e sem ela de 2 a 3
        catalogo = {entradaDeTeste("tabela_w", kColunasComNome, 1, 1),
                    entradaDeTeste("tabela_w", kColunasSimples, 2, 3), ancora};
        break;
    case 4:   // cifradaFica: v com a coluna cifrada de 1 a 1 e de 2 a 3
        catalogo = {entradaDeTeste("tabela_v", kColunasComCifrada, 1, 1),
                    entradaDeTeste("tabela_v", kColunasComCifrada, 2, 3), ancora};
        break;
    case 5:   // cifradaAteOTopo: y com a coluna cifrada de 1 a 3, até o topo
        catalogo = {entradaDeTeste("tabela_y", kColunasComCifrada, 1, 3), ancora};
        break;
    default:  // catalogoBaseValido: o catálogo de três versões usado pelos outros slots
        catalogo = catalogoDeTresVersoes();
        break;
    }
    QCOMPARE(codigoDe(sql::validarCatalogo(catalogo)), esperado);
}

void TstCopiaCatalogo::anteriorConhecidoForaDaCompletude_data()
{
    QTest::addColumn<QStringList>("tabelas");       // tabelas do banco real, como o information_schema as lista
    QTest::addColumn<QString>("dona");
    QTest::addColumn<int>("lugar");                 // 0 primeiro, 1 segundo
    QTest::addColumn<int>("versao");
    QTest::addColumn<int>("modo");                  // 0 pela função, 1 conjunto vazio, 2 conjunto dado direto
    QTest::addColumn<QStringList>("conjuntoDireto");
    QTest::addColumn<QString>("esperadoConjunto");  // só modo 0
    QTest::addColumn<QString>("esperadoCompletude");
    QTest::addColumn<QString>("esperadoComparacao");
    QTest::addColumn<QStringList>("conjuntoEsperado");  // o que a função devolve, nesta ordem (só nas linhas que passam)
    const QString ok = QStringLiteral("<ok>");
    const QString divergente = QStringLiteral("copia.estrutura_divergente");
    const QString foraDoCatalogo = QStringLiteral("copia.tabela_fora_do_catalogo");
    const QString dona = QStringLiteral("notalivre");
    const QStringList conhecido{"tabela_a", "tabela_b", "nl_ant_tabela_a", "nl_ant_tabela_c", "nl_ant_marca"};
    const QStringList conjuntoPrimeiro{"nl_ant_tabela_a", "nl_ant_tabela_c", "nl_ant_marca"};
    const QStringList conjuntoSegundo{"nl_ant2_tabela_a", "nl_ant2_tabela_c", "nl_ant2_marca"};

    QTest::newRow("conhecido") << conhecido << dona << 0 << 1 << 0 << QStringList() << ok << ok << ok << conjuntoPrimeiro;
    QTest::newRow("conhecido_segundo_lugar")
        << QStringList{"tabela_a", "tabela_b", "nl_ant2_tabela_a", "nl_ant2_tabela_c", "nl_ant2_marca"} << dona << 1 << 1 << 0
        << QStringList() << ok << ok << ok << conjuntoSegundo;
    QTest::newRow("outra_dona") << conhecido << QStringLiteral("outro") << 0 << 1 << 0 << QStringList() << divergente
                                << QString() << QString() << QStringList();
    QTest::newRow("tabela_a_mais")
        << QStringList{"tabela_a", "tabela_b", "nl_ant_tabela_a", "nl_ant_tabela_c", "nl_ant_extra", "nl_ant_marca"} << dona
        << 0 << 1 << 0 << QStringList() << divergente << QString() << QString() << QStringList();
    QTest::newRow("tabela_a_menos")
        << QStringList{"tabela_a", "tabela_b", "nl_ant_tabela_a", "nl_ant_marca"} << dona << 0 << 1 << 0 << QStringList()
        << divergente << QString() << QString() << QStringList();
    QTest::newRow("sem_marca")
        << QStringList{"tabela_a", "tabela_b", "nl_ant_tabela_a", "nl_ant_tabela_c"} << dona << 0 << 1 << 0 << QStringList()
        << divergente << QString() << QString() << QStringList();
    QTest::newRow("versao_fora_do_catalogo") << conhecido << dona << 0 << 4 << 0 << QStringList() << divergente << QString()
                                             << QString() << QStringList();
    QTest::newRow("sem_conjunto") << QStringList{"tabela_a", "tabela_b", "nl_ant_x"} << dona << 0 << 1 << 1 << QStringList()
                                  << QString() << foraDoCatalogo << divergente << QStringList();
    QTest::newRow("fora_do_conjunto")
        << QStringList{"tabela_a", "tabela_b", "nl_ant_tabela_a", "nl_ant_tabela_c", "nl_ant_marca", "nl_ant_x"} << dona << 0
        << 1 << 2 << QStringList{"nl_ant_tabela_a", "nl_ant_tabela_c", "nl_ant_marca"} << QString() << foraDoCatalogo
        << divergente << QStringList();
}

void TstCopiaCatalogo::anteriorConhecidoForaDaCompletude()
{
    QFETCH(QStringList, tabelas);
    QFETCH(QString, dona);
    QFETCH(int, lugar);
    QFETCH(int, versao);
    QFETCH(int, modo);
    QFETCH(QStringList, conjuntoDireto);
    QFETCH(QString, esperadoConjunto);
    QFETCH(QString, esperadoCompletude);
    QFETCH(QString, esperadoComparacao);
    QFETCH(QStringList, conjuntoEsperado);
    const auto lugarDeTeste = lugar == 0 ? sql::LugarAnterior::Primeiro : sql::LugarAnterior::Segundo;
    const std::vector<sql::EntradaCatalogo> catalogoDoTeste = catalogoDeTresVersoes();

    std::vector<QByteArray> nomes;
    for (const auto& nome : tabelas) {
        nomes.push_back(nome.toUtf8());
    }
    std::vector<QByteArray> conjunto;
    if (modo == 0) {
        const auto conhecido = sql::conjuntoDoAnteriorConhecido(dona.toUtf8(), "notalivre", versao, lugarDeTeste, nomes,
                                                                catalogoDoTeste);
        if (!conhecido.has_value()) {
            QCOMPARE(QString::fromStdString(conhecido.error().codigo()), esperadoConjunto);
            return;
        }
        QCOMPARE(QStringLiteral("<ok>"), esperadoConjunto);
        conjunto = *conhecido;
        // O conjunto é comparado nome a nome, na ordem: um G que o deduzisse pelo prefixo não passaria aqui.
        QStringList obtidoConjunto;
        for (const QByteArray& nome : conjunto) {
            obtidoConjunto << QString::fromUtf8(nome);
        }
        QCOMPARE(obtidoConjunto, conjuntoEsperado);
    } else if (modo == 2) {
        for (const auto& nome : conjuntoDireto) {
            conjunto.push_back(nome.toUtf8());
        }
    }

    // Completude sobre o catálogo da versão 3, escrito aqui; o conjunto do anterior sai dela (DA-3.1d.16).
    std::vector<sql::TabelaBanco> tabelasDoBanco;
    for (const auto& nome : nomes) {
        tabelasDoBanco.push_back(tabelaBanco(nome.constData(), {colunaBanco("id", "int(11)")}));
    }
    const std::vector<sql::EntradaCatalogo> catalogoV3{entradaDeTeste("tabela_a", kColunasSimples, 3, 3),
                                                       entradaDeTeste("tabela_b", kColunasSimples, 3, 3)};
    const auto completude = sql::conferirCompletude(catalogoV3, bancoCom(tabelasDoBanco), conjunto);
    QCOMPARE(codigoDeValor(completude), esperadoCompletude);

    // Comparação: o temporário tem as tabelas da versão 3 e a marca; o conjunto sai do lado real.
    const std::vector<sql::TabelaBanco> temporario{
        tabelaBanco("tabela_a", {colunaBanco("id", "int(11)")}),
        tabelaBanco("tabela_b", {colunaBanco("id", "int(11)")}),
        tabelaBanco("nl_restauro_marca", {colunaBanco("id", "int(11)")})};
    const auto comparado = sql::compararEstrutura(tabelasDoBanco, temporario, QByteArray("nl_restauro_marca"), conjunto);
    QCOMPARE(codigoDe(comparado), esperadoComparacao);
}

void TstCopiaCatalogo::chaveEstrangeiraRecusadaNaMigracao_data()
{
    QTest::addColumn<QByteArray>("primeira");
    QTest::addColumn<QByteArray>("segunda");
    QTest::addColumn<QString>("esperado");
    const QString recusa = QStringLiteral("copia.chave_estrangeira_na_migracao");
    const QString passa = QStringLiteral("<ok>");
    QTest::newRow("com_nome") << QByteArray("CREATE TABLE a (id INT PRIMARY KEY, b INT, CONSTRAINT fk_a FOREIGN KEY (b) REFERENCES t (id))")
                              << QByteArray() << recusa;
    QTest::newRow("sem_nome") << QByteArray("CREATE TABLE a (id INT PRIMARY KEY, b INT, FOREIGN KEY (b) REFERENCES t (id))")
                              << QByteArray() << recusa;
    QTest::newRow("inline") << QByteArray("CREATE TABLE a (id INT PRIMARY KEY, b INT REFERENCES t (id))") << QByteArray() << recusa;
    QTest::newRow("alter_table") << QByteArray("ALTER TABLE x ADD FOREIGN KEY (b) REFERENCES t (id)") << QByteArray() << recusa;
    QTest::newRow("minusculas") << QByteArray("create table a (id int primary key, b int, foreign key (b) references t (id))")
                                << QByteArray() << recusa;
    QTest::newRow("na_segunda_migracao") << QByteArray("CREATE TABLE a (id INT PRIMARY KEY)")
                                         << QByteArray("CREATE TABLE c (id INT PRIMARY KEY, d INT, FOREIGN KEY (d) REFERENCES a (id))")
                                         << recusa;
    QTest::newRow("sem_chave_estrangeira") << QByteArray("CREATE TABLE a (id INT PRIMARY KEY, b INT)") << QByteArray() << passa;
    QTest::newRow("palavra_colada") << QByteArray("CREATE TABLE a (id INT PRIMARY KEY, referencesx INT, foreign_id INT)")
                                    << QByteArray() << passa;
}

void TstCopiaCatalogo::chaveEstrangeiraRecusadaNaMigracao()
{
    QFETCH(QByteArray, primeira);
    QFETCH(QByteArray, segunda);
    QFETCH(QString, esperado);
    std::vector<sql::ArquivoMigracao> arquivos{sql::ArquivoMigracao{QStringLiteral("V0001__a.sql"), primeira}};
    if (!segunda.isEmpty()) {
        arquivos.push_back(sql::ArquivoMigracao{QStringLiteral("V0002__c.sql"), segunda});
    }
    const auto catalogo = sql::catalogoDe(arquivos);
    QVERIFY(catalogo.has_value());
    QCOMPARE(codigoDe(sql::recusarChaveEstrangeiraNaMigracao(*catalogo)), esperado);
}

void TstCopiaCatalogo::tabelaDoCatalogoAusenteNoBancoRecusada()
{
    // Completude exata (DA-3.1c.46): o catálogo tem duas entradas e o banco tem só uma. A geração não grava cópia sem a
    // seção da tabela que falta, e a restauração posicional a recusaria depois.
    const std::vector<sql::EntradaCatalogo> dois{sql::entradaMigracoes(), catalogoDeTeste().front()};
    const auto indices = sql::conferirCompletude(dois, bancoCom({migracaoBanco()}));
    QVERIFY(!indices.has_value());
    QCOMPARE(codigoDeValor(indices), QStringLiteral("copia.estrutura_divergente"));
}

void TstCopiaCatalogo::colunaForaDoCatalogoRecusada()
{
    // Coluna a mais na tabela do banco: a cópia não sabe levá-la, então recusa.
    const auto catalogo = catalogoDeTeste();
    const auto indices = sql::conferirCompletude(
        catalogo, bancoCom({tabelaBanco("tabela_a", {colunaBanco("id", "int(11)"),
                                                     colunaBanco("nome", "varchar(255)", "utf8mb4", "utf8mb4_bin"),
                                                     colunaBanco("extra", "int(11)")})}));
    QVERIFY(!indices.has_value());
    QCOMPARE(codigoDeValor(indices), QStringLiteral("copia.coluna_divergente"));
}

void TstCopiaCatalogo::tipoForaDaListaRecusado()
{
    QFETCH(QByteArray, tipo);
    QFETCH(QByteArray, charset);
    QFETCH(QByteArray, collation);
    const auto catalogo = catalogoDeTeste();
    const sql::ColunaBanco nome{QByteArray("nome"), tipo, false, QByteArray(), charset, collation};
    const auto indices = sql::conferirCompletude(
        catalogo, bancoCom({tabelaBanco("tabela_a", {colunaBanco("id", "int(11)"), nome})}));
    QVERIFY(!indices.has_value());
    QCOMPARE(codigoDeValor(indices), QStringLiteral("copia.tipo_nao_suportado"));
}

void TstCopiaCatalogo::tipoForaDaListaRecusado_data()
{
    QTest::addColumn<QByteArray>("tipo");
    QTest::addColumn<QByteArray>("charset");
    QTest::addColumn<QByteArray>("collation");
    QTest::newRow("decimal") << QByteArray("decimal(10,2)") << QByteArray() << QByteArray();
    QTest::newRow("float") << QByteArray("float") << QByteArray() << QByteArray();
    QTest::newRow("double") << QByteArray("double") << QByteArray() << QByteArray();
    QTest::newRow("timestamp") << QByteArray("timestamp") << QByteArray() << QByteArray();
    QTest::newRow("datetime sem 6") << QByteArray("datetime") << QByteArray() << QByteArray();
    QTest::newRow("json") << QByteArray("json") << QByteArray() << QByteArray();
    QTest::newRow("bit") << QByteArray("bit(1)") << QByteArray() << QByteArray();
    QTest::newRow("enum") << QByteArray("enum('a','b')") << QByteArray("utf8mb4") << QByteArray("utf8mb4_bin");
    QTest::newRow("bigint sem sinal") << QByteArray("bigint(20) unsigned") << QByteArray() << QByteArray();
    QTest::newRow("texto latin1") << QByteArray("varchar(10)") << QByteArray("latin1")
                                  << QByteArray("latin1_swedish_ci");
    QTest::newRow("texto sem _bin") << QByteArray("varchar(10)") << QByteArray("utf8mb4")
                                    << QByteArray("utf8mb4_general_ci");
}

void TstCopiaCatalogo::objetoNaoSuportadoRecusado()
{
    QFETCH(QByteArray, objeto);
    const auto catalogo = catalogoDeTeste();
    sql::BancoDescrito banco = bancoCom({tabelaABanco()});
    if (objeto == "visao") {
        banco.tabelas.front().visao = true;
    } else if (objeto == "gatilho") {
        banco.gatilhos = 1;
    } else if (objeto == "rotina") {
        banco.rotinas = 1;
    } else if (objeto == "evento") {
        banco.eventos = 1;
    } else if (objeto == "chave estrangeira") {
        banco.tabelas.front().chaveEstrangeira = true;
    } else if (objeto == "AUTO_INCREMENT") {
        banco.tabelas.front().autoIncremento = true;
    }
    const auto indices = sql::conferirCompletude(catalogo, banco);
    QVERIFY(!indices.has_value());
    QCOMPARE(codigoDeValor(indices), QStringLiteral("copia.objeto_nao_suportado"));
}

void TstCopiaCatalogo::objetoNaoSuportadoRecusado_data()
{
    QTest::addColumn<QByteArray>("objeto");
    QTest::newRow("visao") << QByteArray("visao");
    QTest::newRow("gatilho") << QByteArray("gatilho");
    QTest::newRow("rotina") << QByteArray("rotina");
    QTest::newRow("evento") << QByteArray("evento");
    QTest::newRow("chave estrangeira") << QByteArray("chave estrangeira");
    QTest::newRow("AUTO_INCREMENT") << QByteArray("AUTO_INCREMENT");
}

void TstCopiaCatalogo::tabelaSemChavePrimariaRecusada()
{
    sql::TabelaBanco semChave = tabelaABanco();
    semChave.indices.clear();
    const auto indices = sql::conferirCompletude(catalogoDeTeste(), bancoCom({semChave}));
    QVERIFY(!indices.has_value());
    QCOMPARE(codigoDeValor(indices), QStringLiteral("copia.objeto_nao_suportado"));
}

void TstCopiaCatalogo::migracaoInterrompidaRecusada()
{
    // Linha com sucesso 0 (migração que parou no meio): a cópia não sai dela.
    const auto catalogo = catalogoDeMigracoes();
    QVERIFY(catalogo.size() == 2);
    const std::vector<sql::LinhaMigracaoBanco> linhas{
        sql::LinhaMigracaoBanco{1, checksumDoCatalogo(catalogo, 0), 1},
        sql::LinhaMigracaoBanco{2, checksumDoCatalogo(catalogo, 1), 0},
    };
    const auto copia = sql::migracoesDoBanco(linhas, catalogo);
    QVERIFY(!copia.has_value());
    QCOMPARE(codigoDeValor(copia), QStringLiteral("copia.migracao_interrompida"));
}

void TstCopiaCatalogo::bancoSemSchemaRecusado()
{
    const auto catalogo = catalogoDeMigracoes();
    const auto copia = sql::migracoesDoBanco({}, catalogo);
    QVERIFY(!copia.has_value());
    QCOMPARE(codigoDeValor(copia), QStringLiteral("copia.banco_sem_schema"));
}

void TstCopiaCatalogo::schemaMaisNovoQueOCatalogoRecusado()
{
    // Banco com três migrações contíguas, catálogo com duas: a cópia vem de um binário mais novo, e não restaura aqui.
    const auto catalogo = catalogoDeMigracoes();
    const std::vector<sql::LinhaMigracaoBanco> linhas{
        sql::LinhaMigracaoBanco{1, checksumDoCatalogo(catalogo, 0), 1},
        sql::LinhaMigracaoBanco{2, checksumDoCatalogo(catalogo, 1), 1},
        sql::LinhaMigracaoBanco{3, checksumDoCatalogo(catalogo, 1), 1},
    };
    const auto copia = sql::migracoesDoBanco(linhas, catalogo);
    QVERIFY(!copia.has_value());
    QCOMPARE(codigoDeValor(copia), QStringLiteral("copia.schema_mais_novo"));

    const std::vector<sql::MigracaoCopia> copiaDeTresVersoes{
        sql::MigracaoCopia{1, checksumDoCatalogo(catalogo, 0)},
        sql::MigracaoCopia{2, checksumDoCatalogo(catalogo, 1)},
        sql::MigracaoCopia{3, checksumDoCatalogo(catalogo, 1)},
    };
    QCOMPARE(codigoDeValor(sql::conferirSchemaDaCopia(copiaDeTresVersoes, catalogo)),
             QStringLiteral("copia.schema_mais_novo"));
}

void TstCopiaCatalogo::checksumDaCopiaDiferenteDoCatalogoRecusado()
{
    // A versão 2 tem o checksum de outro SQL: o catálogo do binário é outro, e a cópia não restaura.
    const auto catalogo = catalogoDeMigracoes();
    const std::vector<sql::LinhaMigracaoBanco> linhas{
        sql::LinhaMigracaoBanco{1, checksumDoCatalogo(catalogo, 0), 1},
        sql::LinhaMigracaoBanco{2, checksumDoCatalogo(catalogo, 0), 1},
    };
    const auto copia = sql::migracoesDoBanco(linhas, catalogo);
    QVERIFY(!copia.has_value());
    QCOMPARE(codigoDeValor(copia), QStringLiteral("copia.catalogo_divergente"));
}

void TstCopiaCatalogo::prefixoDoCatalogoPelaVersaoDaCopia()
{
    // Cópia de uma migração contra catálogo de duas: restaura o prefixo de uma; a de duas, as duas.
    const auto catalogo = catalogoDeMigracoes();
    const std::vector<sql::MigracaoCopia> primeira{sql::MigracaoCopia{1, checksumDoCatalogo(catalogo, 0)}};
    const auto prefixoDeUma = sql::conferirSchemaDaCopia(primeira, catalogo);
    QVERIFY(prefixoDeUma.has_value());
    QCOMPARE(prefixoDeUma->size(), std::size_t{1});
    QCOMPARE(prefixoDeUma->at(0).sql, catalogo.at(0).sql);

    const std::vector<sql::MigracaoCopia> ambas{sql::MigracaoCopia{1, checksumDoCatalogo(catalogo, 0)},
                                                sql::MigracaoCopia{2, checksumDoCatalogo(catalogo, 1)}};
    const auto prefixoDeDuas = sql::conferirSchemaDaCopia(ambas, catalogo);
    QVERIFY(prefixoDeDuas.has_value());
    QCOMPARE(prefixoDeDuas->size(), std::size_t{2});
}

void TstCopiaCatalogo::isolamentoForaDoRepeatableReadRecusado()
{
    QFETCH(QByteArray, valor);
    QFETCH(QString, codigo);
    const auto resultado = sql::conferirIsolamento(valor);
    QCOMPARE(codigoDe(resultado), codigo);
}

void TstCopiaCatalogo::isolamentoForaDoRepeatableReadRecusado_data()
{
    QTest::addColumn<QByteArray>("valor");
    QTest::addColumn<QString>("codigo");
    QTest::newRow("read committed") << QByteArray("READ-COMMITTED") << QStringLiteral("copia.isolamento_inadequado");
    QTest::newRow("read uncommitted") << QByteArray("READ-UNCOMMITTED") << QStringLiteral("copia.isolamento_inadequado");
    QTest::newRow("vazio") << QByteArray() << QStringLiteral("copia.isolamento_inadequado");
    QTest::newRow("repeatable read") << QByteArray("REPEATABLE-READ") << QStringLiteral("<ok>");
    QTest::newRow("serializable") << QByteArray("SERIALIZABLE") << QStringLiteral("<ok>");
}

void TstCopiaCatalogo::estruturaIgualAceita()
{
    const std::vector<sql::TabelaBanco> real{tabelaABanco()};
    const std::vector<sql::TabelaBanco> temporario{tabelaABanco()};
    QCOMPARE(codigoDe(sql::compararEstrutura(real, temporario, QByteArray("nl_restauro_marca"))), QStringLiteral("<ok>"));
}

void TstCopiaCatalogo::estruturaDivergenteRecusada()
{
    QFETCH(int, caso);
    sql::TabelaBanco base = tabelaABanco();
    base.indices.push_back(sql::IndiceBanco{QByteArray("ix_nome"), {QByteArray("nome")}, true, false});
    const std::vector<sql::TabelaBanco> real{base};

    sql::TabelaBanco alterada = base;
    switch (caso) {
    case 0: alterada.colunas[1].tipoSql = QByteArray("varchar(20)"); break;
    case 1: alterada.colunas[1].collation = QByteArray("utf8mb4_general_ci"); break;
    case 2: alterada.colunas[1].anulavel = true; break;
    case 3: alterada.colunas[1].padrao = QByteArray("x"); break;
    case 4: std::swap(alterada.colunas[0], alterada.colunas[1]); break;
    case 5: alterada.indices.push_back(sql::IndiceBanco{QByteArray("ix_extra"), {QByteArray("id")}, false, false}); break;
    case 6: alterada.indices[1].unico = false; break;
    default: QFAIL("caso desconhecido"); break;
    }
    const std::vector<sql::TabelaBanco> temporario{alterada};
    QCOMPARE(codigoDe(sql::compararEstrutura(real, temporario, QByteArray("nl_restauro_marca"))),
             QStringLiteral("copia.estrutura_divergente"));
}

void TstCopiaCatalogo::estruturaDivergenteRecusada_data()
{
    QTest::addColumn<int>("caso");
    QTest::newRow("tipo") << 0;
    QTest::newRow("collation") << 1;
    QTest::newRow("nulidade") << 2;
    QTest::newRow("padrao") << 3;
    QTest::newRow("ordem de coluna") << 4;
    QTest::newRow("indice a mais") << 5;
    QTest::newRow("indice sem unicidade") << 6;
}

void TstCopiaCatalogo::tabelaMarcaForaDaComparacao()
{
    // A tabela-marca do temporário fica fora da comparação; sem o nome dela, a mesma diferença reprova.
    const std::vector<sql::TabelaBanco> real{tabelaABanco()};
    const std::vector<sql::TabelaBanco> temporario{
        tabelaABanco(), tabelaBanco("nl_restauro_marca", {colunaBanco("valor", "binary(16)")})};
    QCOMPARE(codigoDe(sql::compararEstrutura(real, temporario, QByteArray("nl_restauro_marca"))), QStringLiteral("<ok>"));
    QCOMPARE(codigoDe(sql::compararEstrutura(real, temporario, QByteArray("outra_marca"))),
             QStringLiteral("copia.estrutura_divergente"));
}

QTEST_GUILESS_MAIN(TstCopiaCatalogo)
#include "tst_copia_catalogo.moc"
