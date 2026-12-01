// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Testes da preservação das linhas na restauração (NL-3.1d, passo 2, DA-3.1d.6): funções puras sobre linhas montadas à
// mão, sem servidor e sem arquivo. Cada linha de dados termina em uma única QCOMPARE de um texto que é o código do erro,
// "<ok>" ou "<sem regra>".

#include <nl/foundation/sql/copia_preservacao.h>

#include <QByteArray>
#include <QDate>
#include <QString>
#include <QtTest>

#include <nl/base/erro.h>

#include <cstdint>
#include <expected>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace sql = nl::foundation::sql;

namespace {

// Valores de linha, pelo tipo da coluna. Texto e bytes são o mesmo alternativo do Valor (QByteArray).
sql::Valor inteiro(qint64 valor) { return sql::Valor(valor); }
sql::Valor texto(const char* valor) { return sql::Valor(QByteArray(valor)); }
sql::Valor nulo() { return sql::Valor(sql::Nulo{}); }
sql::Valor dia(int ano, int mes, int diaDoMes) { return sql::Valor(QDate(ano, mes, diaDoMes)); }

// Linha de valores, anexados um a um: a construção por initializer_list dispara maybe-uninitialized no GCC 16 com -O3.
template <typename... Valores>
sql::Linha linha(Valores&&... valores)
{
    sql::Linha resultado;
    resultado.reserve(sizeof...(Valores));
    (resultado.append(sql::Valor(std::forward<Valores>(valores))), ...);
    return resultado;
}

// Colunas da tabela_a na versão 1 (k) e na versão 2 (N), e variantes para as recusas de tipo e de chave.
const sql::ColunaCatalogo kColunasA1[] = {
    {"id", sql::TipoColunaCopia::Inteiro},
    {"nome", sql::TipoColunaCopia::Texto},
    {"dados", sql::TipoColunaCopia::Bytes},
    {"valor_centavos", sql::TipoColunaCopia::Inteiro},
    {"emitida_em", sql::TipoColunaCopia::Data},
    {"antiga", sql::TipoColunaCopia::Texto},
};
const sql::ColunaCatalogo kColunasA2[] = {
    {"id", sql::TipoColunaCopia::Inteiro},
    {"nome", sql::TipoColunaCopia::Texto},
    {"dados", sql::TipoColunaCopia::Bytes},
    {"valor_centavos", sql::TipoColunaCopia::Inteiro},
    {"emitida_em", sql::TipoColunaCopia::Data},
    {"obs", sql::TipoColunaCopia::Texto},
    {"nivel", sql::TipoColunaCopia::Inteiro},
    {"apelido", sql::TipoColunaCopia::Texto},
};
const sql::ColunaCatalogo kColunasA2ValorTexto[] = {
    {"id", sql::TipoColunaCopia::Inteiro},
    {"nome", sql::TipoColunaCopia::Texto},
    {"dados", sql::TipoColunaCopia::Bytes},
    {"valor_centavos", sql::TipoColunaCopia::Texto},
    {"emitida_em", sql::TipoColunaCopia::Data},
    {"obs", sql::TipoColunaCopia::Texto},
    {"nivel", sql::TipoColunaCopia::Inteiro},
    {"apelido", sql::TipoColunaCopia::Texto},
};
const sql::ColunaCatalogo kColunasA2DadosTexto[] = {
    {"id", sql::TipoColunaCopia::Inteiro},
    {"nome", sql::TipoColunaCopia::Texto},
    {"dados", sql::TipoColunaCopia::Texto},
    {"valor_centavos", sql::TipoColunaCopia::Inteiro},
    {"emitida_em", sql::TipoColunaCopia::Data},
    {"obs", sql::TipoColunaCopia::Texto},
    {"nivel", sql::TipoColunaCopia::Inteiro},
    {"apelido", sql::TipoColunaCopia::Texto},
};
const sql::ColunaCatalogo kColunasC[] = {{"id", sql::TipoColunaCopia::Inteiro}};
const sql::ColunaCatalogo kColunasN[] = {
    {"id", sql::TipoColunaCopia::Inteiro},
    {"nome", sql::TipoColunaCopia::Texto},
};
const QByteArrayView kChaveId[] = {"id"};
const QByteArrayView kChaveIdNome[] = {"id", "nome"};

// Entrada de catálogo de teste: os SQL são literais, como no produto; a faixa é a versão dada.
sql::EntradaCatalogo entradaDe(QByteArrayView tabela, std::span<const sql::ColunaCatalogo> colunas,
                               std::span<const QByteArrayView> chave, int versao)
{
    return sql::EntradaCatalogo{
        tabela,
        colunas,
        chave,
        sql::Consulta::de("SELECT id FROM tabela ORDER BY id LIMIT 3"),
        sql::Consulta::de("SELECT id FROM tabela WHERE id > ? ORDER BY id LIMIT 3"),
        sql::Consulta::de("INSERT INTO tabela (id) VALUES (?)"),
        versao,
        versao,
    };
}

// Catálogo padrão: tabela_c só em k, tabela_a em k (v1) e N (v2), tabela_n só em N.
std::vector<sql::EntradaCatalogo> catalogoPadrao()
{
    return {
        entradaDe("tabela_c", kColunasC, kChaveId, 1),
        entradaDe("tabela_a", kColunasA1, kChaveId, 1),
        entradaDe("tabela_a", kColunasA2, kChaveId, 2),
        entradaDe("tabela_n", kColunasN, kChaveId, 2),
    };
}

// Catálogo de duas versões com a tabela_a de N trocada (tipo ou chave).
std::vector<sql::EntradaCatalogo> catalogoCom(std::span<const sql::ColunaCatalogo> colunasN,
                                              std::span<const QByteArrayView> chaveN)
{
    return {
        entradaDe("tabela_a", kColunasA1, kChaveId, 1),
        entradaDe("tabela_a", colunasN, chaveN, 2),
    };
}

sql::PadraoDaColunaNova padraoDe(QByteArrayView tabela, QByteArrayView coluna, sql::Valor valor)
{
    return sql::PadraoDaColunaNova{tabela, coluna, std::move(valor)};
}

std::vector<sql::PadraoDaColunaNova> padroesPadrao()
{
    return {
        padraoDe("tabela_a", "obs", texto("")),
        padraoDe("tabela_a", "nivel", inteiro(0)),
        padraoDe("tabela_a", "apelido", nulo()),
    };
}

// Caso de uma página: o par, o catálogo, os padrões, a tabela e as duas páginas.
struct Caso {
    std::vector<sql::EntradaCatalogo> catalogo;
    sql::ParVersoes par{1, 2};
    QByteArray tabela;
    std::vector<sql::PadraoDaColunaNova> padroes;
    sql::Linhas real;
    sql::Linhas temporario;
};

Caso casoPadrao()
{
    Caso caso;
    caso.catalogo = catalogoPadrao();
    caso.tabela = QByteArray("tabela_a");
    caso.padroes = padroesPadrao();
    return caso;
}

// Linha da tabela_a como o real a lê (k: seis colunas).
sql::Linha linhaReal(qint64 id, qint64 valor = 100)
{
    return linha(inteiro(id), texto("Ana"), texto("dados"), inteiro(valor), dia(2026, 1, 1), texto("x"));
}

// Linha da tabela_a como o temporário a grava (N: oito colunas, com os três padrões).
sql::Linha linhaTemporario(qint64 id, qint64 valor = 100)
{
    return linha(inteiro(id), texto("Ana"), texto("dados"), inteiro(valor), dia(2026, 1, 1),
                      texto(""), inteiro(0), nulo());
}

// Texto do resultado de uma página: o código do primeiro erro, "<ok>", ou "<sem regra>" sem a tabela no plano.
QByteArray codigoDo(const std::expected<void, nl::base::Erro>& resultado)
{
    return resultado ? QByteArray("<ok>") : QByteArray::fromStdString(resultado.error().codigo());
}

QByteArray resultadoDaPagina(const Caso& caso)
{
    const auto plano = sql::planoDePreservacao(caso.catalogo, caso.par, caso.padroes);
    if (!plano) {
        return QByteArray::fromStdString(plano.error().codigo());
    }
    for (const sql::PreservacaoDaTabela& regra : *plano) {
        if (regra.tabela == caso.tabela) {
            return codigoDo(sql::conferirPaginaPreservada(regra, caso.real, caso.temporario));
        }
    }
    return QByteArray("<sem regra>");
}

// Casos da nl_migracao: par (1, 3), catálogo de três migrações e as duas páginas.
struct CasoNl {
    std::vector<sql::Migracao> catalogo;
    sql::ParVersoes par{1, 3};
    sql::Linhas real;
    sql::Linhas temporario;
};

sql::Linha linhaMigracao(qint64 versao, const char* descricao, char marca, const char* aplicada, qint64 sucesso = 1)
{
    QByteArray checksum(32, marca);
    return linha(inteiro(versao), texto(descricao), sql::Valor(std::move(checksum)), texto(aplicada),
                      inteiro(sucesso));
}

std::vector<sql::Migracao> catalogoTresMigracoes()
{
    return {
        sql::Migracao{1, QStringLiteral("a"), QByteArray(), QByteArray(32, 'a')},
        sql::Migracao{2, QStringLiteral("b"), QByteArray(), QByteArray(32, 'b')},
        sql::Migracao{3, QStringLiteral("c"), QByteArray(), QByteArray(32, 'c')},
    };
}

QByteArray resultadoDaMigracao(const CasoNl& caso)
{
    return codigoDo(sql::conferirNlMigracaoPreservada(caso.par, caso.catalogo, caso.real, caso.temporario));
}

// Casos por slot: o nome da linha de dados escolhe o caso. Nome desconhecido vira tabela sem regra, que nunca passa.
Caso casoDeLinhasIguais(std::string_view nome)
{
    Caso caso = casoPadrao();
    if (nome == "uma_linha") {
        caso.real = {linhaReal(1)};
        caso.temporario = {linhaTemporario(1)};
    } else if (nome == "varias_linhas") {
        caso.real = {linhaReal(1), linhaReal(2), linhaReal(3)};
        caso.temporario = {linhaTemporario(1), linhaTemporario(2), linhaTemporario(3)};
    } else if (nome == "paginas_vazias") {
        // Página vazia nos dois lados: a última página de uma tabela sem sobra.
    } else if (nome == "dinheiro_nos_extremos") {
        caso.real = {linhaReal(1, std::numeric_limits<qint64>::min()), linhaReal(2, std::numeric_limits<qint64>::max())};
        caso.temporario = {linhaTemporario(1, std::numeric_limits<qint64>::min()),
                           linhaTemporario(2, std::numeric_limits<qint64>::max())};
    } else {
        caso.tabela = QByteArray("<sem caso>");
    }
    return caso;
}

Caso casoDeValorAlterado(std::string_view nome)
{
    Caso caso = casoPadrao();
    caso.real = {linhaReal(1)};
    caso.temporario = {linhaTemporario(1)};
    if (nome == "coluna_em_claro") {
        caso.temporario[0][1] = texto("Ana ");
    } else if (nome == "coluna_de_bytes") {
        caso.temporario[0][2] = texto("dadoS");
    } else if (nome == "inteiro_de_dinheiro") {
        caso.real[0][3] = inteiro(9007199254740993LL);
        caso.temporario[0][3] = inteiro(9007199254740992LL);
    } else if (nome == "nulo_virou_valor") {
        caso.real[0][1] = nulo();
        caso.temporario[0][1] = texto("");
    } else if (nome == "data") {
        caso.temporario[0][4] = dia(2026, 1, 2);
    } else {
        caso.tabela = QByteArray("<sem caso>");
    }
    return caso;
}

Caso casoDeLinhaAMaisOuAMenos(std::string_view nome)
{
    Caso caso = casoPadrao();
    if (nome == "linha_a_menos_no_temporario") {
        caso.real = {linhaReal(1), linhaReal(2)};
        caso.temporario = {linhaTemporario(1)};
    } else if (nome == "linha_a_mais_no_temporario") {
        caso.real = {linhaReal(1)};
        caso.temporario = {linhaTemporario(1), linhaTemporario(2)};
    } else if (nome == "chave_trocada") {
        caso.real = {linhaReal(1)};
        caso.temporario = {linhaTemporario(2)};
    } else {
        caso.tabela = QByteArray("<sem caso>");
    }
    return caso;
}

Caso casoDeColunaNovaAprova(std::string_view nome)
{
    Caso caso = casoPadrao();
    if (nome == "texto_inteiro_e_nulo") {
        caso.real = {linhaReal(1)};
        caso.temporario = {linhaTemporario(1)};
    } else if (nome == "varias_linhas") {
        caso.real = {linhaReal(1), linhaReal(2)};
        caso.temporario = {linhaTemporario(1), linhaTemporario(2)};
    } else {
        caso.tabela = QByteArray("<sem caso>");
    }
    return caso;
}

Caso casoDeColunaNovaReprova(std::string_view nome)
{
    Caso caso = casoPadrao();
    caso.real = {linhaReal(1)};
    caso.temporario = {linhaTemporario(1)};
    if (nome == "texto_diferente_do_padrao") {
        caso.temporario[0][5] = texto("x");
    } else if (nome == "nulo_no_lugar_de_zero") {
        caso.temporario[0][6] = nulo();
    } else if (nome == "texto_no_lugar_de_nulo") {
        caso.temporario[0][7] = texto("");
    } else if (nome == "sem_padrao_declarado") {
        caso.padroes.erase(caso.padroes.begin());   // sai o padrão de obs
    } else if (nome == "padrao_sem_coluna_nova") {
        caso.padroes.push_back(padraoDe("tabela_a", "nome", texto("")));   // nome existe em k: o padrão sobra
    } else {
        caso.tabela = QByteArray("<sem caso>");
    }
    return caso;
}

Caso casoDeTabelaNova(std::string_view nome)
{
    Caso caso = casoPadrao();
    caso.tabela = QByteArray("tabela_n");
    if (nome == "com_uma_linha") {
        caso.temporario = {linha(inteiro(1), texto("Ana"))};
    } else if (nome == "vazia_aprova") {
        // Tabela nova sem linha: a regra SoEmN aceita a página vazia.
    } else {
        caso.tabela = QByteArray("<sem caso>");
    }
    return caso;
}

Caso casoDeMudancaDeTipo(std::string_view nome)
{
    Caso caso = casoPadrao();
    if (nome == "inteiro_para_texto") {
        caso.catalogo = catalogoCom(kColunasA2ValorTexto, kChaveId);
    } else if (nome == "bytes_para_texto") {
        caso.catalogo = catalogoCom(kColunasA2DadosTexto, kChaveId);
    } else if (nome == "chave_primaria_mudou") {
        caso.catalogo = catalogoCom(kColunasA2, kChaveIdNome);
    } else {
        caso.tabela = QByteArray("<sem caso>");
    }
    return caso;
}

std::vector<sql::Migracao> catalogoNl() { return catalogoTresMigracoes(); }

CasoNl casoDeNlMigracao(std::string_view nome)
{
    CasoNl caso;
    caso.catalogo = catalogoNl();
    const sql::Linha antiga = linhaMigracao(1, "a", 'a', "2026-11-01 10:00:00.000000");
    const sql::Linha nova2 = linhaMigracao(2, "b", 'b', "2026-12-01 09:00:00.000000");
    const sql::Linha nova3 = linhaMigracao(3, "c", 'c', "2026-12-01 09:00:00.000000");
    caso.real = {antiga};
    caso.temporario = {antiga, nova2, nova3};
    if (nome == "linhas_novas_do_catalogo") {
        // Caso base: o temporário é o real mais as linhas novas do catálogo.
    } else if (nome == "linha_antiga_mudada") {
        caso.temporario[0] = linhaMigracao(1, "a", 'z', "2026-11-01 10:00:00.000000");
    } else if (nome == "linha_antiga_com_aplicada_em_mudado") {
        caso.temporario[0] = linhaMigracao(1, "a", 'a', "2026-11-01 10:00:00.000001");
    } else if (nome == "linha_nova_com_checksum_errado") {
        caso.temporario[1] = linhaMigracao(2, "b", 'x', "2026-12-01 09:00:00.000000");
    } else if (nome == "linha_nova_com_sucesso_zero") {
        caso.temporario[1] = linhaMigracao(2, "b", 'b', "2026-12-01 09:00:00.000000", 0);
    } else if (nome == "linha_nova_com_descricao_errada") {
        caso.temporario[1] = linhaMigracao(2, "B", 'b', "2026-12-01 09:00:00.000000");
    } else if (nome == "linha_a_mais_fora_do_catalogo") {
        caso.temporario.push_back(linhaMigracao(4, "d", 'd', "2026-12-01 09:00:00.000000"));
    } else if (nome == "linha_nova_faltando") {
        caso.temporario.pop_back();
    } else {
        caso.par = sql::ParVersoes{0, 0};   // nome desconhecido: par inválido, nunca passa
    }
    return caso;
}

} // namespace

