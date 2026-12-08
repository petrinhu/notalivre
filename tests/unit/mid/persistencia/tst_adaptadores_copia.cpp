// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Testes de unidade dos adaptadores puros da cópia (NL-3.1c, passo 5a e 5a-c, plano 5.2): sem servidor. Cada slot prova uma
// regra: o texto do servidor não sai (com código e valor dentro dele), só o DDL literal do temporário passa, a migração
// recusa além do schema, a marca só aceita 16 bytes do leitor, e a fonte de tempo devolve 16 bytes e sorteios que mudam.
// Toda asserção sai com a mensagem no log.

#include <QByteArray>
#include <QDateTime>
#include <QString>
#include <QThread>
#include <QtTest>

#include <cerrno>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <expected>
#include <optional>
#include <set>
#include <span>
#include <sstream>
#include <string>
#include <sys/types.h>
#include <utility>

#include <nl/base/erro.h>
#include <nl/foundation/sql/consulta.h>
#include <nl/foundation/sql/migrador.h>
#include <nl/foundation/log/log.h>

#include "adaptadores_copia.h"
#include "banco_temporario.h"
#include "fonte_de_tempo.h"
#include "falsa_copia.h"
#include "registro_da_migracao.h"

#include <QJsonDocument>
#include <QJsonObject>

namespace mid = nl::mid::persistencia;
namespace sql = nl::foundation::sql;

namespace {

// Leitor falso no molde do getrandom: cada chamada consome um passo do roteiro, e o último passo se repete. Sem captura,
// por isso o estado é deste arquivo, e cada linha o zera antes de chamar a marca.
struct Passo {
    ssize_t retorno;
    int erro;
};

constexpr char kBytesDoLeitorFalso[] = "0123456789abcdef";
static_assert(sizeof(kBytesDoLeitorFalso) - 1 == 16, "o padrão do leitor falso tem 16 bytes");

const Passo* roteiroAtual = nullptr;
std::size_t tamanhoDoRoteiro = 0;
std::size_t chamadasDoLeitor = 0;
bool pedidoForaDoContrato = false;

ssize_t leitorDoRoteiro(void* destino, std::size_t tamanho, unsigned int flags)
{
    if (tamanho != 16 || flags != 0) {
        pedidoForaDoContrato = true;
    }
    const std::size_t indice = chamadasDoLeitor < tamanhoDoRoteiro ? chamadasDoLeitor : tamanhoDoRoteiro - 1;
    ++chamadasDoLeitor;
    const Passo passo = roteiroAtual[indice];
    errno = passo.erro;
    if (passo.retorno == 16) {
        std::memcpy(destino, kBytesDoLeitorFalso, 16);
    }
    return passo.retorno;
}

} // namespace

class TstAdaptadoresCopia : public QObject
{
    Q_OBJECT

private slots:
    void semTextoDoServidorTrocaOTexto();
    void semTextoDoServidorTrocaOTexto_data();
    void semTextoDoServidorEmTodoCodigoDoBanco();
    void ehDdlDoTemporarioAceitaSoOsLiterais();
    void ehDdlDoTemporarioAceitaSoOsLiterais_data();
    void ehDdlDoRealAceitaSoOsLiterais();
    void trocaSoComOLiteralDoPar();
    void esperaDoRenameViraTrocaOcupada();
    void resultadoRegravadoComOMesmoValorConfere();
    void primeirasEmbutidasRecusaAlemDoSchema();
    void marcaDoLeitorSoAceitaDezesseisBytes();
    void marcaDoLeitorSoAceitaDezesseisBytes_data();
    void fonteDeTempoDevolve16Bytes();
    void valoresDaChaveTiradosDaLinha();
    void valoresDaChaveTiradosDaLinha_data();
    void familiaPelaVersao();
    void familiaPelaVersao_data();
    void dadosDaTrocaComInstanteDoServidor();
    void camposDoEventoSoDaAllowlist();
    void camposDaLimpezaSoDaAllowlist();
    void frentesDoRegistroNaoLancam();
    void codigoForaDoFormatoNaoVaiAoLog();
    void dropDoAnteriorSoComOLiteralDaVersao();
    void esperaDoDropViraLimpezaOcupada();
    void relogioDaMigracaoDoSistemaAnda();
};

