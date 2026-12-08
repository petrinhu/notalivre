// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Testes de unidade da retenção na abertura (NL-3.1d, passo 7b, ordem seção 3.3 e emenda 3.5): sem servidor, com as frentes
// falsas de falsa_copia.h. Um slot por processo. A primeira asserção de cada linha é o QCOMPARE do resumo da retenção;
// os ajudantes conferem a própria montagem antes disso (QVERIFY2).

#include "falsa_copia.h"
#include "nl/mid/persistencia/migracao_banco.h"

#include <QDateTime>
#include <QStringList>
#include <QTimeZone>
#include <QtTest>

#include <chrono>
#include <cstdint>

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

constexpr qint64 kDia = 24 * kHora;

// Nome de cópia com a geração no instante `instante` e o aleatório fixo (o formato de nomeDaCopia).
QByteArray nomeDeCopiaEm(std::chrono::system_clock::time_point instante, std::uint64_t aleatorio)
{
    return mid::nomeDaCopia(instante, aleatorio).texto().toLatin1();
}

// O mesmo nome com R de saída `saida`, no formato de renomearComR (a falsa usa o mesmo carimbo).
QByteArray nomeComREm(const QByteArray& nome, std::chrono::system_clock::time_point saida)
{
    const QString carimbo = QDateTime::fromSecsSinceEpoch(segundosDo(saida), QTimeZone::utc())
                                .toString(QStringLiteral("yyyyMMdd'T'HHmmss'Z'"));
    QString comR = QString::fromLatin1(nome).chopped(QStringLiteral(".nlcopia").size());
    comR += QStringLiteral("-R") + carimbo + QStringLiteral(".nlcopia");
    return comR.toLatin1();
}

void plantaCopia(Mundo& m, const QByteArray& nome)
{
    m.ops.arquivos[QString::fromLatin1(nome)] = QByteArray("copia guardada");
}