class TstCopiaPreservacao : public QObject
{
    Q_OBJECT

private slots:
    void linhasIguaisAprovam();
    void linhasIguaisAprovam_data();
    void valorAlteradoPelaMigracaoReprova();
    void valorAlteradoPelaMigracaoReprova_data();
    void linhaAMaisOuAMenosReprova();
    void linhaAMaisOuAMenosReprova_data();
    void colunaNovaComPadraoAprova();
    void colunaNovaComPadraoAprova_data();
    void colunaNovaForaDoPadraoReprova();
    void colunaNovaForaDoPadraoReprova_data();
    void tabelaNovaComLinhaReprova();
    void tabelaNovaComLinhaReprova_data();
    void mudancaDeTipoRecusada();
    void mudancaDeTipoRecusada_data();
    void nlMigracaoGanhaSoAsLinhasDoCatalogo();
    void nlMigracaoGanhaSoAsLinhasDoCatalogo_data();
};

void TstCopiaPreservacao::linhasIguaisAprovam()
{
    QFETCH(QByteArray, esperado);
    QCOMPARE(resultadoDaPagina(casoDeLinhasIguais(std::string_view(QTest::currentDataTag()))), esperado);
}

void TstCopiaPreservacao::linhasIguaisAprovam_data()
{
    QTest::addColumn<QByteArray>("esperado");
    QTest::newRow("uma_linha") << QByteArray("<ok>");
    QTest::newRow("varias_linhas") << QByteArray("<ok>");
    QTest::newRow("paginas_vazias") << QByteArray("<ok>");
    QTest::newRow("dinheiro_nos_extremos") << QByteArray("<ok>");
}

