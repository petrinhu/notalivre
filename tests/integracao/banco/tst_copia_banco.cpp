// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Testes de integração da cópia no banco (NL-3.1c, passos 5b2 e 5b3, DA-3.1c.58, .60 e .61): 18 slots (NL-3.1d, 6a3: 2 do estado real), um por comportamento,
// contra o servidor do par. Todo slot conecta pela conta do produto (8 privilégios), cria e apaga o banco real
// notalivre_teste_copia e o reservado notalivre_restauro, e guarda as cópias numa pasta temporária em /var/tmp.
// Cada processo (um slot) imprime uma linha NL-TLS: a primeira conexão do processo; as outras não imprimem, porque o
// harness conta uma por slot. Linhas de dados (restoAlheioNaoEApagado, bancoRealRecusadoAntesDeQualquerDdl) são laços
// dentro do próprio slot, e não funções de dados do QTest, para não multiplicar a linha NL-TLS.
// No R, os adaptadores do temporário e a trava nl_restauro são esboços que devolvem copia.nao_implementado.

#include "ambiente_banco.h"
#include "banco_temporario.h"
#include "entrada_do_estado.h"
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
#include <nl/mid/persistencia/migracao_banco.h>
#include <nl/mid/persistencia/operacoes_copia_banco.h>
#include <nl/mid/persistencia/pasta_copias.h>

#include <mysql.h>

#include <array>
#include <QByteArray>
#include <QDate>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QString>
#include <QTemporaryDir>
#include <QtTest>

#include <sys/resource.h>

#include <array>
#include <cstddef>
#include <expected>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <variant>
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

