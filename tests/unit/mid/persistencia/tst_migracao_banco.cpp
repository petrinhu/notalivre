// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Testes de unidade da migração do banco (NL-3.1d, passo 6a3, ordem seção 4.4): sem servidor, com as frentes falsas de
// falsa_copia.h. Um slot por processo (um teste no CTest por slot, mid.persistencia.migracao.<slot>). Nascem vermelhos no R6a3:
// a primeira asserção de cada linha é o código, o texto composto ou o diário positivo, que o esboço não produz.

#include "falsa_copia.h"
#include "entrada_do_estado.h"
#include "estado_migracao.h"
#include "nl/mid/persistencia/migracao_banco.h"

#include <QtTest>

#include <stdexcept>

namespace {

// Texto do resultado da migração: "nada", "migrado" ou o código da recusa.
QString textoDaMigracao(const std::expected<mid::ResultadoDaMigracao, mid::RecusaDaMigracao>& resultado)
{
    if (!resultado) {
        return QString::fromStdString(resultado.error().erro.codigo());
    }
    return *resultado == mid::ResultadoDaMigracao::NadaAMigrar ? QStringLiteral("nada") : QStringLiteral("migrado");
}

QString travasDo(const QStringList& diario)
{
    QStringList travas;
    for (const QString& evento : diario) {
        if (evento.startsWith(QStringLiteral("trava:"))) {
            travas << evento;
        }
    }
    return travas.join(QLatin1Char(' '));
}

QString textoDaMarca(const std::expected<std::optional<mid::MarcaDoAnterior>, nl::base::Erro>& marca)
{
    if (!marca) {
        return QString::fromStdString(marca.error().codigo());
    }
    if (!marca->has_value()) {
        return QStringLiteral("sem_marca");
    }
    const mid::MarcaDoAnterior& m = **marca;
    const QString dona = m.dona ? QString::fromUtf8(*m.dona) : QStringLiteral("-");
    const QString k = m.versaoAnterior ? QString::number(*m.versaoAnterior) : QStringLiteral("-");
    const QString n = m.versaoNova ? QString::number(*m.versaoNova) : QStringLiteral("-");
    const QString troca = m.troca ? QString::number(m.troca->segundosUtc) : QStringLiteral("-");
    const QString nome = m.nomeDaCopia ? QString::fromUtf8(*m.nomeDaCopia) : QStringLiteral("-");
    QString resultado = QStringLiteral("sem");
    if (m.resultado == mid::ResultadoPosTroca::Aprovada) {
        resultado = QStringLiteral("aprovada");
    } else if (m.resultado == mid::ResultadoPosTroca::Retido) {
        resultado = QStringLiteral("retido");
    }
    return QStringLiteral("dona=%1 k=%2 n=%3 troca=%4 nome=%5 resultado=%6")
        .arg(dona, k, n, troca, nome, resultado);
}

QString textoDoInstante(const std::expected<qint64, nl::base::Erro>& instante)
{
    if (!instante) {
        return QString::fromStdString(instante.error().codigo());
    }
    return QString::number(*instante);
}

// Linha de marca com as seis colunas do SELECT do adaptador, na ordem de marcaDaLinha.
sql::Linha marcaLinha(const QByteArray& dona, qint64 k, qint64 n, qint64 troca,
                                           const QByteArray& nome, qint64 resultado)
{
    return sql::Linha{sql::Valor(dona), sql::Valor(k), sql::Valor(n), sql::Valor(troca),
                                           sql::Valor(nome), sql::Valor(resultado)};
}

sql::Valor nulo() { return sql::Valor(sql::Nulo{}); }

// Entrada de itens com a coluna "segredo" cifrada, com a faixa de versões dada (inclusiva nos dois lados).
mid::EntradaDeCopia entradaCifrada(int inicial, int final)
{
    static const std::vector<sql::ColunaCatalogo> colunas = [] {
        std::vector<sql::ColunaCatalogo> lista(std::begin(kColunasItens), std::end(kColunasItens));
        lista.push_back(sql::ColunaCatalogo{"segredo", kColunasItens[1].tipo, true});
        return lista;
    }();
    mid::EntradaDeCopia entrada = entradaItens();
    entrada.catalogo.colunas = std::span<const sql::ColunaCatalogo>(colunas);
    entrada.catalogo.versaoInicial = inicial;
    entrada.catalogo.versaoFinal = final;
    return entrada;
}

// Catálogo com uma tabela cifrada na versão 1 e sem a coluna cifrada na versão 2 (a coluna sai entre k e k+1).
mid::CatalogoDeCopia catalogoComColunaCifradaQueSai()
{
    mid::CatalogoDeCopia catalogo = catalogoDeTeste();
    mid::EntradaDeCopia v2 = entradaItens();
    v2.catalogo.versaoInicial = 2;
    catalogo.tabelas = {entradaCifrada(1, 1), v2};
    return catalogo;
}

// Linhas da marca (forma), para as linhas de marcaLidaPorForma e de estadoDeAntes.
sql::Linhas linhasDaMarca(const QByteArray& forma)
{
    const QByteArray dona("notalivre_produto");
    if (forma == "completa") {
        return sql::Linhas{marcaLinha(dona, 1, 2, 86400, "copia_x", 1)};
    }
    if (forma == "colunas_da_troca_nulas") {
        return sql::Linhas{sql::Linha{sql::Valor(dona), nulo(), nulo(), nulo(), nulo(), nulo()}};
    }
    if (forma == "resultado_dois_retido") {
        return sql::Linhas{marcaLinha(dona, 1, 2, 86400, "copia_x", 2)};
    }
    if (forma == "resultado_tres_retido") {
        return sql::Linhas{marcaLinha(dona, 1, 2, 86400, "copia_x", 3)};
    }
    if (forma == "duas_linhas") {
        return sql::Linhas{marcaLinha(dona, 1, 2, 86400, "copia_x", 1), marcaLinha(dona, 1, 2, 86400, "copia_x", 1)};
    }
    if (forma == "tipo_trocado") {
        return sql::Linhas{sql::Linha{sql::Valor(dona), sql::Valor(QByteArray("1")), sql::Valor(qint64{2}),
                                      sql::Valor(qint64{86400}), sql::Valor(QByteArray("copia_x")), sql::Valor(qint64{1})}};
    }
    return sql::Linhas{}; // sem_linha
}

// Linhas do instante do servidor (forma), para instanteDoServidorPorForma.
sql::Linhas linhasDoInstante(const QByteArray& forma)
{
    if (forma == "inteiro") {
        return sql::Linhas{sql::Linha{sql::Valor(qint64{86400})}};
    }
    if (forma == "nulo") {
        return sql::Linhas{sql::Linha{nulo()}};
    }
    if (forma == "texto") {
        return sql::Linhas{sql::Linha{sql::Valor(QByteArray("86400"))}};
    }
    if (forma == "duas_colunas") {
        return sql::Linhas{sql::Linha{sql::Valor(qint64{1}), sql::Valor(qint64{2})}};
    }
    return sql::Linhas{}; // sem_linha
}

// Real em k=1: a migração de número 2 some da origem (a origem só tem as duas primeiras).
void realEmK1(Mundo& m)
{
    m.ops.tabelaOrigem("nl_migracao")->linhas.removeLast();
}

// Cópia da tabela com outro nome (o anterior, nl_ant_), mesmas colunas e sem linhas.
sql::TabelaBanco renomeada(sql::TabelaBanco t, const char* nome)
{
    t.nome = nome;
    return t;
}

} // namespace