void TstAdaptadoresCopia::semTextoDoServidorTrocaOTexto_data()
{
    QTest::addColumn<QByteArray>("codigo");
    QTest::addColumn<QByteArray>("entrada");
    QTest::addColumn<QByteArray>("esperada");
    // Texto do servidor com chave, IP, número de erro e caminho: nada disso pode sair na mensagem do adaptador.
    const QByteArray doServidor = "Duplicate entry '123.456.789-00' for key 'PRIMARY' at 10.0.0.5 (1045) /var/lib/mysql";
    const QByteArray recusa = QByteArray("o banco recusou a opera") + QByteArray("\xc3\xa7\xc3\xa3") + QByteArray("o");
    QTest::newRow("erro de execucao") << QByteArray("sql.execucao") << doServidor << recusa;
    QTest::newRow("erro de preparo") << QByteArray("sql.preparo") << doServidor << recusa;
    QTest::newRow("erro de leitura") << QByteArray("sql.leitura") << doServidor << recusa;
    QTest::newRow("erro de transacao") << QByteArray("sql.transacao") << doServidor
        << QByteArray("a transa\xc3\xa7\xc3\xa3o do banco falhou");
    QTest::newRow("conexao perdida") << QByteArray("sql.conexao_perdida") << doServidor
        << QByteArray("n\xc3\xa3o foi poss\xc3\xadvel abrir a conex\xc3\xa3o com o banco");
    QTest::newRow("conexao recusada") << QByteArray("sql.conexao_recusada") << doServidor
        << QByteArray("n\xc3\xa3o foi poss\xc3\xadvel abrir a conex\xc3\xa3o com o banco");
    QTest::newRow("tls recusado") << QByteArray("sql.tls_recusado") << doServidor
        << QByteArray("a conex\xc3\xa3o segura com o banco foi recusada");
    QTest::newRow("trava ocupada") << QByteArray("migracao.trava_ocupada") << doServidor
        << QByteArray("a trava da migra\xc3\xa7\xc3\xa3o n\xc3\xa3o foi dada");
    QTest::newRow("codigo desconhecido") << QByteArray("zzz.desconhecido") << doServidor
        << QByteArray("falha interna da c\xc3\xb3pia");
    // Código da cópia: a mensagem já é do produto, e passa como está (a saída é igual à entrada).
    QTest::newRow("codigo da copia passa") << QByteArray("copia.arquivo_trocado")
        << QByteArray("a c\xc3\xb3pia mudou desde a gera\xc3\xa7\xc3\xa3o")
        << QByteArray("a c\xc3\xb3pia mudou desde a gera\xc3\xa7\xc3\xa3o");
}

void TstAdaptadoresCopia::semTextoDoServidorTrocaOTexto()
{
    QFETCH(QByteArray, codigo);
    QFETCH(QByteArray, entrada);
    QFETCH(QByteArray, esperada);
    const nl::base::Erro origem{codigo.toStdString(), std::nullopt, entrada.toStdString()};
    const nl::base::Erro saida = mid::semTextoDoServidor(origem);
    QCOMPARE(QString::fromStdString(saida.codigo()), QString::fromStdString(origem.codigo()));
    QCOMPARE(QString::fromStdString(saida.mensagem()), QString::fromUtf8(esperada));
    if (codigo.startsWith("copia.")) {
        return;
    }
    // Nas linhas do servidor, nenhum pedaço do texto de entrada sai.
    const QString mensagem = QString::fromStdString(saida.mensagem());
    for (const char* pedaco : {"123.456.789-00", "10.0.0.5", "1045", "/var/lib", "PRIMARY", "Duplicate entry"}) {
        QVERIFY2(!mensagem.contains(QString::fromUtf8(pedaco)), pedaco);
    }
}

// Laço sobre todos os códigos sql.* e migracao.* de src/foundation/sql e src/mid/persistencia, tirados por git grep no
// a9c59b4 com o padrão [A-Za-z0-9_.]. Quatro itens são prefixos de starts_with (sql., migracao., sql.conexao_ e
// migracao.trava_): o adaptador os trata como código comum, e o laço também. Código novo cai na regra geral de
// semTextoDoServidor (a que troca toda mensagem que não é copia.*); para ganhar mensagem própria, acrescente aqui.
void TstAdaptadoresCopia::semTextoDoServidorEmTodoCodigoDoBanco()
{
    static const char* const codigos[] = {
        "migracao.",
        "migracao.aplicadas_com_buraco",
        "migracao.catalogo_checksum_divergente",
        "migracao.catalogo_vazio",
        "migracao.checksum_divergente",
        "migracao.interrompida",
        "migracao.nome_invalido",
        "migracao.schema_mais_novo",
        "migracao.sql_divergente",
        "migracao.trava_",
        "migracao.trava_falhou",
        "migracao.trava_ocupada",
        "migracao.versao_com_buraco",
        "migracao.versao_repetida",
        "sql.",
        "sql.conexao_",
        "sql.conexao_perdida",
        "sql.conexao_recusada",
        "sql.ddl_em_transacao",
        "sql.execucao",
        "sql.host_fora_do_loopback",
        "sql.impressao_invalida",
        "sql.leitura",
        "sql.opcao_recusada",
        "sql.plugin_desconhecido",
        "sql.plugin_proibido",
        "sql.plugin_sha2_no_modo_aberto",
        "sql.plugins_vazio",
        "sql.porta_invalida",
        "sql.preparo",
        "sql.sem_vinculo",
        "sql.senha_ausente",
        "sql.tls_recusado",
        "sql.transacao",
        "sql.transacao_aninhada",
        "sql.vinculo_quantidade",
    };
    // Texto de servidor cheio de valor: número de erro, usuário, IP, caminho e um CPF. Nenhum pedaço pode sair.
    const QByteArray doServidor = "erro 1045 usuario root_app em 10.0.0.5 caminho /var/lib/mysql valor 123.456.789-00";
    static const char* const pedacos[] = {"1045", "root_app", "10.0.0.5", "/var/lib", "123.456.789-00"};
    for (const char* codigo : codigos) {
        const nl::base::Erro origem{codigo, std::nullopt, doServidor.toStdString()};
        const nl::base::Erro saida = mid::semTextoDoServidor(origem);
        QVERIFY2(saida.codigo() == codigo, codigo);
        QVERIFY2(!saida.mensagem().empty(), codigo);
        const QString mensagem = QString::fromStdString(saida.mensagem());
        for (const char* pedaco : pedacos) {
            QVERIFY2(!mensagem.contains(QString::fromUtf8(pedaco)), codigo);
        }
        // Texto fixo do migracao.trava_falhou (NL-3.1d, passo 6a2, T5): a soltura e a tomada falham no servidor.
        if (QByteArray(codigo) == QByteArrayLiteral("migracao.trava_falhou")) {
            QCOMPARE(mensagem, QStringLiteral("a trava da migração falhou no servidor"));
        }
    }
}

