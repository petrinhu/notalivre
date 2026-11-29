// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Testes de integração da Foundation da cópia no banco (NL-3.1c, passo 5b1, DA-3.1c.58): 4 slots, um por comportamento,
// contra o servidor do par. Todo slot conecta pela conta do produto (8 privilégios) e cria e apaga o banco
// notalivre_teste_copia_sql. A primeira conexão de cada slot imprime uma linha NL-TLS antes de qualquer asserção; as
// outras conexões do slot não imprimem, porque o harness conta uma por slot. No R, cada função da cópia é esboço e cada
// slot falha por copia.nao_implementado, por asserção.

#include "ambiente_banco.h"
#include "impressao_banco.h"
#include "registro_conector.h"

#include <nl/base/erro.h>
#include <nl/foundation/sql/consulta.h>
#include <nl/foundation/sql/copia_banco.h>
#include <nl/foundation/sql/copia_catalogo.h>
#include <nl/foundation/sql/copia_formato.h>
#include <nl/foundation/sql/dados_conexao.h>
#include <nl/foundation/sql/executor.h>
#include <nl/foundation/sql/migrador.h>
#include <nl/foundation/sql/parametro.h>

#include <mysql.h>

#include <QByteArray>
#include <QCryptographicHash>
#include <QDate>
#include <QList>
#include <QString>
#include <QtTest>

#include <array>
#include <cstddef>
#include <expected>
#include <limits>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

namespace sql = nl::foundation::sql;