class TstMigracaoBanco : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {}
    void cleanupTestCase() {}

    // Passo 1: sem confirmação não se migra, e nada é tocado.
    void semConfirmacaoNaoMigra();

    // Passo 2: nome reservado é recusado antes de qualquer trava.
    void nomeReservadoRecusadoSemTravar_data();
    void nomeReservadoRecusadoSemTravar();

    // Passo 0: o catálogo do produto é validado antes de tudo.
    void catalogoDoProdutoValidadoAntesDeTudo_data();
    void catalogoDoProdutoValidadoAntesDeTudo();

    // Passo 5: catálogo da versão k.
    void catalogoDeCopiaDaVersao_data();
    void catalogoDeCopiaDaVersao();

    // Passo 4: leitura da marca por forma.
    void marcaLidaPorForma_data();
    void marcaLidaPorForma();

    // Passo 4: instante do servidor por forma.
    void instanteDoServidorPorForma_data();
    void instanteDoServidorPorForma();

    // Passo 4b: a coluna cifrada que sai decide pelo catálogo.
    void cifradaSaiPeloCatalogo();

    // Passo 4 e 4a/4b: o estado de antes decide antes da copia.
    void estadoDeAntesDecideAntesDaCopia_data();
    void estadoDeAntesDecideAntesDaCopia();

    // Falha em cada passo deixa o original intacto e as travas soltas.
    void falhaEmCadaPassoDeixaOOriginal_data();
    void falhaEmCadaPassoDeixaOOriginal();

    // Travas na ordem e soltas no inverso, também nos caminhos de soltura que falha ou lança.
    void travasNaOrdemESoltasNoInverso_data();
    void travasNaOrdemESoltasNoInverso();
};