void TstCopiaPreservacao::valorAlteradoPelaMigracaoReprova()
{
    QFETCH(QByteArray, esperado);
    QCOMPARE(resultadoDaPagina(casoDeValorAlterado(std::string_view(QTest::currentDataTag()))), esperado);
}

void TstCopiaPreservacao::valorAlteradoPelaMigracaoReprova_data()
{
    QTest::addColumn<QByteArray>("esperado");
    QTest::newRow("coluna_em_claro") << QByteArray("migracao.preservacao_divergente");
    QTest::newRow("coluna_de_bytes") << QByteArray("migracao.preservacao_divergente");
    QTest::newRow("inteiro_de_dinheiro") << QByteArray("migracao.preservacao_divergente");
    QTest::newRow("nulo_virou_valor") << QByteArray("migracao.preservacao_divergente");
    QTest::newRow("data") << QByteArray("migracao.preservacao_divergente");
}

void TstCopiaPreservacao::linhaAMaisOuAMenosReprova()
{
    QFETCH(QByteArray, esperado);
    QCOMPARE(resultadoDaPagina(casoDeLinhaAMaisOuAMenos(std::string_view(QTest::currentDataTag()))), esperado);
}

void TstCopiaPreservacao::linhaAMaisOuAMenosReprova_data()
{
    QTest::addColumn<QByteArray>("esperado");
    QTest::newRow("linha_a_menos_no_temporario") << QByteArray("migracao.preservacao_divergente");
    QTest::newRow("linha_a_mais_no_temporario") << QByteArray("migracao.preservacao_divergente");
    QTest::newRow("chave_trocada") << QByteArray("migracao.preservacao_divergente");
}