// Os 22 DDL do caso, escritos à mão (passo 4a da NL-3.1d): CREATE dos dois nomes, DROP TABLE qualificado e DROP DATABASE.
const sql::Ddl& ddlDoCaso(int caso)
{
    static const sql::Ddl casos[] = {
        sql::Ddl::de("CREATE DATABASE notalivre_restauro CHARACTER SET utf8mb4 COLLATE utf8mb4_bin"),
        sql::Ddl::de("CREATE DATABASE notalivre_restauro2 CHARACTER SET utf8mb4 COLLATE utf8mb4_bin"),
        sql::Ddl::de("CREATE DATABASE notalivre_restauro CHARACTER SET latin1 COLLATE latin1_swedish_ci"),
        sql::Ddl::de("CREATE TABLE nl_restauro_marca (id INT NOT NULL PRIMARY KEY, valor BINARY(16) NOT NULL) ENGINE=InnoDB"),
        sql::Ddl::de("CREATE TABLE t (a INT)"),
        sql::Ddl::de("DROP TABLE notalivre_restauro.t_itens"),
        sql::Ddl::de("DROP TABLE notalivre_restauro2.nl_restauro_marca"),
        sql::Ddl::de("DROP TABLE t_itens"),
        sql::Ddl::de("DROP TABLE notalivre_produto.t_itens"),
        sql::Ddl::de("DROP TABLE notalivre_restauro3.t_itens"),
        sql::Ddl::de("DROP TABLE notalivre_restauro.a.b"),
        sql::Ddl::de("DROP TABLE notalivre_restauro.a, notalivre_produto.b"),
        sql::Ddl::de("DROP TABLE  notalivre_restauro.a"),
        sql::Ddl::de("DROP TABLE notalivre_restauro."),
        sql::Ddl::de("DROP TABLE IF EXISTS notalivre_restauro.a"),
        sql::Ddl::de("drop table notalivre_restauro.a"),
        sql::Ddl::de("DROP TABLE notalivre_restauro.`a`"),
        sql::Ddl::de("DROP DATABASE notalivre_restauro"),
        sql::Ddl::de("DROP DATABASE notalivre_restauro2"),
        sql::Ddl::de("DROP DATABASE notalivre_produto"),
        sql::Ddl::de("drop database notalivre_restauro"),
        sql::Ddl::de("DROP DATABASE  notalivre_restauro"),
    };
    return casos[caso];
}

void TstAdaptadoresCopia::ehDdlDoTemporarioAceitaSoOsLiterais_data()
{
    QTest::addColumn<QList<int>>("casos");
    QTest::addColumn<QByteArray>("esperado");
    QTest::newRow("create_dos_dois_nomes") << QList<int>{0, 1, 2, 3, 4} << QByteArray("sim sim nao nao nao");
    QTest::newRow("drop_table_qualificado")
        << QList<int>{5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16}
        << QByteArray("sim sim nao nao nao nao nao nao nao nao nao nao");
    QTest::newRow("drop_database_recusado") << QList<int>{17, 18, 19, 20, 21} << QByteArray("nao nao nao nao nao");
}

// Uma só comparação por linha: a resposta de cada caso, `sim` ou `nao`, em ordem. Um caso isolado nasceria verde.
void TstAdaptadoresCopia::ehDdlDoTemporarioAceitaSoOsLiterais()
{
    QFETCH(QList<int>, casos);
    QFETCH(QByteArray, esperado);
    QByteArray resposta;
    for (const int caso : casos) {
        if (!resposta.isEmpty()) {
            resposta.append(' ');
        }
        resposta.append(mid::ehDdlDoTemporario(ddlDoCaso(caso)) ? "sim" : "nao");
    }
    QCOMPARE(resposta, esperado);
}