void TstMigracaoBanco::semConfirmacaoNaoMigra()
{
    Mundo mundo;
    ObservadorFalso observador{mundo.ops};
    auto operacoes = mid::OperacoesDaMigracao{mundo.ops, mundo.ops, mundo.ops, mundo.ops, mundo.ops,
                                              mundo.ops, mundo.ops, mundo.ops};
    const auto resultado = mid::migrarBanco(operacoes, mundo.catalogo, std::nullopt, observador);
    QCOMPARE(textoDaMigracao(resultado), QStringLiteral("migracao.sem_confirmacao"));
    QVERIFY(mundo.ops.diario.isEmpty());
}

void TstMigracaoBanco::nomeReservadoRecusadoSemTravar_data()
{
    QTest::addColumn<QByteArray>("conexao");
    QTest::newRow("restauro") << QByteArray("notalivre_restauro");
    QTest::newRow("restauro2_maiusculo") << QByteArray("NOTALIVRE_RESTAURO2");
    QTest::newRow("prefixo_ant") << QByteArray("nl_ant_x");
    QTest::newRow("prefixo_ant2") << QByteArray("NL_ANT2_x");
}

void TstMigracaoBanco::nomeReservadoRecusadoSemTravar()
{
    QFETCH(QByteArray, conexao);
    Mundo mundo;
    mundo.ops.conexao = conexao;
    ObservadorFalso observador{mundo.ops};
    auto operacoes = mid::OperacoesDaMigracao{mundo.ops, mundo.ops, mundo.ops, mundo.ops, mundo.ops,
                                              mundo.ops, mundo.ops, mundo.ops};
    const auto resultado = mid::migrarBanco(operacoes, mundo.catalogo, mid::ConfirmacaoDaMigracao::doUsuario(), observador);
    QCOMPARE(textoDaMigracao(resultado), QStringLiteral("migracao.nome_reservado"));
    QCOMPARE(mundo.ops.diario.join(QLatin1Char(' ')), QStringLiteral("banco:conexao"));
}

void TstMigracaoBanco::catalogoDoProdutoValidadoAntesDeTudo_data()
{
    QTest::addColumn<QByteArray>("caso");
    QTest::addColumn<QString>("codigo");
    QTest::newRow("produto_passa") << QByteArray("produto_passa") << QStringLiteral("copia.banco_sem_schema");
    QTest::newRow("chave_estrangeira") << QByteArray("chave_estrangeira")
                                       << QStringLiteral("copia.chave_estrangeira_na_migracao");
    QTest::newRow("coluna_cifrada_removida") << QByteArray("coluna_cifrada_removida")
                                             << QStringLiteral("copia.coluna_cifrada_removida");
    QTest::newRow("faixas_sobrepostas") << QByteArray("faixas_sobrepostas") << QStringLiteral("copia.catalogo_invalido");
}

