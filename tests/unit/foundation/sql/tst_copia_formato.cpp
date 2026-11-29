// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Testes de unidade do formato da cópia (NL-3.1c, passos 2 e 2b): sem servidor e sem arquivo do sistema, sobre QBuffer.
// Cada recusa afirma o código exato. Os arquivos adulterados recalculam o SHA-256 do corpo, para o hash não mascarar a
// recusa que o slot prova. O QtCore só entra nos slots de oráculo (qtDecodificaAMesmaCopia, codificacaoIgualADoQt).

#include <QString>
#include <QByteArray>
#include <QBuffer>
#include <QCborArray>
#include <QCborParserError>
#include <QCborStreamWriter>
#include <QCborValue>
#include <QCryptographicHash>
#include <QDate>
#include <QStringList>
#include <QtTest>

#include <nl/base/erro.h>
#include <nl/foundation/sql/copia_formato.h>
#include <nl/foundation/sql/parametro.h>

#include <algorithm>
#include <cstdint>
#include <expected>
#include <limits>
#include <optional>
#include <utility>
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

// Corpo com o rodapé de SHA-256 recalculado: a forma de um arquivo íntegro para a conferência.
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

nl::base::Erro erroDeTeste(const char* mensagem)
{
    return nl::base::Erro{"copia.gravacao", std::nullopt, mensagem};
}

// Escreve a cópia com o escritor incremental sobre um QBuffer. Devolve os bytes e o ArquivoEscrito.
std::expected<std::pair<QByteArray, sql::ArquivoEscrito>, nl::base::Erro> escreverTudo(const sql::CopiaBanco& copia)
{
    QByteArray bytes;
    QBuffer destino(&bytes);
    if (!destino.open(QIODevice::WriteOnly)) {
        return std::unexpected(erroDeTeste("dispositivo de teste não abriu"));
    }
    sql::EscritorCopia escritor(destino);
    if (auto iniciada = escritor.iniciar(copia.cabecalho, copia.secoes.size()); !iniciada) {
        return std::unexpected(iniciada.error());
    }
    for (const sql::SecaoTabelaCopia& secao : copia.secoes) {
        if (auto aberta = escritor.abrirSecao(secao.nome, secao.colunas, secao.linhas.size()); !aberta) {
            return std::unexpected(aberta.error());
        }
        for (const sql::Linha& linha : secao.linhas) {
            if (auto escrita = escritor.escreverLinha(linha); !escrita) {
                return std::unexpected(escrita.error());
            }
        }
        if (auto fechada = escritor.fecharSecao(); !fechada) {
            return std::unexpected(fechada.error());
        }
    }
    auto escrito = escritor.terminar();
    if (!escrito) {
        return std::unexpected(escrito.error());
    }
    return std::pair<QByteArray, sql::ArquivoEscrito>{bytes, *escrito};
}

// Lê um arquivo inteiro: conferência, cabeçalho, seções, linhas e fechamento. Nada é lido sem a conferência antes.
std::expected<sql::CopiaBanco, nl::base::Erro> lerTudo(const QByteArray& arquivo)
{
    QBuffer origem;
    origem.setData(arquivo);
    if (!origem.open(QIODevice::ReadOnly)) {
        return std::unexpected(erroDeTeste("dispositivo de teste não abriu"));
    }
    auto conferido = sql::conferirArquivoCopia(origem);
    if (!conferido) {
        return std::unexpected(conferido.error());
    }
    auto leitor = sql::LeitorCopia::abrir(origem, *conferido);
    if (!leitor) {
        return std::unexpected(leitor.error());
    }
    sql::CopiaBanco resultado;
    auto cabecalho = leitor->cabecalho();
    if (!cabecalho) {
        return std::unexpected(cabecalho.error());
    }
    resultado.cabecalho = *cabecalho;
    for (;;) {
        auto secao = leitor->proximaSecao();
        if (!secao) {
            return std::unexpected(secao.error());
        }
        if (!secao->has_value()) {
            break;
        }
        sql::SecaoTabelaCopia lida;
        lida.nome = (*secao)->nome;
        lida.colunas = (*secao)->colunas;
        for (;;) {
            auto linha = leitor->proximaLinha();
            if (!linha) {
                return std::unexpected(linha.error());
            }
            if (!linha->has_value()) {
                break;
            }
            lida.linhas.append(std::move(**linha));
        }
        if (auto fechada = leitor->fecharSecao(); !fechada) {
            return std::unexpected(fechada.error());
        }
        resultado.secoes.push_back(std::move(lida));
    }
    if (auto fim = leitor->fechar(); !fim) {
        return std::unexpected(fim.error());
    }
    return resultado;
}