namespace {

constexpr QByteArrayView kBancoDeTeste = "notalivre_teste_copia_sql";
constexpr QByteArrayView kBancoQueNaoExiste = "notalivre_teste_copia_nao_existe";
constexpr QByteArrayView kNomeDaTravaDeTeste = "nl_teste_copia_trava";

// Migração de teste: uma tabela com um de cada tipo da lista fechada. A nl_migracao é criada pelo migrar.
constexpr std::array<sql::MigracaoEmbutida, 1> kTiposV1{{
    {"V0001__cria_tipos.sql",
     sql::Ddl::de("CREATE TABLE nl_teste_copia_tipos (id INT NOT NULL PRIMARY KEY, valor_int BIGINT NOT NULL, "
                  "texto VARCHAR(100) NULL, bytes_crus VARBINARY(256) NULL, dia DATE NULL, instante DATETIME(6) NULL, "
                  "anulavel INT NULL) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_bin")},
}};

// Catálogo de teste, com LIMIT 3 nos literais para cruzar páginas com poucas linhas (DA-3.1c.4).
constexpr sql::ColunaCatalogo kColunasTipos[] = {
    {"id", sql::TipoColunaCopia::Inteiro},
    {"valor_int", sql::TipoColunaCopia::Inteiro},
    {"texto", sql::TipoColunaCopia::Texto},
    {"bytes_crus", sql::TipoColunaCopia::Bytes},
    {"dia", sql::TipoColunaCopia::Data},
    {"instante", sql::TipoColunaCopia::Instante},
    {"anulavel", sql::TipoColunaCopia::Inteiro},
};
constexpr QByteArrayView kChaveTipos[] = {"id"};
const sql::EntradaCatalogo kEntradaTipos{
    "nl_teste_copia_tipos",
    kColunasTipos,
    kChaveTipos,
    sql::Consulta::de("SELECT id, valor_int, texto, bytes_crus, dia, CAST(instante AS CHAR(26)), anulavel "
                      "FROM nl_teste_copia_tipos ORDER BY id LIMIT 3"),
    sql::Consulta::de("SELECT id, valor_int, texto, bytes_crus, dia, CAST(instante AS CHAR(26)), anulavel "
                      "FROM nl_teste_copia_tipos WHERE id > ? ORDER BY id LIMIT 3"),
    sql::Consulta::de("INSERT INTO nl_teste_copia_tipos (id, valor_int, texto, bytes_crus, dia, instante, anulavel) "
                      "VALUES (?, ?, ?, ?, ?, CAST(? AS DATETIME(6)), ?)"),
};

constexpr const char* kInstantes[] = {
    "2026-11-28 12:34:56.123456", "1999-12-31 23:59:59.999999", "2000-02-29 00:00:00.000001",
    "1970-01-01 00:00:00.000000", "2038-01-19 03:14:07.500000", "2026-11-28 00:00:00.000100",
    "2026-12-31 23:59:59.000001",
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

// Banco do slot limpo: sai o que sobrou de outra execução, e o novo nasce com utf8mb4 e utf8mb4_bin.
bool prepararBanco(sql::Executor& setup)
{
    return setup.executarDdl(sql::Ddl::de("DROP DATABASE IF EXISTS notalivre_teste_copia_sql")).has_value()
        && setup.executarDdl(sql::Ddl::de(
                                "CREATE DATABASE notalivre_teste_copia_sql CHARACTER SET utf8mb4 COLLATE utf8mb4_bin"))
               .has_value();
}

// Código do erro, ou "ok": seguro para qualquer resultado, então pode ir na mensagem da asserção.
template <typename T>
QByteArray situacao(const std::expected<T, nl::base::Erro>& resultado)
{
    return resultado ? QByteArrayLiteral("ok") : QByteArray::fromStdString(resultado.error().codigo());
}

sql::Valor valorIntDe(qint64 i)
{
    if (i == 1) {
        return std::numeric_limits<qint64>::min();
    }
    if (i == 2) {
        return std::numeric_limits<qint64>::max();
    }
    return i * 10 - 15;
}

sql::Valor textoDe(qint64 i)
{
    if (i % 3 == 0) {
        return sql::Nulo{};
    }
    return QByteArray("a\xc3\xa7\xc3\xa3o \xf0\x9f\x98\x80 ") + QByteArray::number(i);
}

sql::Valor bytesDe(qint64 i)
{
    if (i == 2) {
        return QByteArray();   // vazio, que não é nulo
    }
    if (i % 2 == 1) {
        QByteArray bytes;
        for (int b = 0; b < 256; ++b) {
            bytes.append(static_cast<char>(b));
        }
        return bytes;
    }
    return sql::Nulo{};
}

sql::Valor dataDe(qint64 i)
{
    if (i == 6) {
        return sql::Nulo{};
    }
    return QDate(2026, 11, 28).addDays(i);
}

sql::Valor instanteDe(qint64 i)
{
    if (i == 7) {
        return sql::Nulo{};
    }
    return QByteArray(kInstantes[static_cast<std::size_t>(i - 1)]);
}

sql::Valor anulavelDe(qint64 i)
{
    if (i == 2 || i == 5) {
        return sql::Nulo{};
    }
    return i;
}

sql::Linha linhaDeTeste(qint64 i)
{
    return sql::Linha{i, valorIntDe(i), textoDe(i), bytesDe(i), dataDe(i), instanteDe(i), anulavelDe(i)};
}

// Sete linhas, com nulo, vazio, extremos do BIGINT, quatro bytes e 256 valores, e instante com microssegundos.
sql::Linhas linhasDeTeste()
{
    sql::Linhas linhas;
    for (qint64 i = 1; i <= 7; ++i) {
        linhas.append(linhaDeTeste(i));
    }
    return linhas;
}

QByteArray bytesDoDdl()
{
    const auto texto = kTiposV1.front().ddl.texto();
    return QByteArray(texto.data(), texto.size());
}

bool valoresIguais(const sql::Valor& esquerdo, const sql::Valor& direito)
{
    if (esquerdo.index() != direito.index()) {
        return false;
    }
    if (const auto* inteiro = std::get_if<qint64>(&esquerdo)) {
        return *inteiro == std::get<qint64>(direito);
    }
    if (const auto* bytes = std::get_if<QByteArray>(&esquerdo)) {
        return *bytes == std::get<QByteArray>(direito);
    }
    if (const auto* dia = std::get_if<QDate>(&esquerdo)) {
        return *dia == std::get<QDate>(direito);
    }
    return true;   // nulo dos dois lados
}

// As linhas obtidas são as esperadas de inicio em diante, quantidade a quantidade, valor a valor.
bool paginaIgual(const sql::Linhas& obtida, const sql::Linhas& esperada, qsizetype inicio, qsizetype quantidade)
{
    if (obtida.size() != quantidade) {
        return false;
    }
    for (qsizetype k = 0; k < quantidade; ++k) {
        const sql::Linha& o = obtida.at(k);
        const sql::Linha& e = esperada.at(inicio + k);
        if (o.size() != e.size()) {
            return false;
        }
        for (qsizetype c = 0; c < o.size(); ++c) {
            if (!valoresIguais(o.at(c), e.at(c))) {
                return false;
            }
        }
    }
    return true;
}

// Índice com a unicidade, a chave primária e as colunas dados, na ordem.
bool temIndice(const sql::TabelaBanco& tabela, bool primario, bool unico, const QList<QByteArray>& colunas)
{
    for (const sql::IndiceBanco& indice : tabela.indices) {
        if (indice.primario == primario && indice.unico == unico
            && QList<QByteArray>(indice.colunas.begin(), indice.colunas.end()) == colunas) {
            return true;
        }
    }
    return false;
}

} // namespace

class TesteCopiaSqlBanco : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void sessaoEIsolamentoLidos();
    void descricaoBateComOBancoCriado();
    void travasTomadasEsperadasESoltas();
    void paginasContagemEInsercaoIdaEVolta();
};