void TstMigracaoBanco::catalogoDoProdutoValidadoAntesDeTudo()
{
    QFETCH(QByteArray, caso);
    QFETCH(QString, codigo);
    Mundo mundo;
    mid::CatalogoDeCopia produto = mundo.catalogo;
    if (caso == "chave_estrangeira") {
        produto.migracoes[0].sql = QByteArray("CREATE TABLE t (id INT REFERENCES outra(id))");
    } else if (caso == "coluna_cifrada_removida") {
        produto = catalogoComColunaCifradaQueSai();
    } else if (caso == "faixas_sobrepostas") {
        produto.tabelas.push_back(produto.tabelas.front());
    } else if (caso == "produto_passa") {
        produto = mid::catalogoDoProduto(QByteArray("1.0.0"));
        mundo.ops.tabelaOrigem("nl_migracao")->linhas.clear();
    }
    ObservadorFalso observador{mundo.ops};
    auto operacoes = mid::OperacoesDaMigracao{mundo.ops, mundo.ops, mundo.ops, mundo.ops, mundo.ops,
                                              mundo.ops, mundo.ops, mundo.ops};
    const auto resultado = mid::migrarBanco(operacoes, produto, mid::ConfirmacaoDaMigracao::doUsuario(), observador);
    QCOMPARE(textoDaMigracao(resultado), codigo);
    if (caso != "produto_passa") {
        QVERIFY(mundo.ops.diario.isEmpty());
    } else {
        QCOMPARE(travasDo(mundo.ops.diario),
                 QStringLiteral("trava:base:travar trava:migrando:travar trava:migrando:destravar trava:base:destravar"));
    }
}

void TstMigracaoBanco::catalogoDeCopiaDaVersao_data()
{
    QTest::addColumn<int>("versao");
    QTest::addColumn<QString>("esperado");
    QTest::newRow("versao_1") << 1 << QStringLiteral("tabelas=1 migracoes=1");
    QTest::newRow("versao_do_meio") << 2 << QStringLiteral("tabelas=2 migracoes=2");
    QTest::newRow("versao_fora") << 3 << QStringLiteral("copia.versao_fora_do_catalogo");
}

void TstMigracaoBanco::catalogoDeCopiaDaVersao()
{
    QFETCH(int, versao);
    QFETCH(QString, esperado);
    mid::CatalogoDeCopia produto = catalogoDeTeste();
    produto.tabelas[0].catalogo.versaoFinal = 2;   // a tabela de itens termina em 2
    produto.tabelas[1].catalogo.versaoInicial = 2; // a tabela de migrações nasce em 2
    const auto catalogoK = mid::catalogoDeCopiaDaVersao(produto, versao);
    if (!catalogoK) {
        QCOMPARE(QString::fromStdString(catalogoK.error().codigo()), esperado);
        return;
    }
    QCOMPARE(QStringLiteral("tabelas=%1 migracoes=%2")
                 .arg(catalogoK->tabelas.size())
                 .arg(catalogoK->migracoes.size()),
             esperado);
}

void TstMigracaoBanco::marcaLidaPorForma_data()
{
    QTest::addColumn<QByteArray>("forma");
    QTest::addColumn<QString>("esperado");
    QTest::newRow("completa") << QByteArray("completa")
                              << QStringLiteral("dona=notalivre_produto k=1 n=2 troca=86400 nome=copia_x resultado=aprovada");
    QTest::newRow("colunas_da_troca_nulas") << QByteArray("colunas_da_troca_nulas")
                                            << QStringLiteral("dona=notalivre_produto k=- n=- troca=- nome=- resultado=sem");
    QTest::newRow("resultado_dois_retido") << QByteArray("resultado_dois_retido")
                                           << QStringLiteral("dona=notalivre_produto k=1 n=2 troca=86400 nome=copia_x resultado=retido");
    QTest::newRow("resultado_tres_retido") << QByteArray("resultado_tres_retido")
                                           << QStringLiteral("dona=notalivre_produto k=1 n=2 troca=86400 nome=copia_x resultado=retido");
    QTest::newRow("sem_linha") << QByteArray("sem_linha") << QStringLiteral("sem_marca");
    QTest::newRow("duas_linhas") << QByteArray("duas_linhas") << QStringLiteral("migracao.estado_inconsistente");
    QTest::newRow("tipo_trocado") << QByteArray("tipo_trocado") << QStringLiteral("migracao.estado_inconsistente");
}