void TstCopiaPreservacao::colunaNovaComPadraoAprova()
{
    QFETCH(QByteArray, esperado);
    QCOMPARE(resultadoDaPagina(casoDeColunaNovaAprova(std::string_view(QTest::currentDataTag()))), esperado);
}

void TstCopiaPreservacao::colunaNovaComPadraoAprova_data()
{
    QTest::addColumn<QByteArray>("esperado");
    QTest::newRow("texto_inteiro_e_nulo") << QByteArray("<ok>");
    QTest::newRow("varias_linhas") << QByteArray("<ok>");
}

void TstCopiaPreservacao::colunaNovaForaDoPadraoReprova()
{
    QFETCH(QByteArray, esperado);
    QCOMPARE(resultadoDaPagina(casoDeColunaNovaReprova(std::string_view(QTest::currentDataTag()))), esperado);
}

void TstCopiaPreservacao::colunaNovaForaDoPadraoReprova_data()
{
    QTest::addColumn<QByteArray>("esperado");
    QTest::newRow("texto_diferente_do_padrao") << QByteArray("migracao.preservacao_divergente");
    QTest::newRow("nulo_no_lugar_de_zero") << QByteArray("migracao.preservacao_divergente");
    QTest::newRow("texto_no_lugar_de_nulo") << QByteArray("migracao.preservacao_divergente");
    QTest::newRow("sem_padrao_declarado") << QByteArray("copia.catalogo_invalido");
    QTest::newRow("padrao_sem_coluna_nova") << QByteArray("copia.catalogo_invalido");
}