// Registro do Connector/C deste processo: uma linha NL-CONECTOR por processo, antes das asserções.
void TesteCopiaSqlBanco::initTestCase()
{
    const QString cabecalho = QStringLiteral(MARIADB_PACKAGE_VERSION);
    const QString execucao = QString::fromUtf8(mysql_get_client_info());
    registrarNlConector(cabecalho, execucao, QStringLiteral("nd"), QStringLiteral(NL_MARIADB_PREFIXO_DO_BUILD));
    QVERIFY2(execucao == cabecalho, "libmariadb carregado com versão diferente da do cabeçalho compilado: PARADA ao CISO");
}

// Sai o banco do teste, mesmo se o slot falhou no meio. Conexão que não abre não apaga nada, e o próximo slot limpa.
void TesteCopiaSqlBanco::cleanup()
{
    const Arranjo a = arranjoProduto();
    if (!a.falta.isEmpty()) {
        return;
    }
    auto setup = sql::Executor::conectar(dadosDe(a, a.dados->base.toUtf8()));
    if (setup) {
        static_cast<void>(setup->executarDdl(sql::Ddl::de("DROP DATABASE IF EXISTS notalivre_teste_copia_sql")));
    }
}

// Sessão e isolamento: o banco da conexão, a versão, o isolamento (um dos quatro níveis) e o nulo depois do DROP.
void TesteCopiaSqlBanco::sessaoEIsolamentoLidos()
{
    const auto a = arranjoDoSlot("sessaoEIsolamentoLidos");
    QVERIFY2(a.falta.isEmpty(), a.falta.constData());
    auto setup = abrir(a, a.dados->base.toUtf8(), "sessaoEIsolamentoLidos");
    QVERIFY(setup.has_value());
    QVERIFY(prepararBanco(*setup));
    auto copia = abrirSemLinha(a, kBancoDeTeste);
    QVERIFY(copia.has_value());

    const auto banco = sql::bancoDaSessao(*copia);
    QVERIFY2(banco.has_value(), situacao(banco).constData());
    QVERIFY2(banco->has_value(), "DATABASE() veio nulo com o banco da conexão");
    QCOMPARE(**banco, kBancoDeTeste.toByteArray());

    const auto versao = sql::versaoDoServidor(*copia);
    QVERIFY2(versao.has_value(), situacao(versao).constData());
    QVERIFY2(!versao->isEmpty(), "VERSION() veio vazio");

    const auto isolamento = sql::lerIsolamento(*copia);
    QVERIFY2(isolamento.has_value(), situacao(isolamento).constData());
    const QList<QByteArray> niveis{"READ-UNCOMMITTED", "READ-COMMITTED", "REPEATABLE-READ", "SERIALIZABLE"};
    QVERIFY2(niveis.contains(*isolamento), "isolamento lido fora dos quatro níveis conhecidos");

    QVERIFY(copia->executarDdl(sql::Ddl::de("DROP DATABASE notalivre_teste_copia_sql")).has_value());
    const auto depois = sql::bancoDaSessao(*copia);
    QVERIFY2(depois.has_value(), situacao(depois).constData());
    QVERIFY2(!depois->has_value(), "DATABASE() não voltou nulo depois de a própria sessão apagar o banco");
}