// Dispositivo que entrega outro conteúdo no segundo seek(0). O primeiro é o da conferência; o segundo é o do
// LeitorCopia::abrir, que volta ao começo para a passada de leitura (DA-3.1c.40).
class DispositivoQueTrocaNoSegundoSeek : public QBuffer
{
public:
    explicit DispositivoQueTrocaNoSegundoSeek(QByteArray depois) : depois_(std::move(depois)) {}

    bool seek(qint64 posicao) override
    {
        if (posicao == 0 && ++seeks_ == 2) {
            // setData não faz nada com o dispositivo aberto (qbuffer.html): a troca vai direto ao buffer interno,
            // que é o que setData faria com o dispositivo fechado.
            buffer() = depois_;
        }
        return QBuffer::seek(posicao);
    }

private:
    QByteArray depois_;
    int seeks_ = 0;
};

// Consome a cópia inteira pelo leitor e devolve o que o fechar devolveu.
std::expected<QByteArray, nl::base::Erro> lerAteOFim(sql::LeitorCopia& leitor)
{
    auto cabecalho = leitor.cabecalho();
    if (!cabecalho) {
        return std::unexpected(cabecalho.error());
    }
    for (;;) {
        auto secao = leitor.proximaSecao();
        if (!secao) {
            return std::unexpected(secao.error());
        }
        if (!secao->has_value()) {
            break;
        }
        for (;;) {
            auto linha = leitor.proximaLinha();
            if (!linha) {
                return std::unexpected(linha.error());
            }
            if (!linha->has_value()) {
                break;
            }
        }
        if (auto fechada = leitor.fecharSecao(); !fechada) {
            return std::unexpected(fechada.error());
        }
    }
    return leitor.fechar();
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

// Dispositivo que anota o maior pedido de leitura. Testa que o leitor não puxa mais que um bloco por vez.
class DispositivoMedido : public QBuffer
{
public:
    qint64 maiorPedido = 0;

protected:
    qint64 readData(char* dados, qint64 maximo) override
    {
        maiorPedido = std::max(maiorPedido, maximo);
        return QBuffer::readData(dados, maximo);
    }
};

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
    void formatoDesconhecidoRecusado_data();
    void versaoDeFormatoMaisNovaRecusada();
    void versaoDeFormatoMaisNovaRecusada_data();
    void comprimentoMaiorQueOArquivoRecusado();
    void itemForaDoPerfilRecusado();
    void itemForaDoPerfilRecusado_data();
    void textoComUtf8InvalidoRecusado();
    void rodapeDaTabelaDivergenteRecusado();
    void qtDecodificaAMesmaCopia();
    void codificacaoIgualADoQt();
    void escritorEntregaCadaLinhaAoDispositivo();
    void leitorNaoAdiantaMaisQueUmBloco();
    void fecharDevolveOHashDoQueFoiLido();
};

void TstCopiaFormato::idaEVoltaDeCadaTipo()
{
    // Inteiro mínimo, máximo, zero e negativo; texto de 4 bytes e maior que 256; bytes com os 256 valores; data;
    // instante com microssegundos; nulo em cada coluna.
    const sql::CopiaBanco original = copiaDeTeste();
    const auto escrito = escreverTudo(original);
    QVERIFY(escrito.has_value());
    const auto lida = lerTudo(escrito->first);
    QVERIFY(lida.has_value());
    QVERIFY(mesmaCopia(original, *lida));
}

void TstCopiaFormato::codificacaoDeterministica()
{
    // Mesma cópia, mesmos bytes; e ler e escrever de novo devolve os mesmos bytes (forma mais curta em toda parte).
    const auto primeiro = escreverTudo(copiaDeTeste());
    const auto segundo = escreverTudo(copiaDeTeste());
    QVERIFY(primeiro.has_value());
    QVERIFY(segundo.has_value());
    QCOMPARE(primeiro->first, segundo->first);

    const auto relida = lerTudo(primeiro->first);
    QVERIFY(relida.has_value());
    const auto reescrita = escreverTudo(*relida);
    QVERIFY(reescrita.has_value());
    QCOMPARE(reescrita->first, primeiro->first);
}