void TstCopiaPreservacao::tabelaNovaComLinhaReprova()
{
    QFETCH(QByteArray, esperado);
    QCOMPARE(resultadoDaPagina(casoDeTabelaNova(std::string_view(QTest::currentDataTag()))), esperado);
}

void TstCopiaPreservacao::tabelaNovaComLinhaReprova_data()
{
    QTest::addColumn<QByteArray>("esperado");
    QTest::newRow("com_uma_linha") << QByteArray("migracao.preservacao_divergente");
    QTest::newRow("vazia_aprova") << QByteArray("<ok>");
}

void TstCopiaPreservacao::mudancaDeTipoRecusada()
{
    QFETCH(QByteArray, esperado);
    QCOMPARE(resultadoDaPagina(casoDeMudancaDeTipo(std::string_view(QTest::currentDataTag()))), esperado);
}

void TstCopiaPreservacao::mudancaDeTipoRecusada_data()
{
    QTest::addColumn<QByteArray>("esperado");
    QTest::newRow("inteiro_para_texto") << QByteArray("migracao.mudanca_nao_suportada");
    QTest::newRow("bytes_para_texto") << QByteArray("migracao.mudanca_nao_suportada");
    QTest::newRow("chave_primaria_mudou") << QByteArray("migracao.mudanca_nao_suportada");
}

