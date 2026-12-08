// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Testes de unidade da retenção na abertura (NL-3.1d, passo 7b, ordem seção 3.3 e emenda 3.5): sem servidor, com as frentes
// falsas de falsa_copia.h. Um slot por processo. A primeira asserção de cada linha é o QCOMPARE do resumo da retenção;
// os ajudantes conferem a própria montagem antes disso (QVERIFY2).

#include "falsa_copia.h"
#include "nl/mid/persistencia/migracao_banco.h"

#include <QStringList>
#include <QtTest>

#include <chrono>

namespace {

constexpr qint64 kHora = 3600;

// Servidor em T0 mais `segundos`; relógio local da abertura em T0 mais `segundos` (T0 é instanteFixo()).
qint64 servidorEm(qint64 segundos)
{
    return segundosT0() + segundos;
}

std::chrono::system_clock::time_point localEm(qint64 segundos)
{
    return instanteFixo() + std::chrono::seconds(segundos);
}

// Última posição de um DROP de dados do anterior (não o da marca): -1 se não houve.
int ultimaDadoDoAnterior(const QStringList& diario)
{
    int pos = -1;
    for (qsizetype i = 0; i < diario.size(); ++i) {
        const QString& evento = diario.at(i);
        if (evento.startsWith(QStringLiteral("real:drop:")) && !evento.endsWith(QStringLiteral("marca"))) {
            pos = static_cast<int>(i);
        }
    }
    return pos;
}

int ultimaPosicaoDe(const QStringList& diario, const QString& prefixo)
{
    int pos = -1;
    for (qsizetype i = 0; i < diario.size(); ++i) {
        if (diario.at(i).startsWith(prefixo)) {
            pos = static_cast<int>(i);
        }
    }
    return pos;
}

// Quantas cópias da pasta da falsa terminam com o sufixo (um R com o instante certo).
int contaComSufixo(Mundo& m, const QString& sufixo)
{
    int total = 0;
    for (const auto& par : m.ops.arquivos) {
        total += par.first.endsWith(sufixo) ? 1 : 0;
    }
    return total;
}

// Verdadeiro se alguma tabela do real ainda tem o prefixo de anterior (nl_ant ou nl_ant2).
bool temTabelaDoAnterior(Mundo& m)
{
    for (const Tabela& tabela : m.ops.origem) {
        if (tabela.descricao.nome.startsWith("nl_ant")) {
            return true;
        }
    }
    return false;
}

} // namespace

class TstRetencaoAbertura : public QObject {
    Q_OBJECT

private slots:
    // Passo 3 e 4: o anterior sai na ordem dados, R, marca; com posse e banco conferidos antes de cada DROP.
    void limpezaNaOrdemDadosArquivoMarca_data();
    void limpezaNaOrdemDadosArquivoMarca();

    // Morte no meio da limpeza: a abertura seguinte refaz com o R conservador (instante local da segunda abertura).
    void morteNaLimpezaRefazComRConservador_data();
    void morteNaLimpezaRefazComRConservador();

    // Pós-troca sem resultado é refeita antes de tudo, só com o real na versão nova da marca e no N do binário.
    void posTrocaSemResultadoRefeitaNaAbertura_data();
    void posTrocaSemResultadoRefeitaNaAbertura();

    // Prazo do anterior pelo instante do servidor, nunca pelo local; cofre atrasado e cópia citada ausente não apagam.
    void prazoDoAnteriorNaAbertura_data();
    void prazoDoAnteriorNaAbertura();
};

