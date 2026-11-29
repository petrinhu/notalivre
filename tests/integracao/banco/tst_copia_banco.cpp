// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Testes de integração da geração da cópia no banco (NL-3.1c, passo 5b2, DA-3.1c.58 e .60): 3 slots, um por comportamento,
// contra o servidor do par. Todo slot conecta pela conta do produto (8 privilégios), cria e apaga o banco
// notalivre_teste_copia e guarda as cópias numa pasta temporária em /var/tmp. A primeira conexão de cada slot imprime uma
// linha NL-TLS antes de qualquer asserção; as outras conexões do slot não imprimem, porque o harness conta uma por slot.
// No R, cada adaptador é esboço e cada slot falha por copia.nao_implementado, por asserção.

#include "ambiente_banco.h"
#include "impressao_banco.h"
#include "registro_conector.h"

#include <nl/base/erro.h>
#include <nl/foundation/cripto/aead.h>
#include <nl/foundation/sql/consulta.h>
#include <nl/foundation/sql/copia_banco.h>
#include <nl/foundation/sql/dados_conexao.h>
#include <nl/foundation/sql/executor.h>
#include <nl/foundation/sql/migracao.h>
#include <nl/foundation/sql/migrador.h>
#include <nl/foundation/sql/parametro.h>
#include <nl/mid/persistencia/catalogo_copia_produto.h>
#include <nl/mid/persistencia/copia_seguranca.h>
#include <nl/mid/persistencia/operacoes_copia_banco.h>
#include <nl/mid/persistencia/pasta_copias.h>

#include <mysql.h>

#include <QByteArray>
#include <QDate>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QString>
#include <QTemporaryDir>
#include <QtTest>

#include <array>
#include <cstddef>
#include <expected>
#include <optional>
#include <utility>
#include <vector>

namespace sql = nl::foundation::sql;
namespace mid = nl::mid::persistencia;
namespace cripto = nl::foundation::cripto;