void TstCopiaFormato::sha256DoArquivoInteiroDevolvido()
{
    // O terminar devolve o SHA-256 de todos os bytes escritos (2.2, item 1); o rodapé guarda o SHA-256 do corpo.
    const auto escrito = escreverTudo(copiaDeTeste());
    QVERIFY(escrito.has_value());
    QCOMPARE(escrito->second.sha256, sha256(escrito->first));
    QCOMPARE(escrito->second.tamanho, qint64{escrito->first.size()});
    QCOMPARE(escrito->first.last(kRodape), sha256(corpoDe(escrito->first)));
}

void TstCopiaFormato::hashErradoRecusadoAntesDoParse()
{
    // Um caractere trocado na marca mantém o CBOR válido e o texto UTF-8 válido. Só o hash, conferido antes do parse, o
    // recusa: se o parse rodasse antes, a resposta seria copia.formato_desconhecido e o slot reprova (M5).
    const auto escrito = escreverTudo(copiaMinima());
    QVERIFY(escrito.has_value());
    QByteArray adulterado = escrito->first;
    const qsizetype posicao = adulterado.indexOf("NLCOPIA");
    QVERIFY(posicao > 0);
    adulterado[posicao] = 'X';
    QCOMPARE(codigoDe(lerTudo(adulterado)), QStringLiteral("copia.arquivo_corrompido"));
}

void TstCopiaFormato::hashErradoEMalformadoRecusadoPeloHash()
{
    // Corpo que não é CBOR do perfil (indefinido, 0x9f), com rodapé que não confere. Recusa pelo hash, não pelo parse (M6).
    const QByteArray arquivo = QByteArray::fromHex("9f") + QByteArray(kRodape, '\0');
    QCOMPARE(codigoDe(lerTudo(arquivo)), QStringLiteral("copia.arquivo_corrompido"));
}

void TstCopiaFormato::qualquerByteTrocadoOuCorteRecusado()
{
    // Todo byte trocado e todo corte de um arquivo pequeno são recusados: nenhum arquivo adulterado vira cópia válida.
    const auto escrito = escreverTudo(copiaMinima());
    QVERIFY(escrito.has_value());
    const QByteArray& bytes = escrito->first;
    QVERIFY(lerTudo(bytes).has_value());
    for (qsizetype posicao = 0; posicao < bytes.size(); ++posicao) {
        QByteArray trocado = bytes;
        trocado[posicao] = static_cast<char>(trocado[posicao] ^ 0x01);
        QVERIFY2(!lerTudo(trocado).has_value(), qPrintable(QStringLiteral("byte %1 trocado foi aceito").arg(posicao)));
    }
    for (qsizetype corte = 0; corte < bytes.size(); ++corte) {
        QVERIFY2(!lerTudo(bytes.first(corte)).has_value(), qPrintable(QStringLiteral("corte em %1 foi aceito").arg(corte)));
    }
}

void TstCopiaFormato::formatoDesconhecidoRecusado()
{
    QFETCH(QByteArray, corpo);
    QCOMPARE(codigoDe(lerTudo(comRodape(corpo))), QStringLiteral("copia.formato_desconhecido"));
}

void TstCopiaFormato::formatoDesconhecidoRecusado_data()
{
    QTest::addColumn<QByteArray>("corpo");
    // Marca de outro formato, com versão 1 e o resto do corpo qualquer: a marca é conferida antes de tudo o mais.
    QTest::newRow("marca errada") << QByteArray::fromHex("84" "674e4c434f504958" "01" "80");
    // Versão 0 não existe no formato: abaixo do mínimo, é desconhecida, não mais nova.
    QTest::newRow("versao 0") << QByteArray::fromHex("84" "674e4c434f504941" "00" "80");
}

void TstCopiaFormato::versaoDeFormatoMaisNovaRecusada()
{
    QFETCH(QByteArray, corpo);
    QCOMPARE(codigoDe(lerTudo(comRodape(corpo))), QStringLiteral("copia.formato_mais_novo"));
}