void TstRetencaoAbertura::limpezaNaOrdemDadosArquivoMarca_data()
{
    QTest::addColumn<QByteArray>("caso");
    QTest::addColumn<QString>("esperado");
    QTest::newRow("um_lugar") << QByteArray("um_lugar")
                              << QStringLiteral("apagados=1 gravados=0 retidos=0 semcopia=0 renomeadas=1");
    QTest::newRow("dois_lugares") << QByteArray("dois_lugares")
                                  << QStringLiteral("apagados=2 gravados=0 retidos=0 semcopia=0 renomeadas=2");
    QTest::newRow("trava_perdida_nao_apaga") << QByteArray("trava_perdida_nao_apaga") << QStringLiteral("migracao.trava_perdida");
    QTest::newRow("posse_cai_entre_drops") << QByteArray("posse_cai_entre_drops") << QStringLiteral("migracao.trava_perdida");
    QTest::newRow("banco_trocado_entre_drops") << QByteArray("banco_trocado_entre_drops")
                                               << QStringLiteral("migracao.banco_trocado");
    QTest::newRow("copia_some_entre_drops") << QByteArray("copia_some_entre_drops")
                                            << QStringLiteral("apagados=0 gravados=0 retidos=0 semcopia=1 renomeadas=0");
}

void TstRetencaoAbertura::limpezaNaOrdemDadosArquivoMarca()
{
    QFETCH(QByteArray, caso);
    QFETCH(QString, esperado);
    Mundo m;
    mid::CatalogoDeCopia produto = m.catalogo;
    qint64 servidor = servidorEm(48 * kHora);
    if (caso == "dois_lugares") {
        mid::CatalogoDeCopia montagem;
        doisAnterioresGuardados(m, montagem);
        produto = comOsDropsDeDoisPares(montagem);
        servidor = servidorEm(49 * kHora);
    } else {
        anteriorGuardado(m);
    }
    if (caso == "trava_perdida_nao_apaga") {
        m.ops.posseDaBase = false;
    }
    if (caso == "posse_cai_entre_drops") {
        m.ops.posseCaiDepoisDoPrimeiroDrop = true;
    }
    if (caso == "banco_trocado_entre_drops") {
        m.ops.conexaoMudaDepoisDoPrimeiroDrop = true;
    }
    if (caso == "copia_some_entre_drops") {
        m.ops.copiaSomeDepoisDoPrimeiroDrop = true;
    }
    m.ops.agoraSegundosUtc = servidor;
    m.ops.agoraLocal = localEm(48 * kHora);
    m.ops.diario.clear();
    ObservadorFalso observador{m.ops};
    auto operacoes = operacoesDe(m);
    const auto resultado = mid::retencaoNaAbertura(operacoes, produto, observador);
    QCOMPARE(textoDoAnterior(resultado), esperado);

    const QStringList& diario = m.ops.diario;
    if (caso == "um_lugar") {
        const int renomear = ultimaPosicaoDe(diario, QStringLiteral("arquivo:renomear:"));
        QVERIFY2(ultimaDadoDoAnterior(diario) >= 0 && ultimaDadoDoAnterior(diario) < renomear,
                 "os DROP de dados saem antes do R");
        QVERIFY2(renomear < ultimaPosicaoDe(diario, QStringLiteral("real:drop:DROP TABLE nl_ant_marca")),
                 "o R sai antes do DROP da marca");
        QCOMPARE(contaComSufixo(m, QStringLiteral("-R20261130T120000Z.nlcopia")), 1);
        QVERIFY(!temTabelaDoAnterior(m));
    } else if (caso == "dois_lugares") {
        const int fimDoPrimeiro = ultimaPosicaoDe(diario, QStringLiteral("real:drop:DROP TABLE nl_ant_marca"));
        const int inicioDoSegundo = posicaoDe(diario, QStringLiteral("real:drop:DROP TABLE nl_ant2_"));
        QVERIFY2(fimDoPrimeiro >= 0 && fimDoPrimeiro < inicioDoSegundo, "a sequência do lugar 1 sai inteira antes da do lugar 2");
        QCOMPARE(contaComSufixo(m, QStringLiteral("-R20261130T120000Z.nlcopia")), 2);
        QVERIFY(!temTabelaDoAnterior(m));
        QVERIFY(m.ops.travas.empty());
    } else if (caso == "trava_perdida_nao_apaga") {
        QCOMPARE(contagemDe(diario, QStringLiteral("real:drop:")), 0);
        QCOMPARE(contagemDe(diario, QStringLiteral("arquivo:renomear:")), 0);
    } else if (caso == "copia_some_entre_drops") {
        // A cópia sumiu depois do primeiro DROP: a conferência antes do segundo DROP para o lugar, sem DROP e sem R.
        QCOMPARE(contagemDe(diario, QStringLiteral("real:drop:")), 1);
        QCOMPARE(contagemDe(diario, QStringLiteral("arquivo:renomear:")), 0);
        QVERIFY(m.ops.travas.empty());
    } else {
        // posse_cai_entre_drops e banco_trocado_entre_drops: sai um DROP só, e nenhum R.
        QCOMPARE(contagemDe(diario, QStringLiteral("real:drop:")), 1);
        QCOMPARE(contagemDe(diario, QStringLiteral("arquivo:renomear:")), 0);
    }
}

