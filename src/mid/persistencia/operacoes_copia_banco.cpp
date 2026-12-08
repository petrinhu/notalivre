// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Adaptadores reais da cópia sobre o banco (NL-3.1c, passos 5b2 e 5b3, DA-3.1c.58, .60 e .61): geração e restauração.
// Os nomes das classes concretas são diferentes dos das interfaces de copia_seguranca.h (desvio declarado no relatório).

#include "nl/mid/persistencia/operacoes_copia_banco.h"

#include "adaptadores_copia.h"
#include "retencao.h"

#include <nl/base/erro.h>
#include <nl/foundation/sql/consulta.h>
#include <nl/foundation/sql/copia_banco.h>
#include <nl/foundation/sql/executor.h>
#include <nl/foundation/sql/parametro.h>

#include <QByteArray>

#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <span>
#include <functional>
#include <memory>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

namespace nl::mid::persistencia {
namespace {

using nl::base::Erro;
using nl::foundation::sql::Executor;
using nl::foundation::sql::Linha;
using nl::foundation::sql::Linhas;

// Trava da restauração ocupada: o código da cópia, com mensagem fixa. A trava da base mantém o código do migrador.
Erro travaDoRestauro(const Erro& erro)
{
    if (erro.codigo() == "migracao.trava_ocupada") {
        return Erro{"copia.restauracao_ocupada", std::nullopt, "a restauração já está em curso neste servidor"};
    }
    return semTextoDoServidor(erro);
}

Erro conexaoSemBanco()
{
    return Erro{"copia.conexao_sem_banco", std::nullopt, "a conexão do app não está num banco"};
}

// Conexão do app com o banco real. A identidade, o isolamento e a trava da base são da Foundation; o banco da conexão e a
// trava nl_restauro são do passo 5b3.
class ConexaoSqlDoApp final : public ConexaoDoBancoReal {
public:
    explicit ConexaoSqlDoApp(Executor& executor) : executor_(executor) {}

    Resultado<QByteArray> bancoDaConexaoReal() override
    {
        auto nome = nl::foundation::sql::bancoDaSessao(executor_);
        if (!nome) {
            return std::unexpected(semTextoDoServidor(nome.error()));
        }
        if (!nome->has_value()) {
            return std::unexpected(conexaoSemBanco());
        }
        return **nome;
    }

    Resultado<IdentidadeDoServidor> identidadeDoServidor() override
    {
        auto versao = nl::foundation::sql::versaoDoServidor(executor_);
        if (!versao) {
            return std::unexpected(semTextoDoServidor(versao.error()));
        }
        return IdentidadeDoServidor{familiaPelaVersao(*versao), *versao};
    }

    Resultado<QByteArray> lerIsolamento() override
    {
        auto valor = nl::foundation::sql::lerIsolamento(executor_);
        if (!valor) {
            return std::unexpected(semTextoDoServidor(valor.error()));
        }
        return *valor;
    }

    Resultado<void> travar(Trava trava) override
    {
        switch (trava) {
        case Trava::BaseDoMigrador: {
            auto tomada = nl::foundation::sql::tomarTravaDaBase(executor_);
            if (!tomada) {
                return std::unexpected(semTextoDoServidor(tomada.error()));
            }
            return {};
        }
        case Trava::RestauroDoTemporario: {
            auto tomada = nl::foundation::sql::tomarTravaNomeada(executor_, kNomeDaTravaDoRestauro);
            if (!tomada) {
                return std::unexpected(travaDoRestauro(tomada.error()));
            }
            return {};
        }
        case Trava::MigracaoEmCurso: {
            auto tomada = nl::foundation::sql::tomarTravaDaMigracaoEmCurso(executor_);
            if (!tomada) {
                return std::unexpected(semTextoDoServidor(tomada.error()));
            }
            return {};
        }
        }
        // Valor fora do enum, por conversão: fail-closed (T1), sem `default` no switch.
        return std::unexpected(semTextoDoServidor(Erro{"migracao.trava_falhou", std::nullopt, ""}));
    }

