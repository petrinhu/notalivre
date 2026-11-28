// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Testes de unidade do formato da cópia do banco (NL-3.1c, passo 2): sem servidor e sem arquivo. Cada recusa afirma o
// código exato. Os arquivos adulterados recalculam o SHA-256 do corpo, para o hash não mascarar a recusa que o slot prova;
// só os slots que provam a ordem entre o hash e o parse deixam o hash errado de propósito.

#include <nl/base/erro.h>
#include <nl/foundation/sql/copia_formato.h>
#include <nl/foundation/sql/parametro.h>

#include <QByteArray>
#include <QCryptographicHash>
#include <QDate>
#include <QString>
#include <QStringList>
#include <QtTest>

#include <cstdint>
#include <expected>
#include <limits>
#include <variant>
#include <vector>

namespace sql = nl::foundation::sql;

namespace {

constexpr qsizetype kRodape = 32;

QString codigoDe(const nl::base::Erro& erro)
{
    return QString::fromStdString(erro.codigo());
}

template <typename T>
QString codigoDe(const std::expected<T, nl::base::Erro>& resultado)
{
    return resultado.has_value() ? QStringLiteral("<ok>") : codigoDe(resultado.error());
}

QByteArray sha256(QByteArrayView dados)
{
    return QCryptographicHash::hash(dados, QCryptographicHash::Sha256);
}

// Corpo com o rodapé de SHA-256 recalculado: a forma de um arquivo íntegro para o leitor.
QByteArray comRodape(const QByteArray& corpo)
{
    return corpo + sha256(corpo);
}

QByteArray corpoDe(const QByteArray& arquivo)
{
    return arquivo.first(arquivo.size() - kRodape);
}

// Prefixo de um corpo válido até o começo do cabeçalho: array de 4, marca "NLCOPIA" e versão de formato 1.
QByteArray prefixoDoCorpo()
{
    return QByteArray::fromHex("84" "674e4c434f504941" "01");
}

sql::Valor inteiroDe(qint64 valor)
{
    return sql::Valor{valor};
}

sql::Valor textoDe(const QByteArray& texto)
{
    return sql::Valor{texto};
}

sql::Valor nulo()
{
    return sql::Valor{sql::Nulo{}};
}

QByteArray checksumDe(char letra)
{
    return sha256(QByteArray(1, letra));
}

sql::CabecalhoCopia cabecalhoDeTeste()
{
    sql::CabecalhoCopia cabecalho;
    cabecalho.instanteUtcSegundos = 1798761600;
    cabecalho.versaoApp = QByteArray("1.0.0");
    cabecalho.familiaServidor = QByteArray("MariaDB");
    cabecalho.versaoServidor = QByteArray("10.11.9");
    cabecalho.migracoes = {sql::MigracaoCopia{1, checksumDe('A')}};
    return cabecalho;
}

// Cópia com todos os tipos e os valores de fronteira de cada um.
sql::CopiaBanco copiaDeTeste()
{
    sql::CopiaBanco copia;
    copia.cabecalho = cabecalhoDeTeste();

    sql::SecaoTabelaCopia tabela;
    tabela.nome = QByteArray("tabela_teste");
    tabela.colunas = {
        sql::ColunaCopia{QByteArray("id"), sql::TipoColunaCopia::Inteiro},
        sql::ColunaCopia{QByteArray("texto"), sql::TipoColunaCopia::Texto},
        sql::ColunaCopia{QByteArray("dados"), sql::TipoColunaCopia::Bytes},
        sql::ColunaCopia{QByteArray("dia"), sql::TipoColunaCopia::Data},
        sql::ColunaCopia{QByteArray("quando"), sql::TipoColunaCopia::Instante},
    };

    QByteArray todosOsBytes;
    for (int valor = 0; valor < 256; ++valor) {
        todosOsBytes.append(static_cast<char>(valor));
    }
    const QByteArray quatroBytes("\xf0\x9f\x98\x80", 4);   // caractere de 4 bytes em UTF-8

    tabela.linhas.append(sql::Linha{inteiroDe(std::numeric_limits<qint64>::min()),
                                    textoDe(QByteArray("a")), sql::Valor{todosOsBytes},
                                    sql::Valor{QDate(2026, 11, 28)}, textoDe(QByteArray("2026-11-28 18:39:00.000001"))});
    tabela.linhas.append(sql::Linha{inteiroDe(std::numeric_limits<qint64>::max()),
                                    textoDe(quatroBytes + QByteArray(300, 'x')), sql::Valor{QByteArray()},
                                    sql::Valor{QDate(2000, 2, 29)}, textoDe(QByteArray("1970-01-01 00:00:00.000000"))});
    tabela.linhas.append(sql::Linha{inteiroDe(0), textoDe(QByteArray()), sql::Valor{QByteArray()},
                                    sql::Valor{QDate(1, 1, 1)}, textoDe(QByteArray("0001-01-01 00:00:00.000000"))});
    tabela.linhas.append(sql::Linha{inteiroDe(-1), nulo(), nulo(), nulo(), nulo()});
    copia.secoes.push_back(tabela);

    sql::SecaoTabelaCopia vazia;
    vazia.nome = QByteArray("tabela_vazia");
    vazia.colunas = {sql::ColunaCopia{QByteArray("id"), sql::TipoColunaCopia::Inteiro}};
    copia.secoes.push_back(vazia);
    return copia;
}

// Cópia mínima: uma seção, uma coluna e uma linha. Usada pelos slots que varrem cada byte do arquivo.
sql::CopiaBanco copiaMinima()
{
    sql::CopiaBanco copia;
    copia.cabecalho = cabecalhoDeTeste();
    sql::SecaoTabelaCopia tabela;
    tabela.nome = QByteArray("tabela_minima");
    tabela.colunas = {sql::ColunaCopia{QByteArray("id"), sql::TipoColunaCopia::Inteiro}};
    tabela.linhas.append(sql::Linha{inteiroDe(7)});
    copia.secoes.push_back(tabela);
    return copia;
}

bool mesmoValor(const sql::Valor& esquerdo, const sql::Valor& direito)
{
    if (esquerdo.index() != direito.index()) {
        return false;
    }
    if (const auto* valor = std::get_if<qint64>(&esquerdo)) {
        return *valor == std::get<qint64>(direito);
    }
    if (const auto* valor = std::get_if<QByteArray>(&esquerdo)) {
        return *valor == std::get<QByteArray>(direito);
    }
    if (const auto* valor = std::get_if<QDate>(&esquerdo)) {
        return *valor == std::get<QDate>(direito);
    }
    return true;   // Nulo, com o mesmo índice
}

bool mesmaSecao(const sql::SecaoTabelaCopia& esquerda, const sql::SecaoTabelaCopia& direita)
{
    if (esquerda.nome != direita.nome || esquerda.colunas.size() != direita.colunas.size()
        || esquerda.linhas.size() != direita.linhas.size()) {
        return false;
    }
    for (std::size_t i = 0; i < esquerda.colunas.size(); ++i) {
        if (esquerda.colunas[i].nome != direita.colunas[i].nome || esquerda.colunas[i].tipo != direita.colunas[i].tipo) {
            return false;
        }
    }
    for (qsizetype linha = 0; linha < esquerda.linhas.size(); ++linha) {
        const sql::Linha& a = esquerda.linhas.at(linha);
        const sql::Linha& b = direita.linhas.at(linha);
        if (a.size() != b.size()) {
            return false;
        }
        for (qsizetype coluna = 0; coluna < a.size(); ++coluna) {
            if (!mesmoValor(a.at(coluna), b.at(coluna))) {
                return false;
            }
        }
    }
    return true;
}

bool mesmaCopia(const sql::CopiaBanco& esquerda, const sql::CopiaBanco& direita)
{
    const sql::CabecalhoCopia& a = esquerda.cabecalho;
    const sql::CabecalhoCopia& b = direita.cabecalho;
    if (a.instanteUtcSegundos != b.instanteUtcSegundos || a.versaoApp != b.versaoApp
        || a.familiaServidor != b.familiaServidor || a.versaoServidor != b.versaoServidor
        || a.migracoes.size() != b.migracoes.size() || esquerda.secoes.size() != direita.secoes.size()) {
        return false;
    }
    for (std::size_t i = 0; i < a.migracoes.size(); ++i) {
        if (a.migracoes[i].versao != b.migracoes[i].versao || a.migracoes[i].checksum != b.migracoes[i].checksum) {
            return false;
        }
    }
    for (std::size_t i = 0; i < esquerda.secoes.size(); ++i) {
        if (!mesmaSecao(esquerda.secoes[i], direita.secoes[i])) {
            return false;
        }
    }
    return true;
}

// Corpo mínimo com um item no lugar do cabeçalho: o leitor tem de recusar esse item pelo perfil.
QByteArray arquivoComItem(const QByteArray& itemHex)
{
    return comRodape(prefixoDoCorpo() + QByteArray::fromHex(itemHex));
}

} // namespace