namespace {

constexpr QByteArrayView kBancoDeTeste = "notalivre_teste_copia";

// Colunas das duas tabelas de teste: um de cada tipo da lista fechada (DA-3.1c.5), com a chave primária em id.
#define NL_TESTE_COLUNAS                                                                                                 \
    "id INT NOT NULL PRIMARY KEY, valor_int BIGINT NOT NULL, texto VARCHAR(100) NULL, bytes_crus VARBINARY(64) NULL, "  \
    "dia DATE NULL, instante DATETIME(6) NULL, anulavel INT NULL"
#define NL_TESTE_SUFIXO "ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_bin"

// As duas migrações de teste: o migrar cria as duas tabelas, e a nl_migracao fica com as versões 1 e 2.
constexpr std::array<sql::MigracaoEmbutida, 2> kMigracoesDeTeste{{
    {"V0001__cria_tipos.sql", sql::Ddl::de("CREATE TABLE nl_teste_copia_tipos (" NL_TESTE_COLUNAS ") " NL_TESTE_SUFIXO)},
    {"V0002__cria_outra.sql", sql::Ddl::de("CREATE TABLE nl_teste_copia_outra (" NL_TESTE_COLUNAS ") " NL_TESTE_SUFIXO)},
}};

// SQL literal das duas tabelas, com LIMIT 3 no literal para cruzar páginas com poucas linhas (DA-3.1c.4).
#define NL_TESTE_PRIMEIRA(T) \
    "SELECT id, valor_int, texto, bytes_crus, dia, CAST(instante AS CHAR(26)), anulavel FROM " T " ORDER BY id LIMIT 3"
#define NL_TESTE_PROXIMA(T)                                                                                              \
    "SELECT id, valor_int, texto, bytes_crus, dia, CAST(instante AS CHAR(26)), anulavel FROM " T " WHERE id > ? ORDER BY " \
    "id LIMIT 3"
#define NL_TESTE_INSERE(T) \
    "INSERT INTO " T " (id, valor_int, texto, bytes_crus, dia, instante, anulavel) VALUES (?, ?, ?, ?, ?, CAST(? AS DATETIME(6)), ?)"

constexpr sql::ColunaCatalogo kColunasTipos[] = {
    {"id", sql::TipoColunaCopia::Inteiro},
    {"valor_int", sql::TipoColunaCopia::Inteiro},
    {"texto", sql::TipoColunaCopia::Texto},
    {"bytes_crus", sql::TipoColunaCopia::Bytes},
    {"dia", sql::TipoColunaCopia::Data},
    {"instante", sql::TipoColunaCopia::Instante},
    {"anulavel", sql::TipoColunaCopia::Inteiro},
};
constexpr QByteArrayView kChaveTabela[] = {"id"};

const sql::EntradaCatalogo kEntradaTipos{
    "nl_teste_copia_tipos",
    kColunasTipos,
    kChaveTabela,
    sql::Consulta::de(NL_TESTE_PRIMEIRA("nl_teste_copia_tipos")),
    sql::Consulta::de(NL_TESTE_PROXIMA("nl_teste_copia_tipos")),
    sql::Consulta::de(NL_TESTE_INSERE("nl_teste_copia_tipos")),
};
const sql::EntradaCatalogo kEntradaOutra{
    "nl_teste_copia_outra",
    kColunasTipos,
    kChaveTabela,
    sql::Consulta::de(NL_TESTE_PRIMEIRA("nl_teste_copia_outra")),
    sql::Consulta::de(NL_TESTE_PROXIMA("nl_teste_copia_outra")),
    sql::Consulta::de(NL_TESTE_INSERE("nl_teste_copia_outra")),
};

struct Arranjo {
    std::optional<DadosBanco> dados;
    QByteArray senha;
    QByteArray falta;
};

// Dados do servidor e a senha da conta do produto. Sem variável ou sem arquivo, a falta vai na mensagem e o slot falha.
Arranjo arranjoProduto()
{
    Arranjo arranjo;
    arranjo.dados = dadosDoAmbiente();
    if (!arranjo.dados) {
        arranjo.falta = QByteArrayLiteral("NL_BANCO_* ausente ou inválido: o teste do banco falha, nunca pula");
        return arranjo;
    }
    const auto senha = senhaDoArquivo(arranjo.dados->arquivoSenhaProduto);
    if (!senha) {
        arranjo.falta = QByteArrayLiteral("arquivo da senha da conta do produto ausente ou vazio");
        return arranjo;
    }
    arranjo.senha = *senha;
    return arranjo;
}

// Falta de ambiente: a linha de recusa sai antes da asserção que falha, como nas conexões recusadas.
Arranjo arranjoDoSlot(const char* slot)
{
    Arranjo arranjo = arranjoProduto();
    if (!arranjo.falta.isEmpty()) {
        qInfo("NL-TLS conexao=%s resultado=recusa cliente=nulo servidor=vazio versao=vazio status=nd msg=arranjo erro=0",
              slot);
    }
    return arranjo;
}

// MySQL é o par com servidor TLS e certificado em disco: modo fixado. Os outros pares usam o modo aberto.
bool ehMysql(const DadosBanco& dados)
{
    return dados.servidorTls == QStringLiteral("sim") && dados.certificado == QStringLiteral("disco");
}

sql::DadosConexao dadosDe(const Arranjo& a, QByteArrayView banco)
{
    const bool mysql = ehMysql(*a.dados);
    return sql::DadosConexao{
        .host = a.dados->host.toUtf8(),
        .porta = static_cast<int>(a.dados->porta),
        .banco = banco.toByteArray(),
        .usuario = a.dados->usuarioProduto.toUtf8(),
        .senhaNulTerminada = a.senha.constData(),
        .pluginsPermitidos = mysql ? QByteArray("caching_sha2_password") : QByteArray("mysql_native_password"),
        .modo = mysql ? sql::ModoTls(sql::ModoFixado(impressaoParaFixar(*a.dados))) : sql::ModoTls(sql::ModoAberto{}),
    };
}

// Primeira conexão do slot: imprime a linha NL-TLS antes de qualquer asserção. Recusa também imprime.
std::optional<sql::Executor> abrir(const Arranjo& a, QByteArrayView banco, const char* slot)
{
    auto resultado = sql::Executor::conectar(dadosDe(a, banco));
    if (resultado) {
        const QByteArray cifra = resultado->cifraTlsDaSessao();
        qInfo("NL-TLS conexao=%s resultado=tls cliente=%s servidor=nd versao=nd status=nd msg=nenhuma erro=0", slot,
              cifra.isEmpty() ? "nulo" : cifra.constData());
        return std::move(*resultado);
    }
    qInfo("NL-TLS conexao=%s resultado=recusa cliente=nulo servidor=vazio versao=vazio status=nd msg=%s erro=0", slot,
          resultado.error().codigo().c_str());
    return std::nullopt;
}

// Outras conexões do mesmo slot: sem linha NL-TLS.
std::optional<sql::Executor> abrirSemLinha(const Arranjo& a, QByteArrayView banco)
{
    auto resultado = sql::Executor::conectar(dadosDe(a, banco));
    if (!resultado) {
        return std::nullopt;
    }
    return std::move(*resultado);
}

// Código do erro, ou "ok": seguro para qualquer resultado, então pode ir na mensagem da asserção.
template <typename T>
QByteArray situacao(const std::expected<T, nl::base::Erro>& resultado)
{
    return resultado ? QByteArrayLiteral("ok") : QByteArray::fromStdString(resultado.error().codigo());
}

// Banco do slot limpo: sai o que sobrou de outra execução, e o novo nasce com utf8mb4 e utf8mb4_bin.
bool prepararBanco(sql::Executor& setup)
{
    return setup.executarDdl(sql::Ddl::de("DROP DATABASE IF EXISTS notalivre_teste_copia")).has_value()
        && setup.executarDdl(sql::Ddl::de(
                                "CREATE DATABASE notalivre_teste_copia CHARACTER SET utf8mb4 COLLATE utf8mb4_bin"))
               .has_value();
}

// Uma linha da tabela de teste: id, valor_int, texto, bytes_crus, dia, instante e anulavel (nulo).
sql::Linha linhaDe(qint64 id, const sql::Valor& texto, const sql::Valor& bytes)
{
    sql::Linha linha;
    linha.append(sql::Valor(id));
    linha.append(sql::Valor(id * 10 - 15));
    linha.append(texto);
    linha.append(bytes);
    linha.append(sql::Valor(QDate(2026, 11, 28).addDays(id)));
    linha.append(sql::Valor(QByteArray("2026-11-28 12:00:00.") + QByteArray::number(100000 + id)));
    linha.append(sql::Valor(sql::Nulo{}));
    return linha;
}

// Banco real do slot: migrado pelas duas migrações de teste, pela conta do produto. Os slots conectam e pedem a geração.
struct Cenario {
    QTemporaryDir pastaTemp{QStringLiteral("/var/tmp/nl-copia-banco-XXXXXX")};
    QString copias;
    std::optional<sql::Executor> real;
};

void montarCenario(const Arranjo& a, const char* slot, Cenario& cenario)
{
    QVERIFY2(cenario.pastaTemp.isValid(), "a pasta temporária do slot em /var/tmp não foi criada");
    cenario.copias = cenario.pastaTemp.path() + QStringLiteral("/notalivre/copias");
    auto setup = abrir(a, a.dados->base.toUtf8(), slot);
    QVERIFY2(setup.has_value(), "a conexão de preparo do slot devia abrir");
    QVERIFY2(prepararBanco(*setup), "o banco de teste devia ser criado");
    cenario.real = abrirSemLinha(a, kBancoDeTeste);
    QVERIFY2(cenario.real.has_value(), "a conexão do app com o banco de teste devia abrir");
    const auto migrado = sql::migrar(*cenario.real, kMigracoesDeTeste);
    QVERIFY2(migrado.has_value(), situacao(migrado).constData());
}

// Catálogo de teste: a nl_migracao do produto, as duas tabelas e as migrações de teste, com checksums de catalogoDe.
mid::CatalogoDeCopia catalogoDeTeste()
{
    mid::CatalogoDeCopia catalogo = mid::catalogoDoProduto(QByteArray("teste"));
    catalogo.tabelas.push_back(mid::EntradaDeCopia{
        kEntradaTipos, sql::Consulta::de("SELECT COUNT(*) FROM nl_teste_copia_tipos"), false});
    catalogo.tabelas.push_back(mid::EntradaDeCopia{
        kEntradaOutra, sql::Consulta::de("SELECT COUNT(*) FROM nl_teste_copia_outra"), false});
    std::vector<sql::ArquivoMigracao> arquivos;
    for (const sql::MigracaoEmbutida& migracao : kMigracoesDeTeste) {
        arquivos.push_back(sql::ArquivoMigracao{QString::fromUtf8(migracao.nome), migracao.ddl.texto().toByteArray()});
    }
    if (auto migracoes = sql::catalogoDe(arquivos); migracoes) {
        catalogo.migracoes = std::move(*migracoes);
    }
    return catalogo;
}

// A geração com as operações reais: uma função nova a cada chamada, porque gerarCopia recebe as operações por referência.
mid::Resultado<mid::CopiaGerada> gerar(mid::OperacoesReaisDaCopia& ops, const mid::CatalogoDeCopia& catalogo)
{
    mid::OperacoesDaGeracao geracao = ops.geracao();
    return mid::gerarCopia(geracao, catalogo);
}

// Quantas entradas a pasta de cópias tem, ocultas inclusive: a prova de que nenhum arquivo nasceu.
int entradasEm(const QString& caminho)
{
    return static_cast<int>(QDir(caminho).entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot).size());
}