void TstMigracaoBanco::marcaLidaPorForma()
{
    QFETCH(QByteArray, forma);
    QFETCH(QString, esperado);
    QCOMPARE(textoDaMarca(mid::marcaDaLinha(linhasDaMarca(forma))), esperado);
}

void TstMigracaoBanco::instanteDoServidorPorForma_data()
{
    QTest::addColumn<QByteArray>("forma");
    QTest::addColumn<QString>("esperado");
    const QString estranho = QStringLiteral("migracao.estado_inconsistente");
    QTest::newRow("inteiro") << QByteArray("inteiro") << QStringLiteral("86400");
    QTest::newRow("nulo") << QByteArray("nulo") << estranho;
    QTest::newRow("texto") << QByteArray("texto") << estranho;
    QTest::newRow("sem_linha") << QByteArray("sem_linha") << estranho;
    QTest::newRow("duas_colunas") << QByteArray("duas_colunas") << estranho;
}

void TstMigracaoBanco::instanteDoServidorPorForma()
{
    QFETCH(QByteArray, forma);
    QFETCH(QString, esperado);
    QCOMPARE(textoDoInstante(mid::instanteDaLinha(linhasDoInstante(forma))), esperado);
}

void TstMigracaoBanco::cifradaSaiPeloCatalogo()
{
    const mid::CatalogoDeCopia semCifrada = catalogoDeTeste();
    mid::CatalogoDeCopia cifradaQueFica = catalogoDeTeste();
    cifradaQueFica.tabelas = {entradaCifrada(1, 2147483647)};
    const mid::CatalogoDeCopia cifradaQueSai = catalogoComColunaCifradaQueSai();
    mid::CatalogoDeCopia tabelaCifradaTermina = catalogoDeTeste();
    tabelaCifradaTermina.tabelas = {entradaCifrada(1, 1)};
    const QString texto = QStringList{
        mid::cifradaSaiDoAnterior(semCifrada, 1, 2) ? "sim" : "nao",
        mid::cifradaSaiDoAnterior(cifradaQueFica, 1, 2) ? "sim" : "nao",
        mid::cifradaSaiDoAnterior(cifradaQueSai, 1, 2) ? "sim" : "nao",
        mid::cifradaSaiDoAnterior(tabelaCifradaTermina, 1, 2) ? "sim" : "nao",
    }.join(QLatin1Char(' '));
    QCOMPARE(texto, QStringLiteral("nao nao sim sim"));
}

void TstMigracaoBanco::estadoDeAntesDecideAntesDaCopia_data()
{
    QTest::addColumn<QByteArray>("caso");
    QTest::addColumn<QString>("esperado");
    QTest::newRow("nada_a_migrar") << QByteArray("nada_a_migrar") << QStringLiteral("nada");
    QTest::newRow("schema_mais_novo") << QByteArray("schema_mais_novo") << QStringLiteral("copia.schema_mais_novo");
    QTest::newRow("anterior_alheio") << QByteArray("anterior_alheio") << QStringLiteral("migracao.anterior_alheio");
    QTest::newRow("estado_inconsistente") << QByteArray("estado_inconsistente")
                                          << QStringLiteral("migracao.estado_inconsistente");
    QTest::newRow("um_lugar_ocupado_segue") << QByteArray("um_lugar_ocupado_segue")
                                            << QStringLiteral("migracao.nao_implementado");
    QTest::newRow("lugares_ocupados_com_instante") << QByteArray("lugares_ocupados_com_instante")
                                                   << QStringLiteral("migracao.lugares_ocupados@1172800");
    QTest::newRow("lugares_ocupados_cofre_atrasado_sem_instante")
        << QByteArray("lugares_ocupados_cofre_atrasado_sem_instante") << QStringLiteral("migracao.lugares_ocupados@sem");
    QTest::newRow("cofre_indisponivel_segura") << QByteArray("cofre_indisponivel_segura")
                                               << QStringLiteral("migracao.lugares_ocupados@sem");
}