// Descrição: duas tabelas, com a ordem e os tipos conferidos; a forma do inteiro e do padrão por família (INFERÊNCIA).
void TesteCopiaSqlBanco::descricaoBateComOBancoCriado()
{
    const auto a = arranjoDoSlot("descricaoBateComOBancoCriado");
    QVERIFY2(a.falta.isEmpty(), a.falta.constData());
    auto setup = abrir(a, a.dados->base.toUtf8(), "descricaoBateComOBancoCriado");
    QVERIFY(setup.has_value());
    QVERIFY(prepararBanco(*setup));
    auto copia = abrirSemLinha(a, kBancoDeTeste);
    QVERIFY(copia.has_value());

    QVERIFY(copia->executarDdl(sql::Ddl::de(
                "CREATE TABLE nl_teste_desc_a (id INT NOT NULL AUTO_INCREMENT PRIMARY KEY, c_tiny TINYINT NOT NULL, "
                "c_small SMALLINT NOT NULL, c_medium MEDIUMINT NOT NULL, c_big BIGINT NOT NULL, "
                "c_varchar VARCHAR(40) NULL, c_text TEXT NULL, c_binary BINARY(16) NOT NULL, "
                "c_varbinary VARBINARY(20) NULL, c_blob BLOB NULL, c_date DATE NULL, c_datetime DATETIME(6) NULL, "
                "c_padrao INT NOT NULL DEFAULT 7, UNIQUE KEY ux_desc_a_varchar (c_varchar), "
                "KEY ix_desc_a_tiny_small (c_tiny, c_small)) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_bin"))
                    .has_value());
    QVERIFY(copia->executarDdl(sql::Ddl::de(
                "CREATE TABLE nl_teste_desc_b (x INT NOT NULL PRIMARY KEY) ENGINE=InnoDB "
                "DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_bin")).has_value());

    const auto descrito = sql::descreverBanco(*copia, kBancoDeTeste);
    QVERIFY2(descrito.has_value(), situacao(descrito).constData());
    const sql::BancoDescrito& banco = *descrito;
    QVERIFY2(banco.tabelas.size() == 2, "descrição devolveu tabelas além das duas criadas");
    QCOMPARE(banco.gatilhos, 0);
    QCOMPARE(banco.rotinas, 0);
    QCOMPARE(banco.eventos, 0);

    const sql::TabelaBanco& a1 = banco.tabelas.at(0);
    QCOMPARE(a1.nome, QByteArrayLiteral("nl_teste_desc_a"));
    QCOMPARE(banco.tabelas.at(1).nome, QByteArrayLiteral("nl_teste_desc_b"));
    QVERIFY(!a1.visao);
    QVERIFY(!a1.chaveEstrangeira);
    QVERIFY(a1.autoIncremento);
    QVERIFY(!banco.tabelas.at(1).autoIncremento);

    const QList<QByteArray> nomes{"id",       "c_tiny",    "c_small",    "c_medium", "c_big",    "c_varchar", "c_text",
                                  "c_binary", "c_varbinary", "c_blob",   "c_date",   "c_datetime", "c_padrao"};
    QList<QByteArray> obtidos;
    for (const sql::ColunaBanco& coluna : a1.colunas) {
        obtidos.append(coluna.nome);
    }
    QVERIFY2(obtidos == nomes, "nomes ou ordem das colunas diferentes do criado");

    QVERIFY(!a1.colunas.at(0).anulavel);
    QVERIFY(a1.colunas.at(5).anulavel);
    QCOMPARE(a1.colunas.at(5).charset, QByteArrayLiteral("utf8mb4"));
    QCOMPARE(a1.colunas.at(5).collation, QByteArrayLiteral("utf8mb4_bin"));
    QCOMPARE(a1.colunas.at(6).collation, QByteArrayLiteral("utf8mb4_bin"));
    QVERIFY(a1.colunas.at(1).charset.isEmpty());
    // Coluna anulável sem padrão: o MySQL devolve nulo; o MariaDB devolve o texto NULL (MDEV-40428). Confere-se pela família.
    const auto versao = sql::versaoDoServidor(*copia);
    QVERIFY2(versao.has_value(), situacao(versao).constData());
    if (versao->contains("MariaDB")) {
        QVERIFY2(a1.colunas.at(5).padrao.has_value() && *a1.colunas.at(5).padrao == QByteArrayLiteral("NULL"),
                 "padrão de coluna anulável sem padrão diferente do texto NULL no MariaDB");
    } else {
        QVERIFY2(!a1.colunas.at(5).padrao.has_value(), "padrão de coluna anulável sem padrão diferente de nulo no MySQL");
    }
    QVERIFY2(a1.colunas.at(12).padrao.has_value() && *a1.colunas.at(12).padrao == QByteArrayLiteral("7"),
             "padrão da coluna c_padrao diferente de 7");
    // INFERÊNCIA por família: a largura de exibição do inteiro muda no MySQL 8.0.19 e depois (sem largura) e no MariaDB.
    QCOMPARE(a1.colunas.at(12).tipoSql, ehMysql(*a.dados) ? QByteArrayLiteral("int") : QByteArrayLiteral("int(11)"));
    QCOMPARE(a1.colunas.at(4).tipoSql, ehMysql(*a.dados) ? QByteArrayLiteral("bigint") : QByteArrayLiteral("bigint(20)"));

    QVERIFY(a1.indices.size() == 3);
    QVERIFY(temIndice(a1, true, true, {"id"}));
    QVERIFY(temIndice(a1, false, true, {"c_varchar"}));
    QVERIFY(temIndice(a1, false, false, {"c_tiny", "c_small"}));
    QVERIFY(banco.tabelas.at(1).indices.size() == 1);
    QVERIFY(temIndice(banco.tabelas.at(1), true, true, {"x"}));
}