void TstAdaptadoresCopia::ehDdlDoRealAceitaSoOsLiterais()
{
    // Catálogo de S12 (par 1 a 2). Aceitos: o RENAME do par e os DROP do anterior do par. Recusados: RENAME com tabela fora do catálogo, tabela fora
    // da lista, banco fora da lista, espaço a mais e DDL do temporário. Uma resposta juntada numa QCOMPARE só.
    const mid::CatalogoDeCopia produto = catalogoDeTeste();
    const std::vector<sql::Ddl> casos{
        produto.trocas[0].renomear,
        produto.dropsDoAnterior[0].apagar[0],
        produto.dropsDoAnterior[0].apagar[2],
        sql::Ddl::de("DROP TABLE t_itens"),
        sql::Ddl::de("DROP DATABASE notalivre_produto"),
        sql::Ddl::de("RENAME TABLE t_outra TO nl_ant_t_outra, notalivre_restauro.t_outra TO t_outra, notalivre_restauro.nl_restauro_marca TO nl_ant_marca"),
        sql::Ddl::de("RENAME TABLE t_itens TO nl_ant_t_itens, nl_migracao TO nl_ant_nl_migracao, "
                     "notalivre_restauro.t_itens TO t_itens, notalivre_restauro.nl_migracao TO nl_migracao, "
                     "notalivre_restauro.nl_restauro_marca TO nl_ant_marca "),
        sql::Ddl::de("DROP TABLE notalivre_restauro.t_itens"),
    };
    QByteArray resposta;
    for (const sql::Ddl& ddl : casos) {
        if (!resposta.isEmpty()) {
            resposta.append(' ');
        }
        resposta.append(mid::ehDdlDoReal(ddl, produto) ? "sim" : "nao");
    }
    QCOMPARE(resposta, QByteArray("sim sim sim nao nao nao nao nao"));
}

void TstAdaptadoresCopia::trocaSoComOLiteralDoPar()
{
    // Catálogo de S12 (par 1 a 2). Quatro casos da troca, em ordem: o literal exato do par no lugar 1 e banco 1; um DROP do
    // anterior (não é RENAME); o literal do lugar 2 com a chave do lugar 1; o literal de S12 com a chave do par (2, 3), que
    // devolve copia.par_fora_do_catalogo. Uma resposta juntada numa QCOMPARE só.
    const mid::CatalogoDeCopia produto = catalogoDeTeste();
    const auto veredicto = [&produto](const sql::Ddl& ddl, sql::ParVersoes par, sql::LugarAnterior lugar,
                                      sql::BancoDeTrabalho banco) -> const char* {
        return mid::renomearConferido(ddl, par, lugar, banco, produto).has_value() ? "sim" : "nao";
    };
    const sql::ParVersoes par12{1, 2};
    const char* partes[] = {
        veredicto(produto.trocas[0].renomear, par12, sql::LugarAnterior::Primeiro, sql::BancoDeTrabalho::Primeiro),
        veredicto(produto.dropsDoAnterior[0].apagar[0], par12, sql::LugarAnterior::Primeiro, sql::BancoDeTrabalho::Primeiro),
        veredicto(produto.trocas[2].renomear, par12, sql::LugarAnterior::Primeiro, sql::BancoDeTrabalho::Primeiro),
        veredicto(produto.trocas[0].renomear, sql::ParVersoes{2, 3}, sql::LugarAnterior::Primeiro, sql::BancoDeTrabalho::Primeiro),
    };
    QByteArray resposta;
    for (const char* parte : partes) {
        if (!resposta.isEmpty()) {
            resposta.append(' ');
        }
        resposta.append(parte);
    }
    QCOMPARE(resposta, QByteArray("sim nao nao nao"));
}

void TstAdaptadoresCopia::esperaDoRenameViraTrocaOcupada()
{
    // A espera esgotada do RENAME vira migracao.troca_ocupada; qualquer outro erro sai como veio. Códigos juntados numa QCOMPARE só.
    const nl::base::Erro esgotada{"sql.espera_esgotada", std::nullopt, "espera esgotada"};
    const nl::base::Erro execucao{"sql.execucao", std::nullopt, "falha de execução"};
    const std::string resposta = mid::erroDaTroca(esgotada).codigo() + " " + mid::erroDaTroca(execucao).codigo();
    QCOMPARE(QByteArray::fromStdString(resposta), QByteArray("migracao.troca_ocupada sql.execucao"));
}

void TstAdaptadoresCopia::resultadoRegravadoComOMesmoValorConfere()
{
    // Casos (linhas afetadas, valor lido depois, valor esperado), em ordem. Respostas juntadas numa QCOMPARE só.
    const auto veredicto = [](std::uint64_t afetadas, std::optional<int> lido, int esperado) -> std::string {
        auto conferido = mid::gravacaoDoResultadoConfere(afetadas, lido, esperado);
        return conferido ? std::string("ok") : conferido.error().codigo();
    };
    const std::string partes[] = {
        veredicto(1, std::nullopt, 1),
        veredicto(0, 1, 1),
        veredicto(0, 2, 1),
        veredicto(0, std::nullopt, 1),
        veredicto(2, std::nullopt, 1),
    };
    std::string resposta;
    for (const std::string& parte : partes) {
        if (!resposta.empty()) {
            resposta += ' ';
        }
        resposta += parte;
    }
    QCOMPARE(QByteArray::fromStdString(resposta),
             QByteArray("ok ok migracao.resultado_invalido migracao.resultado_invalido migracao.resultado_invalido"));
}