void TstMigracaoBanco::estadoDeAntesDecideAntesDaCopia()
{
    QFETCH(QByteArray, caso);
    QFETCH(QString, esperado);
    Mundo mundo;
    ObservadorFalso observador{mundo.ops};
    auto operacoes = mid::OperacoesDaMigracao{mundo.ops, mundo.ops, mundo.ops, mundo.ops, mundo.ops,
                                              mundo.ops, mundo.ops, mundo.ops};
    mid::CatalogoDeCopia produto = mundo.catalogo;
    if (caso == "schema_mais_novo") {
        mundo.ops.tabelaOrigem("nl_migracao")->linhas.push_back(linhaMigracao(3, "tres", 'C', "2026-11-27 10:00:00.000000", 1));
    } else if (caso == "anterior_alheio") {
        mundo.ops.origem.push_back(Tabela{tabelaBanco("nl_ant_x", {colunaBanco("id", "int")}), sql::Linhas{}});
    } else if (caso == "estado_inconsistente") {
        mundo.ops.origem.push_back(Tabela{renomeada(tabelaMarcaBanco(), "nl_ant_marca"), sql::Linhas{}});
    } else if (caso == "um_lugar_ocupado_segue") {
        // Real em k=2 (duas migrações na origem) e N=3: o fluxo segue até o passo 4 e para no esboço do passo seguinte.
        sql::Migracao tres;
        tres.versao = 3;
        tres.descricao = QStringLiteral("tres");
        tres.checksum = checksumDe('C');
        produto.migracoes.push_back(tres);
        mundo.ops.migracoesDoBinario = produto.migracoes;
        mundo.ops.origem.push_back(Tabela{renomeada(tabelaItensBanco(), "nl_ant_t_itens"), sql::Linhas{}});
        mundo.ops.origem.push_back(Tabela{renomeada(tabelaMigracaoBanco(), "nl_ant_nl_migracao"), sql::Linhas{}});
        mundo.ops.origem.push_back(Tabela{renomeada(tabelaMarcaBanco(), "nl_ant_marca"), sql::Linhas{}});
        mundo.ops.marcaPrimeiro = sql::Linhas{marcaLinha("notalivre_produto", 1, 2, 1000000, "copia_x", 1)};
    }
    if (caso == "lugares_ocupados_com_instante" || caso == "lugares_ocupados_cofre_atrasado_sem_instante"
        || caso == "cofre_indisponivel_segura") {
        const sql::Linhas marcaDoPrimeiro{marcaLinha("notalivre_produto", 1, 2, 1000000, "copia_x", 1)};
        const sql::Linhas marcaDoSegundo{marcaLinha("notalivre_produto", 1, 2, 1000050, "copia_x", 1)};
        mundo.ops.marcaPrimeiro = marcaDoPrimeiro;
        mundo.ops.marcaSegundo = marcaDoSegundo;
        mundo.ops.agoraSegundosUtc = 1000100;
        mundo.ops.cofreAtrasadoResposta = caso == "lugares_ocupados_cofre_atrasado_sem_instante";
        mundo.ops.cofreIndisponivel = caso == "cofre_indisponivel_segura";
        if (caso != "lugares_ocupados_com_instante") {
            // Coluna cifrada que sai entre k e k+1: com o gancho de hoje, o cofre é lido e a vida do anterior sai sem instante.
            produto = catalogoComColunaCifradaQueSai();
        }
        // Os dois lugares ocupados, por construção: é aí que o átomo lê agoraDoServidor (4.3, passo 4b).
        const mid::EstadoDoBanco estado{.precisaMigrar = true,
                                        .primeiro = mid::SituacaoDoLugar::Guardado,
                                        .segundo = mid::SituacaoDoLugar::Guardado};
        const auto lugares = mid::lugaresOcupados(produto, estado, 2,
                                                  mid::marcaDaLinha(marcaDoPrimeiro).value_or(std::nullopt),
                                                  mid::marcaDaLinha(marcaDoSegundo).value_or(std::nullopt),
                                                  mid::InstanteDoServidor{1000100}, mundo.ops);
        if (!lugares) {
            QCOMPARE(QString::fromStdString(lugares.error().codigo()), esperado);
            return;
        }
        const auto proxima = mid::lugarDaProximaTroca(lugares->primeiro, lugares->segundo);
        const QString texto = proxima ? QStringLiteral("nao_recusado")
                                      : QStringLiteral("%1@%2").arg(QString::fromStdString(proxima.error().erro.codigo()),
                                                                    proxima.error().venceEm
                                                                        ? QString::number(proxima.error().venceEm->segundosUtc)
                                                                        : QStringLiteral("sem"));
        QCOMPARE(texto, esperado);
        return;
    }
    const auto resultado = mid::migrarBanco(operacoes, produto, mid::ConfirmacaoDaMigracao::doUsuario(), observador);
    if (caso == "um_lugar_ocupado_segue") {
        QVERIFY2(mundo.ops.diario.join(QLatin1Char(' ')).startsWith(QStringLiteral("banco:conexao trava:base:travar trava:migrando:travar origem:migracoes origem:descrever estado:marca:primeiro temp:ler temp2:ler")),
                 "o diário deve começar pela conexão, as duas travas e as leituras do passo 4");
    }
    QCOMPARE(textoDaMigracao(resultado), esperado);
    if (caso != "um_lugar_ocupado_segue") {
        // Recusa e nada_a_migrar: o banco real não recebe arquivo, DDL nem sessão de escrita (item 9 da decisão).
        QVERIFY(!mundo.ops.diario.join(QLatin1Char(' ')).contains(QStringLiteral("arquivo:novo"))
                && !mundo.ops.diario.join(QLatin1Char(' ')).contains(QStringLiteral("ddl:"))
                && !mundo.ops.diario.join(QLatin1Char(' ')).contains(QStringLiteral("sessao:")));
    }
}