void TstCopiaPreservacao::nlMigracaoGanhaSoAsLinhasDoCatalogo()
{
    QFETCH(QByteArray, esperado);
    QCOMPARE(resultadoDaMigracao(casoDeNlMigracao(std::string_view(QTest::currentDataTag()))), esperado);
}

void TstCopiaPreservacao::nlMigracaoGanhaSoAsLinhasDoCatalogo_data()
{
    QTest::addColumn<QByteArray>("esperado");
    QTest::newRow("linhas_novas_do_catalogo") << QByteArray("<ok>");
    QTest::newRow("linha_antiga_mudada") << QByteArray("migracao.preservacao_divergente");
    QTest::newRow("linha_antiga_com_aplicada_em_mudado") << QByteArray("migracao.preservacao_divergente");
    QTest::newRow("linha_nova_com_checksum_errado") << QByteArray("migracao.preservacao_divergente");
    QTest::newRow("linha_nova_com_sucesso_zero") << QByteArray("migracao.preservacao_divergente");
    QTest::newRow("linha_nova_com_descricao_errada") << QByteArray("migracao.preservacao_divergente");
    QTest::newRow("linha_a_mais_fora_do_catalogo") << QByteArray("migracao.preservacao_divergente");
    QTest::newRow("linha_nova_faltando") << QByteArray("migracao.preservacao_divergente");
}

QTEST_GUILESS_MAIN(TstCopiaPreservacao)
#include "tst_copia_preservacao.moc"