void TstAdaptadoresCopia::primeirasEmbutidasRecusaAlemDoSchema()
{
    static const sql::MigracaoEmbutida embutidas[] = {
        {"V0001__um.sql", sql::Ddl::de("CREATE TABLE um (a INT)")},
        {"V0002__dois.sql", sql::Ddl::de("CREATE TABLE dois (a INT)")},
    };
    const std::span<const sql::MigracaoEmbutida> lista(embutidas);

    // Primeiro o recorte de uma migração: QVERIFY2 sai da função na primeira falha, e este bloco precisa aparecer no log.
    const auto uma = mid::primeirasEmbutidas(lista, 1);
    QVERIFY2(uma.has_value(), "uma migração é um recorte válido");
    QCOMPARE(uma->size(), std::size_t{1});
    QVERIFY2(uma->data() == lista.data(), "o recorte começa no primeiro item da lista de entrada");

    const auto nenhuma = mid::primeirasEmbutidas(lista, 0);
    QVERIFY2(nenhuma.has_value(), "zero migrações é um recorte válido");
    QVERIFY2(nenhuma->empty(), "zero migrações devolve vazio");

    const auto todas = mid::primeirasEmbutidas(lista, 2);
    QVERIFY2(todas.has_value(), "o schema inteiro passa");
    QCOMPARE(todas->size(), std::size_t{2});

    const auto alem = mid::primeirasEmbutidas(lista, 3);
    QVERIFY2(!alem.has_value(), "mais migrações que o binário recusa");
    QCOMPARE(QString::fromStdString(alem.error().codigo()), QStringLiteral("copia.schema_mais_novo"));
}

void TstAdaptadoresCopia::marcaDoLeitorSoAceitaDezesseisBytes_data()
{
    QTest::addColumn<int>("caso");
    QTest::addColumn<bool>("devolveOsBytes");
    // Chamadas esperadas do leitor; -1 quer dizer que a linha não confere a contagem.
    QTest::addColumn<int>("chamadasEsperadas");
    QTest::newRow("erro do kernel") << 0 << false << -1;
    QTest::newRow("retorno curto") << 1 << false << -1;
    QTest::newRow("sem a chamada") << 2 << false << -1;
    QTest::newRow("interrupcao sempre") << 3 << false << 3;
    QTest::newRow("interrupcao e depois tudo") << 4 << true << -1;
    QTest::newRow("interrupcao duas vezes e depois tudo") << 6 << true << 3;
    QTest::newRow("interrupcao tres vezes e depois tudo") << 7 << false << 3;
    QTest::newRow("tudo de uma vez") << 5 << true << -1;
}

void TstAdaptadoresCopia::marcaDoLeitorSoAceitaDezesseisBytes()
{
    QFETCH(int, caso);
    QFETCH(bool, devolveOsBytes);
    QFETCH(int, chamadasEsperadas);
    // Roteiros do leitor falso. A interrupção (EINTR) repete a chamada; a terceira interrupção seguida devolve vazio.
    static const Passo erroDoKernel[] = {{-1, EIO}};
    static const Passo retornoCurto[] = {{8, 0}};
    static const Passo semAChamada[] = {{-1, ENOSYS}};
    static const Passo interrupcaoSempre[] = {{-1, EINTR}};
    static const Passo interrupcaoEDepoisTudo[] = {{-1, EINTR}, {16, 0}};
    static const Passo interrupcaoDuasVezesEDepoisTudo[] = {{-1, EINTR}, {-1, EINTR}, {16, 0}};
    static const Passo interrupcaoTresVezesEDepoisTudo[] = {{-1, EINTR}, {-1, EINTR}, {-1, EINTR}, {16, 0}};
    static const Passo tudoDeUmaVez[] = {{16, 0}};
    std::span<const Passo> roteiro{tudoDeUmaVez};
    switch (caso) {
    case 0: roteiro = std::span<const Passo>{erroDoKernel}; break;
    case 1: roteiro = std::span<const Passo>{retornoCurto}; break;
    case 2: roteiro = std::span<const Passo>{semAChamada}; break;
    case 3: roteiro = std::span<const Passo>{interrupcaoSempre}; break;
    case 4: roteiro = std::span<const Passo>{interrupcaoEDepoisTudo}; break;
    case 6: roteiro = std::span<const Passo>{interrupcaoDuasVezesEDepoisTudo}; break;
    case 7: roteiro = std::span<const Passo>{interrupcaoTresVezesEDepoisTudo}; break;
    default: break;
    }
    roteiroAtual = roteiro.data();
    tamanhoDoRoteiro = roteiro.size();
    chamadasDoLeitor = 0;
    pedidoForaDoContrato = false;

    const QByteArray marca = mid::marcaDoLeitor(&leitorDoRoteiro);
    QVERIFY2(!pedidoForaDoContrato, "o leitor é pedido com 16 bytes e flags zero");
    if (devolveOsBytes) {
        QCOMPARE(marca, QByteArray(kBytesDoLeitorFalso, 16));
    } else {
        QVERIFY2(marca.isEmpty(), "sem os 16 bytes do leitor, a marca vem vazia");
    }
    if (chamadasEsperadas >= 0) {
        QCOMPARE(chamadasDoLeitor, static_cast<std::size_t>(chamadasEsperadas));
    }
}