QByteArray lerArquivo(const QString& caminho)
{
    QFile arquivo(caminho);
    if (!arquivo.open(QIODevice::ReadOnly)) {
        return QByteArray();
    }
    return arquivo.readAll();
}

QString caminhoDaCopia(const QString& pasta, const mid::CopiaGerada& copia)
{
    return pasta + QStringLiteral("/") + copia.nome.texto();
}

class TesteCopiaBanco : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void tabelaForaDoCatalogoNaoGeraArquivo();
    void copiaEsperaATravaDaBase();
    void copiaSemTextoClaroDaFixture();
};

void TesteCopiaBanco::initTestCase()
{
    const QString cabecalho = QStringLiteral(MARIADB_PACKAGE_VERSION);
    const QString execucao = QString::fromUtf8(mysql_get_client_info());
    registrarNlConector(cabecalho, execucao, QStringLiteral("nd"), QStringLiteral(NL_MARIADB_PREFIXO_DO_BUILD));
    QVERIFY2(execucao == cabecalho, "libmariadb carregado com versão diferente da do cabeçalho compilado: PARADA ao CISO");
}

// Sai o banco do teste, mesmo se o slot falhou no meio. Conexão que não abre não apaga nada, e o próximo slot limpa.
void TesteCopiaBanco::cleanup()
{
    const Arranjo a = arranjoProduto();
    if (!a.falta.isEmpty()) {
        return;
    }
    auto setup = sql::Executor::conectar(dadosDe(a, a.dados->base.toUtf8()));
    if (setup) {
        static_cast<void>(setup->executarDdl(sql::Ddl::de("DROP DATABASE IF EXISTS notalivre_teste_copia")));
    }
}