void TstRetencaoAbertura::morteNaLimpezaRefazComRConservador_data()
{
    QTest::addColumn<QByteArray>("caso");
    QTest::addColumn<QString>("primeiraAbertura");
    QTest::addColumn<QString>("esperado");
    QTest::newRow("morte_antes_do_r") << QByteArray("morte_antes_do_r") << QStringLiteral("arquivo:renomear")
                                      << QStringLiteral("apagados=1 gravados=0 retidos=0 semcopia=0 renomeadas=1");
    QTest::newRow("morte_depois_do_r") << QByteArray("morte_depois_do_r") << QStringLiteral("real:drop_marca")
                                       << QStringLiteral("apagados=1 gravados=0 retidos=0 semcopia=0 renomeadas=0");
    QTest::newRow("interrompida_com_cofre_atrasado_fica") << QByteArray("interrompida_com_cofre_atrasado_fica")
                                                          << QStringLiteral("arquivo:renomear")
                                                          << QStringLiteral("apagados=0 gravados=0 retidos=0 semcopia=0 renomeadas=0");
}

void TstRetencaoAbertura::morteNaLimpezaRefazComRConservador()
{
    QFETCH(QByteArray, caso);
    QFETCH(QString, primeiraAbertura);
    QFETCH(QString, esperado);
    Mundo m;
    anteriorGuardado(m);
    const mid::CatalogoDeCopia produto = m.catalogo;
    m.ops.agoraSegundosUtc = servidorEm(48 * kHora);
    m.ops.agoraLocal = localEm(48 * kHora);
    m.ops.falhas << primeiraAbertura;
    ObservadorFalso observador{m.ops};
    auto operacoes = operacoesDe(m);
    // A primeira abertura morre no ponto da falha; o resultado dela não importa aqui.
    static_cast<void>(mid::retencaoNaAbertura(operacoes, produto, observador));
    m.ops.falhas.clear();
    m.ops.agoraLocal = localEm(49 * kHora);
    m.ops.diario.clear();
    mid::CatalogoDeCopia segunda = produto;
    if (caso == "interrompida_com_cofre_atrasado_fica") {
        // A segunda abertura vê um cofre atrasado e um produto com cifrada que sai: o lugar em LimpezaInterrompida fica.
        segunda = produtoComCifradaQueSai(m.catalogo);
        m.ops.cofreAtrasadoResposta = true;
    }
    const auto resultado = mid::retencaoNaAbertura(operacoes, segunda, observador);
    QCOMPARE(textoDoAnterior(resultado), esperado);

    if (caso == "morte_antes_do_r") {
        // O R do nome é o da segunda abertura (T0 mais 49 h, mais tarde que o real): conservador.
        QCOMPARE(entradasComPrefixo(m.ops.diario, QStringLiteral("real:drop:")),
                 (QStringList{QStringLiteral("real:drop:DROP TABLE nl_ant_marca")}));
        QCOMPARE(contaComSufixo(m, QStringLiteral("-R20261130T130000Z.nlcopia")), 1);
    } else if (caso == "interrompida_com_cofre_atrasado_fica") {
        QCOMPARE(contagemDe(m.ops.diario, QStringLiteral("real:drop:")), 0);
        QCOMPARE(contagemDe(m.ops.diario, QStringLiteral("arquivo:renomear:")), 0);
        QVERIFY2(contagemDe(m.ops.diario, QStringLiteral("cofres:atrasado")) > 0, "o cofre atrasado foi consultado");
    } else {
        QCOMPARE(contagemDe(m.ops.diario, QStringLiteral("arquivo:renomear:")), 0);
    }
}