void TstAdaptadoresCopia::fonteDeTempoDevolve16Bytes()
{
    mid::FonteDeTempoDoSistema fonte;
    std::set<QByteArray> marcas;
    std::set<std::uint64_t> sorteios;
    for (int i = 0; i < 8; ++i) {
        const QByteArray marca = fonte.aleatorio16();
        QVERIFY2(marca.size() == 16, "a marca tem exatamente 16 bytes");
        marcas.insert(marca);
        sorteios.insert(fonte.aleatorio64());
    }
    QVERIFY2(marcas.size() > 1, "dois valores da marca são diferentes entre si");
    QVERIFY2(sorteios.size() > 1, "o aleatório de 64 bits não repete em oito sorteios");
    const auto agora = std::chrono::system_clock::now();
    const auto lido = fonte.agora();
    const auto diferenca = agora > lido ? agora - lido : lido - agora;
    QVERIFY2(diferenca < std::chrono::seconds(5), "o relógio é o do sistema");
}

// Chave da última linha da página (DA-3.1c.60): a chave sai pelas posições dela nas colunas, na ordem da chavePrimaria.
namespace {

constexpr sql::ColunaCatalogo kColunasDaChave[] = {
    {"a", sql::TipoColunaCopia::Inteiro},
    {"b", sql::TipoColunaCopia::Texto},
    {"c", sql::TipoColunaCopia::Inteiro},
};
constexpr QByteArrayView kChaveA[] = {"a"};
constexpr QByteArrayView kChaveCA[] = {"c", "a"};
constexpr QByteArrayView kChaveC[] = {"c"};

sql::EntradaCatalogo entradaComChave(std::span<const QByteArrayView> chave)
{
    return sql::EntradaCatalogo{
        "tabela_da_chave",
        kColunasDaChave,
        chave,
        sql::Consulta::de("SELECT a, b, c FROM tabela_da_chave ORDER BY a LIMIT 3"),
        sql::Consulta::de("SELECT a, b, c FROM tabela_da_chave WHERE a > ? ORDER BY a LIMIT 3"),
        sql::Consulta::de("INSERT INTO tabela_da_chave (a, b, c) VALUES (?, ?, ?)"),
    };
}

} // namespace

void TstAdaptadoresCopia::valoresDaChaveTiradosDaLinha_data()
{
    QTest::addColumn<int>("caso");
    QTest::newRow("chave simples na primeira coluna") << 0;
    QTest::newRow("chave composta fora de ordem") << 1;
    QTest::newRow("linha curta recusada") << 2;
}

void TstAdaptadoresCopia::valoresDaChaveTiradosDaLinha()
{
    QFETCH(int, caso);
    const std::span<const QByteArrayView> chave = caso == 0   ? std::span<const QByteArrayView>(kChaveA)
                                                  : caso == 1 ? std::span<const QByteArrayView>(kChaveCA)
                                                              : std::span<const QByteArrayView>(kChaveC);
    const sql::EntradaCatalogo entrada = entradaComChave(chave);
    sql::Linha linha;
    linha.append(qint64(7));
    linha.append(QByteArray("y"));
    if (caso != 2) {
        linha.append(qint64(3));
    }
    const auto valores = mid::valoresDaChave(entrada, linha);

    if (caso == 2) {
        QVERIFY2(!valores.has_value(), "linha mais curta que a posição da chave devia recusar");
        QCOMPARE(QByteArray::fromStdString(valores.error().codigo()), QByteArray("sql.leitura"));
        return;
    }
    QVERIFY2(valores.has_value(), "a chave devia sair da linha");
    if (caso == 0) {
        QCOMPARE(valores->size(), qsizetype(1));
        const auto* primeiro = std::get_if<qint64>(&(*valores)[0]);
        QVERIFY2(primeiro != nullptr && *primeiro == 7, "a chave simples devia ser a coluna a, valor 7");
    } else {
        QCOMPARE(valores->size(), qsizetype(2));
        const auto* primeiro = std::get_if<qint64>(&(*valores)[0]);
        const auto* segundo = std::get_if<qint64>(&(*valores)[1]);
        QVERIFY2(primeiro != nullptr && *primeiro == 3, "a chave composta devia começar pela coluna c, valor 3");
        QVERIFY2(segundo != nullptr && *segundo == 7, "a chave composta devia seguir com a coluna a, valor 7");
    }
}