class TstCopiaFormato : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase() {}
    void cleanupTestCase() {}
    void idaEVoltaDeCadaTipo();
    void codificacaoDeterministica();
    void sha256DoArquivoInteiroDevolvido();
    void hashErradoRecusadoAntesDoParse();
    void hashErradoEMalformadoRecusadoPeloHash();
    void qualquerByteTrocadoOuCorteRecusado();
    void formatoDesconhecidoRecusado();
    void versaoDeFormatoMaisNovaRecusada();
    void comprimentoMaiorQueOArquivoRecusado();
    void itemForaDoPerfilRecusado();
    void itemForaDoPerfilRecusado_data();
    void textoComUtf8InvalidoRecusado();
    void rodapeDaTabelaDivergenteRecusado();
};

void TstCopiaFormato::idaEVoltaDeCadaTipo()
{
    // Inteiro mínimo, máximo, zero e negativo; texto de 4 bytes e maior que 256; bytes com os 256 valores; data;
    // instante com microssegundos; nulo em cada coluna.
    const sql::CopiaBanco original = copiaDeTeste();
    const auto arquivo = sql::escreverCopia(original);
    QVERIFY(arquivo.has_value());
    const auto lida = sql::lerCopia(arquivo->bytes);
    QVERIFY(lida.has_value());
    QVERIFY(mesmaCopia(original, *lida));
}