// Cinco linhas, para a segunda página passar pela chave (valoresDaChave e o lerPagina com chave). Controle positivo
// primeiro: a geração dá certo e grava um arquivo; depois, com uma tabela a mais no real, recusa sem arquivo novo.
void TesteCopiaBanco::tabelaForaDoCatalogoNaoGeraArquivo()
{
    const auto a = arranjoDoSlot("tabelaForaDoCatalogoNaoGeraArquivo");
    QVERIFY2(a.falta.isEmpty(), a.falta.constData());
    Cenario cenario;
    montarCenario(a, "tabelaForaDoCatalogoNaoGeraArquivo", cenario);
    QVERIFY(cenario.real.has_value());

    sql::Linhas linhas;
    for (qint64 id = 1; id <= 5; ++id) {
        linhas.append(linhaDe(id, sql::Valor(QByteArray("texto ") + QByteArray::number(id)),
                              sql::Valor(QByteArray(1, static_cast<char>(id)))));
    }
    QVERIFY2(sql::inserirPagina(*cenario.real, kEntradaTipos, linhas).has_value(), "as linhas de teste deviam entrar");

    auto pasta = mid::abrirPastaCopias(cenario.copias);
    QVERIFY2(pasta.has_value(), situacao(pasta).constData());
    mid::OperacoesReaisDaCopia ops(*cenario.real, std::move(*pasta));
    const mid::CatalogoDeCopia catalogo = catalogoDeTeste();

    const auto primeira = gerar(ops, catalogo);
    QVERIFY2(primeira.has_value(), situacao(primeira).constData());
    QCOMPARE(entradasEm(cenario.copias), 1);

    QVERIFY2(cenario.real->executarDdl(sql::Ddl::de("CREATE TABLE nl_teste_copia_fora (x INT NOT NULL PRIMARY KEY) "
                                                    "ENGINE=InnoDB"))
                 .has_value(),
             "a tabela de fora devia ser criada no banco real");
    const auto segunda = gerar(ops, catalogo);
    QVERIFY2(!segunda.has_value(), "tabela fora do catálogo devia recusar a geração");
    QCOMPARE(QByteArray::fromStdString(segunda.error().codigo()), QByteArray("copia.tabela_fora_do_catalogo"));
    QCOMPARE(entradasEm(cenario.copias), 1);
}