void TstMigracaoBanco::falhaEmCadaPassoDeixaOOriginal_data()
{
    QTest::addColumn<QByteArray>("passo");
    QTest::addColumn<QString>("esperado");
    QTest::newRow("sem_confirmacao") << QByteArray("sem_confirmacao") << QStringLiteral("migracao.sem_confirmacao");
    QTest::newRow("nome_reservado") << QByteArray("nome_reservado") << QStringLiteral("migracao.nome_reservado");
    QTest::newRow("trava_da_base") << QByteArray("trava_da_base") << QStringLiteral("teste.falha.travar:base");
    QTest::newRow("trava_da_migracao") << QByteArray("trava_da_migracao") << QStringLiteral("teste.falha.travar:migrando");
    QTest::newRow("estado") << QByteArray("estado") << QStringLiteral("teste.falha.temp:ler");
    QTest::newRow("catalogo_k") << QByteArray("catalogo_k") << QStringLiteral("copia.versao_fora_do_catalogo");
}

void TstMigracaoBanco::falhaEmCadaPassoDeixaOOriginal()
{
    QFETCH(QByteArray, passo);
    QFETCH(QString, esperado);
    Mundo mundo;
    mid::CatalogoDeCopia produto = mundo.catalogo;
    std::optional<mid::ConfirmacaoDaMigracao> confirmacao = mid::ConfirmacaoDaMigracao::doUsuario();
    if (passo == "sem_confirmacao") {
        confirmacao = std::nullopt;
    } else if (passo == "nome_reservado") {
        mundo.ops.conexao = QByteArray("notalivre_restauro");
    } else if (passo == "trava_da_base") {
        mundo.ops.falhas << QStringLiteral("travar:base");
    } else if (passo == "trava_da_migracao") {
        mundo.ops.falhas << QStringLiteral("travar:migrando");
    } else if (passo == "estado") {
        mundo.ops.falhas << QStringLiteral("temp:ler");
    } else if (passo == "catalogo_k") {
        for (mid::EntradaDeCopia& tabela : produto.tabelas) {
            tabela.catalogo.versaoInicial = 2;
        }
        realEmK1(mundo);
    }
    ObservadorFalso observador{mundo.ops};
    auto operacoes = mid::OperacoesDaMigracao{mundo.ops, mundo.ops, mundo.ops, mundo.ops, mundo.ops,
                                              mundo.ops, mundo.ops, mundo.ops};
    const auto resultado = mid::migrarBanco(operacoes, produto, confirmacao, observador);
    QCOMPARE(textoDaMigracao(resultado), esperado);
    QVERIFY(mundo.ops.travas.empty());
    QVERIFY(mundo.ops.arquivos.empty());
}