void TstCopiaFormato::codificacaoDeterministica()
{
    // Mesma cópia, mesmos bytes; e ler e escrever de novo devolve os mesmos bytes (forma mais curta em toda parte).
    const auto primeiro = sql::escreverCopia(copiaDeTeste());
    const auto segundo = sql::escreverCopia(copiaDeTeste());
    QVERIFY(primeiro.has_value());
    QVERIFY(segundo.has_value());
    QCOMPARE(primeiro->bytes, segundo->bytes);

    const auto relida = sql::lerCopia(primeiro->bytes);
    QVERIFY(relida.has_value());
    const auto reescrita = sql::escreverCopia(*relida);
    QVERIFY(reescrita.has_value());
    QCOMPARE(reescrita->bytes, primeiro->bytes);
}

void TstCopiaFormato::sha256DoArquivoInteiroDevolvido()
{
    // A escrita devolve o SHA-256 de todos os bytes do arquivo (2.2, item 1); o rodapé guarda o SHA-256 do corpo.
    const auto arquivo = sql::escreverCopia(copiaDeTeste());
    QVERIFY(arquivo.has_value());
    QCOMPARE(arquivo->sha256, sha256(arquivo->bytes));
    QCOMPARE(arquivo->bytes.last(kRodape), sha256(corpoDe(arquivo->bytes)));
}