// Outra sessão toma a trava da base pela Foundation: a geração espera e recusa, sem arquivo novo. Com a trava solta, dá
// certo. A outra sessão é do mesmo banco de teste, porque o nome da trava sai do DATABASE() da conexão.
void TesteCopiaBanco::copiaEsperaATravaDaBase()
{
    const auto a = arranjoDoSlot("copiaEsperaATravaDaBase");
    QVERIFY2(a.falta.isEmpty(), a.falta.constData());
    Cenario cenario;
    montarCenario(a, "copiaEsperaATravaDaBase", cenario);
    QVERIFY(cenario.real.has_value());

    auto pasta = mid::abrirPastaCopias(cenario.copias);
    QVERIFY2(pasta.has_value(), situacao(pasta).constData());
    mid::OperacoesReaisDaCopia ops(*cenario.real, std::move(*pasta));
    const mid::CatalogoDeCopia catalogo = catalogoDeTeste();

    const auto primeira = gerar(ops, catalogo);
    QVERIFY2(primeira.has_value(), situacao(primeira).constData());
    QCOMPARE(entradasEm(cenario.copias), 1);

    auto outra = abrirSemLinha(a, kBancoDeTeste);
    QVERIFY2(outra.has_value(), "a outra sessão devia abrir no banco de teste");
    QVERIFY2(sql::tomarTravaDaBase(*outra).has_value(), "a outra sessão devia tomar a trava da base");
    const auto ocupada = gerar(ops, catalogo);
    QVERIFY2(!ocupada.has_value(), "com a trava da base tomada, a geração devia recusar");
    QCOMPARE(QByteArray::fromStdString(ocupada.error().codigo()), QByteArray("migracao.trava_ocupada"));
    QCOMPARE(entradasEm(cenario.copias), 1);

    QVERIFY2(sql::soltarTravaDaBase(*outra).has_value(), "a outra sessão devia soltar a trava da base");
    const auto depois = gerar(ops, catalogo);
    QVERIFY2(depois.has_value(), situacao(depois).constData());
    QCOMPARE(entradasEm(cenario.copias), 2);
}