// Terceira migração, só do slot de cópia grande: uma tabela com linhas de 4 KiB (VARBINARY(8192)).
constexpr std::array<sql::MigracaoEmbutida, 3> kMigracoesComGrande{{
    {"V0001__cria_tipos.sql", sql::Ddl::de("CREATE TABLE nl_teste_copia_tipos (" NL_TESTE_COLUNAS ") " NL_TESTE_SUFIXO)},
    {"V0002__cria_outra.sql", sql::Ddl::de("CREATE TABLE nl_teste_copia_outra (" NL_TESTE_COLUNAS ") " NL_TESTE_SUFIXO)},
    {"V0003__cria_grande.sql",
     sql::Ddl::de("CREATE TABLE nl_teste_copia_grande (id INT NOT NULL PRIMARY KEY, carga VARBINARY(8192) NOT NULL) "
                  NL_TESTE_SUFIXO)},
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
constexpr sql::ColunaCatalogo kColunasGrande[] = {
    {"id", sql::TipoColunaCopia::Inteiro},
    {"carga", sql::TipoColunaCopia::Bytes},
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
// Mesma tabela, com o INSERT defeituoso do slot restauracaoDivergenteReprova: id e valor_int trocados de posição.
const sql::EntradaCatalogo kEntradaTiposTrocada{
    "nl_teste_copia_tipos",
    kColunasTipos,
    kChaveTabela,
    sql::Consulta::de(NL_TESTE_PRIMEIRA("nl_teste_copia_tipos")),
    sql::Consulta::de(NL_TESTE_PROXIMA("nl_teste_copia_tipos")),
    sql::Consulta::de("INSERT INTO nl_teste_copia_tipos (valor_int, id, texto, bytes_crus, dia, instante, anulavel) "
                      "VALUES (?, ?, ?, ?, ?, CAST(? AS DATETIME(6)), ?)"),
};
const sql::EntradaCatalogo kEntradaGrande{
    "nl_teste_copia_grande",
    kColunasGrande,
    kChaveTabela,
    sql::Consulta::de("SELECT id, carga FROM nl_teste_copia_grande ORDER BY id LIMIT 200"),
    sql::Consulta::de("SELECT id, carga FROM nl_teste_copia_grande WHERE id > ? ORDER BY id LIMIT 200"),
    sql::Consulta::de("INSERT INTO nl_teste_copia_grande (id, carga) VALUES (?, ?)"),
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

// Conexão sem linha NL-TLS: as outras conexões do slot, e as da fábrica da cópia.
std::optional<sql::Executor> abrirSemLinha(const Arranjo& a, QByteArrayView banco)
{
    auto resultado = sql::Executor::conectar(dadosDe(a, banco));
    if (!resultado) {
        return std::nullopt;
    }
    return std::move(*resultado);
}

// Só a primeira conexão do processo imprime a linha NL-TLS (DA-3.1c.58): o slot inteiro tem uma.
bool gLinhaTlsImpressa = false;

// Primeira conexão do slot: imprime a linha NL-TLS antes de qualquer asserção. Recusa também imprime.
std::optional<sql::Executor> abrir(const Arranjo& a, QByteArrayView banco, const char* slot)
{
    if (gLinhaTlsImpressa) {
        return abrirSemLinha(a, banco);
    }
    gLinhaTlsImpressa = true;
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

// Fábrica de conexões pelo nome, com a conta do produto. Quem monta tem a senha; a cópia só passa o nome.
mid::AbrirConexaoPeloNome abridorDo(const Arranjo& a)
{
    return [a](QByteArrayView nome) -> std::expected<sql::Executor, nl::base::Erro> {
        return sql::Executor::conectar(dadosDe(a, nome));
    };
}

// Código do erro, ou "ok": seguro para qualquer resultado, então pode ir na mensagem da asserção.
template <typename T>
QByteArray situacao(const std::expected<T, nl::base::Erro>& resultado)
{
    return resultado ? QByteArrayLiteral("ok") : QByteArray::fromStdString(resultado.error().codigo());
}

// Banco do slot limpo: sai o que sobrou de outra execução (o reservado e o real), e o novo nasce com utf8mb4_bin.
bool prepararBanco(sql::Executor& setup)
{
    return setup.executarDdl(sql::Ddl::de("DROP DATABASE IF EXISTS notalivre_restauro")).has_value()
        && setup.executarDdl(sql::Ddl::de("DROP DATABASE IF EXISTS notalivre_teste_copia")).has_value()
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

// Uma linha da tabela grande: id e carga de 4 KiB.
sql::Linha linhaGrande(qint64 id)
{
    sql::Linha linha;
    linha.append(sql::Valor(id));
    linha.append(sql::Valor(QByteArray(4096, static_cast<char>('a' + id % 26))));
    return linha;
}

// Cenário de um slot: pasta de cópias em /var/tmp, banco real migrado pela conta do produto e a conexão do app nele.
struct Cenario {
    QTemporaryDir pastaTemp{QStringLiteral("/var/tmp/nl-copia-banco-XXXXXX")};
    QString copias;
    std::optional<sql::Executor> real;
};

void montarCenario(const Arranjo& a, const char* slot, Cenario& cenario,
                   std::span<const sql::MigracaoEmbutida> migracoes = kMigracoesDeTeste)
{
    cenario.copias = cenario.pastaTemp.path() + QStringLiteral("/notalivre/copias");
    auto setup = abrir(a, a.dados->base.toUtf8(), slot);
    QVERIFY2(cenario.pastaTemp.isValid(), "a pasta temporária do slot em /var/tmp não foi criada");
    QVERIFY2(setup.has_value(), "a conexão de preparo do slot devia abrir");
    QVERIFY2(prepararBanco(*setup), "o banco de teste devia ser criado");
    cenario.real = abrirSemLinha(a, kBancoDeTeste);
    QVERIFY2(cenario.real.has_value(), "a conexão do app com o banco de teste devia abrir");
    const auto migrado = sql::migrar(*cenario.real, migracoes);
    QVERIFY2(migrado.has_value(), situacao(migrado).constData());
}

// Operações reais sobre a conexão dada, a pasta do slot, a função de abrir conexão e as migrações. Erro da pasta sai com o
// código dela, para a mensagem da asserção dizer a causa.
mid::Resultado<std::unique_ptr<mid::OperacoesReaisDaCopia>> opsSobre(sql::Executor& conexao, const QString& copias,
                                                                      mid::AbrirConexaoPeloNome abrir,
                                                                      std::span<const sql::MigracaoEmbutida> migracoes)
{
    auto pasta = mid::abrirPastaCopias(copias);
    if (!pasta) {
        return std::unexpected(pasta.error());
    }
    return std::make_unique<mid::OperacoesReaisDaCopia>(conexao, std::move(*pasta), std::move(abrir), migracoes);
}

mid::Resultado<std::unique_ptr<mid::OperacoesReaisDaCopia>> opsDe(const Arranjo& a, Cenario& cenario,
                                                                   std::span<const sql::MigracaoEmbutida> migracoes = kMigracoesDeTeste)
{
    return opsSobre(*cenario.real, cenario.copias, abridorDo(a), migracoes);
}

// Catálogo de teste: a nl_migracao do produto, as tabelas do arranjo e as migrações de teste, com checksums de catalogoDe.
// Com três migrações, a tabela grande entra também.
mid::CatalogoDeCopia catalogoDeTeste(std::span<const sql::MigracaoEmbutida> migracoes = kMigracoesDeTeste)
{
    mid::CatalogoDeCopia catalogo = mid::catalogoDoProduto(QByteArray("teste"));
    catalogo.tabelas.push_back(mid::EntradaDeCopia{
        kEntradaTipos, sql::Consulta::de("SELECT COUNT(*) FROM nl_teste_copia_tipos"), false,
        sql::Ddl::de("DROP TABLE notalivre_restauro.nl_teste_copia_tipos"),
        sql::Ddl::de("DROP TABLE notalivre_restauro2.nl_teste_copia_tipos")});
    catalogo.tabelas.push_back(mid::EntradaDeCopia{
        kEntradaOutra, sql::Consulta::de("SELECT COUNT(*) FROM nl_teste_copia_outra"), false,
        sql::Ddl::de("DROP TABLE notalivre_restauro.nl_teste_copia_outra"),
        sql::Ddl::de("DROP TABLE notalivre_restauro2.nl_teste_copia_outra")});
    if (migracoes.size() == 3) {
        catalogo.tabelas.push_back(mid::EntradaDeCopia{
            kEntradaGrande, sql::Consulta::de("SELECT COUNT(*) FROM nl_teste_copia_grande"), false,
            sql::Ddl::de("DROP TABLE notalivre_restauro.nl_teste_copia_grande"),
            sql::Ddl::de("DROP TABLE notalivre_restauro2.nl_teste_copia_grande")});
    }
    catalogo.tabelasDoDescarte = catalogo.tabelas;   // cópia explícita: o descarte de hoje vê as mesmas tabelas (6b1)
    std::vector<sql::ArquivoMigracao> arquivos;
    for (const sql::MigracaoEmbutida& migracao : migracoes) {
        arquivos.push_back(sql::ArquivoMigracao{QString::fromUtf8(migracao.nome), migracao.ddl.texto().toByteArray()});
    }
    if (auto lista = sql::catalogoDe(arquivos); lista) {
        catalogo.migracoes = std::move(*lista);
    }
    return catalogo;
}

// A geração com as operações reais (gerarCopia recebe as operações por referência, então uma função nova a cada chamada).
mid::Resultado<mid::CopiaGerada> gerar(mid::OperacoesReaisDaCopia& ops, const mid::CatalogoDeCopia& catalogo)
{
    mid::OperacoesDaGeracao geracao = ops.geracao();
    return mid::gerarCopia(geracao, catalogo);
}

// A prova de restauração com as operações reais: restauração e conferência, cada uma da sua frente.
mid::Resultado<void> provar(mid::OperacoesReaisDaCopia& ops, const mid::CatalogoDeCopia& catalogo,
                            const mid::CopiaGerada& copia)
{
    mid::OperacoesDaRestauracao restauracao = ops.restauracao();
    mid::OperacoesDaConferencia conferencia = ops.conferencia();
    return mid::provarRestauracao(restauracao, conferencia, catalogo, copia);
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

// Valor de uma célula em texto, com tamanho e tipo: serve de comparação entre bancos (não é formato de nada).
QByteArray textoDoValor(const sql::Valor& valor)
{
    if (std::holds_alternative<sql::Nulo>(valor)) {
        return QByteArrayLiteral("<nulo>");
    }
    if (const auto* inteiro = std::get_if<qint64>(&valor)) {
        return QByteArrayLiteral("i") + QByteArray::number(*inteiro);
    }
    if (const auto* bytes = std::get_if<QByteArray>(&valor)) {
        return QByteArrayLiteral("b") + QByteArray::number(bytes->size()) + QByteArrayLiteral(":") + bytes->toHex();
    }
    return QByteArrayLiteral("d") + std::get<QDate>(valor).toString(Qt::ISODate).toUtf8();
}

QByteArray textoDasLinhas(const sql::Linhas& linhas)
{
    QByteArray texto;
    for (const sql::Linha& linha : linhas) {
        for (const sql::Valor& valor : linha) {
            texto += textoDoValor(valor) + QByteArrayLiteral(";");
        }
        texto += QByteArrayLiteral("\n");
    }
    return texto;
}

// Todas as linhas de uma tabela, página a página, pela conexão dada (a sua ordem de chave: id na primeira coluna).
std::optional<sql::Linhas> todasAsLinhas(sql::Executor& conexao, const sql::EntradaCatalogo& entrada)
{
    sql::Linhas todas;
    std::optional<sql::Linha> ultima;
    for (;;) {
        auto pagina = sql::lerPagina(conexao, entrada, ultima);
        if (!pagina || pagina->isEmpty()) {
            return pagina ? std::optional<sql::Linhas>(todas) : std::nullopt;
        }
        for (const sql::Linha& linha : *pagina) {
            todas.append(linha);
        }
        ultima = sql::Linha{pagina->last().at(0)};
    }
}

// Resumo do banco da conexão: estrutura (tabelas, colunas e índices) e as linhas das duas tabelas de teste. Igual antes e
// depois de uma prova quer dizer que o banco real não mudou (DA-3.1c.54).
std::optional<QByteArray> resumoDo(sql::Executor& conexao, QByteArrayView nome)
{
    auto banco = sql::descreverBanco(conexao, nome);
    if (!banco) {
        return std::nullopt;
    }
    QByteArray resumo;
    for (const sql::TabelaBanco& tabela : banco->tabelas) {
        resumo += QByteArrayLiteral("T:") + tabela.nome + QByteArrayLiteral("|");
        for (const sql::ColunaBanco& coluna : tabela.colunas) {
            resumo += coluna.nome + QByteArrayLiteral(":") + coluna.tipoSql
                    + (coluna.anulavel ? QByteArrayLiteral("N") : QByteArrayLiteral("n")) + QByteArrayLiteral(";");
        }
        for (const sql::IndiceBanco& indice : tabela.indices) {
            resumo += QByteArrayLiteral("I:") + indice.nome + (indice.unico ? QByteArrayLiteral("u") : QByteArrayLiteral("d"))
                    + QByteArrayLiteral(";");
        }
        resumo += QByteArrayLiteral("\n");
    }
    for (const sql::EntradaCatalogo* entrada : {&kEntradaTipos, &kEntradaOutra}) {
        auto linhas = todasAsLinhas(conexao, *entrada);
        if (!linhas) {
            return std::nullopt;
        }
        resumo += textoDasLinhas(*linhas);
    }
    return resumo;
}

// Nomes das tabelas de um banco, em ordem, pela conexão dada; "erro" quando a consulta falha.
QByteArray nomesDasTabelas(sql::Executor& conexao, QByteArrayView nome)
{
    auto banco = sql::descreverBanco(conexao, nome);
    if (!banco) {
        return QByteArrayLiteral("erro");
    }
    QByteArray nomes;
    for (const sql::TabelaBanco& tabela : banco->tabelas) {
        nomes += tabela.nome + QByteArrayLiteral(",");
    }
    return nomes;
}

// Banco ausente no servidor, pelo information_schema lido pela conexão dada. Consulta que falha conta como não ausente.
bool ausente(sql::Executor& conexao, QByteArrayView nome)
{
    const auto schemata = sql::lerSchemata(conexao, nome);
    return schemata && !schemata->has_value();
}

// Charset e collation do banco pela conexão dada; "ausente" quando não existe e "erro" quando a consulta falha.
QByteArray collationDo(sql::Executor& conexao, QByteArrayView nome)
{
    const auto schemata = sql::lerSchemata(conexao, nome);
    if (!schemata) {
        return QByteArrayLiteral("erro");
    }
    if (!schemata->has_value()) {
        return QByteArrayLiteral("ausente");
    }
    return (*schemata)->collation;
}

// Cria o banco reservado com as opções dadas pela conexão do real, sem nenhuma tabela, e devolve uma conexão nele.
std::optional<sql::Executor> novoReservado(const Arranjo& a, sql::Executor& real, const sql::Ddl& criar)
{
    static const sql::Ddl apagar = sql::Ddl::de("DROP DATABASE IF EXISTS notalivre_restauro");
    if (!real.executarDdl(apagar) || !real.executarDdl(criar)) {
        return std::nullopt;
    }
    return abrirSemLinha(a, QByteArrayView("notalivre_restauro"));
}

// Apaga o reservado pela conexão do real (sem efeito quando não existe).
bool apagarReservado(sql::Executor& real)
{
    return real.executarDdl(sql::Ddl::de("DROP DATABASE IF EXISTS notalivre_restauro")).has_value();
}

// Estado do reservado pela conexão dada: "ausente", "vazio <charset> <collation>" ou "tabelas <n>"; "erro" se a consulta falha.
QByteArray estadoDoReservado(sql::Executor& conexao, QByteArrayView nome)
{
    const auto schemata = sql::lerSchemata(conexao, nome);
    if (!schemata) {
        return QByteArrayLiteral("erro");
    }
    if (!schemata->has_value()) {
        return QByteArrayLiteral("ausente");
    }
    const auto banco = sql::descreverBanco(conexao, nome);
    if (!banco) {
        return QByteArrayLiteral("erro");
    }
    if (banco->tabelas.empty()) {
        return QByteArrayLiteral("vazio ") + (*schemata)->charset + QByteArrayLiteral(" ") + (*schemata)->collation;
    }
    return QByteArrayLiteral("tabelas ") + QByteArray::number(static_cast<qsizetype>(banco->tabelas.size()));
}

// Um catálogo com a tabela alterada: o INSERT trocado da entrada dada, mantendo o resto da entrada.
mid::CatalogoDeCopia comInsercaoTrocada(const mid::CatalogoDeCopia& original, QByteArrayView tabela,
                                        const sql::EntradaCatalogo& trocada)
{
    mid::CatalogoDeCopia catalogo = original;
    for (mid::EntradaDeCopia& entrada : catalogo.tabelas) {
        if (entrada.catalogo.tabela == tabela) {
            entrada.catalogo = trocada;
        }
    }
    return catalogo;
}

// Fábrica que mente (DA-3.1c.63, B1 e B4). Outro banco: abre o banco de teste no lugar do pedido. Sem banco: recria o banco de
// teste a cada abertura (a abertura anterior o apagou, e conectar num banco inexistente recusa no servidor antes do produto
// conferir), abre nele, o apaga pela própria conexão e devolve a conexão com DATABASE() nulo.
enum class Mentira : unsigned char { OutroBanco, SemBanco };

mid::AbrirConexaoPeloNome fabricaQueMente(const Arranjo& a, Mentira mentira)
{
    return [a, mentira](QByteArrayView) -> std::expected<sql::Executor, nl::base::Erro> {
        if (mentira == Mentira::OutroBanco) {
            return sql::Executor::conectar(dadosDe(a, kBancoDeTeste));
        }
        auto preparo = sql::Executor::conectar(dadosDe(a, a.dados->base.toUtf8()));
        if (!preparo) {
            return std::unexpected(preparo.error());
        }
        auto recriado = preparo->executarDdl(sql::Ddl::de("DROP DATABASE IF EXISTS notalivre_teste_copia"));
        if (!recriado) {
            return std::unexpected(recriado.error());
        }
        recriado = preparo->executarDdl(sql::Ddl::de(
            "CREATE DATABASE notalivre_teste_copia CHARACTER SET utf8mb4 COLLATE utf8mb4_bin"));
        if (!recriado) {
            return std::unexpected(recriado.error());
        }
        auto conexao = sql::Executor::conectar(dadosDe(a, kBancoDeTeste));
        if (!conexao) {
            return std::unexpected(conexao.error());
        }
        auto apagado = conexao->executarDdl(sql::Ddl::de("DROP DATABASE notalivre_teste_copia"));
        if (!apagado) {
            return std::unexpected(apagado.error());
        }
        return conexao;
    };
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
    void copiaERestauracaoIgualLinhaALinha();
    void restauradoDecifraComAChaveDeSempre();
    void bancoRealIntactoDepoisDaProva();
    void estruturaDivergenteRecusada();
    void restauracaoDivergenteReprova();
    void restoAlheioNaoEApagado();
    void restoDeTentativaAnteriorEApagado();
    void restoVazioReaproveitado();
    void restoVazioComOutraCollationRecusado();
    void bancoRealRecusadoAntesDeQualquerDdl();
    void provaEsperaATravaDoTemporario();
    void copiaDeSchemaMaisNovoRecusadaSemEscrita();
    void copiaGrandeMedida();
    void sessaoDoTemporarioConfereOBancoAoAbrir();
    void restoSemDropDatabase();
    void estadoDoRealLidoPeloServidor();
    void instanteDaTrocaLidoComoInteiro();
};

// Marca do anterior no banco de teste pelo DDL de produção (ddlTabelaDaMarca) e o RENAME para o lugar do anterior,
// como a troca a deixa (6a3).
static bool criarMarcaDoAnterior(sql::Executor& real)
{
    return real.executarDdl(mid::ddlTabelaDaMarca()).has_value()
           && real.executarDdl(sql::Ddl::de("RENAME TABLE " NL_TABELA_DA_MARCA " TO " NL_PREFIXO_DO_ANTERIOR "marca"))
                  .has_value();
}

void TesteCopiaBanco::estadoDoRealLidoPeloServidor()
{
    const auto a = arranjoDoSlot("estadoDoRealLidoPeloServidor");
    QVERIFY2(a.falta.isEmpty(), a.falta.constData());
    Cenario cenario;
    montarCenario(a, "estadoDoRealLidoPeloServidor", cenario);
    QVERIFY2(cenario.real.has_value(), "a conexão do app com o banco de teste devia estar aberta");
    QVERIFY2(criarMarcaDoAnterior(*cenario.real), "a nl_ant_marca de teste devia ser criada");
    const std::array parametros{sql::Parametro::inteiro(1), sql::Parametro::bytes(QByteArray(16, 'M')),
                                sql::Parametro::bytes("notalivre_produto"), sql::Parametro::inteiro(1),
                                sql::Parametro::inteiro(2), sql::Parametro::bytes("copia_teste"), sql::Parametro::inteiro(1)};
    const auto inserida = cenario.real->executar(
        sql::Consulta::de("INSERT INTO nl_ant_marca (id, valor, dona, versao_anterior, versao_nova, troca_em, nome_da_copia, "
                          "resultado_pos_troca) VALUES (?, ?, ?, ?, ?, UTC_TIMESTAMP(), ?, ?)"),
        parametros);
    QVERIFY2(inserida.has_value() && *inserida == 1,
             inserida ? "a linha de marca devia entrar" : situacao(inserida).constData());

    auto estado = mid::estadoDoRealSobre(*cenario.real);
    const auto linhas = estado->lerMarca(sql::LugarAnterior::Primeiro);
    QVERIFY2(linhas.has_value(), situacao(linhas).constData());
    const auto marca = mid::marcaDaLinha(*linhas);
    QVERIFY2(marca.has_value() && marca->has_value(), "a marca devia ser lida por forma");
    const mid::MarcaDoAnterior& m = **marca;
    const auto agora = estado->agoraDoServidor();
    QVERIFY2(agora.has_value(), situacao(agora).constData());
    const bool recente = agora.value() - m.troca->segundosUtc >= 0 && agora.value() - m.troca->segundosUtc <= 300;
    QCOMPARE(QStringLiteral("%1 %2 %3 %4 %5")
                 .arg(QString::fromUtf8(*m.dona), QString::number(*m.versaoAnterior), QString::number(*m.versaoNova),
                      QString::fromUtf8(*m.nomeDaCopia), recente ? QStringLiteral("sim") : QStringLiteral("nao")),
             QStringLiteral("notalivre_produto 1 2 copia_teste sim"));
}

void TesteCopiaBanco::instanteDaTrocaLidoComoInteiro()
{
    const auto a = arranjoDoSlot("instanteDaTrocaLidoComoInteiro");
    QVERIFY2(a.falta.isEmpty(), a.falta.constData());
    Cenario cenario;
    montarCenario(a, "instanteDaTrocaLidoComoInteiro", cenario);
    QVERIFY2(cenario.real.has_value(), "a conexão do app com o banco de teste devia estar aberta");
    QVERIFY2(criarMarcaDoAnterior(*cenario.real), "a nl_ant_marca de teste devia ser criada");
    // MAKEDATE(1970, 2) é 1970-01-02: 86400 segundos depois da origem (62167219200 é TO_SECONDS de 1970-01-01).
    const std::array parametros{sql::Parametro::inteiro(1), sql::Parametro::bytes(QByteArray(16, 'M')),
                                sql::Parametro::bytes("notalivre_produto"), sql::Parametro::inteiro(1),
                                sql::Parametro::inteiro(2), sql::Parametro::bytes("copia_teste"), sql::Parametro::inteiro(1)};
    const auto inserida = cenario.real->executar(
        sql::Consulta::de("INSERT INTO nl_ant_marca (id, valor, dona, versao_anterior, versao_nova, troca_em, nome_da_copia, "
                          "resultado_pos_troca) VALUES (?, ?, ?, ?, ?, MAKEDATE(1970, 2), ?, ?)"),
        parametros);
    QVERIFY2(inserida.has_value() && *inserida == 1,
             inserida ? "a linha de marca devia entrar" : situacao(inserida).constData());

    auto estado = mid::estadoDoRealSobre(*cenario.real);
    const auto linhas = estado->lerMarca(sql::LugarAnterior::Primeiro);
    QVERIFY2(linhas.has_value(), situacao(linhas).constData());
    const auto marca = mid::marcaDaLinha(*linhas);
    QVERIFY2(marca.has_value() && marca->has_value(), "a marca devia ser lida por forma");
    QCOMPARE(QString::number((**marca).troca->segundosUtc), QStringLiteral("86400"));
}

void TesteCopiaBanco::initTestCase()
{
    const QString cabecalho = QStringLiteral(MARIADB_PACKAGE_VERSION);
    const QString execucao = QString::fromUtf8(mysql_get_client_info());
    registrarNlConector(cabecalho, execucao, QStringLiteral("nd"), QStringLiteral(NL_MARIADB_PREFIXO_DO_BUILD));
    QVERIFY2(execucao == cabecalho, "libmariadb carregado com versão diferente da do cabeçalho compilado: PARADA ao CISO");
}

// Sai os bancos do teste, mesmo se o slot falhou no meio. Conexão que não abre não apaga nada, e o próximo slot limpa.
void TesteCopiaBanco::cleanup()
{
    const Arranjo a = arranjoProduto();
    if (!a.falta.isEmpty()) {
        return;
    }
    auto setup = sql::Executor::conectar(dadosDe(a, a.dados->base.toUtf8()));
    if (setup) {
        static_cast<void>(setup->executarDdl(sql::Ddl::de("DROP DATABASE IF EXISTS notalivre_restauro")));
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
    QVERIFY2(cenario.real.has_value(), "a conexão do app com o banco de teste devia estar aberta");

    sql::Linhas linhas;
    for (qint64 id = 1; id <= 5; ++id) {
        linhas.append(linhaDe(id, sql::Valor(QByteArray("texto ") + QByteArray::number(id)),
                              sql::Valor(QByteArray(1, static_cast<char>(id)))));
    }
    QVERIFY2(sql::inserirPagina(*cenario.real, kEntradaTipos, linhas).has_value(), "as linhas de teste deviam entrar");

    auto ops = opsDe(a, cenario);
    QVERIFY2(ops.has_value(), situacao(ops).constData());
    const mid::CatalogoDeCopia catalogo = catalogoDeTeste();

    const auto primeira = gerar(**ops, catalogo);
    QVERIFY2(primeira.has_value(), situacao(primeira).constData());
    QCOMPARE(entradasEm(cenario.copias), 1);

    QVERIFY2(cenario.real->executarDdl(sql::Ddl::de("CREATE TABLE nl_teste_copia_fora (x INT NOT NULL PRIMARY KEY) "
                                                    "ENGINE=InnoDB"))
                 .has_value(),
             "a tabela de fora devia ser criada no banco real");
    const auto segunda = gerar(**ops, catalogo);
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
    QVERIFY2(cenario.real.has_value(), "a conexão do app com o banco de teste devia estar aberta");

    auto ops = opsDe(a, cenario);
    QVERIFY2(ops.has_value(), situacao(ops).constData());
    const mid::CatalogoDeCopia catalogo = catalogoDeTeste();

    const auto primeira = gerar(**ops, catalogo);
    QVERIFY2(primeira.has_value(), situacao(primeira).constData());
    QCOMPARE(entradasEm(cenario.copias), 1);

    auto outra = abrirSemLinha(a, kBancoDeTeste);
    QVERIFY2(outra.has_value(), "a outra sessão devia abrir no banco de teste");
    QVERIFY2(sql::tomarTravaDaBase(*outra).has_value(), "a outra sessão devia tomar a trava da base");
    const auto ocupada = gerar(**ops, catalogo);
    QVERIFY2(!ocupada.has_value(), "com a trava da base tomada, a geração devia recusar");
    QCOMPARE(QByteArray::fromStdString(ocupada.error().codigo()), QByteArray("migracao.trava_ocupada"));
    QCOMPARE(entradasEm(cenario.copias), 1);

    QVERIFY2(sql::soltarTravaDaBase(*outra).has_value(), "a outra sessão devia soltar a trava da base");
    const auto depois = gerar(**ops, catalogo);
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
    QVERIFY2(cenario.real.has_value(), "a conexão do app com o banco de teste devia estar aberta");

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

    auto ops = opsDe(a, cenario);
    QVERIFY2(ops.has_value(), situacao(ops).constData());
    const mid::CatalogoDeCopia catalogo = catalogoDeTeste();

    const auto cifrada = gerar(**ops, catalogo);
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
    const auto controle = gerar(**ops, catalogo);
    QVERIFY2(controle.has_value(), situacao(controle).constData());
    const QByteArray bytesDeControle = lerArquivo(caminhoDaCopia(cenario.copias, *controle));
    QVERIFY2(bytesDeControle.contains(cpf), "a varredura devia achar o texto claro no controle, ou não enxerga nada");
}

// Restaura a cópia no reservado e relê as duas tabelas com uma conexão do teste, antes do descarte. A conferência linha a
// linha da orquestração é a prova; esta releitura é o oráculo independente: o temporário tem de ser igual ao real.
void TesteCopiaBanco::copiaERestauracaoIgualLinhaALinha()
{
    const auto a = arranjoDoSlot("copiaERestauracaoIgualLinhaALinha");
    QVERIFY2(a.falta.isEmpty(), a.falta.constData());
    Cenario cenario;
    montarCenario(a, "copiaERestauracaoIgualLinhaALinha", cenario);
    QVERIFY2(cenario.real.has_value(), "a conexão do app com o banco de teste devia estar aberta");

    sql::Linhas linhas;
    for (qint64 id = 1; id <= 5; ++id) {
        linhas.append(linhaDe(id, sql::Valor(QByteArray("texto ") + QByteArray::number(id)),
                              sql::Valor(QByteArray(1, static_cast<char>(id)))));
    }
    QVERIFY2(sql::inserirPagina(*cenario.real, kEntradaTipos, linhas).has_value(), "as linhas de teste deviam entrar");
    auto ops = opsDe(a, cenario);
    QVERIFY2(ops.has_value(), situacao(ops).constData());
    const mid::CatalogoDeCopia catalogo = catalogoDeTeste();
    const auto copia = gerar(**ops, catalogo);
    QVERIFY2(copia.has_value(), situacao(copia).constData());

    mid::OperacoesDaRestauracao restauracao = (**ops).restauracao();
    mid::Resultado<void> conferida;
    std::optional<QByteArray> doReservado;
    const auto restaurada = mid::comBancoDeTrabalho(
        restauracao, catalogo, *copia, [&](mid::BancoDeTrabalho& banco) -> mid::Resultado<void> {
            mid::OperacoesDaConferencia conferencia = (**ops).conferencia();
            conferida = mid::conferir(banco, conferencia, catalogo, *copia);
            if (!conferida) {
                return conferida;
            }
            auto oraculo = abrirSemLinha(a, QByteArrayView("notalivre_restauro"));
            if (oraculo) {
                auto tipos = todasAsLinhas(*oraculo, kEntradaTipos);
                auto outra = todasAsLinhas(*oraculo, kEntradaOutra);
                if (tipos && outra) {
                    doReservado = textoDasLinhas(*tipos) + textoDasLinhas(*outra);
                }
            }
            return conferida;
        });
    QVERIFY2(restaurada.has_value(), situacao(restaurada).constData());
    QVERIFY2(conferida.has_value(), situacao(conferida).constData());
    QVERIFY2(doReservado.has_value(), "o oráculo devia reler o reservado");

    auto tiposReais = todasAsLinhas(*cenario.real, kEntradaTipos);
    auto outraReal = todasAsLinhas(*cenario.real, kEntradaOutra);
    QVERIFY2(tiposReais && outraReal, "o oráculo devia reler o banco real");
    QCOMPARE(*doReservado, textoDasLinhas(*tiposReais) + textoDasLinhas(*outraReal));
    QCOMPARE(estadoDoReservado(*cenario.real, "notalivre_restauro"), QByteArray("vazio utf8mb4 utf8mb4_bin"));
}

// Passo 4a da NL-3.1d (DA-3.1d.8): duas provas seguidas, ambas ok, e o reservado fica vazio com as opções da criação,
// sem DROP DATABASE. O descarte é por tabela, e o banco de trabalho sobrevive vazio para o próximo passo.
void TesteCopiaBanco::restoSemDropDatabase()
{
    const auto a = arranjoDoSlot("restoSemDropDatabase");
    QVERIFY2(a.falta.isEmpty(), a.falta.constData());
    Cenario cenario;
    montarCenario(a, "restoSemDropDatabase", cenario);
    QVERIFY2(cenario.real.has_value(), "a conexão do app com o banco de teste devia estar aberta");

    sql::Linhas linhas;
    for (qint64 id = 1; id <= 3; ++id) {
        linhas.append(linhaDe(id, sql::Valor(QByteArray("texto ") + QByteArray::number(id)),
                              sql::Valor(QByteArray(1, static_cast<char>(id)))));
    }
    QVERIFY2(sql::inserirPagina(*cenario.real, kEntradaTipos, linhas).has_value(), "as linhas de teste deviam entrar");
    auto ops = opsDe(a, cenario);
    QVERIFY2(ops.has_value(), situacao(ops).constData());
    const mid::CatalogoDeCopia catalogo = catalogoDeTeste();
    const auto copia = gerar(**ops, catalogo);
    QVERIFY2(copia.has_value(), situacao(copia).constData());

    QCOMPARE(situacao(provar(**ops, catalogo, *copia)), QByteArray("ok"));
    QCOMPARE(estadoDoReservado(*cenario.real, "notalivre_restauro"), QByteArray("vazio utf8mb4 utf8mb4_bin"));
    QCOMPARE(situacao(provar(**ops, catalogo, *copia)), QByteArray("ok"));
    QCOMPARE(estadoDoReservado(*cenario.real, "notalivre_restauro"), QByteArray("vazio utf8mb4 utf8mb4_bin"));
}

// Campo cifrado com cifrarAes256Gcm: depois de restaurar, o temporário decifra com a mesma chave e a mesma AAD. A chave não
// passa pela cópia; só o teste a tem.
void TesteCopiaBanco::restauradoDecifraComAChaveDeSempre()
{
    const auto a = arranjoDoSlot("restauradoDecifraComAChaveDeSempre");
    QVERIFY2(a.falta.isEmpty(), a.falta.constData());
    Cenario cenario;
    montarCenario(a, "restauradoDecifraComAChaveDeSempre", cenario);
    QVERIFY2(cenario.real.has_value(), "a conexão do app com o banco de teste devia estar aberta");

    const QByteArray chave(32, '\x11');
    const QByteArray nonce(12, '\x22');
    const QByteArray aad("nl_teste_copia_tipos.bytes_crus");
    const QByteArray cpf("123.456.789-09");
    const auto cifrado = cripto::cifrarAes256Gcm(chave, nonce, aad, cpf);
    QVERIFY2(cifrado.has_value(), situacao(cifrado).constData());
    QVERIFY2(sql::inserirPagina(*cenario.real, kEntradaTipos,
                                sql::Linhas{linhaDe(1, sql::Valor(sql::Nulo{}), sql::Valor(cifrado->textoComTag))})
                 .has_value(),
             "a linha cifrada devia entrar");

    auto ops = opsDe(a, cenario);
    QVERIFY2(ops.has_value(), situacao(ops).constData());
    const mid::CatalogoDeCopia catalogo = catalogoDeTeste();
    const auto copia = gerar(**ops, catalogo);
    QVERIFY2(copia.has_value(), situacao(copia).constData());

    mid::OperacoesDaRestauracao restauracao = (**ops).restauracao();
    std::optional<QByteArray> claroRestaurado;
    const auto restaurada = mid::comBancoDeTrabalho(
        restauracao, catalogo, *copia, [&](mid::BancoDeTrabalho&) -> mid::Resultado<void> {
            auto oraculo = abrirSemLinha(a, QByteArrayView("notalivre_restauro"));
            if (!oraculo) {
                return std::unexpected(nl::base::Erro{"teste.oraculo_sem_conexao", std::nullopt, "o oráculo não abriu conexão no reservado"});
            }
            auto linhas = todasAsLinhas(*oraculo, kEntradaTipos);
            if (!linhas || linhas->isEmpty()) {
                return std::unexpected(nl::base::Erro{"teste.oraculo_sem_linhas", std::nullopt, "o oráculo não leu linhas do reservado"});
            }
            const QByteArray bytes = std::get<QByteArray>(linhas->first().at(3));
            QByteArray claro(bytes.size(), '\0');
            const auto tamanho = cripto::decifrarAes256Gcm(
                chave, nonce, aad, bytes,
                std::span<unsigned char>(reinterpret_cast<unsigned char*>(claro.data()), static_cast<std::size_t>(claro.size())));
            if (tamanho) {
                claro.truncate(*tamanho);
                claroRestaurado = claro;
            }
            return {};
        });
    QVERIFY2(restaurada.has_value(), situacao(restaurada).constData());
    QVERIFY2(claroRestaurado.has_value(), "o campo restaurado devia decifrar com a chave do teste");
    QCOMPARE(*claroRestaurado, cpf);
}

// Resumo do banco real antes e depois da prova; o reservado some; e o DROP de outro banco pelo caminho do temporário é
// recusado, sem efeito no real (único caminho de DROP do app).
void TesteCopiaBanco::bancoRealIntactoDepoisDaProva()
{
    const auto a = arranjoDoSlot("bancoRealIntactoDepoisDaProva");
    QVERIFY2(a.falta.isEmpty(), a.falta.constData());
    Cenario cenario;
    montarCenario(a, "bancoRealIntactoDepoisDaProva", cenario);
    QVERIFY2(cenario.real.has_value(), "a conexão do app com o banco de teste devia estar aberta");

    sql::Linhas linhas;
    for (qint64 id = 1; id <= 5; ++id) {
        linhas.append(linhaDe(id, sql::Valor(QByteArray("texto ") + QByteArray::number(id)),
                              sql::Valor(QByteArray(1, static_cast<char>(id)))));
    }
    QVERIFY2(sql::inserirPagina(*cenario.real, kEntradaTipos, linhas).has_value(), "as linhas de teste deviam entrar");
    auto ops = opsDe(a, cenario);
    QVERIFY2(ops.has_value(), situacao(ops).constData());
    const mid::CatalogoDeCopia catalogo = catalogoDeTeste();
    const auto copia = gerar(**ops, catalogo);
    QVERIFY2(copia.has_value(), situacao(copia).constData());

    const auto antes = resumoDo(*cenario.real, kBancoDeTeste);
    QVERIFY2(antes.has_value(), "o resumo do real antes da prova devia sair");
    const auto prova = provar(**ops, catalogo, *copia);
    QCOMPARE(situacao(prova), QByteArray("ok"));
    const auto depois = resumoDo(*cenario.real, kBancoDeTeste);
    QVERIFY2(depois.has_value(), "o resumo do real depois da prova devia sair");
    QCOMPARE(*depois, *antes);
    QCOMPARE(estadoDoReservado(*cenario.real, "notalivre_restauro"), QByteArray("vazio utf8mb4 utf8mb4_bin"));

    mid::OperacoesDaRestauracao restauracao = (**ops).restauracao();
    const auto dropAlheio = restauracao.ddl.executarDdl(sql::Ddl::de("DROP DATABASE notalivre_teste_copia_inexistente"));
    QCOMPARE(situacao(dropAlheio), QByteArray("copia.ddl_fora_do_temporario"));
    const auto depoisDoDrop = resumoDo(*cenario.real, kBancoDeTeste);
    QVERIFY2(depoisDoDrop.has_value(), "o real devia continuar legível depois do DDL recusado");
    QCOMPARE(*depoisDoDrop, *antes);
}

// Índice a mais no real, feito fora das migrações: a cópia gera, mas a prova recusa por estrutura, e o temporário some.
void TesteCopiaBanco::estruturaDivergenteRecusada()
{
    const auto a = arranjoDoSlot("estruturaDivergenteRecusada");
    QVERIFY2(a.falta.isEmpty(), a.falta.constData());
    Cenario cenario;
    montarCenario(a, "estruturaDivergenteRecusada", cenario);
    QVERIFY2(cenario.real.has_value(), "a conexão do app com o banco de teste devia estar aberta");

    sql::Linhas linhas;
    for (qint64 id = 1; id <= 2; ++id) {
        linhas.append(linhaDe(id, sql::Valor(QByteArray("texto ") + QByteArray::number(id)),
                              sql::Valor(QByteArray(1, static_cast<char>(id)))));
    }
    QVERIFY2(sql::inserirPagina(*cenario.real, kEntradaTipos, linhas).has_value(), "as linhas de teste deviam entrar");
    auto ops = opsDe(a, cenario);
    QVERIFY2(ops.has_value(), situacao(ops).constData());
    const mid::CatalogoDeCopia catalogo = catalogoDeTeste();

    const auto limpa = gerar(**ops, catalogo);
    QVERIFY2(limpa.has_value(), situacao(limpa).constData());
    const auto controle = provar(**ops, catalogo, *limpa);
    QVERIFY2(controle.has_value(), situacao(controle).constData());

    QVERIFY2(cenario.real->executarDdl(sql::Ddl::de("CREATE INDEX nl_teste_copia_tipos_extra ON nl_teste_copia_tipos "
                                                    "(valor_int)"))
                 .has_value(),
             "o índice a mais devia entrar no banco real");
    const auto copia = gerar(**ops, catalogo);
    QVERIFY2(copia.has_value(), situacao(copia).constData());
    QCOMPARE(situacao(provar(**ops, catalogo, *copia)), QByteArray("copia.estrutura_divergente"));
    QCOMPARE(estadoDoReservado(*cenario.real, "notalivre_restauro"), QByteArray("vazio utf8mb4 utf8mb4_bin"));
}

// INSERT defeituoso do catálogo de restauração (id e valor_int trocados de posição, as duas não nulas): a linha entra, e a
// conferência linha a linha recusa; o temporário some.
void TesteCopiaBanco::restauracaoDivergenteReprova()
{
    const auto a = arranjoDoSlot("restauracaoDivergenteReprova");
    QVERIFY2(a.falta.isEmpty(), a.falta.constData());
    Cenario cenario;
    montarCenario(a, "restauracaoDivergenteReprova", cenario);
    QVERIFY2(cenario.real.has_value(), "a conexão do app com o banco de teste devia estar aberta");

    sql::Linhas linhas;
    for (qint64 id = 1; id <= 3; ++id) {
        linhas.append(linhaDe(id, sql::Valor(QByteArray("texto ") + QByteArray::number(id)),
                              sql::Valor(QByteArray(1, static_cast<char>(id)))));
    }
    QVERIFY2(sql::inserirPagina(*cenario.real, kEntradaTipos, linhas).has_value(), "as linhas de teste deviam entrar");
    auto ops = opsDe(a, cenario);
    QVERIFY2(ops.has_value(), situacao(ops).constData());
    const mid::CatalogoDeCopia catalogo = catalogoDeTeste();
    const auto copia = gerar(**ops, catalogo);
    QVERIFY2(copia.has_value(), situacao(copia).constData());
    QCOMPARE(situacao(provar(**ops, catalogo, *copia)), QByteArray("ok"));

    const mid::CatalogoDeCopia defeituoso = comInsercaoTrocada(catalogo, "nl_teste_copia_tipos", kEntradaTiposTrocada);
    QCOMPARE(situacao(provar(**ops, defeituoso, *copia)), QByteArray("copia.restauracao_divergente"));
    QCOMPARE(estadoDoReservado(*cenario.real, "notalivre_restauro"), QByteArray("vazio utf8mb4 utf8mb4_bin"));
}

// Três reservados alheios, um por linha, criados pela conexão do real: nenhum é apagado, e a restauração recusa.
void TesteCopiaBanco::restoAlheioNaoEApagado()
{
    const auto a = arranjoDoSlot("restoAlheioNaoEApagado");
    QVERIFY2(a.falta.isEmpty(), a.falta.constData());
    Cenario cenario;
    montarCenario(a, "restoAlheioNaoEApagado", cenario);
    QVERIFY2(cenario.real.has_value(), "a conexão do app com o banco de teste devia estar aberta");

    auto ops = opsDe(a, cenario);
    QVERIFY2(ops.has_value(), situacao(ops).constData());
    const mid::CatalogoDeCopia catalogo = catalogoDeTeste();
    const auto copia = gerar(**ops, catalogo);
    QVERIFY2(copia.has_value(), situacao(copia).constData());
    QCOMPARE(situacao(provar(**ops, catalogo, *copia)), QByteArray("ok"));
    QCOMPARE(estadoDoReservado(*cenario.real, "notalivre_restauro"), QByteArray("vazio utf8mb4 utf8mb4_bin"));

    static const sql::Ddl criar = sql::Ddl::de("CREATE DATABASE notalivre_restauro CHARACTER SET utf8mb4 COLLATE utf8mb4_bin");

    // Linha 1: tabela alheia, sem a marca.
    auto conn = novoReservado(a, *cenario.real, criar);
    QVERIFY2(conn.has_value(), "o reservado devia abrir na linha de tabela alheia");
    QVERIFY2(conn->executarDdl(sql::Ddl::de("CREATE TABLE alheia_sem_marca (x INT NOT NULL PRIMARY KEY) ENGINE=InnoDB"))
                 .has_value(),
             "a tabela alheia devia entrar");
    QCOMPARE(situacao(provar(**ops, catalogo, *copia)), QByteArray("copia.banco_temporario_ocupado"));
    QCOMPARE(nomesDasTabelas(*cenario.real, "notalivre_restauro"), QByteArray("alheia_sem_marca,"));
    conn.reset();
    QVERIFY2(apagarReservado(*cenario.real), "o reservado devia sair entre as linhas");

    // Linha 2: só tabelas do catálogo, sem a marca.
    conn = novoReservado(a, *cenario.real, criar);
    QVERIFY2(conn.has_value(), "o reservado devia abrir na linha de tabela do catálogo sem marca");
    QVERIFY2(conn->executarDdl(sql::Ddl::de("CREATE TABLE nl_teste_copia_tipos (" NL_TESTE_COLUNAS ") " NL_TESTE_SUFIXO))
                 .has_value(),
             "a tabela do catálogo devia entrar");
    QCOMPARE(situacao(provar(**ops, catalogo, *copia)), QByteArray("copia.banco_temporario_ocupado"));
    QCOMPARE(nomesDasTabelas(*cenario.real, "notalivre_restauro"), QByteArray("nl_teste_copia_tipos,"));
    conn.reset();
    QVERIFY2(apagarReservado(*cenario.real), "o reservado devia sair entre as linhas");

    // Linha 3: com a marca, e uma tabela fora do catálogo.
    conn = novoReservado(a, *cenario.real, criar);
    QVERIFY2(conn.has_value(), "o reservado devia abrir na linha de marca com tabela de fora");
    QVERIFY2(conn->executarDdl(sql::Ddl::de("CREATE TABLE nl_restauro_marca (id INT NOT NULL PRIMARY KEY, valor BINARY(16) "
                                            "NOT NULL) ENGINE=InnoDB"))
                 .has_value(),
             "a marca devia entrar");
    QVERIFY2(conn->executarDdl(sql::Ddl::de("CREATE TABLE nl_teste_copia_fora (x INT NOT NULL PRIMARY KEY) ENGINE=InnoDB"))
                 .has_value(),
             "a tabela de fora devia entrar");
    QCOMPARE(situacao(provar(**ops, catalogo, *copia)), QByteArray("copia.banco_temporario_ocupado"));
    QCOMPARE(nomesDasTabelas(*cenario.real, "notalivre_restauro"),
             QByteArray("nl_restauro_marca,nl_teste_copia_fora,"));
    conn.reset();
    QVERIFY2(apagarReservado(*cenario.real), "o reservado devia sair no fim do slot");
}

// Resto com a marca e só as tabelas do catálogo (tentativa anterior que não descartou): apagado e recriado; a prova passa.
void TesteCopiaBanco::restoDeTentativaAnteriorEApagado()
{
    const auto a = arranjoDoSlot("restoDeTentativaAnteriorEApagado");
    QVERIFY2(a.falta.isEmpty(), a.falta.constData());
    Cenario cenario;
    montarCenario(a, "restoDeTentativaAnteriorEApagado", cenario);
    QVERIFY2(cenario.real.has_value(), "a conexão do app com o banco de teste devia estar aberta");

    sql::Linhas linhas;
    for (qint64 id = 1; id <= 2; ++id) {
        linhas.append(linhaDe(id, sql::Valor(QByteArray("texto ") + QByteArray::number(id)),
                              sql::Valor(QByteArray(1, static_cast<char>(id)))));
    }
    QVERIFY2(sql::inserirPagina(*cenario.real, kEntradaTipos, linhas).has_value(), "as linhas de teste deviam entrar");
    auto ops = opsDe(a, cenario);
    QVERIFY2(ops.has_value(), situacao(ops).constData());
    const mid::CatalogoDeCopia catalogo = catalogoDeTeste();
    const auto copia = gerar(**ops, catalogo);
    QVERIFY2(copia.has_value(), situacao(copia).constData());

    static const sql::Ddl criar = sql::Ddl::de("CREATE DATABASE notalivre_restauro CHARACTER SET utf8mb4 COLLATE utf8mb4_bin");
    auto conn = novoReservado(a, *cenario.real, criar);
    QVERIFY2(conn.has_value(), "o reservado devia abrir para o resto");
    QVERIFY2(conn->executarDdl(sql::Ddl::de("CREATE TABLE nl_restauro_marca (id INT NOT NULL PRIMARY KEY, valor BINARY(16) "
                                            "NOT NULL) ENGINE=InnoDB"))
                 .has_value(),
             "a marca do resto devia entrar");
    QVERIFY2(conn->executarDdl(sql::Ddl::de("CREATE TABLE nl_teste_copia_tipos (" NL_TESTE_COLUNAS ") " NL_TESTE_SUFIXO))
                 .has_value(),
             "a tabela do catálogo no resto devia entrar");
    QVERIFY2(conn->executarDdl(sql::Ddl::de("CREATE TABLE nl_teste_copia_outra (" NL_TESTE_COLUNAS ") " NL_TESTE_SUFIXO))
                 .has_value(),
             "a outra tabela do catálogo no resto devia entrar");
    conn.reset();

    QCOMPARE(situacao(provar(**ops, catalogo, *copia)), QByteArray("ok"));
    QCOMPARE(estadoDoReservado(*cenario.real, "notalivre_restauro"), QByteArray("vazio utf8mb4 utf8mb4_bin"));
}

// Reservado vazio com as opções da criação: reaproveitado, e a prova passa. Sem DROP e sem CREATE (decisão de
// decidirResto, provada na unidade); aqui a prova do resultado.
void TesteCopiaBanco::restoVazioReaproveitado()
{
    const auto a = arranjoDoSlot("restoVazioReaproveitado");
    QVERIFY2(a.falta.isEmpty(), a.falta.constData());
    Cenario cenario;
    montarCenario(a, "restoVazioReaproveitado", cenario);
    QVERIFY2(cenario.real.has_value(), "a conexão do app com o banco de teste devia estar aberta");

    sql::Linhas linhas;
    for (qint64 id = 1; id <= 2; ++id) {
        linhas.append(linhaDe(id, sql::Valor(QByteArray("texto ") + QByteArray::number(id)),
                              sql::Valor(QByteArray(1, static_cast<char>(id)))));
    }
    QVERIFY2(sql::inserirPagina(*cenario.real, kEntradaTipos, linhas).has_value(), "as linhas de teste deviam entrar");
    auto ops = opsDe(a, cenario);
    QVERIFY2(ops.has_value(), situacao(ops).constData());
    const mid::CatalogoDeCopia catalogo = catalogoDeTeste();
    const auto copia = gerar(**ops, catalogo);
    QVERIFY2(copia.has_value(), situacao(copia).constData());

    static const sql::Ddl criar = sql::Ddl::de("CREATE DATABASE notalivre_restauro CHARACTER SET utf8mb4 COLLATE utf8mb4_bin");
    auto conn = novoReservado(a, *cenario.real, criar);
    QVERIFY2(conn.has_value(), "o reservado vazio devia abrir");
    conn.reset();

    QCOMPARE(situacao(provar(**ops, catalogo, *copia)), QByteArray("ok"));
    QCOMPARE(estadoDoReservado(*cenario.real, "notalivre_restauro"), QByteArray("vazio utf8mb4 utf8mb4_bin"));
}

// Reservado vazio com outra collation (utf8mb4_general_ci): recusa sem DDL, e o banco segue com a mesma collation.
void TesteCopiaBanco::restoVazioComOutraCollationRecusado()
{
    const auto a = arranjoDoSlot("restoVazioComOutraCollationRecusado");
    QVERIFY2(a.falta.isEmpty(), a.falta.constData());
    Cenario cenario;
    montarCenario(a, "restoVazioComOutraCollationRecusado", cenario);
    QVERIFY2(cenario.real.has_value(), "a conexão do app com o banco de teste devia estar aberta");

    sql::Linhas linhas;
    for (qint64 id = 1; id <= 2; ++id) {
        linhas.append(linhaDe(id, sql::Valor(QByteArray("texto ") + QByteArray::number(id)),
                              sql::Valor(QByteArray(1, static_cast<char>(id)))));
    }
    QVERIFY2(sql::inserirPagina(*cenario.real, kEntradaTipos, linhas).has_value(), "as linhas de teste deviam entrar");
    auto ops = opsDe(a, cenario);
    QVERIFY2(ops.has_value(), situacao(ops).constData());
    const mid::CatalogoDeCopia catalogo = catalogoDeTeste();
    const auto copia = gerar(**ops, catalogo);
    QVERIFY2(copia.has_value(), situacao(copia).constData());

    static const sql::Ddl criar = sql::Ddl::de("CREATE DATABASE notalivre_restauro CHARACTER SET utf8mb4 COLLATE utf8mb4_general_ci");
    auto conn = novoReservado(a, *cenario.real, criar);
    QVERIFY2(conn.has_value(), "o reservado com outra collation devia abrir");
    conn.reset();

    QCOMPARE(situacao(provar(**ops, catalogo, *copia)), QByteArray("copia.banco_temporario_ocupado"));
    QCOMPARE(collationDo(*cenario.real, "notalivre_restauro"), QByteArray("utf8mb4_general_ci"));
    QVERIFY2(nomesDasTabelas(*cenario.real, "notalivre_restauro").isEmpty(), "o reservado devia seguir vazio");
    QVERIFY2(apagarReservado(*cenario.real), "o reservado devia sair no fim do slot");
}

// Duas linhas de conexão recusada antes de qualquer DDL, com o banco intacto: conexão real no próprio nome reservado, e
// conexão que perdeu o banco (DATABASE() nulo) pelo DROP do próprio banco.
void TesteCopiaBanco::bancoRealRecusadoAntesDeQualquerDdl()
{
    const auto a = arranjoDoSlot("bancoRealRecusadoAntesDeQualquerDdl");
    QVERIFY2(a.falta.isEmpty(), a.falta.constData());
    Cenario cenario;
    montarCenario(a, "bancoRealRecusadoAntesDeQualquerDdl", cenario);
    QVERIFY2(cenario.real.has_value(), "a conexão do app com o banco de teste devia estar aberta");

    sql::Linhas linhas;
    for (qint64 id = 1; id <= 2; ++id) {
        linhas.append(linhaDe(id, sql::Valor(QByteArray("texto ") + QByteArray::number(id)),
                              sql::Valor(QByteArray(1, static_cast<char>(id)))));
    }
    QVERIFY2(sql::inserirPagina(*cenario.real, kEntradaTipos, linhas).has_value(), "as linhas de teste deviam entrar");
    auto ops = opsDe(a, cenario);
    QVERIFY2(ops.has_value(), situacao(ops).constData());
    const mid::CatalogoDeCopia catalogo = catalogoDeTeste();
    const auto copia = gerar(**ops, catalogo);
    QVERIFY2(copia.has_value(), situacao(copia).constData());
    QCOMPARE(situacao(provar(**ops, catalogo, *copia)), QByteArray("ok"));

    // Linha 1: a conexão do app está num banco chamado notalivre_restauro.
    static const sql::Ddl criar = sql::Ddl::de("CREATE DATABASE notalivre_restauro CHARACTER SET utf8mb4 COLLATE utf8mb4_bin");
    auto noReservado = novoReservado(a, *cenario.real, criar);
    QVERIFY2(noReservado.has_value(), "o reservado devia abrir para a linha de nome reservado");
    QVERIFY2(noReservado->executarDdl(sql::Ddl::de("CREATE TABLE nl_restauro_marca (id INT NOT NULL PRIMARY KEY, valor "
                                                   "BINARY(16) NOT NULL) ENGINE=InnoDB"))
                 .has_value(),
             "a marca devia entrar no reservado");
    auto opsNoReservado = opsSobre(*noReservado, cenario.copias, abridorDo(a), kMigracoesDeTeste);
    QVERIFY2(opsNoReservado.has_value(), situacao(opsNoReservado).constData());
    const auto noNome = provar(**opsNoReservado, catalogo, *copia);
    QCOMPARE(situacao(noNome), QByteArray("copia.nome_reservado"));
    const auto tabelasAntes = nomesDasTabelas(*noReservado, "notalivre_restauro");
    QCOMPARE(tabelasAntes, QByteArray("nl_restauro_marca,"));
    noReservado.reset();
    QVERIFY2(apagarReservado(*cenario.real), "o reservado devia sair entre as linhas");

    // Linha 2: a conexão perdeu o banco (o próprio DROP do banco dela); o DATABASE() volta nulo.
    QVERIFY2(cenario.real->executarDdl(sql::Ddl::de("DROP DATABASE notalivre_teste_copia")).has_value(),
             "o próprio banco da conexão devia cair");
    const auto semBanco = provar(**ops, catalogo, *copia);
    QCOMPARE(situacao(semBanco), QByteArray("copia.conexao_sem_banco"));
    QVERIFY2(ausente(*cenario.real, "notalivre_restauro"), "nenhum reservado devia existir depois da recusa");
}

// Outra sessão com a trava nl_restauro: a prova espera a espera da Foundation, recusa sem DDL, e passa depois de solta.
void TesteCopiaBanco::provaEsperaATravaDoTemporario()
{
    const auto a = arranjoDoSlot("provaEsperaATravaDoTemporario");
    QVERIFY2(a.falta.isEmpty(), a.falta.constData());
    Cenario cenario;
    montarCenario(a, "provaEsperaATravaDoTemporario", cenario);
    QVERIFY2(cenario.real.has_value(), "a conexão do app com o banco de teste devia estar aberta");

    sql::Linhas linhas;
    for (qint64 id = 1; id <= 2; ++id) {
        linhas.append(linhaDe(id, sql::Valor(QByteArray("texto ") + QByteArray::number(id)),
                              sql::Valor(QByteArray(1, static_cast<char>(id)))));
    }
    QVERIFY2(sql::inserirPagina(*cenario.real, kEntradaTipos, linhas).has_value(), "as linhas de teste deviam entrar");
    auto ops = opsDe(a, cenario);
    QVERIFY2(ops.has_value(), situacao(ops).constData());
    const mid::CatalogoDeCopia catalogo = catalogoDeTeste();
    const auto copia = gerar(**ops, catalogo);
    QVERIFY2(copia.has_value(), situacao(copia).constData());

    auto outra = abrirSemLinha(a, kBancoDeTeste);
    QVERIFY2(outra.has_value(), "a outra sessão devia abrir no banco de teste");
    QVERIFY2(sql::tomarTravaNomeada(*outra, "nl_restauro").has_value(), "a outra sessão devia tomar nl_restauro");
    QCOMPARE(situacao(provar(**ops, catalogo, *copia)), QByteArray("copia.restauracao_ocupada"));
    QVERIFY2(ausente(*cenario.real, "notalivre_restauro"), "com a trava tomada não podia haver DDL do reservado");
    QVERIFY2(sql::soltarTravaNomeada(*outra, "nl_restauro").has_value(), "a outra sessão devia soltar nl_restauro");
    QCOMPARE(situacao(provar(**ops, catalogo, *copia)), QByteArray("ok"));
}

// Cópia com duas migrações e catálogo com uma: a restauração recusa antes de criar o temporário.
void TesteCopiaBanco::copiaDeSchemaMaisNovoRecusadaSemEscrita()
{
    const auto a = arranjoDoSlot("copiaDeSchemaMaisNovoRecusadaSemEscrita");
    QVERIFY2(a.falta.isEmpty(), a.falta.constData());
    Cenario cenario;
    montarCenario(a, "copiaDeSchemaMaisNovoRecusadaSemEscrita", cenario);
    QVERIFY2(cenario.real.has_value(), "a conexão do app com o banco de teste devia estar aberta");

    sql::Linhas linhas;
    for (qint64 id = 1; id <= 2; ++id) {
        linhas.append(linhaDe(id, sql::Valor(QByteArray("texto ") + QByteArray::number(id)),
                              sql::Valor(QByteArray(1, static_cast<char>(id)))));
    }
    QVERIFY2(sql::inserirPagina(*cenario.real, kEntradaTipos, linhas).has_value(), "as linhas de teste deviam entrar");
    auto ops = opsDe(a, cenario);
    QVERIFY2(ops.has_value(), situacao(ops).constData());
    const mid::CatalogoDeCopia catalogo = catalogoDeTeste();
    const auto copia = gerar(**ops, catalogo);
    QVERIFY2(copia.has_value(), situacao(copia).constData());

    const mid::CatalogoDeCopia umaSo = catalogoDeTeste(std::span<const sql::MigracaoEmbutida>(kMigracoesDeTeste).first(1));
    QCOMPARE(situacao(provar(**ops, umaSo, *copia)), QByteArray("copia.schema_mais_novo"));
    QVERIFY2(ausente(*cenario.real, "notalivre_restauro"), "a recusa não podia criar o temporário");
}

// 2.000 linhas de 4 KiB: gera, restaura e confere. Só mede (tempo, tamanho e pico de memória residente); sem limite de tempo.
void TesteCopiaBanco::copiaGrandeMedida()
{
    const auto a = arranjoDoSlot("copiaGrandeMedida");
    QVERIFY2(a.falta.isEmpty(), a.falta.constData());
    Cenario cenario;
    montarCenario(a, "copiaGrandeMedida", cenario, kMigracoesComGrande);
    QVERIFY2(cenario.real.has_value(), "a conexão do app com o banco de teste devia estar aberta");

    sql::Linhas grandes;
    for (qint64 id = 1; id <= 2000; ++id) {
        grandes.append(linhaGrande(id));
    }
    QVERIFY2(sql::inserirPagina(*cenario.real, kEntradaGrande, grandes).has_value(), "as linhas grandes deviam entrar");
    auto ops = opsDe(a, cenario, kMigracoesComGrande);
    QVERIFY2(ops.has_value(), situacao(ops).constData());
    const mid::CatalogoDeCopia catalogo = catalogoDeTeste(kMigracoesComGrande);

    QElapsedTimer relogio;
    relogio.start();
    const auto copia = gerar(**ops, catalogo);
    QVERIFY2(copia.has_value(), situacao(copia).constData());
    const auto prova = provar(**ops, catalogo, *copia);
    const qint64 tempoMs = relogio.elapsed();
    QCOMPARE(situacao(prova), QByteArray("ok"));

    struct rusage uso{};
    static_cast<void>(getrusage(RUSAGE_SELF, &uso));
    qInfo("NL-COPIA-MEDIDA tempo_ms=%lld bytes=%lld pico_kib=%ld", static_cast<long long>(tempoMs),
          static_cast<long long>(copia->tamanho), uso.ru_maxrss);
    QCOMPARE(estadoDoReservado(*cenario.real, "notalivre_restauro"), QByteArray("vazio utf8mb4 utf8mb4_bin"));
}

// As duas sessões do temporário conferem o DATABASE() ao abrir (B1 e B4): com a fábrica que mente, as duas aberturas
// recusam com copia.sessao_fora_do_temporario, e o banco de teste fica intacto. O controle, com a fábrica do arranjo, dá certo.
// O slot chama as aberturas direto pelas interfaces que restauracao() e conferencia() devolvem.
void TesteCopiaBanco::sessaoDoTemporarioConfereOBancoAoAbrir()
{
    const auto a = arranjoDoSlot("sessaoDoTemporarioConfereOBancoAoAbrir");
    QVERIFY2(a.falta.isEmpty(), a.falta.constData());
    Cenario cenario;
    montarCenario(a, "sessaoDoTemporarioConfereOBancoAoAbrir", cenario);
    QVERIFY2(cenario.real.has_value(), "a conexão do app com o banco de teste devia estar aberta");
    sql::Linhas linhas;
    for (qint64 id = 1; id <= 2; ++id) {
        linhas.append(linhaDe(id, sql::Valor(QByteArray("texto ") + QByteArray::number(id)),
                              sql::Valor(QByteArray(1, static_cast<char>(id)))));
    }
    QVERIFY2(sql::inserirPagina(*cenario.real, kEntradaTipos, linhas).has_value(), "as linhas de teste deviam entrar");

    // Controle positivo: com a fábrica do arranjo e o reservado vazio, as duas aberturas dão certo.
    {
        static const sql::Ddl criar = sql::Ddl::de("CREATE DATABASE notalivre_restauro CHARACTER SET utf8mb4 COLLATE utf8mb4_bin");
        QVERIFY2(novoReservado(a, *cenario.real, criar).has_value(), "o reservado vazio devia abrir no controle");
        auto ops = opsSobre(*cenario.real, cenario.copias, abridorDo(a), kMigracoesDeTeste);
        QVERIFY2(ops.has_value(), situacao(ops).constData());
        mid::OperacoesDaRestauracao restauracao = (**ops).restauracao();
        mid::OperacoesDaConferencia conferencia = (**ops).conferencia();
        const auto escrita = restauracao.ddl.abrirSessaoDeEscrita(mid::BancoReservado::Primeiro);
        QVERIFY2(escrita.has_value(), situacao(escrita).constData());
        const auto leitura = conferencia.consulta.abrirSessaoDeLeitura(mid::BancoReservado::Primeiro);
        QVERIFY2(leitura.has_value(), situacao(leitura).constData());
    }
    QVERIFY2(apagarReservado(*cenario.real), "o reservado do controle devia sair");

    // Outro banco: a fábrica abre o banco de teste no lugar do pedido. As duas aberturas recusam, e o banco fica igual.
    {
        const auto antes = resumoDo(*cenario.real, kBancoDeTeste);
        QVERIFY2(antes.has_value(), "o resumo do banco de teste antes das aberturas devia sair");
        auto ops = opsSobre(*cenario.real, cenario.copias, fabricaQueMente(a, Mentira::OutroBanco), kMigracoesDeTeste);
        QVERIFY2(ops.has_value(), situacao(ops).constData());
        mid::OperacoesDaRestauracao restauracao = (**ops).restauracao();
        mid::OperacoesDaConferencia conferencia = (**ops).conferencia();
        QCOMPARE(situacao(restauracao.ddl.abrirSessaoDeEscrita(mid::BancoReservado::Primeiro)), QByteArray("copia.sessao_fora_do_temporario"));
        QCOMPARE(situacao(conferencia.consulta.abrirSessaoDeLeitura(mid::BancoReservado::Primeiro)), QByteArray("copia.sessao_fora_do_temporario"));
        const auto depois = resumoDo(*cenario.real, kBancoDeTeste);
        QVERIFY2(depois.has_value(), "o resumo do banco de teste depois das aberturas devia sair");
        QCOMPARE(*depois, *antes);
    }

    // Sem banco: a fábrica apaga o próprio banco, e a conexão devolvida tem DATABASE() nulo. As duas aberturas recusam.
    {
        auto ops = opsSobre(*cenario.real, cenario.copias, fabricaQueMente(a, Mentira::SemBanco), kMigracoesDeTeste);
        QVERIFY2(ops.has_value(), situacao(ops).constData());
        mid::OperacoesDaRestauracao restauracao = (**ops).restauracao();
        mid::OperacoesDaConferencia conferencia = (**ops).conferencia();
        QCOMPARE(situacao(restauracao.ddl.abrirSessaoDeEscrita(mid::BancoReservado::Primeiro)), QByteArray("copia.sessao_fora_do_temporario"));
        QCOMPARE(situacao(conferencia.consulta.abrirSessaoDeLeitura(mid::BancoReservado::Primeiro)), QByteArray("copia.sessao_fora_do_temporario"));
        QVERIFY2(ausente(*cenario.real, "notalivre_restauro"), "nenhum reservado devia existir depois das recusas");
    }
}

} // namespace

QTEST_GUILESS_MAIN(TesteCopiaBanco)

#include "tst_copia_banco.moc"