void TstCopiaFormato::hashErradoRecusadoAntesDoParse()
{
    // Um caractere trocado na marca mantém o CBOR válido e o texto UTF-8 válido. Só o hash, conferido antes do parse, o
    // recusa: se o parse rodasse antes, a resposta seria copia.formato_desconhecido e o slot reprova.
    const auto arquivo = sql::escreverCopia(copiaMinima());
    QVERIFY(arquivo.has_value());
    QByteArray adulterado = arquivo->bytes;
    const qsizetype posicao = adulterado.indexOf("NLCOPIA");
    QVERIFY(posicao > 0);
    adulterado[posicao] = 'X';
    QCOMPARE(codigoDe(sql::lerCopia(adulterado)), QStringLiteral("copia.arquivo_corrompido"));
}

void TstCopiaFormato::hashErradoEMalformadoRecusadoPeloHash()
{
    // Corpo que não é CBOR do perfil (indefinido, 0x9f), com rodapé que não confere. Recusa pelo hash, não pelo parse.
    QByteArray arquivo = QByteArray::fromHex("9f") + QByteArray(kRodape, '\0');
    QCOMPARE(codigoDe(sql::lerCopia(arquivo)), QStringLiteral("copia.arquivo_corrompido"));
}

void TstCopiaFormato::qualquerByteTrocadoOuCorteRecusado()
{
    // Todo byte trocado e todo corte de um arquivo pequeno são recusados: nenhum arquivo adulterado vira cópia válida.
    const auto arquivo = sql::escreverCopia(copiaMinima());
    QVERIFY(arquivo.has_value());
    QVERIFY(sql::lerCopia(arquivo->bytes).has_value());
    for (qsizetype posicao = 0; posicao < arquivo->bytes.size(); ++posicao) {
        QByteArray trocado = arquivo->bytes;
        trocado[posicao] = static_cast<char>(trocado[posicao] ^ 0x01);
        QVERIFY2(!sql::lerCopia(trocado).has_value(), qPrintable(QStringLiteral("byte %1 trocado foi aceito").arg(posicao)));
    }
    for (qsizetype corte = 0; corte < arquivo->bytes.size(); ++corte) {
        QVERIFY2(!sql::lerCopia(arquivo->bytes.first(corte)).has_value(),
                 qPrintable(QStringLiteral("corte em %1 foi aceito").arg(corte)));
    }
}

void TstCopiaFormato::formatoDesconhecidoRecusado()
{
    // Marca de outro formato, com o rodapé recalculado: o hash passa e a marca recusa.
    const auto arquivo = sql::escreverCopia(copiaMinima());
    QVERIFY(arquivo.has_value());
    QByteArray corpo = corpoDe(arquivo->bytes);
    const qsizetype posicao = corpo.indexOf("NLCOPIA");
    QVERIFY(posicao > 0);
    corpo[posicao + 6] = 'X';
    QCOMPARE(codigoDe(sql::lerCopia(comRodape(corpo))), QStringLiteral("copia.formato_desconhecido"));
}

void TstCopiaFormato::versaoDeFormatoMaisNovaRecusada()
{
    // A versão de formato é o inteiro 1 logo depois da marca. Versão 2, com o rodapé recalculado, é recusada.
    const auto arquivo = sql::escreverCopia(copiaMinima());
    QVERIFY(arquivo.has_value());
    QByteArray corpo = corpoDe(arquivo->bytes);
    const qsizetype posicao = corpo.indexOf("NLCOPIA");
    QVERIFY(posicao > 0);
    const qsizetype versao = posicao + 7;
    QVERIFY(corpo.at(versao) == 0x01);
    corpo[versao] = 0x02;
    QCOMPARE(codigoDe(sql::lerCopia(comRodape(corpo))), QStringLiteral("copia.formato_desconhecido"));
}