void TstAdaptadoresCopia::familiaPelaVersao_data()
{
    QTest::addColumn<QByteArray>("versao");
    QTest::addColumn<QByteArray>("esperada");
    QTest::newRow("mariadb com sufixo") << QByteArray("10.11.6-MariaDB-0ubuntu0.24.04.1") << QByteArray("MariaDB");
    QTest::newRow("mysql") << QByteArray("8.4.3") << QByteArray("MySQL");
    QTest::newRow("mariadb no meio do texto") << QByteArray("9.9.9 build MariaDB rc") << QByteArray("MariaDB");
}

void TstAdaptadoresCopia::familiaPelaVersao()
{
    QFETCH(QByteArray, versao);
    QFETCH(QByteArray, esperada);
    QCOMPARE(mid::familiaPelaVersao(versao), esperada);
}

// Gravação dos dados da troca (NL-3.1d, 6c2; emenda (f) do G4a e ressalva 13 do CISO): o instante é o UTC_TIMESTAMP() do
// servidor, dentro do comando. Nenhum NOW( e nenhum relógio do app vão ao banco.
void TstAdaptadoresCopia::dadosDaTrocaComInstanteDoServidor()
{
    const QByteArray texto = mid::consultaGravarDadosDaTroca().texto().toByteArray();
    QCOMPARE(texto, QByteArray("UPDATE nl_restauro_marca SET dona = ?, versao_anterior = ?, versao_nova = ?, troca_em = "
                               "UTC_TIMESTAMP(), nome_da_copia = ? WHERE id = 1 AND valor = ?"));
    QVERIFY(texto.contains("troca_em = UTC_TIMESTAMP()"));
    QVERIFY(!texto.contains("NOW("));
}

// Campos do evento na linha do Log: só os seis da allowlist da migração e nenhum descarte (NL-3.1d, 6c4, ADR-0005 seção 3).
void TstAdaptadoresCopia::camposDoEventoSoDaAllowlist()
{
    std::ostringstream destino;
    nl::foundation::log::Log log{destino, "notalivre", nl::mid::persistencia::allowlistDaMigracao(),
                                 nl::mid::persistencia::catalogoDeEventosDaMigracao()};
    nl::mid::persistencia::RegistroEmLog registro{log};
    registro.registrar(nl::mid::persistencia::EventoDaMigracao{nl::mid::persistencia::TipoDoEvento::Fim,
                                                               QByteArray("migracao.anterior_divergente"), 1, 2, 2, 1200, 7});
    const QJsonObject linha = QJsonDocument::fromJson(QByteArray::fromStdString(destino.str())).object();
    QStringList nomes = linha.value(QStringLiteral("campos")).toObject().keys();
    nomes.sort();
    QCOMPARE(nomes, (QStringList{QStringLiteral("codigo"), QStringLiteral("duracaoMs"), QStringLiteral("tabelas"),
                                 QStringLiteral("tamanhoBytes"), QStringLiteral("versaoAnterior"),
                                 QStringLiteral("versaoNova")}));
    QCOMPARE(static_cast<qint64>(log.descartados()), qint64{0});
}

// Trilha da limpeza no log (NL-3.1d, 7d, ADR-0005 seção 1 e S4): só os quatro campos da trilha entram na linha.
void TstAdaptadoresCopia::camposDaLimpezaSoDaAllowlist()
{
    std::ostringstream destino;
    nl::foundation::log::Log log{destino, "notalivre", nl::mid::persistencia::allowlistDaMigracao(),
                                 nl::mid::persistencia::catalogoDeEventosDaMigracao()};
    nl::mid::persistencia::RegistroEmLog registro{log};
    registro.registrarLimpeza(nl::mid::persistencia::EventoDaLimpeza{
        nl::mid::persistencia::AcaoDaLimpeza::RenomearCopia, 1, 1796040000, QByteArray()});
    const QJsonObject linha = QJsonDocument::fromJson(QByteArray::fromStdString(destino.str())).object();
    QStringList nomes = linha.value(QStringLiteral("campos")).toObject().keys();
    nomes.sort();
    QCOMPARE(nomes, (QStringList{QStringLiteral("acao"), QStringLiteral("codigo"), QStringLiteral("instanteServidor"),
                                 QStringLiteral("lugar")}));
    QCOMPARE(static_cast<qint64>(log.descartados()), qint64{0});

    // Código fora de [a-z0-9._] (um caminho e um texto do servidor) nunca sai cru: sai como o código fixo de codigoParaOLog.
    std::ostringstream destinoSujo;
    nl::foundation::log::Log logSujo{destinoSujo, "notalivre", nl::mid::persistencia::allowlistDaMigracao(),
                                     nl::mid::persistencia::catalogoDeEventosDaMigracao()};
    nl::mid::persistencia::RegistroEmLog registroSujo{logSujo};
    registroSujo.registrarLimpeza(nl::mid::persistencia::EventoDaLimpeza{
        nl::mid::persistencia::AcaoDaLimpeza::RemoverCopia, 0, 1796040000, QByteArray("copia.x/home/u")});
    const QByteArray linhaSuja = QByteArray::fromStdString(destinoSujo.str());
    QVERIFY2(!linhaSuja.contains("/home"), "o caminho do código não pode sair no log");
    const QJsonObject campos = QJsonDocument::fromJson(linhaSuja).object().value(QStringLiteral("campos")).toObject();
    QCOMPARE(campos.value(QStringLiteral("codigo")).toString(), QStringLiteral("migracao.codigo_fora_do_catalogo"));
    QCOMPARE(static_cast<qint64>(logSujo.descartados()), qint64{0});
}

