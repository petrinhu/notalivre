// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Orquestração da migração (NL-3.1d, passo 6a3, ordem seção 4.3): passos 0 a 5. Os passos 6 em diante são do 6a4 e
// devolvem migracao.nao_implementado, com o banco real intacto e as travas soltas em todo caminho (T3).

#include "nl/mid/persistencia/migracao_banco.h"

#include "banco_temporario.h"
#include "entrada_do_estado.h"

#include <QByteArray>

#include <algorithm>
#include <span>
#include <vector>

namespace nl::mid::persistencia {

namespace sql = nl::foundation::sql;

namespace {

template <typename T>
using Passo = std::expected<T, RecusaDaMigracao>;

// Estado de antes, lido nos passos 4 e 4a: o que a decisão precisa, sem a cópia.
struct EstadoDeAntes {
    EstadoDoBanco estado;
    int versaoDoReal = 0;
    std::optional<MarcaDoAnterior> marcaPrimeiro;
    std::optional<MarcaDoAnterior> marcaSegundo;
};

RecusaDaMigracao recusaDe(const nl::base::Erro& erro)
{
    return RecusaDaMigracao{erro, std::nullopt};
}

nl::base::Erro erroDaMigracao(const char* codigo, const char* texto)
{
    return nl::base::Erro{codigo, std::nullopt, texto};
}

// Nome reservado do app ou com prefixo do anterior, sem distinguir maiúsculas (passo 2).
bool nomeReservado(const QByteArray& banco)
{
    const QByteArray minusculo = banco.toLower();
    return ehNomeReservado(banco) || minusculo.startsWith(NL_PREFIXO_DO_ANTERIOR)
           || minusculo.startsWith(NL_PREFIXO_DO_ANTERIOR2);
}

// Soltura das duas travas na ordem inversa da tomada: migrando, depois base. A primeira falha é a devolvida, e a
// segunda soltura roda mesmo assim.
Resultado<void> soltarTravas(OperacoesDaMigracao& operacoes)
{
    const Resultado<void> migrando = operacoes.conexao.destravar(Trava::MigracaoEmCurso);
    const Resultado<void> base = operacoes.conexao.destravar(Trava::BaseDoMigrador);
    if (!migrando) {
        return std::unexpected(migrando.error());
    }
    return base;
}

// Caminho de exceção: cada soltura roda no seu próprio try e a exceção primária segue como veio (T3). Só a soltura
// que lança aqui é engolida.
void soltarTravasNaExcecao(OperacoesDaMigracao& operacoes)
{
    try {
        static_cast<void>(operacoes.conexao.destravar(Trava::MigracaoEmCurso));
    } catch (...) {
        // Exceção secundária da soltura: não troca a primária.
    }
    try {
        static_cast<void>(operacoes.conexao.destravar(Trava::BaseDoMigrador));
    } catch (...) {
        // Exceção secundária da soltura: não troca a primária.
    }
}

// Resto do banco de trabalho: verdadeiro se algum dos dois nomes tem tabela da cópia a apagar (passo 4).
Passo<bool> restoNoTrabalho(OperacoesDaMigracao& operacoes, const CatalogoDeCopia& produto)
{
    const auto primeiro = operacoes.consulta.lerTemporario(BancoReservado::Primeiro);
    if (!primeiro) {
        return std::unexpected(recusaDe(primeiro.error()));
    }
    const auto segundo = operacoes.consulta.lerTemporario(BancoReservado::Segundo);
    if (!segundo) {
        return std::unexpected(recusaDe(segundo.error()));
    }
    const std::vector<QByteArray> nomes = nomesDasTabelas(produto);
    return decidirResto(*primeiro, nomes) == DecisaoDoResto::ApagarTabelas
           || decidirResto(*segundo, nomes) == DecisaoDoResto::ApagarTabelas;
}

// Marca de um lugar: só é lida quando a tabela-marca existe no banco real (passo 4).
Passo<std::optional<MarcaDoAnterior>> lerMarcaDoLugar(OperacoesDaMigracao& operacoes, sql::LugarAnterior lugar,
                                                      const QByteArray& nomeDaTabela,
                                                      const std::vector<QByteArray>& tabelasDoReal)
{
    if (std::find(tabelasDoReal.begin(), tabelasDoReal.end(), nomeDaTabela) == tabelasDoReal.end()) {
        return std::optional<MarcaDoAnterior>{};
    }
    const auto linhas = operacoes.estado.lerMarca(lugar);
    if (!linhas) {
        return std::unexpected(recusaDe(linhas.error()));
    }
    const auto marca = marcaDaLinha(*linhas);
    if (!marca) {
        return std::unexpected(recusaDe(marca.error()));
    }
    return *marca;
}

// Versão do real (k, pelas migrações do banco) e os nomes das tabelas do real. Mesma ordem de leitura de antes.
struct LeituraDoReal {
    int versaoDoReal = 0;
    std::vector<QByteArray> tabelasDoReal;
};

// Marcas dos dois lugares, cada uma só quando a tabela-marca existe no banco real.
struct MarcasDosLugares {
    std::optional<MarcaDoAnterior> primeiro;
    std::optional<MarcaDoAnterior> segundo;
};

// Lê as migrações da origem, confere contra o catálogo do produto (dá k) e descreve as tabelas do real.
Passo<LeituraDoReal> lerVersaoETabelasDoReal(OperacoesDaMigracao& operacoes, const CatalogoDeCopia& produto)
{
    const auto linhasDaOrigem = operacoes.origem.lerMigracoesOrigem();
    if (!linhasDaOrigem) {
        return std::unexpected(recusaDe(linhasDaOrigem.error()));
    }
    const auto migracoes = sql::migracoesDoBanco(*linhasDaOrigem, produto.migracoes);
    if (!migracoes) {
        return std::unexpected(recusaDe(migracoes.error()));
    }
    const auto descrito = operacoes.origem.descreverOrigem();
    if (!descrito) {
        return std::unexpected(recusaDe(descrito.error()));
    }
    LeituraDoReal leitura;
    leitura.versaoDoReal = static_cast<int>(migracoes->size());
    leitura.tabelasDoReal.reserve(descrito->tabelas.size());
    for (const sql::TabelaBanco& tabela : descrito->tabelas) {
        leitura.tabelasDoReal.push_back(tabela.nome);
    }
    return leitura;
}

// Lê a marca de cada lugar, na ordem primeiro e depois segundo, só onde a tabela-marca existe.
Passo<MarcasDosLugares> lerMarcasDosLugares(OperacoesDaMigracao& operacoes, const std::vector<QByteArray>& tabelasDoReal)
{
    const QByteArray marcaPrimeiro(NL_PREFIXO_DO_ANTERIOR "marca");
    const QByteArray marcaSegundo(NL_PREFIXO_DO_ANTERIOR2 "marca");
    const auto primeiro = lerMarcaDoLugar(operacoes, sql::LugarAnterior::Primeiro, marcaPrimeiro, tabelasDoReal);
    if (!primeiro) {
        return std::unexpected(primeiro.error());
    }
    const auto segundo = lerMarcaDoLugar(operacoes, sql::LugarAnterior::Segundo, marcaSegundo, tabelasDoReal);
    if (!segundo) {
        return std::unexpected(segundo.error());
    }
    return MarcasDosLugares{*primeiro, *segundo};
}

// Monta a EntradaDoEstado com o que foi lido e chama estadoDoBanco: a decisão de antes, sem nenhuma leitura nova.
Passo<EstadoDeAntes> decidirEstadoDeAntes(const CatalogoDeCopia& produto, const QByteArray& banco,
                                          const LeituraDoReal& leitura, const MarcasDosLugares& marcas,
                                          bool restoNoTrabalhoLido)
{
    const std::vector<sql::EntradaCatalogo> entradas = entradasDoCatalogo(produto);
    EntradaDoEstado entrada;
    entrada.bancoDaConexao = banco;
    entrada.versaoDoReal = leitura.versaoDoReal;
    entrada.versaoDoBinario = static_cast<int>(produto.migracoes.size());
    entrada.tabelasDoReal = std::span<const QByteArray>(leitura.tabelasDoReal);
    entrada.marcaPrimeiro = marcas.primeiro;
    entrada.marcaSegundo = marcas.segundo;
    entrada.restoNoTrabalho = restoNoTrabalhoLido;
    entrada.catalogo = std::span<const sql::EntradaCatalogo>(entradas);
    const auto estado = estadoDoBanco(entrada);
    if (!estado) {
        return std::unexpected(recusaDe(estado.error()));
    }
    EstadoDeAntes antes;
    antes.estado = *estado;
    antes.versaoDoReal = leitura.versaoDoReal;
    antes.marcaPrimeiro = marcas.primeiro;
    antes.marcaSegundo = marcas.segundo;
    return antes;
}

// Estado de antes, na ordem do plano: migrações e tabelas, marcas, resto do trabalho e, por último, a decisão do estado.
Passo<EstadoDeAntes> lerEstadoDeAntes(OperacoesDaMigracao& operacoes, const CatalogoDeCopia& produto,
                                      const QByteArray& banco)
{
    const auto leitura = lerVersaoETabelasDoReal(operacoes, produto);
    if (!leitura) {
        return std::unexpected(leitura.error());
    }
    const auto marcas = lerMarcasDosLugares(operacoes, leitura->tabelasDoReal);
    if (!marcas) {
        return std::unexpected(marcas.error());
    }
    const auto resto = restoNoTrabalho(operacoes, produto);
    if (!resto) {
        return std::unexpected(resto.error());
    }
    return decidirEstadoDeAntes(produto, banco, *leitura, *marcas, *resto);
}

// Passo 4b: com os dois lugares ocupados, lê o agora do servidor e a decisão dos cofres; depois, o lugar da próxima
// troca. Com um lugar livre, a troca cabe no outro e não há instante a ler.
Passo<void> conferirLugares(OperacoesDaMigracao& operacoes, const CatalogoDeCopia& produto, const EstadoDeAntes& antes)
{
    LugaresDoEstado lugares{LugarOcupado{.situacao = antes.estado.primeiro, .vencimento = std::nullopt},
                            LugarOcupado{.situacao = antes.estado.segundo, .vencimento = std::nullopt}};
    const bool ambosOcupados = antes.estado.primeiro != SituacaoDoLugar::Livre
                               && antes.estado.segundo != SituacaoDoLugar::Livre;
    if (ambosOcupados) {
        const auto agora = operacoes.estado.agoraDoServidor();
        if (!agora) {
            return std::unexpected(recusaDe(agora.error()));
        }
        const auto ocupados =
            lugaresOcupados(produto, antes.estado, antes.versaoDoReal, antes.marcaPrimeiro, antes.marcaSegundo,
                            InstanteDoServidor{*agora}, operacoes.cofres);
        if (!ocupados) {
            return std::unexpected(recusaDe(ocupados.error()));
        }
        lugares = *ocupados;
    }
    const auto proxima = lugarDaProximaTroca(lugares.primeiro, lugares.segundo);
    if (!proxima) {
        const std::optional<qint64> espera = proxima.error().venceEm
                                                 ? std::optional<qint64>{proxima.error().venceEm->segundosUtc}
                                                 : std::nullopt;
        return std::unexpected(RecusaDaMigracao{proxima.error().erro, espera});
    }
    return {};
}

// Passos 4 a 5 da ordem: decisão de nada a migrar, lugares e catálogo da versão k. Passo 6 em diante é do 6a4.
Passo<ResultadoDaMigracao> passosDeEstado(OperacoesDaMigracao& operacoes, const CatalogoDeCopia& produto,
                                          const QByteArray& banco)
{
    const auto antes = lerEstadoDeAntes(operacoes, produto, banco);
    if (!antes) {
        return std::unexpected(antes.error());
    }
    if (!antes->estado.precisaMigrar) {
        return ResultadoDaMigracao::NadaAMigrar;
    }
    const auto lugares = conferirLugares(operacoes, produto, *antes);
    if (!lugares) {
        return std::unexpected(lugares.error());
    }
    const auto catalogoK = catalogoDeCopiaDaVersao(produto, antes->versaoDoReal);
    if (!catalogoK) {
        return std::unexpected(recusaDe(catalogoK.error()));
    }
    return std::unexpected(recusaDe(erroDaMigracao("migracao.nao_implementado", "não implementado")));
}

} // namespace

std::expected<ResultadoDaMigracao, RecusaDaMigracao> migrarBanco(OperacoesDaMigracao& operacoes,
                                                                 const CatalogoDeCopia& produto,
                                                                 std::optional<ConfirmacaoDaMigracao> confirmacao,
                                                                 ObservadorDaMigracao& observador)
{
    // O observador é declarado no 6a3 e não é chamado: P1 a P3 entram no 6a4.
    static_cast<void>(observador);

    // Passo 0: o catálogo do produto é validado antes de qualquer tomada (DA-3.1d.19).
    const auto validado = validarCatalogoDoProduto(produto);
    if (!validado) {
        return std::unexpected(recusaDe(validado.error()));
    }
    // Passo 1: sem confirmação, nada é tocado.
    if (!confirmacao) {
        return std::unexpected(recusaDe(erroDaMigracao("migracao.sem_confirmacao",
                                                       "a atualização do banco não foi confirmada")));
    }
    // Passo 2: nome reservado é recusado antes de qualquer trava.
    const auto banco = operacoes.conexao.bancoDaConexaoReal();
    if (!banco) {
        return std::unexpected(recusaDe(banco.error()));
    }
    if (nomeReservado(*banco)) {
        return std::unexpected(recusaDe(erroDaMigracao("migracao.nome_reservado",
                                                       "o banco da conexão usa um nome reservado do app")));
    }
    // Passo 3: a base, depois a migração em curso. Se a segunda falha, a base sai e o erro dela é o devolvido.
    const auto base = operacoes.conexao.travar(Trava::BaseDoMigrador);
    if (!base) {
        return std::unexpected(recusaDe(base.error()));
    }
    const auto migrando = operacoes.conexao.travar(Trava::MigracaoEmCurso);
    if (!migrando) {
        static_cast<void>(operacoes.conexao.destravar(Trava::BaseDoMigrador));
        return std::unexpected(recusaDe(migrando.error()));
    }
    try {
        const auto resultado = passosDeEstado(operacoes, produto, *banco);
        // As duas travas saem em todo caminho. Erro primário não se troca por erro de soltura (regra do 5b).
        const auto soltura = soltarTravas(operacoes);
        if (!resultado) {
            return std::unexpected(resultado.error());
        }
        if (!soltura) {
            return std::unexpected(recusaDe(soltura.error()));
        }
        return *resultado;
    } catch (...) {
        soltarTravasNaExcecao(operacoes);
        throw;
    }
}

} // namespace nl::mid::persistencia