    Resultado<void> destravar(Trava trava) override
    {
        switch (trava) {
        case Trava::BaseDoMigrador: {
            auto soltada = nl::foundation::sql::soltarTravaDaBase(executor_);
            if (!soltada) {
                return std::unexpected(semTextoDoServidor(soltada.error()));
            }
            return {};
        }
        case Trava::RestauroDoTemporario: {
            auto soltada = nl::foundation::sql::soltarTravaNomeada(executor_, kNomeDaTravaDoRestauro);
            if (!soltada) {
                return std::unexpected(semTextoDoServidor(soltada.error()));
            }
            return {};
        }
        case Trava::MigracaoEmCurso: {
            auto soltada = nl::foundation::sql::soltarTravaDaMigracaoEmCurso(executor_);
            if (!soltada) {
                return std::unexpected(semTextoDoServidor(soltada.error()));
            }
            return {};
        }
        }
        // Valor fora do enum, por conversão: fail-closed (T1), sem `default` no switch.
        return std::unexpected(semTextoDoServidor(Erro{"migracao.trava_falhou", std::nullopt, ""}));
    }

private:
    Executor& executor_;
};

// Leitura do banco real para a geração. Toda chamada passa por semTextoDoServidor, inclusive a da transação.
class LeituraSqlDaOrigem final : public LeituraDaOrigem {
public:
    explicit LeituraSqlDaOrigem(Executor& executor) : executor_(executor) {}

    Resultado<void> leituraConsistente(const std::function<Resultado<void>()>& corpo) override
    {
        auto transacional = executor_.transacao([&corpo](Executor&) -> Resultado<void> { return corpo(); });
        if (!transacional) {
            return std::unexpected(semTextoDoServidor(transacional.error()));
        }
        return {};
    }

    Resultado<nl::foundation::sql::BancoDescrito> descreverOrigem() override
    {
        auto nome = nl::foundation::sql::bancoDaSessao(executor_);
        if (!nome) {
            return std::unexpected(semTextoDoServidor(nome.error()));
        }
        if (!nome->has_value()) {
            return std::unexpected(conexaoSemBanco());
        }
        auto banco = nl::foundation::sql::descreverBanco(executor_, **nome);
        if (!banco) {
            return std::unexpected(semTextoDoServidor(banco.error()));
        }
        return *banco;
    }

    Resultado<std::vector<nl::foundation::sql::LinhaMigracaoBanco>> lerMigracoesOrigem() override
    {
        auto linhas = nl::foundation::sql::lerMigracoes(executor_);
        if (!linhas) {
            return std::unexpected(semTextoDoServidor(linhas.error()));
        }
        return *linhas;
    }

    Resultado<qint64> contarLinhas(const EntradaDeCopia& entrada) override
    {
        auto quantidade = nl::foundation::sql::contarLinhas(executor_, entrada.contagem);
        if (!quantidade) {
            return std::unexpected(semTextoDoServidor(quantidade.error()));
        }
        return *quantidade;
    }

    Resultado<Linhas> lerPaginaOrigem(const EntradaDeCopia& entrada, const std::optional<Linha>& aposChave) override
    {
        std::optional<Linha> chave;
        if (aposChave) {
            auto valores = valoresDaChave(entrada.catalogo, *aposChave);
            if (!valores) {
                return std::unexpected(semTextoDoServidor(valores.error()));
            }
            chave = std::move(*valores);
        }
        auto pagina = nl::foundation::sql::lerPagina(executor_, entrada.catalogo, chave);
        if (!pagina) {
            return std::unexpected(semTextoDoServidor(pagina.error()));
        }
        return *pagina;
    }

private:
    Executor& executor_;
};

} // namespace

struct OperacoesReaisDaCopia::Adaptadores {
    FonteDeTempoDoSistema tempo;
    ConexaoSqlDoApp conexao;
    LeituraSqlDaOrigem origem;
    ArquivosEmDisco arquivos;
    ConsultaSqlDoTemporario consulta;
    DdlSqlDoTemporario ddl;

