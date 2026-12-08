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

#include <algorithm>
#include <span>
#include <stdexcept>

namespace {

// Texto do resultado da migração: "nada", "migrado", "migrado_retido" (sucesso com aviso, 6c3) ou o código da recusa.
QString textoDaMigracao(const std::expected<mid::ResultadoDaMigracao, mid::RecusaDaMigracao>& resultado)
{
    if (!resultado) {
        return QString::fromStdString(resultado.error().erro.codigo());
    }
    if (*resultado == mid::ResultadoDaMigracao::NadaAMigrar) {
        return QStringLiteral("nada");
    }
    if (*resultado == mid::ResultadoDaMigracao::MigradoComAnteriorRetido) {
        return QStringLiteral("migrado_retido");
    }
    return QStringLiteral("migrado");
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

// Operações da migração sobre o mundo falso (NL-3.1d, 6c1; frentes da pré-troca no 6c2). As partes seguintes acrescentam frentes só aqui.
mid::OperacoesDaMigracao operacoesDe(Mundo& mundo)
{
    return mid::OperacoesDaMigracao{mundo.ops, mundo.ops, mundo.ops, mundo.ops, mundo.ops, mundo.ops, mundo.ops,
                                    mundo.ops, mundo.ops, mundo.ops, mundo.ops, mundo.ops, mundo.ops};
}

// DROP do anterior com a tabela de itens sem o prefixo do lugar (NL-3.1d, 6c1; caso drop_do_anterior_sem_prefixo).
const sql::Ddl kApagarSemPrefixo[] = {sql::Ddl::de("DROP TABLE t_itens"), sql::Ddl::de("DROP TABLE nl_ant_nl_migracao"),
                                      sql::Ddl::de("DROP TABLE nl_ant_marca")};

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

// Colunas de t_itens com a coluna nova nota, da versão N em diante (6b2), e com o nome de tipo inteiro (mudança de tipo).
constexpr sql::ColunaCatalogo kColunasItensComNota[] = {{"id", sql::TipoColunaCopia::Inteiro},
                                                        {"nome", sql::TipoColunaCopia::Texto},
                                                        {"nota", sql::TipoColunaCopia::Texto}};
constexpr sql::ColunaCatalogo kColunasItensNomeInteiro[] = {{"id", sql::TipoColunaCopia::Inteiro},
                                                            {"nome", sql::TipoColunaCopia::Inteiro}};
constexpr int kAteAVersaoMaxima = 2147483647;

// Entrada de t_itens com as colunas dadas, na faixa de versões (6b2). A consulta é a da entrada fixa.
mid::EntradaDeCopia itensComColunas(std::span<const sql::ColunaCatalogo> colunas, int inicial, int final)
{
    mid::EntradaDeCopia entrada = entradaItens();
    entrada.catalogo.colunas = colunas;
    entrada.catalogo.versaoInicial = inicial;
    entrada.catalogo.versaoFinal = final;
    return entrada;
}

// Catálogo de k=1 e N=2: t_itens fica em 1..1 e cresce em 2..máx com a coluna nota, de padrão declarado (6b2).
mid::CatalogoDeCopia catalogoComNotaEmN()
{
    mid::CatalogoDeCopia produto = catalogoDeTeste();
    produto.tabelas[0].catalogo.versaoFinal = 1;
    produto.tabelas.insert(produto.tabelas.begin() + 1,
                           itensComColunas(std::span<const sql::ColunaCatalogo>(kColunasItensComNota), 2, kAteAVersaoMaxima));
    produto.padroesDasColunasNovas = {sql::PadraoDaColunaNova{"t_itens", "nota", sql::Valor(QByteArray("padrao"))}};
    return produto;
}

// Catálogo de k=1 e N=2 com o nome de t_itens trocado de texto para inteiro: a mudança de tipo não é suportada (6b2).
mid::CatalogoDeCopia catalogoComTipoTrocado()
{
    mid::CatalogoDeCopia produto = catalogoDeTeste();
    produto.tabelas[0].catalogo.versaoFinal = 1;
    produto.tabelas.insert(produto.tabelas.begin() + 1,
                           itensComColunas(std::span<const sql::ColunaCatalogo>(kColunasItensNomeInteiro), 2, kAteAVersaoMaxima));
    return produto;
}

// Tabela de nome dado no temporário montado pela falsa na migração para N, ou nulo se ela não existe (6b2).
Tabela* tabelaNoTemporario(std::vector<Tabela>& tabelas, const char* nome)
{
    const auto achada = std::find_if(tabelas.begin(), tabelas.end(),
                                     [nome](const Tabela& tabela) { return tabela.descricao.nome == QByteArray(nome); });
    return achada == tabelas.end() ? nullptr : &*achada;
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
    if (forma == "troca_fora_da_faixa") {
        return sql::Linhas{marcaLinha(dona, 1, 2, 253402300800, "copia_x", 1)};
    }
    if (forma == "troca_negativa") {
        return sql::Linhas{marcaLinha(dona, 1, 2, -1, "copia_x", 1)};
    }
    if (forma == "troca_no_teto") {
        return sql::Linhas{marcaLinha(dona, 1, 2, 253402300799, "copia_x", 1)};
    }
    if (forma == "troca_zero") {
        return sql::Linhas{marcaLinha(dona, 1, 2, 0, "copia_x", 1)};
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
    if (forma == "acima_do_teto") {
        return sql::Linhas{sql::Linha{sql::Valor(qint64{253402300800})}};
    }
    if (forma == "no_teto") {
        return sql::Linhas{sql::Linha{sql::Valor(qint64{253402300799})}};
    }
    if (forma == "zero") {
        return sql::Linhas{sql::Linha{sql::Valor(qint64{0})}};
    }
    if (forma == "fora_da_faixa") {
        return sql::Linhas{sql::Linha{sql::Valor(qint64{-1})}};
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

// Diário inteiro como texto, para conferir sequências (ponto:P1 ponto:P2 ...).
QString textoDoDiario(const QStringList& diario)
{
    return diario.join(QLatin1Char(' '));
}

// Real antes e depois da migração: mesmas tabelas, mesmo número de linhas e mesmos valores (o migrador não escreve nele).
bool mesmoReal(const std::vector<Tabela>& antes, const std::vector<Tabela>& depois)
{
    if (antes.size() != depois.size()) {
        return false;
    }
    for (std::size_t i = 0; i < antes.size(); ++i) {
        if (antes[i].descricao.nome != depois[i].descricao.nome || antes[i].linhas.size() != depois[i].linhas.size()) {
            return false;
        }
        for (qsizetype l = 0; l < antes[i].linhas.size(); ++l) {
            const Linha& a = antes[i].linhas.at(l);
            const Linha& b = depois[i].linhas.at(l);
            if (a.size() != b.size()) {
                return false;
            }
            for (qsizetype c = 0; c < a.size(); ++c) {
                if (!valoresIguais(a.at(c), b.at(c))) {
                    return false;
                }
            }
        }
    }
    return true;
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

    // Passo 5c (NL-3.1d, 6c1): sem literal do par, a recusa sai antes de qualquer cópia ou DDL.
    void trocaSemLiteralDoParRecusaAntesDaCopia();

    // Passo 5: catálogo da versão k.
    void catalogoDeCopiaDaVersao_data();
    void catalogoDeCopiaDaVersao();

    // Passo 6b1 (NL-3.1d, U2 e U3): a união das tabelas de todas as versões chega ao descarte da versão k.
    void descarteDaVersaoLevaAUniao_data();
    void descarteDaVersaoLevaAUniao();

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

    // Passo 6 (6a4): a geração usa o catálogo de k, na ordem das tabelas.
    void geracaoUsaOCatalogoDoNDoBanco_data();
    void geracaoUsaOCatalogoDoNDoBanco();
    // Passo 6 (6a4): o anterior conhecido no real fica fora da cópia.
    void anteriorConhecidoForaDaCopia_data();
    void anteriorConhecidoForaDaCopia();
    // Passo 8 (6a4): a C1 recusa o real que muda depois da geração (D1).
    void conferenciaAoVivoDivergenteNaoTroca_data();
    void conferenciaAoVivoDivergenteNaoTroca();
    // Passo 8 (6a4): a C1 confere o isolamento antes de qualquer leitura (D2).
    void conferenciaAoVivoForaDoRepeatableReadRecusada_data();
    void conferenciaAoVivoForaDoRepeatableReadRecusada();
    // Passo 8 (6a4): a C1 passa com o real igual à cópia e o fluxo segue até o passo 9.
    void conferenciaAoVivoIgualSegueAoPasso9();
    // Passo 9 e 10 (6b2): a migração para N e a preservação, na ordem P3, P4, migração, P5.
    void migracaoPreservaIdDeLinha_data();
    void migracaoPreservaIdDeLinha();
    void preservacaoDivergenteNaoTroca_data();
    void preservacaoDivergenteNaoTroca();
    void preservacaoLeORealNumaTransacaoNova();
    void estruturaDeNConferida_data();
    void estruturaDeNConferida();

    // Pré-troca (NL-3.1d, 6c2, passo 11): uma cópia, posse, marca ou real que mudou antes do RENAME recusa sem trocar nada.
    void copiaApagadaAntesDaTrocaNaoTroca();
    void copiaTrocadaAntesDaTrocaNaoTroca();
    void travaPerdidaAntesDaTrocaNaoTroca_data();
    void travaPerdidaAntesDaTrocaNaoTroca();
    void marcaDiferenteAntesDaTrocaNaoTroca_data();
    void marcaDiferenteAntesDaTrocaNaoTroca();
    void bancoRealTrocadoAntesDaTrocaNaoTroca_data();
    void bancoRealTrocadoAntesDaTrocaNaoTroca();
    // Pré-troca (6c2): a troca grava na marca do temporário os dados (dona, versões, nome do arquivo), um só registro.
    void dadosDaTrocaGravadosNaMarca();
    // Troca no real e pós-troca (NL-3.1d, 6c3, passos 12 a 14).
    void trocaUsaOLiteralDoPar_data();
    void trocaUsaOLiteralDoPar();
    void trocaDivergenteNaoApaga_data();
    void trocaDivergenteNaoApaga();
    void conferenciaPosTrocaDivergenteRetemOAnterior_data();
    void conferenciaPosTrocaDivergenteRetemOAnterior();
    void conferenciaPosTrocaAprovadaGravaOResultado();
    void leituraDoPosTrocaFalhaSemResultado();
    void erroNaTrocaReleOEstado_data();
    void erroNaTrocaReleOEstado();
    void descarteFalhaDepoisDaTrocaMantemOResultado_data();
    void descarteFalhaDepoisDaTrocaMantemOResultado();

    // Eventos de log da migração (NL-3.1d, 6c4, DA-3.1d.15): sem caminho, nome nem valor.
    void eventosSemCaminhoNomeOuValor_data();
    void eventosSemCaminhoNomeOuValor();
};

void TstMigracaoBanco::semConfirmacaoNaoMigra()
{
    Mundo mundo;
    ObservadorFalso observador{mundo.ops};
    auto operacoes = operacoesDe(mundo);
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
    auto operacoes = operacoesDe(mundo);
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
    QTest::newRow("troca_com_literal_errado") << QByteArray("troca_com_literal_errado") << QStringLiteral("copia.catalogo_invalido");
    QTest::newRow("anterior_com_pagina_errada") << QByteArray("anterior_com_pagina_errada")
                                                << QStringLiteral("copia.catalogo_invalido");
    QTest::newRow("drop_do_anterior_sem_prefixo") << QByteArray("drop_do_anterior_sem_prefixo")
                                                  << QStringLiteral("copia.catalogo_invalido");
    QTest::newRow("anterior_com_registro_a_mais") << QByteArray("anterior_com_registro_a_mais") << QStringLiteral("copia.catalogo_invalido");
    QTest::newRow("anterior_com_registro_a_menos") << QByteArray("anterior_com_registro_a_menos") << QStringLiteral("copia.catalogo_invalido");
    QTest::newRow("anterior_com_nome_fora_da_uniao") << QByteArray("anterior_com_nome_fora_da_uniao") << QStringLiteral("copia.catalogo_invalido");
    QTest::newRow("anterior_com_registro_duplicado") << QByteArray("anterior_com_registro_duplicado") << QStringLiteral("copia.catalogo_invalido");
    QTest::newRow("anterior_com_tabela_de_mesmo_prefixo") << QByteArray("anterior_com_tabela_de_mesmo_prefixo") << QStringLiteral("copia.catalogo_invalido");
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
    } else if (caso == "troca_com_literal_errado") {
        // O RENAME do lugar 1 e banco 1 com os pedaços fora de ordem: a conferência do passo 0 recusa antes de qualquer trava.
        produto.trocas[0].renomear = sql::Ddl::de("RENAME TABLE nl_migracao TO nl_ant_nl_migracao, t_itens TO nl_ant_t_itens, "
                                                  "notalivre_restauro.t_itens TO t_itens, notalivre_restauro.nl_migracao TO nl_migracao, "
                                                  "notalivre_restauro.nl_restauro_marca TO nl_ant_marca");
    } else if (caso == "anterior_com_pagina_errada") {
        // A página da t_itens no primeiro lugar lendo a tabela de migrações do anterior: a conferência por texto recusa.
        for (mid::PaginasDoAnterior& pagina : produto.paginasDoAnterior) {
            if (pagina.tabela == QByteArrayView("t_itens") && pagina.lugar == sql::LugarAnterior::Primeiro) {
                pagina.primeiraPagina = sql::Consulta::de("SELECT id, nome FROM nl_ant_nl_migracao ORDER BY id LIMIT 500");
            }
        }
    } else if (caso == "drop_do_anterior_sem_prefixo") {
        // O primeiro DROP do anterior da versão k sem o prefixo do lugar.
        produto.dropsDoAnterior[0].apagar = std::span<const sql::Ddl>(kApagarSemPrefixo);
    } else if (caso == "anterior_com_registro_a_mais") {
        // Cinco registros no lugar de quatro: o da t_itens no primeiro lugar, repetido no fim.
        produto.paginasDoAnterior.push_back(kPaginasDoAnterior[0]);
    } else if (caso == "anterior_com_registro_a_menos") {
        // Três registros no lugar de quatro: sai o da nl_migracao no segundo lugar.
        produto.paginasDoAnterior.pop_back();
    } else if (caso == "anterior_com_nome_fora_da_uniao") {
        // Quatro registros, mas o da t_itens no segundo lugar some e entra um de t_novos, que não está na união.
        produto.paginasDoAnterior[1] = kPaginasDasNovas[1];
    } else if (caso == "anterior_com_registro_duplicado") {
        // Quatro registros, e o da t_itens no primeiro lugar ocupa o lugar do que falta (o da t_itens no segundo).
        produto.paginasDoAnterior[1] = produto.paginasDoAnterior[0];
    } else if (caso == "anterior_com_tabela_de_mesmo_prefixo") {
        // As páginas da t_itens leem t_itens_extra, na entrada, e nl_ant_t_itens_extra ou nl_ant2_t_itens_extra, nos registros.
        // O nome da tabela e o do anterior continuam os da união: só o FROM casa por prefixo, e a conferência tem de recusar.
        sql::EntradaCatalogo& itens = produto.tabelas[0].catalogo;
        itens.primeiraPagina = sql::Consulta::de("SELECT id, nome FROM t_itens_extra ORDER BY id LIMIT 500");
        itens.proximaPagina = sql::Consulta::de("SELECT id, nome FROM t_itens_extra WHERE id > ? ORDER BY id LIMIT 500");
        produto.tabelasDoDescarte = produto.tabelas;
        for (mid::PaginasDoAnterior& pagina : produto.paginasDoAnterior) {
            if (pagina.tabela != QByteArrayView("t_itens")) {
                continue;
            }
            if (pagina.lugar == sql::LugarAnterior::Primeiro) {
                pagina.primeiraPagina = sql::Consulta::de("SELECT id, nome FROM nl_ant_t_itens_extra ORDER BY id LIMIT 500");
                pagina.proximaPagina = sql::Consulta::de("SELECT id, nome FROM nl_ant_t_itens_extra WHERE id > ? ORDER BY id LIMIT 500");
            } else {
                pagina.primeiraPagina = sql::Consulta::de("SELECT id, nome FROM nl_ant2_t_itens_extra ORDER BY id LIMIT 500");
                pagina.proximaPagina = sql::Consulta::de("SELECT id, nome FROM nl_ant2_t_itens_extra WHERE id > ? ORDER BY id LIMIT 500");
            }
        }
    } else if (caso == "produto_passa") {
        produto = mid::catalogoDoProduto(QByteArray("1.0.0"));
        mundo.ops.tabelaOrigem("nl_migracao")->linhas.clear();
    }
    ObservadorFalso observador{mundo.ops};
    auto operacoes = operacoesDe(mundo);
    const auto resultado = mid::migrarBanco(operacoes, produto, mid::ConfirmacaoDaMigracao::doUsuario(), observador);
    QCOMPARE(textoDaMigracao(resultado), codigo);
    if (caso != "produto_passa") {
        QVERIFY(mundo.ops.diario.isEmpty());
    } else {
        QCOMPARE(travasDo(mundo.ops.diario),
                 QStringLiteral("trava:base:travar trava:migrando:travar trava:migrando:destravar trava:base:destravar"));
    }
}

void TstMigracaoBanco::trocaSemLiteralDoParRecusaAntesDaCopia()
{
    Mundo mundo;
    realEmK1(mundo);
    mid::CatalogoDeCopia produto = mundo.catalogo;
    comTrocas(produto, conjuntoSemPar());
    ObservadorFalso observador{mundo.ops};
    auto operacoes = operacoesDe(mundo);
    const auto resultado = mid::migrarBanco(operacoes, produto, mid::ConfirmacaoDaMigracao::doUsuario(), observador);
    QCOMPARE(textoDaMigracao(resultado), QStringLiteral("copia.par_fora_do_catalogo"));
    QVERIFY(!mundo.ops.diario.contains(QStringLiteral("ponto:P1")));
    QVERIFY(mundo.ops.diario.filter(QStringLiteral("arquivo:novo")).isEmpty());
    QVERIFY(mundo.ops.diario.filter(QStringLiteral("ddl:")).isEmpty());
    QVERIFY(mundo.ops.travas.empty());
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

void TstMigracaoBanco::descarteDaVersaoLevaAUniao_data()
{
    QTest::addColumn<QByteArray>("caso");
    QTest::addColumn<QString>("esperado");
    QTest::newRow("nome_em_duas_faixas") << QByteArray("nome_em_duas_faixas") << QStringLiteral("t_itens nl_migracao");
    QTest::newRow("tabela_so_de_n") << QByteArray("tabela_so_de_n") << QStringLiteral("t_itens nl_migracao t_novos");
    QTest::newRow("literal_da_segunda_faixa_recusa") << QByteArray("literal_da_segunda_faixa_recusa")
                                                     << QStringLiteral("copia.catalogo_invalido");
}

// Passo 6b1 (NL-3.1d, U2 e U3): a versão k leva para o descarte a união das tabelas de todas as versões, um registro por nome.
void TstMigracaoBanco::descarteDaVersaoLevaAUniao()
{
    QFETCH(QByteArray, caso);
    QFETCH(QString, esperado);
    mid::CatalogoDeCopia produto = catalogoDeTeste();
    if (caso == "nome_em_duas_faixas") {
        // t_itens em 1..1 e em 2..máx: o nome sai uma vez no descarte, e não duas (dois DROP da mesma tabela seriam erro).
        produto.tabelas[0].catalogo.versaoFinal = 1;
        mid::EntradaDeCopia itensNaFaixaDois = entradaItens();
        itensNaFaixaDois.catalogo.versaoInicial = 2;
        produto.tabelas.insert(produto.tabelas.begin() + 1, itensNaFaixaDois);
    } else if (caso == "literal_da_segunda_faixa_recusa") {
        // Segunda faixa de t_itens com o DROP do segundo nome trocado para outro banco: a conferência dos literais recusa (S2).
        produto.tabelas[0].catalogo.versaoFinal = 1;
        mid::EntradaDeCopia itensNaFaixaDois = entradaItens();
        itensNaFaixaDois.catalogo.versaoInicial = 2;
        itensNaFaixaDois.apagarNoSegundo = sql::Ddl::de("DROP TABLE outro_banco.t_itens");
        produto.tabelas.insert(produto.tabelas.begin() + 1, itensNaFaixaDois);
    } else {
        // t_novos nasce na versão 2: fora da versão 1, mas o descarte da versão 1 tem de conhecê-la.
        mid::EntradaDeCopia novos = entradaNovos();
        novos.catalogo.versaoInicial = 2;
        produto.tabelas.push_back(novos);
    }
    const auto catalogoK = mid::catalogoDeCopiaDaVersao(produto, 1);
    QStringList nomes;
    if (catalogoK) {
        for (const mid::EntradaDeCopia& entrada : catalogoK->tabelasDoDescarte) {
            nomes.append(QString::fromUtf8(entrada.catalogo.tabela.toByteArray()));
        }
    }
    const QString obtido = catalogoK ? nomes.join(QStringLiteral(" ")) : QString::fromStdString(catalogoK.error().codigo());
    QCOMPARE(obtido, esperado);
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
    QTest::newRow("troca_fora_da_faixa") << QByteArray("troca_fora_da_faixa") << QStringLiteral("migracao.estado_inconsistente");
    QTest::newRow("troca_negativa") << QByteArray("troca_negativa") << QStringLiteral("migracao.estado_inconsistente");
    QTest::newRow("troca_no_teto") << QByteArray("troca_no_teto")
                                   << QStringLiteral("dona=notalivre_produto k=1 n=2 troca=253402300799 nome=copia_x resultado=aprovada");
    QTest::newRow("troca_zero") << QByteArray("troca_zero")
                                << QStringLiteral("dona=notalivre_produto k=1 n=2 troca=0 nome=copia_x resultado=aprovada");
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
    QTest::newRow("fora_da_faixa") << QByteArray("fora_da_faixa") << estranho;
    QTest::newRow("acima_do_teto") << QByteArray("acima_do_teto") << estranho;
    QTest::newRow("no_teto") << QByteArray("no_teto") << QStringLiteral("253402300799");
    QTest::newRow("zero") << QByteArray("zero") << QStringLiteral("0");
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
                                            << QStringLiteral("migrado");
    QTest::newRow("lugares_ocupados_com_instante") << QByteArray("lugares_ocupados_com_instante")
                                                   << QStringLiteral("migracao.lugares_ocupados@1172800");
    QTest::newRow("lugares_ocupados_cofre_atrasado_sem_instante")
        << QByteArray("lugares_ocupados_cofre_atrasado_sem_instante") << QStringLiteral("migracao.lugares_ocupados@sem");
    QTest::newRow("lugar_ocupado_sem_versao_anterior") << QByteArray("lugar_ocupado_sem_versao_anterior")
                                                       << QStringLiteral("migracao.estado_inconsistente");
    QTest::newRow("cofre_indisponivel_segura") << QByteArray("cofre_indisponivel_segura")
                                               << QStringLiteral("migracao.lugares_ocupados@sem");
    QTest::newRow("um_lugar_ocupado_nao_le_o_agora") << QByteArray("um_lugar_ocupado_nao_le_o_agora")
                                                     << QStringLiteral("migrado");
}

void TstMigracaoBanco::estadoDeAntesDecideAntesDaCopia()
{
    QFETCH(QByteArray, caso);
    QFETCH(QString, esperado);
    Mundo mundo;
    ObservadorFalso observador{mundo.ops};
    auto operacoes = operacoesDe(mundo);
    mid::CatalogoDeCopia produto = mundo.catalogo;
    if (caso == "schema_mais_novo") {
        mundo.ops.tabelaOrigem("nl_migracao")->linhas.push_back(linhaMigracao(3, "tres", 'C', "2026-11-27 10:00:00.000000", 1));
    } else if (caso == "anterior_alheio") {
        mundo.ops.origem.push_back(Tabela{tabelaBanco("nl_ant_x", {colunaBanco("id", "int")}), sql::Linhas{}});
    } else if (caso == "estado_inconsistente") {
        mundo.ops.origem.push_back(Tabela{renomeada(tabelaMarcaBanco(), "nl_ant_marca"), sql::Linhas{}});
    } else if (caso == "um_lugar_ocupado_segue" || caso == "um_lugar_ocupado_nao_le_o_agora") {
        // Real em k=2 (duas migrações na origem) e N=3: o fluxo segue até o passo 4 e para no esboço do passo seguinte.
        sql::Migracao tres;
        tres.versao = 3;
        tres.descricao = QStringLiteral("tres");
        tres.checksum = checksumDe('C');
        produto.migracoes.push_back(tres);
        mundo.ops.migracoesDoBinario = produto.migracoes;
        comTrocas(produto, conjuntoDoPar(sql::ParVersoes{2, 3}, false));
        mundo.ops.origem.push_back(Tabela{renomeada(tabelaItensBanco(), "nl_ant_t_itens"), sql::Linhas{}});
        mundo.ops.origem.push_back(Tabela{renomeada(tabelaMigracaoBanco(), "nl_ant_nl_migracao"), sql::Linhas{}});
        mundo.ops.origem.push_back(Tabela{renomeada(tabelaMarcaBanco(), "nl_ant_marca"), sql::Linhas{}});
        mundo.ops.marcaPrimeiro = sql::Linhas{marcaLinha("notalivre_produto", 1, 2, 1000000, "copia_x", 1)};
    }
    if (caso == "lugares_ocupados_com_instante" || caso == "lugares_ocupados_cofre_atrasado_sem_instante"
        || caso == "cofre_indisponivel_segura" || caso == "lugar_ocupado_sem_versao_anterior") {
        // Primeiro lugar sem versão anterior (k nulo): o átomo deve recusar, não usar o instante.
        const sql::Linhas marcaDoPrimeiro = caso == "lugar_ocupado_sem_versao_anterior"
            ? sql::Linhas{sql::Linha{sql::Valor(QByteArray("notalivre_produto")), nulo(), sql::Valor(qint64{2}),
                                     sql::Valor(qint64{1000000}), sql::Valor(QByteArray("copia_x")), sql::Valor(qint64{1})}}
            : sql::Linhas{marcaLinha("notalivre_produto", 1, 2, 1000000, "copia_x", 1)};
        const sql::Linhas marcaDoSegundo{marcaLinha("notalivre_produto", 1, 2, 1000050, "copia_x", 1)};
        mundo.ops.marcaPrimeiro = marcaDoPrimeiro;
        mundo.ops.marcaSegundo = marcaDoSegundo;
        mundo.ops.agoraSegundosUtc = 1000100;
        mundo.ops.cofreAtrasadoResposta = caso == "lugares_ocupados_cofre_atrasado_sem_instante"
            || caso == "lugar_ocupado_sem_versao_anterior";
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
    if (caso == "um_lugar_ocupado_nao_le_o_agora") {
        mundo.ops.falhas << QStringLiteral("estado:agora");
    }
    const auto resultado = mid::migrarBanco(operacoes, produto, mid::ConfirmacaoDaMigracao::doUsuario(), observador);
    if (caso == "um_lugar_ocupado_nao_le_o_agora") {
        QVERIFY2(!mundo.ops.diario.contains(QStringLiteral("estado:agora")), "um lugar livre não lê o agora do servidor (4b)");
    }
    if (caso == "um_lugar_ocupado_segue") {
        QVERIFY2(mundo.ops.diario.join(QLatin1Char(' ')).startsWith(QStringLiteral("banco:conexao trava:base:travar trava:migrando:travar origem:migracoes origem:descrever estado:marca:primeiro temp:ler temp2:ler")),
                 "o diário deve começar pela conexão, as duas travas e as leituras do passo 4");
    }
    QCOMPARE(textoDaMigracao(resultado), esperado);
    if (!caso.startsWith("um_lugar_ocupado")) {
        // Recusa e nada_a_migrar: o banco real não recebe arquivo, DDL nem sessão de escrita (item 9 da decisão).
        QVERIFY(!mundo.ops.diario.join(QLatin1Char(' ')).contains(QStringLiteral("arquivo:novo"))
                && !mundo.ops.diario.join(QLatin1Char(' ')).contains(QStringLiteral("ddl:"))
                && !mundo.ops.diario.join(QLatin1Char(' ')).contains(QStringLiteral("sessao:")));
    }
    if (caso == "nada_a_migrar") {
        // Nada a migrar não registra evento (NL-3.1d, 6c4, DA-3.1d.15): a lista de eventos fica vazia.
        QVERIFY2(mundo.ops.eventos.isEmpty(), "nada a migrar não registra evento");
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
    QTest::newRow("geracao") << QByteArray("geracao") << QStringLiteral("teste.falha.origem:pagina");
    QTest::newRow("restauracao") << QByteArray("restauracao") << QStringLiteral("teste.falha.sessao:inserir");
    QTest::newRow("prova") << QByteArray("prova") << QStringLiteral("teste.falha.leitura:abrir");
    QTest::newRow("conferencia_ao_vivo") << QByteArray("conferencia_ao_vivo") << QStringLiteral("teste.falha.origem:isolamento");
    QTest::newRow("migracao_do_temporario") << QByteArray("migracao_do_temporario") << QStringLiteral("teste.falha.sessao:migrar");
    QTest::newRow("preservacao") << QByteArray("preservacao") << QStringLiteral("teste.falha.origem:pagina");
    QTest::newRow("gravacao_da_troca") << QByteArray("gravacao_da_troca") << QStringLiteral("teste.falha.troca:gravar");
    QTest::newRow("troca") << QByteArray("troca") << QStringLiteral("teste.falha.real:troca");   // 6c3: falha antes do efeito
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
        comTrocas(produto, conjuntoSemPar());
    } else if (passo == "geracao") {
        mundo.ops.falhas << QStringLiteral("origem:pagina");
        realEmK1(mundo);
    } else if (passo == "restauracao") {
        mundo.ops.falhas << QStringLiteral("sessao:inserir");
        realEmK1(mundo);
    } else if (passo == "prova") {
        mundo.ops.falhas << QStringLiteral("leitura:abrir");
        realEmK1(mundo);
    } else if (passo == "conferencia_ao_vivo") {
        mundo.ops.trocaIsolamentoNaLeitura = 2;   // a geração lê o isolamento; a C1 é a segunda leitura
        mundo.ops.isolamentoFalhaNaTroca = true;
        realEmK1(mundo);
    } else if (passo == "migracao_do_temporario") {
        mundo.ops.migracaoFalhaNaChamada = 2;   // a segunda chamada de migrarAsPrimeiras é a do passo 9
        realEmK1(mundo);
    } else if (passo == "preservacao") {
        realEmK1(mundo);
    } else if (passo == "gravacao_da_troca") {
        mundo.ops.falhas << QStringLiteral("troca:gravar");   // a pré-troca grava os dados da troca na marca (6c2)
        realEmK1(mundo);
    } else if (passo == "troca") {
        mundo.ops.falhas << QStringLiteral("real:troca");     // a troca falha antes do RENAME fazer efeito (6c3)
        realEmK1(mundo);
    }
    const std::vector<Tabela> antes = mundo.ops.origem;
    ObservadorFalso observador{mundo.ops};
    if (passo == "preservacao") {
        observador.mudaEm = mid::PontoDaMigracao::P5;
        observador.mudanca = [](FalsaOperacoes& ops) { ops.falhas << QStringLiteral("origem:pagina"); };
    }
    auto operacoes = operacoesDe(mundo);
    const auto resultado = mid::migrarBanco(operacoes, produto, confirmacao, observador);
    QCOMPARE(textoDaMigracao(resultado), esperado);
    QVERIFY(mundo.ops.travas.empty());
    // A cópia publicada fica (Fase 5): só a geração, que falha antes de publicar, não deixa arquivo.
    const bool copiaPublicada = passo == "restauracao" || passo == "prova" || passo == "conferencia_ao_vivo"
                                || passo == "migracao_do_temporario" || passo == "preservacao"
                                || passo == "gravacao_da_troca" || passo == "troca";
    QCOMPARE(!mundo.ops.arquivos.empty(), copiaPublicada);
    QVERIFY(mundo.ops.nomesTemp().isEmpty());
    QVERIFY(!mundo.ops.temp2 || mundo.ops.temp2->tabelas.empty());
    QVERIFY(mesmoReal(antes, mundo.ops.origem));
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
    QTest::newRow("soltura_da_base_lanca_na_geracao") << QByteArray("soltura_da_base_lanca_na_geracao")
        << QStringLiteral("trava:base:travar trava:migrando:travar trava:base:travar trava:base:destravar trava:migrando:destravar trava:base:destravar")
        << QStringLiteral("lancou");
    QTest::newRow("travar_migrando_lanca") << QByteArray("travar_migrando_lanca")
        << QStringLiteral("trava:base:travar trava:base:destravar") << QStringLiteral("lancou");
    QTest::newRow("soltura_de_migrando_lanca") << QByteArray("soltura_de_migrando_lanca") << ordem
        << QStringLiteral("lancou");
    QTest::newRow("preservacao_lanca") << QByteArray("preservacao_lanca")
        << QStringLiteral("trava:base:travar trava:migrando:travar trava:base:travar trava:base:destravar trava:base:travar trava:restauro:travar trava:base:destravar trava:restauro:destravar trava:migrando:destravar trava:base:destravar")
        << QStringLiteral("lancou");
    // Pré-troca (6c2): lança na posse da base, depois da preservação; as travas saem como na preservação.
    QTest::newRow("pre_troca_lanca") << QByteArray("pre_troca_lanca")
        << QStringLiteral("trava:base:travar trava:migrando:travar trava:base:travar trava:base:destravar trava:base:travar trava:restauro:travar trava:base:destravar trava:restauro:destravar trava:migrando:destravar trava:base:destravar")
        << QStringLiteral("lancou");
    // Troca (6c3): lança em real:troca, depois da conferência de antes do RENAME; entre a pré-troca e o lançamento não há
    // evento de trava, então a sequência é a da pré-troca.
    QTest::newRow("troca_lanca") << QByteArray("troca_lanca")
        << QStringLiteral("trava:base:travar trava:migrando:travar trava:base:travar trava:base:destravar trava:base:travar trava:restauro:travar trava:base:destravar trava:restauro:destravar trava:migrando:destravar trava:base:destravar")
        << QStringLiteral("lancou");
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
    } else if (caso == "soltura_da_base_lanca_na_geracao") {
        mundo.ops.lancar << QStringLiteral("destravar:base");
        realEmK1(mundo);   // k < N: o fluxo chega à geração (passo 6)
    } else if (caso == "travar_migrando_lanca") {
        mundo.ops.lancar << QStringLiteral("travar:migrando");
    } else if (caso == "soltura_de_migrando_lanca") {
        mundo.ops.lancar << QStringLiteral("destravar:migrando");
    } else if (caso == "preservacao_lanca") {
        realEmK1(mundo);   // k < N: o fluxo chega à preservação (passo 10)
    } else if (caso == "pre_troca_lanca") {
        mundo.ops.lancar << QStringLiteral("posse:base");   // a pré-troca toma a posse da base depois da preservação (6c2)
        realEmK1(mundo);
    } else if (caso == "troca_lanca") {
        mundo.ops.lancar << QStringLiteral("real:troca");   // a troca lança depois da conferência de antes do RENAME (6c3)
        realEmK1(mundo);
    }
    ObservadorFalso observador{mundo.ops};
    if (caso == "preservacao_lanca") {
        observador.mudaEm = mid::PontoDaMigracao::P5;
        observador.mudanca = [](FalsaOperacoes& ops) { ops.lancar << QStringLiteral("origem:pagina"); };
    }
    auto operacoes = operacoesDe(mundo);
    const bool lanca = caso == "estado_lanca" || caso == "soltura_da_base_lanca_na_geracao"
                       || caso == "travar_migrando_lanca" || caso == "soltura_de_migrando_lanca"
                       || caso == "preservacao_lanca" || caso == "pre_troca_lanca" || caso == "troca_lanca";
    if (lanca) {
        bool lancou = false;
        try {
            static_cast<void>(mid::migrarBanco(operacoes, mundo.catalogo, mid::ConfirmacaoDaMigracao::doUsuario(), observador));
        } catch (const std::runtime_error& excecao) {
            lancou = QString::fromUtf8(excecao.what()) == QStringLiteral("lançou de propósito");
        }
        QVERIFY(lancou);
        QCOMPARE(travasDo(mundo.ops.diario), travas);
        QVERIFY(mundo.ops.travas.empty());
        return;
    }
    const auto resultado = mid::migrarBanco(operacoes, mundo.catalogo, mid::ConfirmacaoDaMigracao::doUsuario(), observador);
    QCOMPARE(travasDo(mundo.ops.diario), travas);
    QCOMPARE(textoDaMigracao(resultado), codigo);
    QVERIFY(mundo.ops.travas.empty());
}

void TstMigracaoBanco::geracaoUsaOCatalogoDoNDoBanco_data()
{
    QTest::addColumn<QByteArray>("caso");
    QTest::addColumn<int>("k");
    QTest::newRow("k1_de_n2") << QByteArray("k1_de_n2") << 1;
    QTest::newRow("k2_de_n3") << QByteArray("k2_de_n3") << 2;
}

void TstMigracaoBanco::geracaoUsaOCatalogoDoNDoBanco()
{
    QFETCH(QByteArray, caso);
    QFETCH(int, k);
    Mundo mundo;
    mid::CatalogoDeCopia produto = mundo.catalogo;
    // Passo 9 (6b2, decisão 6): a segunda chamada monta t_novos vazia no N do temporário, para a estrutura de N conferir.
    mundo.ops.alterarNaMigracaoParaN = [](std::vector<Tabela>& tabelas) {
        tabelas.push_back(Tabela{renomeada(tabelaItensBanco(), "t_novos"), Linhas{}});
    };
    if (caso == "k1_de_n2") {
        realEmK1(mundo);
    } else {
        sql::Migracao tres;
        tres.versao = 3;
        tres.descricao = QStringLiteral("tres");
        tres.checksum = checksumDe('C');
        produto.migracoes.push_back(tres);
        mundo.ops.migracoesDoBinario = produto.migracoes;
    }
    // Tabela que só nasce em k+1: não pode entrar na cópia de k. Os literais de DROP são os dela (6b1, união do descarte).
    mid::EntradaDeCopia novos = entradaNovos();
    novos.catalogo.versaoInicial = k + 1;
    produto.tabelas.push_back(novos);
    comTrocas(produto, conjuntoDoPar(sql::ParVersoes{k, k + 1}, true));
    ObservadorFalso observador{mundo.ops};
    auto operacoes = operacoesDe(mundo);
    const auto resultado = mid::migrarBanco(operacoes, produto, mid::ConfirmacaoDaMigracao::doUsuario(), observador);
    // As seções da geração são as tabelas de cat(k), na ordem: as páginas lidas, sem repetir a tabela seguida.
    // Só a geração: as páginas lidas antes de P2 (a restauração não entra aqui).
    const qsizetype fimDaGeracao = mundo.ops.diario.indexOf(QStringLiteral("ponto:P2"));
    const QStringList daGeracao = fimDaGeracao < 0 ? mundo.ops.diario : mundo.ops.diario.mid(0, fimDaGeracao);
    QStringList secoes;
    for (const QString& evento : daGeracao) {
        if (evento.startsWith(QStringLiteral("origem:pagina:"))) {
            const QString tabela = evento.mid(14).section(QLatin1Char('@'), 0, 0);
            if (secoes.isEmpty() || secoes.last() != tabela) {
                secoes << tabela;
            }
        }
    }
    QCOMPARE(secoes.join(QLatin1Char(' ')), QStringLiteral("t_itens nl_migracao"));
    // A restauração leva a cópia de k: uma passagem de sessao:migrar:<k>, com o k da versão.
    QCOMPARE(mundo.ops.diario.count(QStringLiteral("sessao:migrar:%1").arg(k)), qsizetype{1});
    QCOMPARE(textoDaMigracao(resultado), QStringLiteral("migrado"));
}

void TstMigracaoBanco::anteriorConhecidoForaDaCopia_data()
{
    QTest::addColumn<QByteArray>("caso");
    QTest::newRow("primeiro_lugar") << QByteArray("primeiro_lugar");
    QTest::newRow("segundo_lugar") << QByteArray("segundo_lugar");
}

void TstMigracaoBanco::anteriorConhecidoForaDaCopia()
{
    QFETCH(QByteArray, caso);
    Mundo mundo;
    mid::CatalogoDeCopia produto = mundo.catalogo;
    sql::Migracao tres;
    tres.versao = 3;
    tres.descricao = QStringLiteral("tres");
    tres.checksum = checksumDe('C');
    produto.migracoes.push_back(tres);
    mundo.ops.migracoesDoBinario = produto.migracoes;
    comTrocas(produto, conjuntoDoPar(sql::ParVersoes{2, 3}, false));
    const bool primeiro = caso == "primeiro_lugar";
    const char* itens = primeiro ? "nl_ant_t_itens" : "nl_ant2_t_itens";
    const char* migracoes = primeiro ? "nl_ant_nl_migracao" : "nl_ant2_nl_migracao";
    const char* marca = primeiro ? "nl_ant_marca" : "nl_ant2_marca";
    const sql::Linhas marcaDoAnterior{marcaLinha("notalivre_produto", 1, 2, 1000000, "copia_x", 1)};
    mundo.ops.origem.push_back(Tabela{renomeada(tabelaItensBanco(), itens),
                                      sql::Linhas{linhaItem(1, "alfa"), linhaItem(2, "beta"), linhaItem(3, "gama")}});
    mundo.ops.origem.push_back(Tabela{renomeada(tabelaMigracaoBanco(), migracoes),
                                      sql::Linhas{linhaMigracao(1, "um", 'A', "2026-11-27 10:00:00.000000", 1)}});
    mundo.ops.origem.push_back(Tabela{renomeada(tabelaMarcaBanco(), marca), marcaDoAnterior});
    if (primeiro) {
        mundo.ops.marcaPrimeiro = marcaDoAnterior;
    } else {
        mundo.ops.marcaSegundo = marcaDoAnterior;
    }
    ObservadorFalso observador{mundo.ops};
    auto operacoes = operacoesDe(mundo);
    const auto resultado = mid::migrarBanco(operacoes, produto, mid::ConfirmacaoDaMigracao::doUsuario(), observador);
    // A geração passa e a C1 passa: P1, P2 e P3 em ordem, e a cópia não leva a seção do anterior.
    const qsizetype p1 = mundo.ops.diario.indexOf(QStringLiteral("ponto:P1"));
    const qsizetype p2 = mundo.ops.diario.indexOf(QStringLiteral("ponto:P2"));
    const qsizetype p3 = mundo.ops.diario.indexOf(QStringLiteral("ponto:P3"));
    QVERIFY2(p1 >= 0 && p1 < p2 && p2 < p3, "os pontos P1, P2 e P3 devem chegar em ordem");
    const QStringList& diario = mundo.ops.diario;   // desvio declarado: referência local, o bloco do CTO usa o nome diario
    const qsizetype p6 = diario.indexOf(QStringLiteral("ponto:P6"));
    const QStringList antes = diario.mid(0, p6 < 0 ? diario.size() : p6);
    const QStringList depois = p6 < 0 ? QStringList{} : diario.mid(p6);
    QVERIFY2(!textoDoDiario(antes).contains(QStringLiteral("origem:pagina:nl_ant")), "a cópia e o fluxo antes da troca não leem nenhum anterior");
    const QString conhecido = QString::fromLatin1(QTest::currentDataTag()) == QLatin1String("primeiro_lugar") ? QStringLiteral("origem:pagina:nl_ant_") : QStringLiteral("origem:pagina:nl_ant2_");
    QVERIFY2(!textoDoDiario(depois).contains(conhecido), "a pós-troca lê só o anterior desta troca, nunca o que já estava guardado");
    QCOMPARE(textoDaMigracao(resultado), QStringLiteral("migrado"));
}

void TstMigracaoBanco::conferenciaAoVivoDivergenteNaoTroca_data()
{
    QTest::addColumn<QByteArray>("caso");
    QTest::newRow("valor_alterado") << QByteArray("valor_alterado");
    QTest::newRow("linha_a_mais_no_real") << QByteArray("linha_a_mais_no_real");
    QTest::newRow("linha_a_menos_no_real") << QByteArray("linha_a_menos_no_real");
    QTest::newRow("estrutura_divergente") << QByteArray("estrutura_divergente");
}

void TstMigracaoBanco::conferenciaAoVivoDivergenteNaoTroca()
{
    QFETCH(QByteArray, caso);
    Mundo mundo;
    realEmK1(mundo);
    ObservadorFalso observador{mundo.ops};
    // O real muda em P3, depois da geração e da prova: a C1 é quem recusa (5.5 item 4).
    observador.mudaEm = mid::PontoDaMigracao::P3;
    if (caso == "valor_alterado") {
        observador.mudanca = [](FalsaOperacoes& ops) { ops.tabelaOrigem("t_itens")->linhas[0] = linhaItem(1, "trocada"); };
    } else if (caso == "linha_a_mais_no_real") {
        observador.mudanca = [](FalsaOperacoes& ops) { ops.tabelaOrigem("t_itens")->linhas.append(linhaItem(4, "delta")); };
    } else if (caso == "linha_a_menos_no_real") {
        observador.mudanca = [](FalsaOperacoes& ops) { ops.tabelaOrigem("t_itens")->linhas.removeLast(); };
    } else {
        observador.mudanca = [](FalsaOperacoes& ops) {
            ops.tabelaOrigem("t_itens")->descricao.colunas.push_back(colunaBanco("extra", "int(11)"));
        };
    }
    auto operacoes = operacoesDe(mundo);
    const auto resultado = mid::migrarBanco(operacoes, mundo.catalogo, mid::ConfirmacaoDaMigracao::doUsuario(), observador);
    QCOMPARE(textoDaMigracao(resultado), QStringLiteral("migracao.conferencia_ao_vivo_divergente"));
    QVERIFY(mundo.ops.nomesTemp().isEmpty());
    QVERIFY(!mundo.ops.temp2 || mundo.ops.temp2->tabelas.empty());
    QVERIFY(mundo.ops.travas.empty());
    for (const QString& evento : mundo.ops.diario) {
        QVERIFY2(!(evento.startsWith(QStringLiteral("ddl:")) && evento.contains(QStringLiteral("notalivre_produto"))),
                 "nenhum DDL no banco real");
    }
}

void TstMigracaoBanco::conferenciaAoVivoForaDoRepeatableReadRecusada_data()
{
    QTest::addColumn<QByteArray>("caso");
    QTest::addColumn<QString>("esperado");
    QTest::newRow("read_committed") << QByteArray("read_committed") << QStringLiteral("copia.isolamento_inadequado");
    QTest::newRow("isolamento_falha") << QByteArray("isolamento_falha") << QStringLiteral("teste.falha.origem:isolamento");
}

void TstMigracaoBanco::conferenciaAoVivoForaDoRepeatableReadRecusada()
{
    QFETCH(QByteArray, caso);
    QFETCH(QString, esperado);
    Mundo mundo;
    realEmK1(mundo);
    mundo.ops.trocaIsolamentoNaLeitura = 2;   // a geração lê o isolamento; a C1 é a segunda leitura
    mundo.ops.isolamentoFalhaNaTroca = caso == "isolamento_falha";
    ObservadorFalso observador{mundo.ops};
    auto operacoes = operacoesDe(mundo);
    const auto resultado = mid::migrarBanco(operacoes, mundo.catalogo, mid::ConfirmacaoDaMigracao::doUsuario(), observador);
    // Primeira asserção (ressalva 14 do CISO): depois de P3, o isolamento é lido antes de qualquer página, e os dois existem.
    const qsizetype indiceP3 = mundo.ops.diario.indexOf(QStringLiteral("ponto:P3"));
    const QStringList depois = indiceP3 < 0 ? QStringList{} : mundo.ops.diario.mid(indiceP3 + 1);
    const qsizetype iso = depois.indexOf(QStringLiteral("origem:isolamento"));
    qsizetype primeiraPagina = -1;
    for (qsizetype i = 0; i < depois.size(); ++i) {
        if (depois.at(i).startsWith(QStringLiteral("origem:pagina:")) || depois.at(i).startsWith(QStringLiteral("leitura:pagina:"))) {
            primeiraPagina = i;
            break;
        }
    }
    QVERIFY2(iso >= 0 && (primeiraPagina < 0 || iso < primeiraPagina),
             "a C1 lê o isolamento antes de qualquer página (D2)");
    QCOMPARE(textoDaMigracao(resultado), esperado);
}

void TstMigracaoBanco::conferenciaAoVivoIgualSegueAoPasso9()
{
    Mundo mundo;
    realEmK1(mundo);
    ObservadorFalso observador{mundo.ops};
    auto operacoes = operacoesDe(mundo);
    const auto resultado = mid::migrarBanco(operacoes, mundo.catalogo, mid::ConfirmacaoDaMigracao::doUsuario(), observador);
    // Primeira asserção (6b2): depois da C1 (P3), o passo 9 chega com P4 e a migração do temporário para N (sessao:migrar:2).
    const qsizetype p3Igual = mundo.ops.diario.indexOf(QStringLiteral("ponto:P3"));
    const qsizetype p4 = mundo.ops.diario.indexOf(QStringLiteral("ponto:P4"));
    const qsizetype migrarN = mundo.ops.diario.indexOf(QStringLiteral("sessao:migrar:2"));
    QVERIFY2(p3Igual >= 0 && p4 > p3Igual && migrarN > p4, "P4 e a migração para N vêm depois da C1 (passo 9)");
    // A C1 passa com o real igual à cópia: P1, P2 e P3 em ordem; o fluxo para em nao_implementado (o 6b ainda não existe).
    const qsizetype p1 = mundo.ops.diario.indexOf(QStringLiteral("ponto:P1"));
    const qsizetype p2 = mundo.ops.diario.indexOf(QStringLiteral("ponto:P2"));
    const qsizetype p3 = mundo.ops.diario.indexOf(QStringLiteral("ponto:P3"));
    QVERIFY2(p1 >= 0 && p1 < p2 && p2 < p3, "os pontos P1, P2 e P3 devem chegar em ordem");
    QCOMPARE(textoDaMigracao(resultado), QStringLiteral("migrado"));
    QVERIFY(mundo.ops.travas.empty());
    QVERIFY(mundo.ops.nomesTemp().isEmpty());
}

void TstMigracaoBanco::migracaoPreservaIdDeLinha_data()
{
    QTest::addColumn<QByteArray>("caso");
    QTest::newRow("k1_para_n2") << QByteArray("k1_para_n2");
    QTest::newRow("coluna_nova_com_padrao") << QByteArray("coluna_nova_com_padrao");
    QTest::newRow("tabela_nova_vazia") << QByteArray("tabela_nova_vazia");
}

// Passos 9 e 10 (NL-3.1d, 6b2): a migração para N vem depois da C1 e antes da preservação, nessa ordem.
void TstMigracaoBanco::migracaoPreservaIdDeLinha()
{
    QFETCH(QByteArray, caso);
    Mundo mundo;
    realEmK1(mundo);
    mid::CatalogoDeCopia produto = mundo.catalogo;
    if (caso == "coluna_nova_com_padrao") {
        produto = catalogoComNotaEmN();
        mundo.ops.alterarNaMigracaoParaN = [](std::vector<Tabela>& tabelas) {
            if (Tabela* itens = tabelaNoTemporario(tabelas, "t_itens"); itens != nullptr) {
                itens->descricao.colunas.push_back(colunaBanco("nota", "varchar(120)", "utf8mb4", "utf8mb4_bin"));
                for (Linha& linha : itens->linhas) {
                    linha.append(sql::Valor(QByteArray("padrao")));
                }
            }
        };
    } else if (caso == "tabela_nova_vazia") {
        mid::EntradaDeCopia novos = entradaNovos();
        novos.catalogo.versaoInicial = 2;
        produto.tabelas.push_back(novos);
        comTrocas(produto, conjuntoDoPar(sql::ParVersoes{1, 2}, true));
        mundo.ops.alterarNaMigracaoParaN = [](std::vector<Tabela>& tabelas) {
            tabelas.push_back(Tabela{renomeada(tabelaItensBanco(), "t_novos"), Linhas{}});
        };
    }
    ObservadorFalso observador{mundo.ops};
    auto operacoes = operacoesDe(mundo);
    const auto resultado = mid::migrarBanco(operacoes, produto, mid::ConfirmacaoDaMigracao::doUsuario(), observador);
    // Primeira asserção (6b2): P3, depois P4 e a migração para N (sessao:migrar:2), e só então P5, a preservação.
    const QStringList diario = mundo.ops.diario;
    const qsizetype p3 = diario.indexOf(QStringLiteral("ponto:P3"));
    const qsizetype p4 = diario.indexOf(QStringLiteral("ponto:P4"));
    const qsizetype migrarN = diario.lastIndexOf(QStringLiteral("sessao:migrar:2"));
    const qsizetype p5 = diario.indexOf(QStringLiteral("ponto:P5"));
    QVERIFY2(p3 >= 0 && p3 < p4 && p4 < migrarN && migrarN < p5,
             "P3, P4, a migração para N e P5 devem chegar nessa ordem");
    QCOMPARE(textoDaMigracao(resultado), QStringLiteral("migrado"));
    QVERIFY(mundo.ops.nomesTemp().isEmpty());
    QVERIFY(mundo.ops.travas.empty());
}

void TstMigracaoBanco::preservacaoDivergenteNaoTroca_data()
{
    QTest::addColumn<QByteArray>("caso");
    QTest::addColumn<QString>("esperado");
    const QString divergente = QStringLiteral("migracao.preservacao_divergente");
    QTest::newRow("valor_alterado") << QByteArray("valor_alterado") << divergente;
    QTest::newRow("linha_a_menos") << QByteArray("linha_a_menos") << divergente;
    QTest::newRow("linha_a_mais") << QByteArray("linha_a_mais") << divergente;
    QTest::newRow("coluna_nova_fora_do_padrao") << QByteArray("coluna_nova_fora_do_padrao") << divergente;
    QTest::newRow("tabela_nova_com_linha") << QByteArray("tabela_nova_com_linha") << divergente;
    QTest::newRow("nl_migracao_linha_antiga_mudada") << QByteArray("nl_migracao_linha_antiga_mudada") << divergente;
    QTest::newRow("mudanca_de_tipo") << QByteArray("mudanca_de_tipo") << QStringLiteral("migracao.mudanca_nao_suportada");
}

// Passos 9 e 10 (NL-3.1d, 6b2, DA-3.1d.6): cada divergência do temporário para N recusa, e nada é trocado.
void TstMigracaoBanco::preservacaoDivergenteNaoTroca()
{
    QFETCH(QByteArray, caso);
    QFETCH(QString, esperado);
    Mundo mundo;
    realEmK1(mundo);
    mid::CatalogoDeCopia produto = mundo.catalogo;
    if (caso == "valor_alterado") {
        mundo.ops.alterarNaMigracaoParaN = [](std::vector<Tabela>& tabelas) {
            if (Tabela* itens = tabelaNoTemporario(tabelas, "t_itens"); itens != nullptr) {
                itens->linhas[0][1] = sql::Valor(QByteArray("trocada"));
            }
        };
    } else if (caso == "linha_a_menos") {
        mundo.ops.alterarNaMigracaoParaN = [](std::vector<Tabela>& tabelas) {
            if (Tabela* itens = tabelaNoTemporario(tabelas, "t_itens"); itens != nullptr) {
                itens->linhas.removeLast();
            }
        };
    } else if (caso == "linha_a_mais") {
        mundo.ops.alterarNaMigracaoParaN = [](std::vector<Tabela>& tabelas) {
            if (Tabela* itens = tabelaNoTemporario(tabelas, "t_itens"); itens != nullptr) {
                itens->linhas.append(linhaItem(4, "delta"));
            }
        };
    } else if (caso == "coluna_nova_fora_do_padrao") {
        produto = catalogoComNotaEmN();
        mundo.ops.alterarNaMigracaoParaN = [](std::vector<Tabela>& tabelas) {
            if (Tabela* itens = tabelaNoTemporario(tabelas, "t_itens"); itens != nullptr) {
                itens->descricao.colunas.push_back(colunaBanco("nota", "varchar(120)", "utf8mb4", "utf8mb4_bin"));
                for (Linha& linha : itens->linhas) {
                    linha.append(sql::Valor(QByteArray("fora")));   // o padrão declarado é "padrao"
                }
            }
        };
    } else if (caso == "tabela_nova_com_linha") {
        mid::EntradaDeCopia novos = entradaNovos();
        novos.catalogo.versaoInicial = 2;
        produto.tabelas.push_back(novos);
        comTrocas(produto, conjuntoDoPar(sql::ParVersoes{1, 2}, true));
        mundo.ops.alterarNaMigracaoParaN = [](std::vector<Tabela>& tabelas) {
            tabelas.push_back(Tabela{renomeada(tabelaItensBanco(), "t_novos"), Linhas{linhaItem(1, "x")}});
        };
    } else if (caso == "nl_migracao_linha_antiga_mudada") {
        mundo.ops.alterarNaMigracaoParaN = [](std::vector<Tabela>& tabelas) {
            if (Tabela* migracoes = tabelaNoTemporario(tabelas, "nl_migracao"); migracoes != nullptr) {
                migracoes->linhas[0][1] = sql::Valor(QByteArray("mudada"));
            }
        };
    } else if (caso == "mudanca_de_tipo") {
        produto = catalogoComTipoTrocado();
    }
    ObservadorFalso observador{mundo.ops};
    auto operacoes = operacoesDe(mundo);
    const auto resultado = mid::migrarBanco(operacoes, produto, mid::ConfirmacaoDaMigracao::doUsuario(), observador);
    QCOMPARE(textoDaMigracao(resultado), esperado);
    QVERIFY(mundo.ops.nomesTemp().isEmpty());
    QVERIFY(mundo.ops.travas.empty());
    if (caso == "mudanca_de_tipo") {
        // O plano de preservação recusa no passo 5c: nem P1 nem arquivo.
        QVERIFY2(!mundo.ops.diario.contains(QStringLiteral("ponto:P1")) && !mundo.ops.diario.contains(QStringLiteral("arquivo:novo")),
                 "a mudança de tipo recusa antes de qualquer cópia");
    } else {
        for (const QString& evento : mundo.ops.diario) {
            QVERIFY2(!(evento.startsWith(QStringLiteral("ddl:")) && evento.contains(QStringLiteral("notalivre_produto"))),
                     "nenhum DDL no banco real");
        }
    }
}

// Passo 10 (NL-3.1d, 6b2, ressalva c do Narciso): a preservação lê o real numa leitura consistente nova, depois de P5.
void TstMigracaoBanco::preservacaoLeORealNumaTransacaoNova()
{
    Mundo mundo;
    realEmK1(mundo);
    ObservadorFalso observador{mundo.ops};
    auto operacoes = operacoesDe(mundo);
    const auto resultado = mid::migrarBanco(operacoes, mundo.catalogo, mid::ConfirmacaoDaMigracao::doUsuario(), observador);
    // Primeira asserção (6b2): depois de P5 há exatamente uma transação de origem, e as páginas do real saem dentro dela.
    const QStringList diario = mundo.ops.diario;
    const qsizetype p5 = diario.indexOf(QStringLiteral("ponto:P5"));
    QVERIFY2(p5 >= 0, "o ponto P5 tem de chegar (passo 10)");
    // 6c3: a janela da preservação vai de P5 até P6 (a troca); P6 tem de chegar depois de P5 (passo 12).
    const qsizetype p6 = diario.indexOf(QStringLiteral("ponto:P6"));
    QVERIFY2(p6 > p5, "o ponto P6 tem de chegar depois de P5 (passo 12, a troca)");
    const QStringList depois = diario.mid(p5 + 1, p6 - p5 - 1);
    QCOMPARE(depois.count(QStringLiteral("origem:transacao:inicio")), qsizetype{1});
    const qsizetype inicio = depois.indexOf(QStringLiteral("origem:transacao:inicio"));
    const qsizetype fim = depois.indexOf(QStringLiteral("origem:transacao:fim"), inicio);
    QVERIFY2(fim > inicio, "a transação da preservação tem de fechar");
    for (qsizetype i = 0; i < depois.size(); ++i) {
        if (depois.at(i).startsWith(QStringLiteral("origem:pagina:"))) {
            QVERIFY2(i > inicio && i < fim, "toda página do real depois de P5 sai dentro da transação nova");
        }
    }
    // Quatro transações no diário inteiro (6c3): geração, C1, preservação e pós-troca.
    QCOMPARE(diario.count(QStringLiteral("origem:transacao:inicio")), qsizetype{4});
    QCOMPARE(textoDaMigracao(resultado), QStringLiteral("migrado"));
}

void TstMigracaoBanco::estruturaDeNConferida_data()
{
    QTest::addColumn<QByteArray>("caso");
    QTest::addColumn<QString>("esperado");
    QTest::newRow("coluna_de_n_ausente") << QByteArray("coluna_de_n_ausente") << QStringLiteral("copia.coluna_divergente");
    QTest::newRow("tabela_de_n_ausente") << QByteArray("tabela_de_n_ausente") << QStringLiteral("copia.estrutura_divergente");
}

// Passo 9 (NL-3.1d, 6b2): a estrutura de N é conferida depois da migração; uma coluna ou uma tabela que falta recusa.
void TstMigracaoBanco::estruturaDeNConferida()
{
    QFETCH(QByteArray, caso);
    QFETCH(QString, esperado);
    Mundo mundo;
    realEmK1(mundo);
    mid::CatalogoDeCopia produto = mundo.catalogo;
    if (caso == "coluna_de_n_ausente") {
        produto = catalogoComNotaEmN();   // a falsa não acrescenta a nota declarada em N
    } else {
        mid::EntradaDeCopia novos = entradaNovos();   // a falsa não cria t_novos
        novos.catalogo.versaoInicial = 2;
        produto.tabelas.push_back(novos);
        comTrocas(produto, conjuntoDoPar(sql::ParVersoes{1, 2}, true));
    }
    ObservadorFalso observador{mundo.ops};
    auto operacoes = operacoesDe(mundo);
    const auto resultado = mid::migrarBanco(operacoes, produto, mid::ConfirmacaoDaMigracao::doUsuario(), observador);
    QCOMPARE(textoDaMigracao(resultado), esperado);
    QVERIFY(mundo.ops.nomesTemp().isEmpty());
    QVERIFY(mundo.ops.travas.empty());
}

namespace {

// Cópia com um byte do corpo trocado e o rodapé refeito (SHA-256 do corpo novo). A conferência do arquivo passa e a
// identidade (SHA-256 do arquivo inteiro, o da memória) falha: copia.arquivo_trocado. Sem refazer o rodapé, o byte
// cairia em copia.arquivo_corrompido, e o teste não chegaria ao caso.
QByteArray comUmByteTrocadoNoCorpo(const QByteArray& bytes)
{
    QByteArray corpo = bytes.first(bytes.size() - sql::kTamanhoRodapeCopia);
    corpo[corpo.size() - 1] = static_cast<char>(corpo[corpo.size() - 1] ^ 0x01);
    return corpo + sha256(corpo);
}

} // namespace

void TstMigracaoBanco::copiaApagadaAntesDaTrocaNaoTroca()
{
    Mundo mundo;
    realEmK1(mundo);
    const std::vector<Tabela> antes = mundo.ops.origem;
    ObservadorFalso observador{mundo.ops};
    observador.mudaEm = mid::PontoDaMigracao::P5;
    observador.mudanca = [](FalsaOperacoes& ops) { ops.arquivos.clear(); };
    auto operacoes = operacoesDe(mundo);
    const auto resultado = mid::migrarBanco(operacoes, mundo.catalogo, mid::ConfirmacaoDaMigracao::doUsuario(), observador);
    QCOMPARE(textoDaMigracao(resultado), QStringLiteral("copia.ausente"));
    QVERIFY(mundo.ops.nomesTemp().isEmpty());
    QVERIFY(mundo.ops.travas.empty());
    QVERIFY(mesmoReal(antes, mundo.ops.origem));
    QVERIFY(entradasComPrefixo(mundo.ops.diario, QStringLiteral("troca:gravar:")).isEmpty());
}

void TstMigracaoBanco::copiaTrocadaAntesDaTrocaNaoTroca()
{
    Mundo mundo;
    realEmK1(mundo);
    const std::vector<Tabela> antes = mundo.ops.origem;
    ObservadorFalso observador{mundo.ops};
    observador.mudaEm = mid::PontoDaMigracao::P5;
    observador.mudanca = [](FalsaOperacoes& ops) {
        for (auto& arquivo : ops.arquivos) {
            arquivo.second = comUmByteTrocadoNoCorpo(arquivo.second);
        }
    };
    auto operacoes = operacoesDe(mundo);
    const auto resultado = mid::migrarBanco(operacoes, mundo.catalogo, mid::ConfirmacaoDaMigracao::doUsuario(), observador);
    QCOMPARE(textoDaMigracao(resultado), QStringLiteral("copia.arquivo_trocado"));
    QVERIFY(!mundo.ops.arquivos.empty());
    QVERIFY(mundo.ops.nomesTemp().isEmpty());
    QVERIFY(mundo.ops.travas.empty());
    QVERIFY(mesmoReal(antes, mundo.ops.origem));
    QVERIFY(entradasComPrefixo(mundo.ops.diario, QStringLiteral("troca:gravar:")).isEmpty());
}

void TstMigracaoBanco::travaPerdidaAntesDaTrocaNaoTroca_data()
{
    QTest::addColumn<QByteArray>("caso");
    QTest::newRow("trava_da_base") << QByteArray("trava_da_base");
    QTest::newRow("trava_do_restauro") << QByteArray("trava_do_restauro");
}

void TstMigracaoBanco::travaPerdidaAntesDaTrocaNaoTroca()
{
    QFETCH(QByteArray, caso);
    Mundo mundo;
    realEmK1(mundo);
    if (caso == "trava_da_base") {
        mundo.ops.posseDaBase = false;
    } else if (caso == "trava_do_restauro") {
        mundo.ops.posseDoRestauro = false;
    }
    const std::vector<Tabela> antes = mundo.ops.origem;
    ObservadorFalso observador{mundo.ops};
    auto operacoes = operacoesDe(mundo);
    const auto resultado = mid::migrarBanco(operacoes, mundo.catalogo, mid::ConfirmacaoDaMigracao::doUsuario(), observador);
    QCOMPARE(textoDaMigracao(resultado), QStringLiteral("migracao.trava_perdida"));
    QVERIFY(mundo.ops.nomesTemp().isEmpty());
    QVERIFY(mundo.ops.travas.empty());
    QVERIFY(!mundo.ops.arquivos.empty());
    QVERIFY(mesmoReal(antes, mundo.ops.origem));
    QVERIFY(entradasComPrefixo(mundo.ops.diario, QStringLiteral("troca:gravar:")).isEmpty());
}

void TstMigracaoBanco::marcaDiferenteAntesDaTrocaNaoTroca_data()
{
    QTest::addColumn<QByteArray>("caso");
    QTest::newRow("valor_trocado") << QByteArray("valor_trocado");
    QTest::newRow("linha_apagada") << QByteArray("linha_apagada");
    // 6c3, emenda E7b: a marca muda depois da gravação dos dados da troca; a conferência de antes do RENAME a acha.
    QTest::newRow("marca_trocada_depois_da_gravacao") << QByteArray("marca_trocada_depois_da_gravacao");
}

void TstMigracaoBanco::marcaDiferenteAntesDaTrocaNaoTroca()
{
    QFETCH(QByteArray, caso);
    Mundo mundo;
    realEmK1(mundo);
    const std::vector<Tabela> antes = mundo.ops.origem;
    ObservadorFalso observador{mundo.ops};
    observador.mudaEm = mid::PontoDaMigracao::P5;
    if (caso == "valor_trocado") {
        observador.mudanca = [](FalsaOperacoes& ops) {
            ops.tabelaTemp(NL_TABELA_DA_MARCA)->linhas[0][1] = sql::Valor(QByteArray(mid::kTamanhoDaMarca, 'X'));
        };
    } else if (caso == "linha_apagada") {
        observador.mudanca = [](FalsaOperacoes& ops) { ops.tabelaTemp(NL_TABELA_DA_MARCA)->linhas.clear(); };
    } else {
        mundo.ops.marcaMudaDepoisDaGravacao = true;   // 6c3: o gancho muda a marca depois de troca:gravar:, não no ponto P5
    }
    auto operacoes = operacoesDe(mundo);
    const auto resultado = mid::migrarBanco(operacoes, mundo.catalogo, mid::ConfirmacaoDaMigracao::doUsuario(), observador);
    QCOMPARE(textoDaMigracao(resultado), QStringLiteral("migracao.marca_divergente"));
    QVERIFY(mundo.ops.nomesTemp().isEmpty());
    QVERIFY(mundo.ops.travas.empty());
    QVERIFY(!mundo.ops.arquivos.empty());
    QVERIFY(mesmoReal(antes, mundo.ops.origem));
    if (caso == "marca_trocada_depois_da_gravacao") {
        // 6c3: a gravação da troca aconteceu; a troca no real e o ponto P6 não.
        QVERIFY(entradasComPrefixo(mundo.ops.diario, QStringLiteral("real:troca:")).isEmpty());
        QVERIFY(!mundo.ops.diario.contains(QStringLiteral("ponto:P6")));
    } else {
        QVERIFY(entradasComPrefixo(mundo.ops.diario, QStringLiteral("troca:gravar:")).isEmpty());
    }
}

void TstMigracaoBanco::bancoRealTrocadoAntesDaTrocaNaoTroca_data()
{
    QTest::addColumn<QByteArray>("caso");
    QTest::addColumn<QString>("esperado");
    QTest::newRow("nome_trocado") << QByteArray("nome_trocado") << QStringLiteral("migracao.banco_trocado");
    QTest::newRow("versao_mudou") << QByteArray("versao_mudou") << QStringLiteral("migracao.versao_mudou");
    QTest::newRow("versao_maior") << QByteArray("versao_maior") << QStringLiteral("migracao.versao_mudou");
    // 6c3: o nome muda depois da gravação dos dados da troca; a conferência de antes do RENAME o pega.
    QTest::newRow("nome_trocado_depois_da_gravacao") << QByteArray("nome_trocado_depois_da_gravacao")
                                                     << QStringLiteral("migracao.banco_trocado");
}

void TstMigracaoBanco::bancoRealTrocadoAntesDaTrocaNaoTroca()
{
    QFETCH(QByteArray, caso);
    QFETCH(QString, esperado);
    Mundo mundo;
    realEmK1(mundo);
    if (caso == "nome_trocado") {
        mundo.ops.conexaoMudaDepoisDeP5 = true;
    } else if (caso == "versao_mudou") {
        mundo.ops.migracoesMudamDepoisDeP5 = true;
    } else if (caso == "versao_maior") {
        mundo.ops.migracoesGanhamDepoisDeP5 = true;
    } else if (caso == "nome_trocado_depois_da_gravacao") {
        mundo.ops.conexaoMudaDepoisDaGravacao = true;   // 6c3: a conexão muda depois de troca:gravar:
    }
    const std::vector<Tabela> antes = mundo.ops.origem;
    ObservadorFalso observador{mundo.ops};
    auto operacoes = operacoesDe(mundo);
    const auto resultado = mid::migrarBanco(operacoes, mundo.catalogo, mid::ConfirmacaoDaMigracao::doUsuario(), observador);
    QCOMPARE(textoDaMigracao(resultado), esperado);
    QVERIFY(mundo.ops.nomesTemp().isEmpty());
    QVERIFY(mundo.ops.travas.empty());
    QVERIFY(!mundo.ops.arquivos.empty());
    QVERIFY(mesmoReal(antes, mundo.ops.origem));
    if (caso == "nome_trocado_depois_da_gravacao") {
        // 6c3: a gravação da troca aconteceu; a troca no real (RENAME) e o ponto P6 não.
        QVERIFY(entradasComPrefixo(mundo.ops.diario, QStringLiteral("real:troca:")).isEmpty());
        QVERIFY(!mundo.ops.diario.contains(QStringLiteral("ponto:P6")));
    } else {
        QVERIFY(entradasComPrefixo(mundo.ops.diario, QStringLiteral("troca:gravar:")).isEmpty());
    }
}

void TstMigracaoBanco::dadosDaTrocaGravadosNaMarca()
{
    Mundo mundo;
    realEmK1(mundo);
    ObservadorFalso observador{mundo.ops};
    auto operacoes = operacoesDe(mundo);
    const auto resultado = mid::migrarBanco(operacoes, mundo.catalogo, mid::ConfirmacaoDaMigracao::doUsuario(), observador);
    // O único arquivo da cópia publicada dá o nome que a gravação leva; ele não tem pasta (emenda (f) do G4a).
    const QString nome = mundo.ops.arquivos.empty() ? QString() : mundo.ops.arquivos.begin()->first;
    QCOMPARE(entradasComPrefixo(mundo.ops.diario, QStringLiteral("troca:gravar:")),
             (QStringList{QStringLiteral("troca:gravar:notalivre_produto:1:2:") + nome}));
    QVERIFY(!nome.contains(QLatin1Char('/')));
    QCOMPARE(textoDaMigracao(resultado), QStringLiteral("migrado"));
}

// Índice do primeiro evento do diário que começa pelo prefixo, ou -1 quando não há nenhum (NL-3.1d, 6c3).
qsizetype indiceDoPrefixo(const QStringList& diario, const QString& prefixo)
{
    for (qsizetype i = 0; i < diario.size(); ++i) {
        if (diario.at(i).startsWith(prefixo)) {
            return i;
        }
    }
    return -1;
}

// Real em k=2 e N=3 (S23), com o anterior guardado no primeiro lugar: a troca vai para o segundo lugar (6c3).
void umLugarOcupadoComN3(Mundo& mundo, mid::CatalogoDeCopia& produto)
{
    sql::Migracao tres;
    tres.versao = 3;
    tres.descricao = QStringLiteral("tres");
    tres.checksum = checksumDe('C');
    produto.migracoes.push_back(tres);
    mundo.ops.migracoesDoBinario = produto.migracoes;
    comTrocas(produto, conjuntoDoPar(sql::ParVersoes{2, 3}, false));
    mundo.ops.origem.push_back(Tabela{renomeada(tabelaItensBanco(), "nl_ant_t_itens"), sql::Linhas{}});
    mundo.ops.origem.push_back(Tabela{renomeada(tabelaMigracaoBanco(), "nl_ant_nl_migracao"), sql::Linhas{}});
    mundo.ops.origem.push_back(Tabela{renomeada(tabelaMarcaBanco(), "nl_ant_marca"), sql::Linhas{}});
    mundo.ops.marcaPrimeiro = sql::Linhas{marcaLinha("notalivre_produto", 1, 2, 1000000, "copia_x", 1)};
}

// Troca no real e pós-troca (NL-3.1d, 6c3, passos 12 a 14). Um slot por processo, como os de 6c2.

void TstMigracaoBanco::trocaUsaOLiteralDoPar_data()
{
    QTest::addColumn<QByteArray>("caso");
    QTest::addColumn<QString>("literal");
    QTest::newRow("primeiro_lugar_primeiro_banco") << QByteArray("primeiro_lugar_primeiro_banco")
                                                   << QString::fromUtf8(kRenomearSemNovas[0].texto());
    QTest::newRow("segundo_lugar") << QByteArray("segundo_lugar") << QString::fromUtf8(kRenomearSemNovas[2].texto());
    QTest::newRow("segundo_banco") << QByteArray("segundo_banco") << QString::fromUtf8(kRenomearSemNovas[1].texto());
}

void TstMigracaoBanco::trocaUsaOLiteralDoPar()
{
    QFETCH(QByteArray, caso);
    QFETCH(QString, literal);
    Mundo mundo;
    mid::CatalogoDeCopia produto = mundo.catalogo;
    if (caso == "segundo_lugar") {
        umLugarOcupadoComN3(mundo, produto);
    } else {
        realEmK1(mundo);
        if (caso == "segundo_banco") {
            mundo.ops.falhas << QStringLiteral("temp:criar_preso");   // o primeiro banco de trabalho está preso: vai o segundo
            mundo.ops.sessaoLeituraBanco = QByteArray("notalivre_restauro2");   // a leitura do segundo banco diz o nome dele (como tst_prova_restauracao)
        }
    }
    ObservadorFalso observador{mundo.ops};
    auto operacoes = operacoesDe(mundo);
    const auto resultado = mid::migrarBanco(operacoes, produto, mid::ConfirmacaoDaMigracao::doUsuario(), observador);
    // Primeira asserção: o único evento real:troca: do diário é o literal exato do conjunto para o lugar e o banco da linha.
    QCOMPARE(entradasComPrefixo(mundo.ops.diario, QStringLiteral("real:troca:")),
             (QStringList{QStringLiteral("real:troca:") + literal}));
    // Depois: P5, P6, real:troca: e P7 nesta ordem; migrado; temporário e travas vazios.
    const qsizetype p5 = mundo.ops.diario.indexOf(QStringLiteral("ponto:P5"));
    const qsizetype p6 = mundo.ops.diario.indexOf(QStringLiteral("ponto:P6"));
    const qsizetype troca = indiceDoPrefixo(mundo.ops.diario, QStringLiteral("real:troca:"));
    const qsizetype p7 = mundo.ops.diario.indexOf(QStringLiteral("ponto:P7"));
    QVERIFY2(p5 >= 0 && p5 < p6 && p6 < troca && troca < p7, "a ordem dos pontos é P5, P6, real:troca:, P7");
    QCOMPARE(textoDaMigracao(resultado), QStringLiteral("migrado"));
    QVERIFY(mundo.ops.nomesTemp().isEmpty());
    QVERIFY(mundo.ops.travas.empty());
}

void TstMigracaoBanco::trocaDivergenteNaoApaga_data()
{
    QTest::addColumn<QByteArray>("caso");
    QTest::newRow("versao_nao_e_n") << QByteArray("versao_nao_e_n");
    QTest::newRow("marca_do_anterior_ausente") << QByteArray("marca_do_anterior_ausente");
}

void TstMigracaoBanco::trocaDivergenteNaoApaga()
{
    QFETCH(QByteArray, caso);
    Mundo mundo;
    realEmK1(mundo);
    if (caso == "versao_nao_e_n") {
        mundo.ops.trocaSemEfeito = true;
    } else {
        mundo.ops.trocaSemMarca = true;
    }
    ObservadorFalso observador{mundo.ops};
    auto operacoes = operacoesDe(mundo);
    const auto resultado = mid::migrarBanco(operacoes, mundo.catalogo, mid::ConfirmacaoDaMigracao::doUsuario(), observador);
    QCOMPARE(textoDaMigracao(resultado), QStringLiteral("migracao.troca_divergente"));
    const bool ddlDoAnterior = std::any_of(mundo.ops.diario.begin(), mundo.ops.diario.end(), [](const QString& evento) {
        return evento.startsWith(QStringLiteral("ddl:")) && evento.contains(QStringLiteral("nl_ant"));
    });
    QVERIFY(!ddlDoAnterior);
    QVERIFY(entradasComPrefixo(mundo.ops.diario, QStringLiteral("real:resultado:")).isEmpty());
    QVERIFY(mundo.ops.travas.empty());
}

void TstMigracaoBanco::conferenciaPosTrocaDivergenteRetemOAnterior_data()
{
    QTest::addColumn<QByteArray>("caso");
    QTest::newRow("valor_alterado") << QByteArray("valor_alterado");
    QTest::newRow("linha_a_mais") << QByteArray("linha_a_mais");
}

void TstMigracaoBanco::conferenciaPosTrocaDivergenteRetemOAnterior()
{
    QFETCH(QByteArray, caso);
    Mundo mundo;
    realEmK1(mundo);
    ObservadorFalso observador{mundo.ops};
    observador.mudaEm = mid::PontoDaMigracao::P7;   // o real muda depois da troca: a pós-troca confere e reté o anterior
    if (caso == "valor_alterado") {
        observador.mudanca = [](FalsaOperacoes& ops) { ops.tabelaOrigem("t_itens")->linhas[0][1] = sql::Valor(QByteArray("trocada")); };
    } else {
        observador.mudanca = [](FalsaOperacoes& ops) { ops.tabelaOrigem("t_itens")->linhas.push_back(linhaItem(4, "delta")); };
    }
    auto operacoes = operacoesDe(mundo);
    const auto resultado = mid::migrarBanco(operacoes, mundo.catalogo, mid::ConfirmacaoDaMigracao::doUsuario(), observador);
    QCOMPARE(entradasComPrefixo(mundo.ops.diario, QStringLiteral("real:resultado:")),
             (QStringList{QStringLiteral("real:resultado:primeiro:retido")}));
    QCOMPARE(textoDaMigracao(resultado), QStringLiteral("migrado_retido"));
    QVERIFY(mundo.ops.tabelaOrigem("nl_ant_marca") != nullptr);   // o anterior fica no real, com a marca
    QVERIFY(entradasComPrefixo(mundo.ops.diario, QStringLiteral("ddl:DROP")).isEmpty());   // nenhum DROP no real
}

void TstMigracaoBanco::conferenciaPosTrocaAprovadaGravaOResultado()
{
    Mundo mundo;
    realEmK1(mundo);
    ObservadorFalso observador{mundo.ops};
    auto operacoes = operacoesDe(mundo);
    const auto resultado = mid::migrarBanco(operacoes, mundo.catalogo, mid::ConfirmacaoDaMigracao::doUsuario(), observador);
    // Primeira asserção: o diário tem a gravação aprovada do resultado da pós-troca no anterior do primeiro lugar.
    QCOMPARE(entradasComPrefixo(mundo.ops.diario, QStringLiteral("real:resultado:")),
             (QStringList{QStringLiteral("real:resultado:primeiro:aprovada")}));
    // Depois de P7: exatamente uma transação de origem, e as páginas do anterior saem dentro dela.
    const qsizetype p7 = mundo.ops.diario.indexOf(QStringLiteral("ponto:P7"));
    QVERIFY2(p7 >= 0, "o ponto P7 tem de chegar");
    const QStringList depois = mundo.ops.diario.mid(p7 + 1);
    QCOMPARE(depois.count(QStringLiteral("origem:transacao:inicio")), qsizetype{1});
    const qsizetype inicio = depois.indexOf(QStringLiteral("origem:transacao:inicio"));
    const qsizetype fim = depois.indexOf(QStringLiteral("origem:transacao:fim"), inicio);
    QVERIFY2(fim > inicio, "a transação da pós-troca tem de fechar");
    for (qsizetype i = 0; i < depois.size(); ++i) {
        if (depois.at(i).startsWith(QStringLiteral("origem:pagina:nl_ant"))) {
            QVERIFY2(i > inicio && i < fim, "toda página do anterior depois de P7 sai dentro da transação da pós-troca");
        }
    }
    QCOMPARE(textoDaMigracao(resultado), QStringLiteral("migrado"));
}

void TstMigracaoBanco::leituraDoPosTrocaFalhaSemResultado()
{
    Mundo mundo;
    realEmK1(mundo);
    ObservadorFalso observador{mundo.ops};
    observador.mudaEm = mid::PontoDaMigracao::P7;
    observador.mudanca = [](FalsaOperacoes& ops) { ops.falhas << QStringLiteral("origem:pagina"); };
    auto operacoes = operacoesDe(mundo);
    const auto resultado = mid::migrarBanco(operacoes, mundo.catalogo, mid::ConfirmacaoDaMigracao::doUsuario(), observador);
    QCOMPARE(textoDaMigracao(resultado), QStringLiteral("teste.falha.origem:pagina"));
    QVERIFY(entradasComPrefixo(mundo.ops.diario, QStringLiteral("real:resultado:")).isEmpty());
    QVERIFY(mundo.ops.nomesTemp().isEmpty());
    QVERIFY(mundo.ops.travas.empty());
}

void TstMigracaoBanco::erroNaTrocaReleOEstado_data()
{
    QTest::addColumn<QByteArray>("caso");
    QTest::addColumn<QString>("esperado");
    QTest::newRow("erro_sem_efeito") << QByteArray("erro_sem_efeito") << QStringLiteral("teste.falha.real:troca");
    QTest::newRow("erro_depois_do_efeito") << QByteArray("erro_depois_do_efeito") << QStringLiteral("migrado");
    QTest::newRow("releitura_falha") << QByteArray("releitura_falha") << QStringLiteral("migracao.troca_incerta");
}

void TstMigracaoBanco::erroNaTrocaReleOEstado()
{
    QFETCH(QByteArray, caso);
    QFETCH(QString, esperado);
    Mundo mundo;
    realEmK1(mundo);
    if (caso == "erro_sem_efeito") {
        mundo.ops.falhas << QStringLiteral("real:troca");
    } else if (caso == "erro_depois_do_efeito") {
        mundo.ops.trocaFalhaDepoisDoEfeito = true;
    } else {
        mundo.ops.falhas << QStringLiteral("real:troca");
        mundo.ops.releituraFalhaDepoisDaTroca = true;
    }
    ObservadorFalso observador{mundo.ops};
    auto operacoes = operacoesDe(mundo);
    const auto resultado = mid::migrarBanco(operacoes, mundo.catalogo, mid::ConfirmacaoDaMigracao::doUsuario(), observador);
    QCOMPARE(textoDaMigracao(resultado), esperado);
    // Depois: a releitura do estado (origem:migracoes) vem depois do real:troca:, e as travas e o temporário saem.
    const qsizetype troca = indiceDoPrefixo(mundo.ops.diario, QStringLiteral("real:troca:"));
    QVERIFY2(troca >= 0, "a troca tem de chegar ao RENAME");
    QVERIFY2(mundo.ops.diario.mid(troca + 1).contains(QStringLiteral("origem:migracoes")),
             "a releitura do estado tem de vir depois do real:troca:");
    QVERIFY(mundo.ops.travas.empty());
    QVERIFY(mundo.ops.nomesTemp().isEmpty());
}

void TstMigracaoBanco::descarteFalhaDepoisDaTrocaMantemOResultado_data()
{
    QTest::addColumn<QByteArray>("caso");
    QTest::addColumn<QString>("esperado");
    QTest::addColumn<QString>("gravado");
    QTest::newRow("migrado") << QByteArray("migrado") << QStringLiteral("migrado") << QStringLiteral("real:resultado:primeiro:aprovada");
    QTest::newRow("retido") << QByteArray("retido") << QStringLiteral("migrado_retido") << QStringLiteral("real:resultado:primeiro:retido");
    QTest::newRow("descarte_e_soltura_falham") << QByteArray("descarte_e_soltura_falham") << QStringLiteral("teste.falha.destravar:restauro")
                                               << QStringLiteral("real:resultado:primeiro:aprovada");
}

void TstMigracaoBanco::descarteFalhaDepoisDaTrocaMantemOResultado()
{
    QFETCH(QByteArray, caso);
    QFETCH(QString, esperado);
    QFETCH(QString, gravado);
    Mundo mundo;
    realEmK1(mundo);
    ObservadorFalso observador{mundo.ops};
    // Falha posta em P7: depois de P7, temp:ler só é lido pelo descarte do temporário (medido na sonda do caminho feliz).
    observador.mudaEm = mid::PontoDaMigracao::P7;
    if (caso == "retido") {
        observador.mudanca = [](FalsaOperacoes& ops) {
            ops.tabelaOrigem("t_itens")->linhas[0][1] = sql::Valor(QByteArray("trocada"));
            ops.falhas << QStringLiteral("temp:ler");
        };
    } else if (caso == "descarte_e_soltura_falham") {
        // Descarte e soltura do restauro falham juntos: a soltura devolve o seu erro como desfecho (decisão do CTO, 6c3d).
        observador.mudanca = [](FalsaOperacoes& ops) {
            ops.falhas << QStringLiteral("temp:ler");
            ops.falhas << QStringLiteral("destravar:restauro");
        };
    } else {
        observador.mudanca = [](FalsaOperacoes& ops) { ops.falhas << QStringLiteral("temp:ler"); };
    }
    auto operacoes = operacoesDe(mundo);
    const auto resultado = mid::migrarBanco(operacoes, mundo.catalogo, mid::ConfirmacaoDaMigracao::doUsuario(), observador);
    // Primeira asserção: a falha do descarte depois da troca não derruba o desfecho da migração.
    QCOMPARE(textoDaMigracao(resultado), esperado);
    QCOMPARE(entradasComPrefixo(mundo.ops.diario, QStringLiteral("real:resultado:")), (QStringList{gravado}));
    QVERIFY(mundo.ops.travas.empty());
}

void TstMigracaoBanco::eventosSemCaminhoNomeOuValor_data()
{
    QTest::addColumn<QByteArray>("caso");
    QTest::addColumn<QString>("esperado");
    QTest::newRow("migrado") << QByteArray("migrado")
                             << QStringLiteral("migracao.fim codigo= versaoAnterior=1 versaoNova=2 tabelas=2 tamanhoBytes={tamanho} duracaoMs=7");
    QTest::newRow("recusa_na_preservacao") << QByteArray("recusa_na_preservacao")
                                           << QStringLiteral("migracao.recusa codigo=migracao.preservacao_divergente versaoAnterior=1 versaoNova=2 tabelas=2 tamanhoBytes={tamanho} duracaoMs=7");
    QTest::newRow("anterior_retido") << QByteArray("anterior_retido")
                                     << QStringLiteral("migracao.fim codigo=migracao.anterior_divergente versaoAnterior=1 versaoNova=2 tabelas=2 tamanhoBytes={tamanho} duracaoMs=7");
}

// Três linhas de migração (NL-3.1d, 6c4): o evento leva só código, versões, contagens, tamanho e duração. Nenhum nome,
// caminho, SHA-256 da cópia nem valor de linha aparece nele (ADR-0005, seção 1; C2).
void TstMigracaoBanco::eventosSemCaminhoNomeOuValor()
{
    QFETCH(QByteArray, caso);
    QFETCH(QString, esperado);
    Mundo mundo;
    realEmK1(mundo);
    ObservadorFalso observador{mundo.ops};
    if (caso == "recusa_na_preservacao") {
        mundo.ops.alterarNaMigracaoParaN = [](std::vector<Tabela>& tabelas) {
            if (Tabela* itens = tabelaNoTemporario(tabelas, "t_itens"); itens != nullptr) {
                itens->linhas[0][1] = sql::Valor(QByteArray("trocada"));
            }
        };
    } else if (caso == "anterior_retido") {
        observador.mudaEm = mid::PontoDaMigracao::P7;
        observador.mudanca = [](FalsaOperacoes& ops) { ops.tabelaOrigem("t_itens")->linhas[0][1] = sql::Valor(QByteArray("trocada")); };
    }
    auto operacoes = operacoesDe(mundo);
    static_cast<void>(mid::migrarBanco(operacoes, mundo.catalogo, mid::ConfirmacaoDaMigracao::doUsuario(), observador));
    const QString tamanho = QString::number(mundo.ops.tamanhoDaUltimaCopia());
    const QString esperadoComTamanho = QString(esperado).replace(QStringLiteral("{tamanho}"), tamanho);
    QCOMPARE(mundo.ops.eventos.join(QLatin1Char('|')), esperadoComTamanho);
    const QString todos = mundo.ops.eventos.join(QLatin1Char('|'));
    const QByteArray copia = mundo.ops.arquivos.empty() ? QByteArray() : mundo.ops.arquivos.begin()->second;
    QVERIFY2(!todos.contains(QStringLiteral("notalivre_produto")), "o evento não leva o nome do banco");
    QVERIFY2(!todos.contains(QStringLiteral("copia-")), "o evento não leva o nome da cópia");
    QVERIFY2(!todos.contains(QLatin1Char('/')), "o evento não leva caminho");
    QVERIFY2(!todos.contains(QString::fromLatin1(sha256(copia).toHex())), "o evento não leva o SHA-256 da cópia");
    QVERIFY2(!todos.contains(QStringLiteral("alfa")), "o evento não leva valor de linha");
}

QTEST_APPLESS_MAIN(TstMigracaoBanco)
#include "tst_migracao_banco.moc"