// Cópia sem anterior vencida na abertura de L1 = T0 + 48 h: geração em L1 menos 48 h menos 30 dias menos 1 s.
QByteArray plantaOrfaVencida(Mundo& m)
{
    const QByteArray nome = nomeDeCopiaEm(localEm(-30 * kDia - 1), 0x2222222222222222ULL);
    plantaCopia(m, nome);
    return nome;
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
    // Só a abertura limpa: a cópia sem anterior vencida sai na abertura, e a migração de nada a migrar não apaga nada.
    void limpezaSoNaAbertura();
    // Prazo da cópia na abertura: pela geração (sem anterior) ou pelo R, e nunca só pelo relógio local.
    void prazoDaCopiaNaAbertura_data();
    void prazoDaCopiaNaAbertura();
    // Trilha da limpeza no log (NL-3.1d, 7d, S4 e S-2): cada remoção e cada lugar parado sai como migracao.limpeza.
    void limpezaDeixaTrilhaNoLog_data();
    void limpezaDeixaTrilhaNoLog();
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
    QTest::newRow("copia_corrompida_fica") << QByteArray("copia_corrompida_fica")
                                           << QStringLiteral("apagados=0 gravados=0 retidos=0 semcopia=1 renomeadas=0");
    QTest::newRow("integridade_com_falha_fica") << QByteArray("integridade_com_falha_fica")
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
    if (caso == "copia_corrompida_fica") {
        m.ops.copiasCorrompidas.insert(nomeDaMarcaPrimeira(m));
    }
    if (caso == "integridade_com_falha_fica") {
        m.ops.falhas.append(QStringLiteral("arquivo:integridade"));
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
    } else if (caso == "copia_corrompida_fica" || caso == "integridade_com_falha_fica") {
        // A cópia não passa na conferência de integridade (ou a conferência falha): o lugar fica, sem DROP e sem R.
        QCOMPARE(contagemDe(diario, QStringLiteral("real:drop:")), 0);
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

void TstRetencaoAbertura::limpezaSoNaAbertura()
{
    // Mundo A: a abertura limpa o anterior vencido e a cópia sem anterior vencida, e guarda a cópia do R.
    Mundo a;
    anteriorGuardado(a);
    const QByteArray orfa = plantaOrfaVencida(a);
    a.ops.agoraSegundosUtc = servidorEm(48 * kHora);
    a.ops.agoraLocal = localEm(48 * kHora);
    a.ops.diario.clear();
    ObservadorFalso observadorA{a.ops};
    auto operacoesA = operacoesDe(a);
    const auto resultadoA = mid::retencaoNaAbertura(operacoesA, a.catalogo, observadorA);
    const QString textoA = textoDoAnterior(resultadoA) + QStringLiteral(" | ") + textoDasCopias(resultadoA);
    QCOMPARE(textoA, QStringLiteral("apagados=1 gravados=0 retidos=0 semcopia=0 renomeadas=1 | removidas=1 guardadas=1 ignoradas=0"));
    QVERIFY(!a.ops.arquivos.contains(QString::fromLatin1(orfa)));

    // Mundo B, igual: a migração de nada a migrar não apaga o anterior, nem a cópia, nem sai R ou remoção.
    Mundo b;
    anteriorGuardado(b);
    plantaOrfaVencida(b);
    b.ops.agoraSegundosUtc = servidorEm(48 * kHora);
    b.ops.agoraLocal = localEm(48 * kHora);
    b.ops.diario.clear();
    mid::ObservadorDaMigracao observadorB;
    auto operacoesB = operacoesDe(b);
    const auto migrado = mid::migrarBanco(operacoesB, b.catalogo, mid::ConfirmacaoDaMigracao::doUsuario(), observadorB);
    QVERIFY2(migrado.has_value(), "a migração de nada a migrar deu erro");
    QCOMPARE(contagemDe(b.ops.diario, QStringLiteral("real:drop:")), 0);
    QCOMPARE(contagemDe(b.ops.diario, QStringLiteral("arquivo:renomear:")), 0);
    QCOMPARE(contagemDe(b.ops.diario, QStringLiteral("arquivo:remover:")), 0);
    QVERIFY(temTabelaDoAnterior(b));
    QCOMPARE(static_cast<int>(b.ops.arquivos.size()), 2);
}

void TstRetencaoAbertura::prazoDaCopiaNaAbertura_data()
{
    QTest::addColumn<QByteArray>("caso");
    QTest::addColumn<QString>("esperado");
    QTest::newRow("sem_anterior_vencida_sai") << QByteArray("sem_anterior_vencida_sai")
                                              << QStringLiteral("removidas=1 guardadas=0 ignoradas=0");
    QTest::newRow("sem_anterior_um_segundo_antes_fica") << QByteArray("sem_anterior_um_segundo_antes_fica")
                                                        << QStringLiteral("removidas=0 guardadas=1 ignoradas=0");
    QTest::newRow("com_r_vencida_sai") << QByteArray("com_r_vencida_sai") << QStringLiteral("removidas=1 guardadas=0 ignoradas=0");
    QTest::newRow("citada_fica") << QByteArray("citada_fica") << QStringLiteral("removidas=0 guardadas=1 ignoradas=0");
    QTest::newRow("citada_com_r_fica_outra_sai") << QByteArray("citada_com_r_fica_outra_sai")
                                                 << QStringLiteral("removidas=1 guardadas=1 ignoradas=0");
    QTest::newRow("fora_do_padrao_fica") << QByteArray("fora_do_padrao_fica") << QStringLiteral("removidas=0 guardadas=0 ignoradas=1");
    QTest::newRow("relogio_local_atras_nao_remove") << QByteArray("relogio_local_atras_nao_remove")
                                                    << QStringLiteral("removidas=0 guardadas=1 ignoradas=0");
    QTest::newRow("insegura_ignorada") << QByteArray("insegura_ignorada") << QStringLiteral("removidas=1 guardadas=0 ignoradas=1");
    QTest::newRow("salto_local_adiante_nao_remove") << QByteArray("salto_local_adiante_nao_remove")
                                                    << QStringLiteral("removidas=0 guardadas=1 ignoradas=0");
    QTest::newRow("sem_servidor_nao_remove") << QByteArray("sem_servidor_nao_remove") << QStringLiteral("teste.falha.estado:agora");
    // 8b (ordem 3.3, emenda 14): a guarda da remoção confere posse e banco antes de cada removerCopia.
    QTest::newRow("posse_caida_nao_remove") << QByteArray("posse_caida_nao_remove") << QStringLiteral("migracao.trava_perdida");
    QTest::newRow("banco_trocado_nao_remove") << QByteArray("banco_trocado_nao_remove") << QStringLiteral("migracao.banco_trocado");
    QTest::newRow("banco_trocado_entre_remocoes") << QByteArray("banco_trocado_entre_remocoes") << QStringLiteral("migracao.banco_trocado");
}

void TstRetencaoAbertura::prazoDaCopiaNaAbertura()
{
    QFETCH(QByteArray, caso);
    QFETCH(QString, esperado);
    Mundo m;
    // Abertura em L = T0 + 100 dias, com o servidor em L (S = L), salvo nas linhas que dizem outro.
    qint64 servidor = servidorEm(100 * kDia);
    std::chrono::system_clock::time_point local = localEm(100 * kDia);
    mid::CatalogoDeCopia produto = m.catalogo;
    QByteArray citadaComR;
    QByteArray outraComR;
    if (caso == "citada_fica") {
        anteriorGuardado(m);
        servidor = servidorEm(kHora);
    } else if (caso == "citada_com_r_fica_outra_sai") {
        // Montagem da cofre_atrasado_nao_apaga: o anterior fica, o cofre atrasado não deixa apagar. Marca viva cita o nome sem R;
        // o arquivo citado sai do mapa e entram a cópia com R da mesma geração (vencida) e outra cópia com R vencida.
        anteriorGuardado(m);
        produto = produtoComCifradaQueSai(m.catalogo);
        m.ops.cofreAtrasadoResposta = true;
        const QByteArray citada = nomeDaMarcaPrimeira(m);
        m.ops.arquivos.erase(QString::fromLatin1(citada));
        citadaComR = nomeComREm(citada, localEm(70 * kDia));
        outraComR = nomeComREm(nomeDeCopiaEm(localEm(60 * kDia), 0x2222222222222222ULL), localEm(70 * kDia));
        plantaCopia(m, citadaComR);
        plantaCopia(m, outraComR);
    } else {
        realEmK1(m);
    }
    if (caso == "sem_anterior_vencida_sai") {
        plantaCopia(m, nomeDeCopiaEm(localEm(68 * kDia), 0x1111111111111111ULL));
    } else if (caso == "sem_anterior_um_segundo_antes_fica") {
        plantaCopia(m, nomeDeCopiaEm(localEm(68 * kDia + 1), 0x1111111111111111ULL));
    } else if (caso == "com_r_vencida_sai") {
        const QByteArray base = nomeDeCopiaEm(localEm(60 * kDia), 0x1111111111111111ULL);
        plantaCopia(m, nomeComREm(base, localEm(70 * kDia)));
    } else if (caso == "fora_do_padrao_fica") {
        plantaCopia(m, QByteArrayLiteral("notas.txt"));
    } else if (caso == "relogio_local_atras_nao_remove") {
        plantaCopia(m, nomeDeCopiaEm(localEm(100 * kDia + kHora), 0x1111111111111111ULL));
    } else if (caso == "insegura_ignorada") {
        plantaCopia(m, nomeDeCopiaEm(localEm(68 * kDia), 0x1111111111111111ULL));
        const QByteArray insegura = nomeDeCopiaEm(localEm(68 * kDia), 0x2222222222222222ULL);
        plantaCopia(m, insegura);
        m.ops.removerInseguro.insert(insegura);
    } else if (caso == "salto_local_adiante_nao_remove") {
        // S = T0 e L = S mais 100 dias: a geração em S menos 1 h é vencida pelo relógio local, nunca pelo do servidor.
        servidor = servidorEm(0);
        plantaCopia(m, nomeDeCopiaEm(localEm(-kHora), 0x1111111111111111ULL));
    } else if (caso == "sem_servidor_nao_remove") {
        plantaCopia(m, nomeDeCopiaEm(localEm(68 * kDia), 0x1111111111111111ULL));
        m.ops.falhas.append(QStringLiteral("estado:agora"));
    } else if (caso == "posse_caida_nao_remove") {
        plantaCopia(m, nomeDeCopiaEm(localEm(68 * kDia), 0x1111111111111111ULL));
        m.ops.posseDaBase = false;
    } else if (caso == "banco_trocado_nao_remove") {
        plantaCopia(m, nomeDeCopiaEm(localEm(68 * kDia), 0x1111111111111111ULL));
        m.ops.conexaoMudaDepoisDaListagem = true;
    } else if (caso == "banco_trocado_entre_remocoes") {
        // Duas cópias vencidas: a guarda tem de conferir o banco antes de cada remoção, não só antes do laço (8b2).
        plantaCopia(m, nomeDeCopiaEm(localEm(68 * kDia), 0x1111111111111111ULL));
        plantaCopia(m, nomeDeCopiaEm(localEm(68 * kDia), 0x2222222222222222ULL));
        m.ops.conexaoMudaDepoisDoPrimeiroRemover = true;
    }
    m.ops.agoraSegundosUtc = servidor;
    m.ops.agoraLocal = local;
    m.ops.diario.clear();
    ObservadorFalso observador{m.ops};
    auto operacoes = operacoesDe(m);
    const auto resultado = mid::retencaoNaAbertura(operacoes, produto, observador);
    QCOMPARE(textoDasCopias(resultado), esperado);

    if (caso == "citada_com_r_fica_outra_sai") {
        QVERIFY2(m.ops.arquivos.contains(QString::fromLatin1(citadaComR)), "a cópia com R da citada, da mesma geração, tem de ficar");
        QVERIFY2(!m.ops.arquivos.contains(QString::fromLatin1(outraComR)), "a outra cópia com R vencida tem de sair");
    }

    if (caso == "fora_do_padrao_fica") {
        QVERIFY2(m.ops.arquivos.contains(QStringLiteral("notas.txt")), "a cópia fora do padrão tem de ficar na pasta");
    }
    if (esperado.startsWith(QStringLiteral("removidas=0")) || esperado.startsWith(QStringLiteral("teste."))) {
        QCOMPARE(contagemDe(m.ops.diario, QStringLiteral("arquivo:remover:")), 0);
    }
    if (caso == "banco_trocado_entre_remocoes") {
        QCOMPARE(contagemDe(m.ops.diario, QStringLiteral("arquivo:remover:")), 1);
    }
    if (caso == "posse_caida_nao_remove" || caso == "banco_trocado_nao_remove") {
        QCOMPARE(contagemDe(m.ops.diario, QStringLiteral("arquivo:remover:")), 0);
        QVERIFY2(m.ops.arquivos.contains(QString::fromLatin1(nomeDeCopiaEm(localEm(68 * kDia), 0x1111111111111111ULL))),
                 "a cópia vencida tem de continuar na pasta quando a guarda recusa");
    }
}

void TstRetencaoAbertura::limpezaDeixaTrilhaNoLog_data()
{
    QTest::addColumn<QByteArray>("caso");
    QTest::addColumn<QString>("esperado");
    // Instantes do servidor: T0 + 48 h = 1796040000 e T0 + 100 dias = 1804507200, com T0 = 1795867200 (2026-11-28 12:00 UTC).
    QTest::newRow("anterior_apagado")
        << QByteArray("anterior_apagado")
        << QStringLiteral("migracao.limpeza acao=apagar_tabela_do_anterior lugar=1 instanteServidor=1796040000 codigo=|"
                          "migracao.limpeza acao=apagar_tabela_do_anterior lugar=1 instanteServidor=1796040000 codigo=|"
                          "migracao.limpeza acao=renomear_copia lugar=1 instanteServidor=1796040000 codigo=|"
                          "migracao.limpeza acao=apagar_marca_do_anterior lugar=1 instanteServidor=1796040000 codigo=");
    QTest::newRow("copia_removida")
        << QByteArray("copia_removida")
        << QStringLiteral("migracao.limpeza acao=remover_copia lugar=0 instanteServidor=1804507200 codigo=");
    // Os códigos com ':' ficam como estão: este teste prova o evento que a retenção emite; a filtragem do código no log
    // é provada pela linha de código fora do padrão em tst_adaptadores_copia (camposDaLimpezaSoDaAllowlist).
    QTest::newRow("drop_falha")
        << QByteArray("drop_falha")
        << QStringLiteral("migracao.limpeza acao=apagar_tabela_do_anterior lugar=1 instanteServidor=1796040000 codigo=teste.falha.real:drop");
    QTest::newRow("copia_some_entre_drops_registra")
        << QByteArray("copia_some_entre_drops_registra")
        << QStringLiteral("migracao.limpeza acao=apagar_tabela_do_anterior lugar=1 instanteServidor=1796040000 codigo=|"
                          "migracao.limpeza acao=lugar_parado lugar=1 instanteServidor=1796040000 codigo=copia.ausente");
    QTest::newRow("copia_corrompida_registra")
        << QByteArray("copia_corrompida_registra")
        << QStringLiteral("migracao.limpeza acao=lugar_parado lugar=1 instanteServidor=1796040000 codigo=copia.arquivo_corrompido");
    // Mesmo caso dos códigos com ':' (ver o comentário de drop_falha).
    QTest::newRow("integridade_com_falha_registra")
        << QByteArray("integridade_com_falha_registra")
        << QStringLiteral("migracao.limpeza acao=lugar_parado lugar=1 instanteServidor=1796040000 codigo=teste.falha.arquivo:integridade");
}

void TstRetencaoAbertura::limpezaDeixaTrilhaNoLog()
{
    QFETCH(QByteArray, caso);
    QFETCH(QString, esperado);
    Mundo m;
    mid::CatalogoDeCopia produto = m.catalogo;
    qint64 servidor = servidorEm(48 * kHora);
    std::chrono::system_clock::time_point local = localEm(48 * kHora);
    if (caso == "copia_removida") {
        // Montagem da sem_anterior_vencida_sai: sem anterior, a cópia de 68 dias sai na abertura de 100 dias.
        realEmK1(m);
        plantaCopia(m, nomeDeCopiaEm(localEm(68 * kDia), 0x1111111111111111ULL));
        servidor = servidorEm(100 * kDia);
        local = localEm(100 * kDia);
    } else {
        anteriorGuardado(m);
    }
    if (caso == "drop_falha") {
        m.ops.falhas.append(QStringLiteral("real:drop"));
    }
    if (caso == "copia_some_entre_drops_registra") {
        m.ops.copiaSomeDepoisDoPrimeiroDrop = true;
    }
    if (caso == "copia_corrompida_registra") {
        m.ops.copiasCorrompidas.insert(nomeDaMarcaPrimeira(m));
    }
    if (caso == "integridade_com_falha_registra") {
        m.ops.falhas.append(QStringLiteral("arquivo:integridade"));
    }
    m.ops.agoraSegundosUtc = servidor;
    m.ops.agoraLocal = local;
    m.ops.diario.clear();
    ObservadorFalso observador{m.ops};
    auto operacoes = operacoesDe(m);
    static_cast<void>(mid::retencaoNaAbertura(operacoes, produto, observador));

    const QStringList limpezas = m.ops.eventos.filter(QStringLiteral("migracao.limpeza"));
    QCOMPARE(limpezas.join(QLatin1Char('|')), esperado);
    for (const QString& linha : limpezas) {
        QVERIFY2(!linha.contains(QLatin1String("nl_ant")) && !linha.contains(QLatin1String("copia-"))
                     && !linha.contains(QLatin1Char('/')) && !linha.contains(QLatin1String("notalivre_produto")),
                 "a trilha não leva nome de tabela, de arquivo, caminho nem banco");
    }
}

QTEST_APPLESS_MAIN(TstRetencaoAbertura)
#include "tst_retencao_abertura.moc"