// Frentes da migração que não lançam (NL-3.1d, 6c4, ADR-0005 seção 3): o relógio e o registro são noexcept. Respostas juntadas.
void TstAdaptadoresCopia::frentesDoRegistroNaoLancam()
{
    const std::string relogio = noexcept(std::declval<mid::RelogioDaMigracao&>().agoraMs()) ? "sim" : "nao";
    const std::string registro =
        noexcept(std::declval<mid::RegistroDaMigracao&>().registrar(std::declval<const mid::EventoDaMigracao&>())) ? "sim"
                                                                                                                     : "nao";
    const std::string resposta = relogio + " " + registro;
    QCOMPARE(QByteArray::fromStdString(resposta), QByteArray("sim sim"));
}

// Código que sai para o Log: o que segue o formato passa, e o resto vira migracao.codigo_fora_do_catalogo (NL-3.1d, 6c4, G6c4b).
// Respostas juntadas numa QCOMPARE só.
void TstAdaptadoresCopia::codigoForaDoFormatoNaoVaiAoLog()
{
    const std::string entradas[] = {"", "migracao.preservacao_divergente", "sql.execucao", "Senha123", "copia.x/home/u",
                                    std::string(65, 'a')};
    std::string resposta;
    for (std::size_t i = 0; i < sizeof(entradas) / sizeof(entradas[0]); ++i) {
        if (i > 0) {
            resposta += '|';
        }
        resposta += mid::codigoParaOLog(entradas[i]);
    }
    QCOMPARE(QByteArray::fromStdString(resposta),
             QByteArray("|migracao.preservacao_divergente|sql.execucao|migracao.codigo_fora_do_catalogo|"
                        "migracao.codigo_fora_do_catalogo|migracao.codigo_fora_do_catalogo"));
}

// DROP do anterior só com o literal da versão e do lugar (NL-3.1d, 7b, DA-3.1d.7). Respostas juntadas por espaço, uma por DDL.
void TstAdaptadoresCopia::dropDoAnteriorSoComOLiteralDaVersao()
{
    const mid::CatalogoDeCopia produto = catalogoDeTeste();
    const auto sim = [&produto](const sql::Ddl& ddl, int k, sql::LugarAnterior lugar) {
        return mid::dropConferido(ddl, k, lugar, produto).has_value() ? std::string("sim") : std::string("nao");
    };
    const std::string resposta = sim(kApagarPrimeiro[0], 1, sql::LugarAnterior::Primeiro) + " " +
                                 sim(kApagarPrimeiro[2], 1, sql::LugarAnterior::Primeiro) + " " +
                                 sim(kApagarSegundo[0], 1, sql::LugarAnterior::Primeiro) + " " +
                                 sim(kRenomearSemNovas[0], 1, sql::LugarAnterior::Primeiro) + " " +
                                 sim(sql::Ddl::de("DROP TABLE t_itens"), 1, sql::LugarAnterior::Primeiro) + " " +
                                 sim(kApagarPrimeiro[0], 2, sql::LugarAnterior::Primeiro);
    QCOMPARE(QByteArray::fromStdString(resposta), QByteArray("sim sim nao nao nao nao"));
}

// Erro do DROP do anterior: a espera esgotada vira limpeza ocupada; o resto sai como veio (NL-3.1d, 7b, E15 b).
void TstAdaptadoresCopia::esperaDoDropViraLimpezaOcupada()
{
    const std::string espera = mid::erroDaLimpeza(nl::base::Erro{"sql.espera_esgotada", std::nullopt, "x"}).codigo();
    const std::string execucao = mid::erroDaLimpeza(nl::base::Erro{"sql.execucao", std::nullopt, "x"}).codigo();
    QCOMPARE(QByteArray::fromStdString(espera + " " + execucao), QByteArray("migracao.limpeza_ocupada sql.execucao"));
}

// Relógio da migração (NL-3.1d, passo 8a): o relógio monotônico anda, em milissegundos, entre duas leituras.
void TstAdaptadoresCopia::relogioDaMigracaoDoSistemaAnda()
{
    mid::RelogioDaMigracaoDoSistema relogio;
    const std::int64_t primeira = relogio.agoraMs();
    QThread::msleep(20);
    const std::int64_t segunda = relogio.agoraMs();
    QVERIFY(segunda - primeira >= 15);
    QVERIFY(primeira > 0);
}

QTEST_APPLESS_MAIN(TstAdaptadoresCopia)
#include "tst_adaptadores_copia.moc"