void TstRetencaoAbertura::posTrocaSemResultadoRefeitaNaAbertura_data()
{
    QTest::addColumn<QByteArray>("caso");
    QTest::addColumn<QString>("esperado");
    QTest::newRow("aprovada") << QByteArray("aprovada") << QStringLiteral("apagados=0 gravados=1 retidos=0 semcopia=0 renomeadas=0");
    QTest::newRow("divergente") << QByteArray("divergente") << QStringLiteral("apagados=0 gravados=1 retidos=1 semcopia=0 renomeadas=0");
    QTest::newRow("binario_mais_novo_nao_confere")
        << QByteArray("binario_mais_novo_nao_confere") << QStringLiteral("apagados=0 gravados=0 retidos=0 semcopia=0 renomeadas=0");
}

void TstRetencaoAbertura::posTrocaSemResultadoRefeitaNaAbertura()
{
    QFETCH(QByteArray, caso);
    QFETCH(QString, esperado);
    Mundo m;
    anteriorGuardado(m);
    mid::CatalogoDeCopia produto = m.catalogo;
    // O resultado da marca volta a nulo: a pós-troca tem de ser refeita (coluna 7 da linha de oito colunas).
    (*m.ops.marcaPrimeiro)[0][7] = sql::Valor(sql::Nulo{});
    if (caso == "divergente") {
        m.ops.tabelaOrigem("nl_ant_t_itens")->linhas[0][1] = sql::Valor(QByteArray("divergente"));
    }
    if (caso == "binario_mais_novo_nao_confere") {
        // O binário tem três versões (N=3): a marca diz versão nova 2, então a refeitura não confere e não roda.
        sql::Migracao tres;
        tres.versao = 3;
        tres.descricao = QStringLiteral("tres");
        tres.checksum = checksumDe('C');
        produto.migracoes.push_back(tres);
        m.ops.migracoesDoBinario = produto.migracoes;
        // Como o ramo de k2_de_n3 (tst_migracao_banco.cpp): t_novos nasce em 3, e o par (2, 3) é o declarado com ela.
        mid::EntradaDeCopia novos = entradaNovos();
        novos.catalogo.versaoInicial = 3;
        produto.tabelas.push_back(novos);
        comTrocas(produto, conjuntoDoPar(sql::ParVersoes{2, 3}, true));
    }
    m.ops.agoraSegundosUtc = servidorEm(1 * kHora);
    m.ops.agoraLocal = localEm(48 * kHora);
    m.ops.diario.clear();
    ObservadorFalso observador{m.ops};
    auto operacoes = operacoesDe(m);
    const auto resultado = mid::retencaoNaAbertura(operacoes, produto, observador);
    QCOMPARE(textoDoAnterior(resultado), esperado);

    const QStringList& diario = m.ops.diario;
    const int listar = posicaoDe(diario, QStringLiteral("arquivo:listar"));
    if (caso == "aprovada" || caso == "divergente") {
        const QString resultadoGravado = caso == "aprovada" ? QStringLiteral("real:resultado:primeiro:aprovada")
                                                            : QStringLiteral("real:resultado:primeiro:retido");
        const int gravado = posicaoDe(diario, resultadoGravado);
        QVERIFY2(gravado >= 0 && (listar < 0 || gravado < listar), "a pós-troca é refeita antes de qualquer leitura de arquivo");
    } else {
        QCOMPARE(contagemDe(diario, QStringLiteral("real:resultado:")), 0);
        QCOMPARE(contagemDe(diario, QStringLiteral("origem:transacao:inicio")), 0);
    }
}