void TstCopiaFormato::comprimentoMaiorQueOArquivoRecusado()
{
    // Marca de texto de 2^40 bytes e de 64 MiB + 1 (acima do teto por valor), e lista de 2^64-1 itens: formato inválido,
    // antes de qualquer alocação. Texto de 40 bytes declarados com 8 no corpo e 32 no rodapé (o excesso máximo): o tipo e o
    // teto passam, e a recusa é de arquivo corrompido, código que o caminho seguinte nunca produz (M7 morre aqui).
    QCOMPARE(codigoDe(sql::lerCopia(comRodape(QByteArray::fromHex("847b0000010000000000")))),
             QStringLiteral("copia.formato_invalido"));
    QCOMPARE(codigoDe(sql::lerCopia(comRodape(QByteArray::fromHex("847b0000000004000001")))),
             QStringLiteral("copia.formato_invalido"));
    QCOMPARE(codigoDe(sql::lerCopia(comRodape(QByteArray::fromHex("849bffffffffffffffff")))),
             QStringLiteral("copia.formato_invalido"));
    QCOMPARE(codigoDe(sql::lerCopia(comRodape(prefixoDoCorpo() + QByteArray::fromHex("85" "00" "7828")
                                              + QByteArray(8, 'a')))),
             QStringLiteral("copia.arquivo_corrompido"));
}

void TstCopiaFormato::itemForaDoPerfilRecusado()
{
    QFETCH(QByteArray, itemHex);
    QFETCH(QString, motivo);
    Q_UNUSED(motivo);
    QCOMPARE(codigoDe(sql::lerCopia(arquivoComItem(itemHex))), QStringLiteral("copia.formato_invalido"));
}

void TstCopiaFormato::itemForaDoPerfilRecusado_data()
{
    QTest::addColumn<QByteArray>("itemHex");
    QTest::addColumn<QString>("motivo");
    QTest::newRow("tamanho indefinido") << QByteArray("9f") << QStringLiteral("indefinido");
    QTest::newRow("tag fora do perfil") << QByteArray("c000") << QStringLiteral("tag");
    QTest::newRow("ponto flutuante") << QByteArray("f93c00") << QStringLiteral("flutuante");
    QTest::newRow("inteiro fora da forma mais curta") << QByteArray("1805") << QStringLiteral("inteiro");
    QTest::newRow("comprimento fora da forma mais curta") << QByteArray("780161") << QStringLiteral("comprimento");
    QTest::newRow("simples fora do perfil") << QByteArray("f5") << QStringLiteral("simples");
    QTest::newRow("mapa fora do perfil") << QByteArray("a0") << QStringLiteral("mapa");
}

void TstCopiaFormato::textoComUtf8InvalidoRecusado()
{
    // Cabeçalho de 5 itens, instante 0, versão de app com o byte 0xff (UTF-8 inválido), com o rodapé recalculado.
    const QByteArray corpo = prefixoDoCorpo() + QByteArray::fromHex("85" "00" "61ff");
    QCOMPARE(codigoDe(sql::lerCopia(comRodape(corpo))), QStringLiteral("copia.formato_invalido"));
}

void TstCopiaFormato::rodapeDaTabelaDivergenteRecusado()
{
    // O último item do corpo é o rodapé da última seção: array de 2, contagem (uma linha) e SHA-256 do bloco de linhas.
    // Adulterar a contagem ou o SHA-256 dessa seção, com o SHA-256 do corpo recalculado, tem de recusar por arquivo corrompido.
    const auto arquivo = sql::escreverCopia(copiaMinima());
    QVERIFY(arquivo.has_value());
    const QByteArray corpo = corpoDe(arquivo->bytes);
    QVERIFY(corpo.size() >= 36);
    QVERIFY(corpo.at(corpo.size() - 36) == static_cast<char>(0x82));
    QVERIFY(corpo.at(corpo.size() - 35) == 0x01);

    QByteArray contagem = corpo;
    contagem[corpo.size() - 35] = 0x02;
    QCOMPARE(codigoDe(sql::lerCopia(comRodape(contagem))), QStringLiteral("copia.arquivo_corrompido"));

    QByteArray sha = corpo;
    sha[corpo.size() - 1] = static_cast<char>(sha.at(corpo.size() - 1) ^ 0x01);
    QCOMPARE(codigoDe(sql::lerCopia(comRodape(sha))), QStringLiteral("copia.arquivo_corrompido"));
}

QTEST_GUILESS_MAIN(TstCopiaFormato)
#include "tst_copia_formato.moc"