// Travas: a da base e a nomeada são tomadas por uma sessão, recusadas na outra, e dadas depois de soltas.
void TesteCopiaSqlBanco::travasTomadasEsperadasESoltas()
{
    const auto a = arranjoDoSlot("travasTomadasEsperadasESoltas");
    QVERIFY2(a.falta.isEmpty(), a.falta.constData());
    auto setup = abrir(a, a.dados->base.toUtf8(), "travasTomadasEsperadasESoltas");
    QVERIFY(setup.has_value());
    QVERIFY(prepararBanco(*setup));
    auto primeira = abrirSemLinha(a, kBancoDeTeste);
    auto segunda = abrirSemLinha(a, kBancoDeTeste);
    QVERIFY(primeira.has_value());
    QVERIFY(segunda.has_value());

    const auto tomadaA = sql::tomarTravaDaBase(*primeira);
    QVERIFY2(tomadaA.has_value(), situacao(tomadaA).constData());
    const auto recusadaB = sql::tomarTravaDaBase(*segunda);
    QVERIFY2(!recusadaB.has_value(), "a segunda sessão tomou a trava da base enquanto a primeira a segura");
    QCOMPARE(QByteArray::fromStdString(recusadaB.error().codigo()), QByteArrayLiteral("migracao.trava_ocupada"));
    QVERIFY2(sql::soltarTravaDaBase(*primeira).has_value(), "soltar a trava da base falhou");
    const auto tomadaB = sql::tomarTravaDaBase(*segunda);
    QVERIFY2(tomadaB.has_value(), situacao(tomadaB).constData());
    QVERIFY2(sql::soltarTravaDaBase(*segunda).has_value(), "soltar a trava da base na segunda sessão falhou");

    const auto nomeadaA = sql::tomarTravaNomeada(*primeira, kNomeDaTravaDeTeste);
    QVERIFY2(nomeadaA.has_value(), situacao(nomeadaA).constData());
    const auto nomeadaB = sql::tomarTravaNomeada(*segunda, kNomeDaTravaDeTeste);
    QVERIFY2(!nomeadaB.has_value(), "a segunda sessão tomou a trava nomeada enquanto a primeira a segura");
    QCOMPARE(QByteArray::fromStdString(nomeadaB.error().codigo()), QByteArrayLiteral("migracao.trava_ocupada"));
    QVERIFY2(sql::soltarTravaNomeada(*primeira, kNomeDaTravaDeTeste).has_value(), "soltar a trava nomeada falhou");
    const auto nomeadaB2 = sql::tomarTravaNomeada(*segunda, kNomeDaTravaDeTeste);
    QVERIFY2(nomeadaB2.has_value(), situacao(nomeadaB2).constData());
    QVERIFY2(sql::soltarTravaNomeada(*segunda, kNomeDaTravaDeTeste).has_value(), "soltar a trava nomeada na segunda falhou");
}