void TstCopiaFormato::versaoDeFormatoMaisNovaRecusada_data()
{
    QTest::addColumn<QByteArray>("corpo");
    // Versão 2 com corpo de 4 itens, e versão 2 num corpo de 5 itens: a versão é conferida antes da quantidade (DA-3.1c.28).
    QTest::newRow("versao 2 com 4 itens") << QByteArray::fromHex("84" "674e4c434f504941" "02" "80");
    QTest::newRow("corpo de 5 itens com versao 2") << QByteArray::fromHex("85" "674e4c434f504941" "02" "80");
}

void TstCopiaFormato::comprimentoMaiorQueOArquivoRecusado()
{
    // Marca de texto de 2^40 bytes e de 64 MiB + 1 (acima do teto por valor), e lista de 2^64-1 itens: formato inválido,
    // antes de qualquer alocação. Texto de 40 bytes declarados com 8 no corpo: comprimento além do corpo, que é estrutura
    // inválida e não integridade, então formato inválido (DA-3.1c.28, M7 morre por esta asserção).
    QCOMPARE(codigoDe(lerTudo(comRodape(QByteArray::fromHex("847b0000010000000000")))), QStringLiteral("copia.formato_invalido"));
    QCOMPARE(codigoDe(lerTudo(comRodape(QByteArray::fromHex("847b0000000004000001")))), QStringLiteral("copia.formato_invalido"));
    QCOMPARE(codigoDe(lerTudo(comRodape(QByteArray::fromHex("849bffffffffffffffff")))), QStringLiteral("copia.formato_invalido"));
    QCOMPARE(codigoDe(lerTudo(comRodape(prefixoDoCorpo() + QByteArray::fromHex("85" "00" "7828") + QByteArray(8, 'a')))),
             QStringLiteral("copia.formato_invalido"));
    // Texto de 4096 bytes declarado (0x79 e 0x1000) com 8 no corpo: passa do arquivo inteiro. A guarda do fim do corpo
    // fica só em lerBytes (DA-3.1c.34); sem ela, a leitura chega ao rodapé e sai copia.arquivo_corrompido (M7).
    QCOMPARE(codigoDe(lerTudo(comRodape(prefixoDoCorpo() + QByteArray::fromHex("85" "00" "791000") + QByteArray(8, 'a')))),
             QStringLiteral("copia.formato_invalido"));
}

void TstCopiaFormato::itemForaDoPerfilRecusado()
{
    QFETCH(QByteArray, itemHex);
    QCOMPARE(codigoDe(lerTudo(comRodape(prefixoDoCorpo() + QByteArray::fromHex(itemHex)))),
             QStringLiteral("copia.formato_invalido"));
}

void TstCopiaFormato::itemForaDoPerfilRecusado_data()
{
    QTest::addColumn<QByteArray>("itemHex");
    QTest::newRow("tamanho indefinido") << QByteArray("9f");
    QTest::newRow("tag fora do perfil") << QByteArray("c000");
    QTest::newRow("ponto flutuante") << QByteArray("f93c00");
    QTest::newRow("inteiro fora da forma mais curta") << QByteArray("1805");
    QTest::newRow("comprimento fora da forma mais curta") << QByteArray("780161");
    QTest::newRow("simples fora do perfil") << QByteArray("f5");
    QTest::newRow("mapa fora do perfil") << QByteArray("a0");
}

void TstCopiaFormato::textoComUtf8InvalidoRecusado()
{
    // Cabeçalho de 5 itens, instante 0, versão de app com o byte 0xff (UTF-8 inválido), com o rodapé recalculado.
    const QByteArray corpo = prefixoDoCorpo() + QByteArray::fromHex("85" "00" "61ff");
    QCOMPARE(codigoDe(lerTudo(comRodape(corpo))), QStringLiteral("copia.formato_invalido"));
}

void TstCopiaFormato::rodapeDaTabelaDivergenteRecusado()
{
    // O último item do corpo é o rodapé da última seção: array de 2, contagem (uma linha) e SHA-256 do bloco de linhas.
    // Adulterar a contagem ou o SHA-256 dessa seção, com o SHA-256 do corpo recalculado, tem de recusar por arquivo corrompido.
    const auto escrito = escreverTudo(copiaMinima());
    QVERIFY(escrito.has_value());
    const QByteArray corpo = corpoDe(escrito->first);
    QVERIFY(corpo.size() >= 36);
    QVERIFY(corpo.at(corpo.size() - 36) == static_cast<char>(0x82));
    QVERIFY(corpo.at(corpo.size() - 35) == 0x01);

    QByteArray contagem = corpo;
    contagem[corpo.size() - 35] = 0x02;
    QCOMPARE(codigoDe(lerTudo(comRodape(contagem))), QStringLiteral("copia.arquivo_corrompido"));

    QByteArray sha = corpo;
    sha[corpo.size() - 1] = static_cast<char>(sha.at(corpo.size() - 1) ^ 0x01);
    QCOMPARE(codigoDe(lerTudo(comRodape(sha))), QStringLiteral("copia.arquivo_corrompido"));
}

