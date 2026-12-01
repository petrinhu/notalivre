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

// tabela_a nasce na 1; tabela_b nasce na 2; tabela_c, com coluna cifrada, termina na 2.
std::vector<sql::EntradaCatalogo> catalogoDeTresVersoes()
{
    return {entradaDeTeste("tabela_a", kColunasSimples, 1, 3), entradaDeTeste("tabela_b", kColunasSimples, 2, 3),
            entradaDeTeste("tabela_c", kColunasComCifrada, 1, 2)};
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
    QVERIFY(!indices.has_value());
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
}

void TstCopiaCatalogo::literalDaTrocaDoParCobreAsDuasVersoes_data()
{
    QTest::addColumn<int>("lugar");
    QTest::addColumn<int>("banco");
    QTest::addColumn<QString>("prefixo");
    QTest::addColumn<QString>("bancoDeTrabalho");
    QTest::newRow("primeiroComRestauro") << 0 << 0 << QStringLiteral("nl_ant_") << QStringLiteral("notalivre_restauro");
    QTest::newRow("primeiroComRestauro2") << 0 << 1 << QStringLiteral("nl_ant_") << QStringLiteral("notalivre_restauro2");
    QTest::newRow("segundoComRestauro") << 1 << 0 << QStringLiteral("nl_ant2_") << QStringLiteral("notalivre_restauro");
    QTest::newRow("segundoComRestauro2") << 1 << 1 << QStringLiteral("nl_ant2_") << QStringLiteral("notalivre_restauro2");
}

void TstCopiaCatalogo::literalDaTrocaDoParCobreAsDuasVersoes()
{
    QFETCH(int, lugar);
    QFETCH(int, banco);
    QFETCH(QString, prefixo);
    QFETCH(QString, bancoDeTrabalho);
    const auto lugarDeTeste = lugar == 0 ? sql::LugarAnterior::Primeiro : sql::LugarAnterior::Segundo;
    const auto bancoDeTeste = banco == 0 ? sql::BancoDeTrabalho::Primeiro : sql::BancoDeTrabalho::Segundo;
    const std::vector<sql::ParVersoes> declarados{sql::ParVersoes{1, 2}};

    // Par declarado: a tabela da versão k com o prefixo do lugar, a da versão N do banco de trabalho certo e a marca.
    const auto literal = sql::literalDaTroca(declarados, sql::ParVersoes{1, 2}, lugarDeTeste, bancoDeTeste);
    QVERIFY(literal.has_value());
    const auto texto = literal->texto();
    const QString sqlTexto = QString::fromLatin1(texto.data(), static_cast<qsizetype>(texto.size()));
    QVERIFY(sqlTexto.contains(prefixo + QStringLiteral("tabela_a")));
    QVERIFY(sqlTexto.contains(bancoDeTrabalho + QStringLiteral(".tabela_b")));
    QVERIFY(sqlTexto.contains(prefixo + QStringLiteral("marca")));

    // Par não declarado: recusa, sem literal.
    const auto naoDeclarado = sql::literalDaTroca(declarados, sql::ParVersoes{5, 6}, lugarDeTeste, bancoDeTeste);
    QCOMPARE(codigoDeValor(naoDeclarado), QStringLiteral("copia.par_fora_do_catalogo"));

    // DROP TABLE do anterior: as tabelas primeiro e a marca por último.
    const auto drops = sql::literaisDoDropDoAnterior(catalogoDeTresVersoes(), 1, lugarDeTeste);
    QVERIFY(drops.has_value());
    QVERIFY(drops->size() >= 2);
    const auto marca = drops->back().texto();
    QVERIFY(QString::fromLatin1(marca.data(), static_cast<qsizetype>(marca.size())).contains(QStringLiteral("marca")));
    for (std::size_t i = 0; i + 1 < drops->size(); ++i) {
        const auto t = (*drops)[i].texto();
        QVERIFY(!QString::fromLatin1(t.data(), static_cast<qsizetype>(t.size())).contains(QStringLiteral("marca")));
    }
}