void TstMigracaoBanco::travasNaOrdemESoltasNoInverso_data()
{
    QTest::addColumn<QByteArray>("caso");
    QTest::addColumn<QString>("travas");
    QTest::addColumn<QString>("codigo");
    const QString ordem = QStringLiteral("trava:base:travar trava:migrando:travar trava:migrando:destravar trava:base:destravar");
    QTest::newRow("nada_a_migrar") << QByteArray("nada_a_migrar") << ordem << QStringLiteral("nada");
    QTest::newRow("segunda_trava_falha") << QByteArray("segunda_trava_falha")
                                         << QStringLiteral("trava:base:travar trava:base:destravar")
                                         << QStringLiteral("teste.falha.travar:migrando");
    QTest::newRow("estado_falha") << QByteArray("estado_falha") << ordem << QStringLiteral("teste.falha.temp:ler");
    QTest::newRow("estado_lanca") << QByteArray("estado_lanca") << ordem << QStringLiteral("lancou");
    QTest::newRow("soltura_falha_no_nada_a_migrar") << QByteArray("soltura_falha_no_nada_a_migrar") << ordem
                                                    << QStringLiteral("teste.falha.destravar:migrando");
    QTest::newRow("soltura_falha_com_erro_primario") << QByteArray("soltura_falha_com_erro_primario") << ordem
                                                     << QStringLiteral("teste.falha.temp:ler");
}

void TstMigracaoBanco::travasNaOrdemESoltasNoInverso()
{
    QFETCH(QByteArray, caso);
    QFETCH(QString, travas);
    QFETCH(QString, codigo);
    Mundo mundo;
    if (caso == "segunda_trava_falha") {
        mundo.ops.falhas << QStringLiteral("travar:migrando");
    } else if (caso == "estado_falha") {
        mundo.ops.falhas << QStringLiteral("temp:ler");
    } else if (caso == "estado_lanca") {
        mundo.ops.lancar << QStringLiteral("temp:ler");
    } else if (caso == "soltura_falha_no_nada_a_migrar") {
        mundo.ops.falhas << QStringLiteral("destravar:migrando");
    } else if (caso == "soltura_falha_com_erro_primario") {
        mundo.ops.falhas << QStringLiteral("temp:ler") << QStringLiteral("destravar:migrando");
    }
    ObservadorFalso observador{mundo.ops};
    auto operacoes = mid::OperacoesDaMigracao{mundo.ops, mundo.ops, mundo.ops, mundo.ops, mundo.ops,
                                              mundo.ops, mundo.ops, mundo.ops};
    if (caso == "estado_lanca") {
        bool lancou = false;
        try {
            static_cast<void>(mid::migrarBanco(operacoes, mundo.catalogo, mid::ConfirmacaoDaMigracao::doUsuario(), observador));
        } catch (const std::runtime_error& excecao) {
            lancou = QString::fromUtf8(excecao.what()) == QStringLiteral("lançou de propósito");
        }
        QCOMPARE(travasDo(mundo.ops.diario), travas);
        QVERIFY(lancou);
        QVERIFY(mundo.ops.travas.empty());
        return;
    }
    const auto resultado = mid::migrarBanco(operacoes, mundo.catalogo, mid::ConfirmacaoDaMigracao::doUsuario(), observador);
    QCOMPARE(travasDo(mundo.ops.diario), travas);
    QCOMPARE(textoDaMigracao(resultado), codigo);
    QVERIFY(mundo.ops.travas.empty());
}

QTEST_APPLESS_MAIN(TstMigracaoBanco)
#include "tst_migracao_banco.moc"