// Páginas, contagem, inserção e ida e volta: 7 linhas em 3 páginas, a nl_migracao atualizada, o SCHEMATA do banco.
void TesteCopiaSqlBanco::paginasContagemEInsercaoIdaEVolta()
{
    const auto a = arranjoDoSlot("paginasContagemEInsercaoIdaEVolta");
    QVERIFY2(a.falta.isEmpty(), a.falta.constData());
    auto setup = abrir(a, a.dados->base.toUtf8(), "paginasContagemEInsercaoIdaEVolta");
    QVERIFY(setup.has_value());
    QVERIFY(prepararBanco(*setup));
    auto copia = abrirSemLinha(a, kBancoDeTeste);
    QVERIFY(copia.has_value());

    const auto migrado = sql::migrar(*copia, kTiposV1);
    QVERIFY2(migrado.has_value(), situacao(migrado).constData());
    QVERIFY(migrado->aplicadas == std::vector<int>{1});

    const sql::Linhas linhas = linhasDeTeste();
    const auto inseridas = sql::inserirPagina(*copia, kEntradaTipos, linhas);
    QVERIFY2(inseridas.has_value(), situacao(inseridas).constData());
    const auto total = sql::contarLinhas(*copia, sql::Consulta::de("SELECT COUNT(*) FROM nl_teste_copia_tipos"));
    QVERIFY2(total.has_value(), situacao(total).constData());
    QCOMPARE(*total, qint64{7});

    const auto pagina1 = sql::lerPagina(*copia, kEntradaTipos, std::nullopt);
    QVERIFY2(pagina1.has_value(), situacao(pagina1).constData());
    QVERIFY2(paginaIgual(*pagina1, linhas, 0, 3), "primeira página diferente da inserida");
    const auto pagina2 = sql::lerPagina(*copia, kEntradaTipos, sql::Linha{qint64{3}});
    QVERIFY2(pagina2.has_value(), situacao(pagina2).constData());
    QVERIFY2(paginaIgual(*pagina2, linhas, 3, 3), "segunda página diferente da inserida");
    const auto pagina3 = sql::lerPagina(*copia, kEntradaTipos, sql::Linha{qint64{6}});
    QVERIFY2(pagina3.has_value(), situacao(pagina3).constData());
    QVERIFY2(paginaIgual(*pagina3, linhas, 6, 1), "terceira página diferente da inserida");
    const auto pagina4 = sql::lerPagina(*copia, kEntradaTipos, sql::Linha{qint64{7}});
    QVERIFY2(pagina4.has_value(), situacao(pagina4).constData());
    QVERIFY2(paginaIgual(*pagina4, linhas, 7, 0), "a página depois da última não veio vazia");

    const auto migracoes = sql::lerMigracoes(*copia);
    QVERIFY2(migracoes.has_value(), situacao(migracoes).constData());
    QVERIFY(migracoes->size() == 1);
    QCOMPARE(migracoes->front().versao, 1);
    QCOMPARE(migracoes->front().sucesso, 1);
    const QByteArray checksum = QCryptographicHash::hash(bytesDoDdl(), QCryptographicHash::Sha256);
    QCOMPARE(migracoes->front().checksum, checksum);

    const sql::AtualizacaoMigracao certa{1, checksum, QByteArrayLiteral("restaurada na prova"),
                                         QByteArrayLiteral("2026-11-28 10:00:00.000001")};
    const auto afetadas = sql::atualizarMigracao(*copia, certa);
    QVERIFY2(afetadas.has_value(), situacao(afetadas).constData());
    QCOMPARE(*afetadas, qint64{1});
    const sql::AtualizacaoMigracao errada{1, QByteArray(32, '\x01'), QByteArrayLiteral("restaurada na prova"),
                                          QByteArrayLiteral("2026-11-28 10:00:00.000001")};
    const auto nenhuma = sql::atualizarMigracao(*copia, errada);
    QVERIFY2(nenhuma.has_value(), situacao(nenhuma).constData());
    QCOMPARE(*nenhuma, qint64{0});

    const auto schemata = sql::lerSchemata(*copia, kBancoDeTeste);
    QVERIFY2(schemata.has_value(), situacao(schemata).constData());
    QVERIFY2(schemata->has_value(), "SCHEMATA sem linha para o banco criado");
    QCOMPARE((*schemata)->charset, QByteArrayLiteral("utf8mb4"));
    QCOMPARE((*schemata)->collation, QByteArrayLiteral("utf8mb4_bin"));
    const auto ausente = sql::lerSchemata(*copia, kBancoQueNaoExiste);
    QVERIFY2(ausente.has_value(), situacao(ausente).constData());
    QVERIFY2(!ausente->has_value(), "SCHEMATA devolveu linha para um banco que não existe");
}

QTEST_GUILESS_MAIN(TesteCopiaSqlBanco)
#include "tst_copia_sql_banco.moc"