    Adaptadores(Executor& executor, PastaCopias pasta, AbrirConexaoPeloNome abrir,
                std::span<const nl::foundation::sql::MigracaoEmbutida> migracoes)
        : conexao(executor),
          origem(executor),
          arquivos(std::move(pasta)),
          consulta(executor, abrir),
          ddl(executor, std::move(abrir), migracoes)
    {
    }
};

OperacoesReaisDaCopia::OperacoesReaisDaCopia(Executor& executor, PastaCopias pasta, AbrirConexaoPeloNome abrirConexao,
                                             std::span<const nl::foundation::sql::MigracaoEmbutida> migracoes)
    : adaptadores_(std::make_unique<Adaptadores>(executor, std::move(pasta), std::move(abrirConexao), migracoes))
{
}

OperacoesReaisDaCopia::~OperacoesReaisDaCopia() = default;

OperacoesDaGeracao OperacoesReaisDaCopia::geracao()
{
    return OperacoesDaGeracao{adaptadores_->tempo, adaptadores_->conexao, adaptadores_->origem, adaptadores_->arquivos};
}

OperacoesDaRestauracao OperacoesReaisDaCopia::restauracao()
{
    return OperacoesDaRestauracao{adaptadores_->tempo, adaptadores_->conexao, adaptadores_->consulta, adaptadores_->ddl,
                                  adaptadores_->arquivos};
}

OperacoesDaConferencia OperacoesReaisDaCopia::conferencia()
{
    return OperacoesDaConferencia{adaptadores_->origem, adaptadores_->consulta, adaptadores_->arquivos};
}

PosseSqlDasTravas::PosseSqlDasTravas(Executor& executor) : executor_(executor) {}

// A base pela Foundation (DA-3.1d.2); o erro do servidor vira o texto fixo do Mid antes de sair.
Resultado<bool> PosseSqlDasTravas::possuiABase()
{
    auto posse = nl::foundation::sql::posseDaTravaDaBase(executor_);
    if (!posse) {
        return std::unexpected(semTextoDoServidor(posse.error()));
    }
    return *posse;
}

// O restauro pelo mesmo nome literal que o travar usa (kNomeDaTravaDoRestauro), sem nome montado.
Resultado<bool> PosseSqlDasTravas::possuiORestauro()
{
    auto posse = nl::foundation::sql::posseDaTravaNomeada(executor_, kNomeDaTravaDoRestauro);
    if (!posse) {
        return std::unexpected(semTextoDoServidor(posse.error()));
    }
    return *posse;
}

// Os valores da chave saem pelas posições de chavePrimaria nas colunas, na ordem dela. Linha que não chega a uma posição,
// ou nome de chave fora das colunas, é resposta fora da forma: sql.leitura, com a mensagem fixa da Foundation.
std::expected<Linha, Erro> valoresDaChave(const nl::foundation::sql::EntradaCatalogo& entrada, const Linha& linha)
{
    // Lista do tamanho da chave desde o início, com atribuição por índice e sem append: o GCC 15 acusa
    // -Werror=maybe-uninitialized do std::variant movido por QList::append (aviso do job flatpak). Mesma forma de copia_leitura.cpp.
    Linha valores;
    valores.resize(static_cast<qsizetype>(entrada.chavePrimaria.size()));
    qsizetype k = 0;
    for (const QByteArrayView nome : entrada.chavePrimaria) {
        std::optional<std::size_t> posicao;
        for (std::size_t i = 0; i < entrada.colunas.size(); ++i) {
            if (entrada.colunas[i].nome == nome) {
                posicao = i;
                break;
            }
        }
        if (!posicao || static_cast<qsizetype>(*posicao) >= linha.size()) {
            return std::unexpected(Erro{"sql.leitura", std::nullopt, "a resposta do banco veio fora da forma esperada"});
        }
        valores[k++] = linha.at(static_cast<qsizetype>(*posicao));
    }
    return valores;
}

// O texto de VERSION() traz MariaDB ou não. Sem o nome da família no texto, o servidor é MySQL.
QByteArray familiaPelaVersao(const QByteArray& versao)
{
    return versao.contains("MariaDB") ? QByteArray("MariaDB") : QByteArray("MySQL");
}

// Átomo da troca (NL-3.1d, 6c3, DA-3.1d.7): o RENAME tem de ser o texto exato do literal do par, lugar e banco.
Resultado<void> renomearConferido(const nl::foundation::sql::Ddl& renomear, nl::foundation::sql::ParVersoes par,
                                  nl::foundation::sql::LugarAnterior lugar, nl::foundation::sql::BancoDeTrabalho banco,
                                  const CatalogoDeCopia& produto)
{
    auto literal = nl::foundation::sql::literalDaTroca(produto.trocas, par, lugar, banco);
    if (!literal) {
        return std::unexpected(literal.error());
    }
    if (nl::foundation::sql::detalhe::vista(renomear.texto()) != nl::foundation::sql::detalhe::vista(literal->texto())) {
        return std::unexpected(Erro{"migracao.ddl_fora_da_lista", std::nullopt,
                                    "o comando da troca não é o literal declarado do par; nada foi trocado"});
    }
    return {};
}

// Átomo da troca (NL-3.1d, 6c3, E6): a espera esgotada do RENAME vira migracao.troca_ocupada; o resto sai como veio.
nl::base::Erro erroDaTroca(const nl::base::Erro& erro)
{
    if (erro.codigo() == "sql.espera_esgotada") {
        return Erro{"migracao.troca_ocupada", std::nullopt, "outra conexão está usando o banco; a troca não foi feita e será tentada de novo"};
    }
    return erro;
}

// Átomo da gravação do resultado (NL-3.1d, 6c3c): uma linha afetada passa; zero linhas passa só se a releitura trouxer o esperado.
Resultado<void> gravacaoDoResultadoConfere(std::uint64_t afetadas, std::optional<int> lidoDepois, int esperado)
{
    if (afetadas == 1) {
        return {};
    }
    if (afetadas == 0 && lidoDepois.has_value() && *lidoDepois == esperado) {
        return {};
    }
    return std::unexpected(Erro{"migracao.resultado_invalido", std::nullopt, "a marca do anterior não recebeu o resultado da conferência"});
}

namespace {

// Volta a espera ao padrão do servidor na exceção: exceção secundária dessa volta é engolida, a primária segue (T3).
void restaurarEsperaNaExcecao(Executor& executor)
{
    try {
        static_cast<void>(executor.executar(nl::foundation::sql::Consulta::de("SET SESSION lock_wait_timeout = DEFAULT"),
                                            std::span<const nl::foundation::sql::Parametro>{}));
    } catch (...) {
        // Exceção secundária da volta: engole de propósito; o erro primário sai pelo throw (S3).
    }
}

// Átomo da espera limitada (NL-3.1d, 6c3 e 7b, E15 b): SET de 30 s, o DDL e a volta ao padrão. O erro do limite e o do DDL
// passam por `mapear` (o da troca ou o da limpeza); o da volta não passa por ele, e o do DDL tem precedência sobre o da volta.
Resultado<void> executarComEsperaLimitada(Executor& executor, const nl::foundation::sql::Ddl& ddl,
                                          nl::base::Erro (*mapear)(const nl::base::Erro&))
{
    auto limitada = executor.executar(nl::foundation::sql::Consulta::de("SET SESSION lock_wait_timeout = 30"),
                                      std::span<const nl::foundation::sql::Parametro>{});
    if (!limitada) {
        return std::unexpected(mapear(semTextoDoServidor(limitada.error())));
    }
    std::expected<void, Erro> feita;
    try {
        feita = executor.executarDdl(ddl);
    } catch (...) {
        restaurarEsperaNaExcecao(executor);
        throw;
    }
    auto restaurada = executor.executar(nl::foundation::sql::Consulta::de("SET SESSION lock_wait_timeout = DEFAULT"),
                                        std::span<const nl::foundation::sql::Parametro>{});
    if (!feita) {
        return std::unexpected(mapear(semTextoDoServidor(feita.error())));
    }
    if (!restaurada) {
        return std::unexpected(semTextoDoServidor(restaurada.error()));
    }
    return {};
}

// Relê o resultado gravado na marca do lugar, por SELECT literal de cada lugar (NF-34). Sem linha ou valor nulo, devolve vazio.
Resultado<std::optional<int>> lerResultadoGravado(Executor& executor, nl::foundation::sql::LugarAnterior lugar)
{
    std::expected<nl::foundation::sql::Linhas, nl::base::Erro> linhas{nl::foundation::sql::Linhas{}};
    switch (lugar) {
    case nl::foundation::sql::LugarAnterior::Primeiro:
        linhas = executor.consultar(nl::foundation::sql::Consulta::de("SELECT resultado_pos_troca FROM nl_ant_marca WHERE id = 1"),
                                    std::span<const nl::foundation::sql::Parametro>{});
        break;
    case nl::foundation::sql::LugarAnterior::Segundo:
        linhas = executor.consultar(nl::foundation::sql::Consulta::de("SELECT resultado_pos_troca FROM nl_ant2_marca WHERE id = 1"),
                                    std::span<const nl::foundation::sql::Parametro>{});
        break;
    }
    if (!linhas) {
        return std::unexpected(semTextoDoServidor(linhas.error()));
    }
    if (linhas->isEmpty() || linhas->first().isEmpty()) {
        return std::optional<int>{};
    }
    const auto* numero = std::get_if<qint64>(&linhas->first().first());
    if (numero == nullptr) {
        return std::optional<int>{};
    }
    return std::optional<int>{static_cast<int>(*numero)};
}

} // namespace

// Átomo do DROP do anterior (NL-3.1d, 7b, DA-3.1d.7): o texto tem de ser, por igualdade, um dos literais do registro para a versão
// k e o lugar; texto fora dessa lista recusa com migracao.ddl_fora_da_lista antes de a conexão ser usada. Lugar ou versão sem registro
// devolve o erro de literaisDoDropDoAnterior como veio (S5 e T3 da revisão do G7b: a causa não se mascara).
Resultado<void> dropConferido(const nl::foundation::sql::Ddl& apagar, int k, nl::foundation::sql::LugarAnterior lugar,
                              const CatalogoDeCopia& produto)
{
    const auto literais = nl::foundation::sql::literaisDoDropDoAnterior(produto.dropsDoAnterior, k, lugar);
    if (!literais) {
        return std::unexpected(literais.error());
    }
    for (const nl::foundation::sql::Ddl& literal : *literais) {
        if (literal.texto() == apagar.texto()) {
            return {};
        }
    }
    return std::unexpected(Erro{"migracao.ddl_fora_da_lista", std::nullopt,
                                "o comando da limpeza não é o literal declarado do anterior; nada foi apagado"});
}

// Átomo da limpeza (NL-3.1d, 7b, E15 b, gêmeo de erroDaTroca): a espera esgotada vira limpeza ocupada; o resto sai como veio.
nl::base::Erro erroDaLimpeza(const nl::base::Erro& erro)
{
    if (erro.codigo() == "sql.espera_esgotada") {
        return Erro{"migracao.limpeza_ocupada", std::nullopt,
                    "outra conexão está usando o banco; a limpeza do original guardado fica para a próxima abertura"};
    }
    return erro;
}

LimpezaSqlNoReal::LimpezaSqlNoReal(Executor& executor, const CatalogoDeCopia& produto) : executor_(executor), produto_(produto) {}

// DROP do anterior: só o literal conferido por dropConferido, com a espera limitada do átomo (E15 b).
// Janela registrada (ordem 3.7, S1): a guarda de retencao_abertura.cpp roda antes desta chamada, e o SET da espera entra depois dela.
// A conexão é aberta com MYSQL_OPT_RECONNECT desligado (src/foundation/sql/opcoes_sessao.cpp:19-23), então uma queda de sessão entre
// a guarda e o DDL vira erro na mesma sessão, e o DDL falha ali. A troca de banco só pela própria conexão, que nada faz entre os dois
// passos. A janela vai à ADR-0010 do passo 13 e ao aceite do Narciso. Mover a guarda para dentro desta função mudaria a frente
// LimpezaNoReal e a falsa, por isso não se muda agora.
Resultado<void> LimpezaSqlNoReal::apagarDoAnterior(const nl::foundation::sql::Ddl& apagar, nl::foundation::sql::LugarAnterior lugar,
                                                   int versaoAnterior)
{
    if (auto conferido = dropConferido(apagar, versaoAnterior, lugar, produto_); !conferido) {
        return std::unexpected(conferido.error());
    }
    return executarComEsperaLimitada(executor_, apagar, erroDaLimpeza);
}

TrocaSqlNoReal::TrocaSqlNoReal(Executor& executor, const CatalogoDeCopia& produto) : executor_(executor), produto_(produto) {}

// O RENAME só com o literal conferido, com espera de 30 s; a espera volta ao padrão em todo caminho (ressalva 3 do CISO).
Resultado<void> TrocaSqlNoReal::executarTroca(const nl::foundation::sql::Ddl& renomear, nl::foundation::sql::ParVersoes par,
                                              nl::foundation::sql::LugarAnterior lugar, nl::foundation::sql::BancoDeTrabalho banco)
{
    if (auto conferido = renomearConferido(renomear, par, lugar, banco, produto_); !conferido) {
        return std::unexpected(conferido.error());
    }
    return executarComEsperaLimitada(executor_, renomear, erroDaTroca);
}

// Resultado da pós-troca na marca do anterior, por literal fixo de cada lugar (ressalva (c) do tech-lead). Sem resultado não grava.
Resultado<void> TrocaSqlNoReal::gravarResultadoPosTroca(nl::foundation::sql::LugarAnterior lugar, ResultadoPosTroca resultado)
{
    qint64 valor = 0;
    switch (resultado) {
    case ResultadoPosTroca::Aprovada:
        valor = 1;
        break;
    case ResultadoPosTroca::Retido:
        valor = 2;
        break;
    case ResultadoPosTroca::SemResultado:
        return std::unexpected(Erro{"migracao.resultado_invalido", std::nullopt, "a conferência pós-troca não tem resultado para gravar"});
    }
    const std::array<nl::foundation::sql::Parametro, 1> parametros{nl::foundation::sql::Parametro::inteiro(valor)};
    std::expected<qint64, Erro> gravada{qint64{0}};
    switch (lugar) {
    case nl::foundation::sql::LugarAnterior::Primeiro:
        gravada = executor_.executar(nl::foundation::sql::Consulta::de("UPDATE nl_ant_marca SET resultado_pos_troca = ? WHERE id = 1"),
                                     parametros);
        break;
    case nl::foundation::sql::LugarAnterior::Segundo:
        gravada = executor_.executar(nl::foundation::sql::Consulta::de("UPDATE nl_ant2_marca SET resultado_pos_troca = ? WHERE id = 1"),
                                     parametros);
        break;
    }
    if (!gravada) {
        return std::unexpected(semTextoDoServidor(gravada.error()));
    }
    // Zero linhas afetadas pode ser o mesmo valor já gravado (MariaDB conta só linhas trocadas): relê só então.
    std::optional<int> lidoDepois;
    if (*gravada == 0) {
        auto lido = lerResultadoGravado(executor_, lugar);
        if (!lido) {
            return std::unexpected(lido.error());
        }
        lidoDepois = *lido;
    }
    return gravacaoDoResultadoConfere(static_cast<std::uint64_t>(*gravada), lidoDepois, static_cast<int>(valor));
}

} // namespace nl::mid::persistencia