void TstCopiaFormato::qtDecodificaAMesmaCopia()
{
    // Oráculo do QtCore: o QCborValue decodifica o corpo do nosso escritor e acha os mesmos valores.
    const auto escrito = escreverTudo(copiaDeTeste());
    QVERIFY(escrito.has_value());
    QCborParserError erro;
    const QCborValue valor = QCborValue::fromCbor(corpoDe(escrito->first), &erro);
    QVERIFY(erro.error == QCborError::NoError);
    QVERIFY(valor.isArray());
    const QCborArray corpoArray = valor.toArray();
    QCOMPARE(corpoArray.size(), qsizetype{4});
    QCOMPARE(corpoArray.at(0).toString(), QStringLiteral("NLCOPIA"));
    QCOMPARE(corpoArray.at(1).toInteger(), qint64{1});
    QCOMPARE(corpoArray.at(2).toArray().at(0).toInteger(), qint64{1798761600});
    const QCborArray secoes = corpoArray.at(3).toArray();
    QCOMPARE(secoes.size(), qsizetype{2});
    const QCborArray primeira = secoes.at(0).toArray();
    QCOMPARE(primeira.at(0).toString(), QStringLiteral("tabela_teste"));
    const QCborArray linhas = primeira.at(2).toArray();
    QCOMPARE(linhas.size(), qsizetype{4});
    QCOMPARE(linhas.at(0).toArray().at(0).toInteger(), std::numeric_limits<qint64>::min());
    QCOMPARE(linhas.at(0).toArray().at(2).toByteArray().size(), qsizetype{256});
    QVERIFY(linhas.at(3).toArray().at(1).isNull());
}

void TstCopiaFormato::codificacaoIgualADoQt()
{
    // Oráculo do QtCore no perfil: o corpo do nosso escritor, com uma seção de cabeçalho conhecido e sem seções, é igual ao
    // que o QCborStreamWriter grava para a mesma estrutura (forma mais curta em toda parte).
    sql::CabecalhoCopia cabecalho;
    cabecalho.instanteUtcSegundos = 5;
    cabecalho.versaoApp = QByteArray("a");
    cabecalho.familiaServidor = QByteArray("b");
    cabecalho.versaoServidor = QByteArray("c");
    const auto escrito = escreverTudo(sql::CopiaBanco{cabecalho, {}});
    QVERIFY(escrito.has_value());

    QByteArray oraculo;
    QBuffer destino(&oraculo);
    QVERIFY(destino.open(QIODevice::WriteOnly));
    QCborStreamWriter escritorQt(&destino);
    escritorQt.startArray(4);
    escritorQt.append(QLatin1StringView(sql::kMarcaCopia));
    escritorQt.append(qint64{1});
    escritorQt.startArray(5);
    escritorQt.append(qint64{5});
    escritorQt.append(QLatin1StringView("a"));
    escritorQt.append(QLatin1StringView("b"));
    escritorQt.append(QLatin1StringView("c"));
    escritorQt.startArray(0);
    escritorQt.endArray();
    escritorQt.startArray(0);
    escritorQt.endArray();
    QCOMPARE(corpoDe(escrito->first), oraculo);
}