void TstRetencaoAbertura::prazoDoAnteriorNaAbertura_data()
{
    QTest::addColumn<QByteArray>("caso");
    QTest::addColumn<QString>("esperado");
    QTest::newRow("anterior_47h59_fica") << QByteArray("anterior_47h59_fica")
                                         << QStringLiteral("apagados=0 gravados=0 retidos=0 semcopia=0 renomeadas=0");
    QTest::newRow("anterior_48h_sai") << QByteArray("anterior_48h_sai")
                                      << QStringLiteral("apagados=1 gravados=0 retidos=0 semcopia=0 renomeadas=1");
    QTest::newRow("pelo_servidor_nao_pelo_local") << QByteArray("pelo_servidor_nao_pelo_local")
                                                  << QStringLiteral("apagados=0 gravados=0 retidos=0 semcopia=0 renomeadas=0");
    QTest::newRow("retido_fica_e_conta") << QByteArray("retido_fica_e_conta")
                                         << QStringLiteral("apagados=0 gravados=0 retidos=1 semcopia=0 renomeadas=0");
    QTest::newRow("marca_alheia_nao_apaga") << QByteArray("marca_alheia_nao_apaga") << QStringLiteral("migracao.anterior_alheio");
    QTest::newRow("servidor_atras_nao_remove") << QByteArray("servidor_atras_nao_remove")
                                               << QStringLiteral("apagados=0 gravados=0 retidos=0 semcopia=0 renomeadas=0");
    QTest::newRow("cofre_atrasado_nao_apaga") << QByteArray("cofre_atrasado_nao_apaga")
                                              << QStringLiteral("apagados=0 gravados=0 retidos=0 semcopia=0 renomeadas=0");
    QTest::newRow("citada_ausente_nao_apaga") << QByteArray("citada_ausente_nao_apaga")
                                              << QStringLiteral("apagados=0 gravados=0 retidos=0 semcopia=1 renomeadas=0");
}

void TstRetencaoAbertura::prazoDoAnteriorNaAbertura()
{
    QFETCH(QByteArray, caso);
    QFETCH(QString, esperado);
    Mundo m;
    anteriorGuardado(m);
    mid::CatalogoDeCopia produto = m.catalogo;
    qint64 servidor = servidorEm(48 * kHora);
    std::chrono::system_clock::time_point local = localEm(48 * kHora);
    if (caso == "anterior_47h59_fica") {
        servidor = servidorEm(48 * kHora - 1);
    } else if (caso == "pelo_servidor_nao_pelo_local") {
        servidor = servidorEm(kHora);
        local = localEm(100 * kHora);
    } else if (caso == "retido_fica_e_conta") {
        (*m.ops.marcaPrimeiro)[0][7] = sql::Valor(qint64(2));
        servidor = servidorEm(100 * kHora);
    } else if (caso == "marca_alheia_nao_apaga") {
        (*m.ops.marcaPrimeiro)[0][2] = sql::Valor(QByteArray("outro_banco"));
    } else if (caso == "servidor_atras_nao_remove") {
        servidor = servidorEm(-kHora);
    } else if (caso == "cofre_atrasado_nao_apaga") {
        produto = produtoComCifradaQueSai(m.catalogo);
        m.ops.cofreAtrasadoResposta = true;
        servidor = servidorEm(100 * kHora);
    } else if (caso == "citada_ausente_nao_apaga") {
        m.ops.arquivos.erase(QString::fromLatin1(nomeDaMarcaPrimeira(m)));
        servidor = servidorEm(100 * kHora);
    }
    m.ops.agoraSegundosUtc = servidor;
    m.ops.agoraLocal = local;
    m.ops.diario.clear();
    ObservadorFalso observador{m.ops};
    auto operacoes = operacoesDe(m);
    const auto resultado = mid::retencaoNaAbertura(operacoes, produto, observador);
    QCOMPARE(textoDoAnterior(resultado), esperado);

    if (caso == "cofre_atrasado_nao_apaga") {
        QVERIFY2(contagemDe(m.ops.diario, QStringLiteral("cofres:atrasado")) > 0, "o cofre atrasado foi consultado");
    }
    if (caso != "anterior_48h_sai") {
        QCOMPARE(contagemDe(m.ops.diario, QStringLiteral("real:drop:")), 0);
        QCOMPARE(contagemDe(m.ops.diario, QStringLiteral("arquivo:renomear:")), 0);
    }
}

QTEST_APPLESS_MAIN(TstRetencaoAbertura)
#include "tst_retencao_abertura.moc"