void TstCopiaCatalogo::colunaCifradaNaoSaiComCofreAtrasado_data()
{
    QTest::addColumn<int>("caso");
    QTest::addColumn<QString>("esperado");
    QTest::newRow("cifradaRemovida") << 0 << QStringLiteral("copia.coluna_cifrada_removida");
    QTest::newRow("tabelaCifradaTermina") << 1 << QStringLiteral("copia.coluna_cifrada_removida");
    QTest::newRow("naoCifradaRemovida") << 2 << QStringLiteral("<ok>");
    QTest::newRow("cifradaFica") << 3 << QStringLiteral("<ok>");
}

void TstCopiaCatalogo::colunaCifradaNaoSaiComCofreAtrasado()
{
    QFETCH(int, caso);
    QFETCH(QString, esperado);
    std::vector<sql::EntradaCatalogo> catalogo;
    switch (caso) {
    case 0:
        catalogo = {entradaDeTeste("tabela_x", kColunasComCifrada, 1, 1), entradaDeTeste("tabela_x", kColunasSimples, 2, 2)};
        break;
    case 1:
        catalogo = {entradaDeTeste("tabela_y", kColunasComCifrada, 1, 2)};
        break;
    case 2:
        catalogo = {entradaDeTeste("tabela_w", kColunasComNome, 1, 1), entradaDeTeste("tabela_w", kColunasSimples, 2, 2)};
        break;
    default:
        catalogo = {entradaDeTeste("tabela_v", kColunasComCifrada, 1, 1), entradaDeTeste("tabela_v", kColunasComCifrada, 2, 2)};
        break;
    }
    QCOMPARE(codigoDe(sql::validarCatalogo(catalogo)), esperado);
}

void TstCopiaCatalogo::anteriorConhecidoForaDaCompletude_data()
{
    QTest::addColumn<QStringList>("tabelas");
    QTest::addColumn<QString>("dona");
    QTest::addColumn<bool>("semConjunto");
    QTest::addColumn<QString>("esperado");
    QTest::newRow("conhecido") << QStringList{"tabela_a", "nl_ant_tabela_a", "nl_ant_marca"} << QStringLiteral("notalivre")
                               << false << QStringLiteral("<ok>");
    QTest::newRow("outraDona") << QStringList{"tabela_a", "nl_ant_tabela_a", "nl_ant_marca"} << QStringLiteral("outro")
                               << false << QStringLiteral("copia.estrutura_divergente");
    QTest::newRow("tabelaAMais") << QStringList{"tabela_a", "nl_ant_tabela_a", "nl_ant_extra", "nl_ant_marca"}
                                 << QStringLiteral("notalivre") << false << QStringLiteral("copia.estrutura_divergente");
    QTest::newRow("tabelaAMenos") << QStringList{"tabela_a", "nl_ant_marca"} << QStringLiteral("notalivre") << false
                                  << QStringLiteral("copia.estrutura_divergente");
    QTest::newRow("semConjunto") << QStringList{"tabela_a", "nl_ant_x"} << QString() << true
                                 << QStringLiteral("copia.tabela_fora_do_catalogo");
}

void TstCopiaCatalogo::anteriorConhecidoForaDaCompletude()
{
    QFETCH(QStringList, tabelas);
    QFETCH(QString, dona);
    QFETCH(bool, semConjunto);
    QFETCH(QString, esperado);
    std::vector<QByteArray> nomes;
    for (const auto& nome : tabelas) {
        nomes.push_back(nome.toUtf8());
    }
    std::vector<QByteArray> conjunto;
    if (!semConjunto) {
        const auto conhecido = sql::conjuntoDoAnteriorConhecido(dona.toUtf8(), "notalivre", 1,
                                                                sql::LugarAnterior::Primeiro, nomes, catalogoDeTresVersoes());
        if (!conhecido.has_value()) {
            QCOMPARE(codigoDeValor(conhecido), esperado);
            return;
        }
        conjunto = *conhecido;
    }
    std::vector<sql::TabelaBanco> tabelasDoBanco;
    for (const auto& nome : nomes) {
        tabelasDoBanco.push_back(tabelaBanco(nome.constData(), {colunaBanco("id", "int(11)")}));
    }
    const std::vector<sql::EntradaCatalogo> catalogo{entradaDeTeste("tabela_a", kColunasSimples, 1, 3)};
    const auto completude = sql::conferirCompletude(catalogo, bancoCom(tabelasDoBanco), conjunto);
    QCOMPARE(codigoDeValor(completude), esperado);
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