// Campos cifrados por cifrarAes256Gcm (só o teste liga o motor cripto): o arquivo não tem o texto claro da fixture. O
// controle, no mesmo slot, põe o mesmo texto numa coluna em claro e a varredura tem de achar.
void TesteCopiaBanco::copiaSemTextoClaroDaFixture()
{
    const auto a = arranjoDoSlot("copiaSemTextoClaroDaFixture");
    QVERIFY2(a.falta.isEmpty(), a.falta.constData());
    Cenario cenario;
    montarCenario(a, "copiaSemTextoClaroDaFixture", cenario);
    QVERIFY(cenario.real.has_value());

    const QByteArray chave(32, '\x11');
    const QByteArray nonce(12, '\x22');
    const QByteArray aad("nl_teste_copia_tipos.bytes_crus");
    const QByteArray cpf("123.456.789-09");
    const QByteArray nome("Fulano de Teste");
    const auto cifradoCpf = cripto::cifrarAes256Gcm(chave, nonce, aad, cpf);
    QVERIFY2(cifradoCpf.has_value(), situacao(cifradoCpf).constData());
    const auto cifradoNome = cripto::cifrarAes256Gcm(chave, nonce, aad, nome);
    QVERIFY2(cifradoNome.has_value(), situacao(cifradoNome).constData());

    sql::Linhas cifradas;
    cifradas.append(linhaDe(1, sql::Valor(sql::Nulo{}), sql::Valor(cifradoCpf->textoComTag)));
    cifradas.append(linhaDe(2, sql::Valor(sql::Nulo{}), sql::Valor(cifradoNome->textoComTag)));
    QVERIFY2(sql::inserirPagina(*cenario.real, kEntradaTipos, cifradas).has_value(), "as linhas cifradas deviam entrar");

    auto pasta = mid::abrirPastaCopias(cenario.copias);
    QVERIFY2(pasta.has_value(), situacao(pasta).constData());
    mid::OperacoesReaisDaCopia ops(*cenario.real, std::move(*pasta));
    const mid::CatalogoDeCopia catalogo = catalogoDeTeste();

    const auto cifrada = gerar(ops, catalogo);
    QVERIFY2(cifrada.has_value(), situacao(cifrada).constData());
    const QString caminhoCifrado = caminhoDaCopia(cenario.copias, *cifrada);
    const QByteArray bytesCifrados = lerArquivo(caminhoCifrado);
    QVERIFY2(bytesCifrados.size() > 0 && bytesCifrados.size() == cifrada->tamanho,
             "o arquivo lido devia ter o tamanho da geração");
    QVERIFY2(!bytesCifrados.contains(cpf), "o CPF da fixture apareceu em claro no arquivo da cópia");
    QVERIFY2(!bytesCifrados.contains(nome), "o nome da fixture apareceu em claro no arquivo da cópia");

    QVERIFY2(sql::inserirPagina(*cenario.real, kEntradaOutra,
                                sql::Linhas{linhaDe(1, sql::Valor(cpf + " " + nome), sql::Valor(sql::Nulo{}))})
                 .has_value(),
             "a linha de controle devia entrar");
    const auto controle = gerar(ops, catalogo);
    QVERIFY2(controle.has_value(), situacao(controle).constData());
    const QByteArray bytesDeControle = lerArquivo(caminhoDaCopia(cenario.copias, *controle));
    QVERIFY2(bytesDeControle.contains(cpf), "a varredura devia achar o texto claro no controle, ou não enxerga nada");
}

} // namespace

QTEST_GUILESS_MAIN(TesteCopiaBanco)

#include "tst_copia_banco.moc"