void TstCopiaFormato::escritorEntregaCadaLinhaAoDispositivo()
{
    // Cada linha entra no dispositivo ao ser escrita: o tamanho do buffer cresce a cada linha, sem acumular a seção.
    QByteArray bytes;
    QBuffer destino(&bytes);
    QVERIFY(destino.open(QIODevice::WriteOnly));
    sql::EscritorCopia escritor(destino);
    QVERIFY(escritor.iniciar(cabecalhoDeTeste(), 1).has_value());
    const std::vector<sql::ColunaCopia> colunas{sql::ColunaCopia{QByteArray("id"), sql::TipoColunaCopia::Inteiro}};
    QVERIFY(escritor.abrirSecao(QByteArray("tabela_longa"), colunas, 3).has_value());
    qint64 antes = bytes.size();
    for (qint64 i = 0; i < 3; ++i) {
        QVERIFY(escritor.escreverLinha(sql::Linha{inteiroDe(i)}).has_value());
        QVERIFY2(bytes.size() > antes, qPrintable(QStringLiteral("linha %1 não entrou no dispositivo").arg(i)));
        antes = bytes.size();
    }
    QVERIFY(escritor.fecharSecao().has_value());
    QVERIFY(escritor.terminar().has_value());
}

void TstCopiaFormato::leitorNaoAdiantaMaisQueUmBloco()
{
    // Valor de 200 KiB: o leitor puxa do dispositivo em pedidos de no máximo um bloco, e o valor volta inteiro.
    sql::CopiaBanco copia;
    copia.cabecalho = cabecalhoDeTeste();
    sql::SecaoTabelaCopia tabela;
    tabela.nome = QByteArray("tabela_grande");
    tabela.colunas = {sql::ColunaCopia{QByteArray("dados"), sql::TipoColunaCopia::Bytes}};
    const QByteArray grande(200 * 1024, 'g');
    tabela.linhas.append(sql::Linha{sql::Valor{grande}});
    copia.secoes.push_back(tabela);
    const auto escrito = escreverTudo(copia);
    QVERIFY(escrito.has_value());

    DispositivoMedido origem;
    origem.setData(escrito->first);
    QVERIFY(origem.open(QIODevice::ReadOnly));
    const auto conferido = sql::conferirArquivoCopia(origem);
    QVERIFY(conferido.has_value());
    origem.maiorPedido = 0;
    auto leitor = sql::LeitorCopia::abrir(origem, *conferido);
    QVERIFY(leitor.has_value());
    QVERIFY(leitor->cabecalho().has_value());
    const auto secao = leitor->proximaSecao();
    QVERIFY(secao.has_value() && secao->has_value());
    const auto linha = leitor->proximaLinha();
    QVERIFY(linha.has_value() && linha->has_value());
    QCOMPARE(std::get<QByteArray>((**linha).at(0)), grande);
    QVERIFY2(origem.maiorPedido <= sql::kBlocoCopia,
             qPrintable(QStringLiteral("pedido de %1 bytes acima do bloco").arg(origem.maiorPedido)));
}

void TstCopiaFormato::fecharDevolveOHashDoQueFoiLido()
{
    // DA-3.1c.40: a cópia A é conferida, e no segundo seek(0) o dispositivo passa a entregar B, outro corpo válido com
    // rodapé recalculado, do mesmo tamanho. O fechar tem de devolver o SHA-256 dos bytes que o leitor consumiu (B), não o
    // da conferência (A).
    const auto antes = escreverTudo(copiaDeTeste());
    QVERIFY(antes.has_value());
    sql::CopiaBanco trocada = copiaDeTeste();
    trocada.secoes[0].linhas[0][1] = sql::Valor{QByteArray("b")};   // troca "a" por "b": mesmo tamanho
    const auto depois = escreverTudo(trocada);
    QVERIFY(depois.has_value());
    QCOMPARE(depois->first.size(), antes->first.size());
    QVERIFY(depois->first != antes->first);

    DispositivoQueTrocaNoSegundoSeek origem(depois->first);
    origem.setData(antes->first);
    QVERIFY(origem.open(QIODevice::ReadOnly));
    const auto conferido = sql::conferirArquivoCopia(origem);
    QVERIFY2(conferido.has_value(), qPrintable(codigoDe(conferido)));
    auto leitor = sql::LeitorCopia::abrir(origem, *conferido);
    QVERIFY2(leitor.has_value(), qPrintable(codigoDe(leitor)));

    const auto fim = lerAteOFim(*leitor);
    QVERIFY2(fim.has_value(), qPrintable(codigoDe(fim)));
    QCOMPARE(*fim, QCryptographicHash::hash(depois->first, QCryptographicHash::Sha256));
    QVERIFY2(*fim != conferido->sha256(), "o fechar devolveu o SHA-256 da conferência, não o dos bytes lidos");
}

QTEST_GUILESS_MAIN(TstCopiaFormato)
#include "tst_copia_formato.moc"
