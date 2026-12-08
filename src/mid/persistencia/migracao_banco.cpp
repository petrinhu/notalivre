// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Orquestração da migração (NL-3.1d, passos 0 a 14, ordens 6a3 a 6c3). O resultado sai da troca e da pós-troca; as travas saem
// em todo caminho e o banco real fica intacto até a troca (T3).

#include "nl/mid/persistencia/migracao_banco.h"

#include "banco_temporario.h"
#include "conferencia_ao_vivo.h"
#include "entrada_do_estado.h"
#include "preservacao_do_temporario.h"
#include "pre_troca.h"
#include "troca_do_banco.h"

#include <QByteArray>

#include <algorithm>
#include <optional>
#include <span>
#include <utility>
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
    std::vector<QByteArray> tabelasDoReal;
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

// Soltura de uma trava com exceção em curso (T3): roda no seu próprio try, e a exceção secundária dela é engolida aqui.
// A primária segue com `throw;` no chamador.
void soltarTravaNaExcecao(ConexaoDoBancoReal& conexao, Trava trava)
{
    try {
        static_cast<void>(conexao.destravar(trava));
    } catch (...) {
        // Exceção secundária da soltura: não troca a primária.
    }
}

// Tomada da migração em curso (emenda 5.7 item 2): se o travar lançar, a base sai no seu próprio try e a exceção segue.
Resultado<void> travarMigracao(OperacoesDaMigracao& operacoes)
{
    try {
        return operacoes.conexao.travar(Trava::MigracaoEmCurso);
    } catch (...) {
        soltarTravaNaExcecao(operacoes.conexao, Trava::BaseDoMigrador);
        throw;
    }
}

// Soltura das duas travas na ordem inversa da tomada: migrando, depois base. Se a soltura da migração lançar, a base sai
// no seu próprio try antes de a exceção seguir, e nada é solto duas vezes (emenda 5.7 item 2). A primeira falha devolvida
// é a de migrando, e a soltura da base roda mesmo assim.
Resultado<void> soltarTravas(OperacoesDaMigracao& operacoes)
{
    Resultado<void> migrando;
    try {
        migrando = operacoes.conexao.destravar(Trava::MigracaoEmCurso);
    } catch (...) {
        soltarTravaNaExcecao(operacoes.conexao, Trava::BaseDoMigrador);
        throw;
    }
    const Resultado<void> base = operacoes.conexao.destravar(Trava::BaseDoMigrador);
    if (!migrando) {
        return std::unexpected(migrando.error());
    }
    return base;
}

// Caminho de exceção do corpo: cada soltura roda no seu próprio try, e a exceção primária segue como veio (T3).
void soltarTravasNaExcecao(OperacoesDaMigracao& operacoes)
{
    soltarTravaNaExcecao(operacoes.conexao, Trava::MigracaoEmCurso);
    soltarTravaNaExcecao(operacoes.conexao, Trava::BaseDoMigrador);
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
    antes.tabelasDoReal = leitura.tabelasDoReal;
    return antes;
}

// Estado de antes, na ordem do plano: migrações e tabelas, marcas, resto do trabalho e, por último, a decisão do estado.
Passo<EstadoDeAntes> lerEstadoDeAntes(OperacoesDaMigracao& operacoes, const CatalogoDeCopia& produto,
                                      const QByteArray& banco, EventoDaMigracao& evento)
{
    const auto leitura = lerVersaoETabelasDoReal(operacoes, produto);
    if (!leitura) {
        return std::unexpected(leitura.error());
    }
    // k entra no evento logo depois da leitura, mesmo que as leituras seguintes recusem (6c4, "as lidas").
    evento.versaoAnterior = leitura->versaoDoReal;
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
// troca. Com um lugar livre, a troca cabe no outro e não há instante a ler. O lugar sai para o plano (NL-3.1d, 6c1, C4).
Passo<sql::LugarAnterior> conferirLugares(OperacoesDaMigracao& operacoes, const CatalogoDeCopia& produto, const EstadoDeAntes& antes)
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
    return *proxima;
}

// Passo 5b (DA-3.1d.16): o anterior conhecido de cada lugar ocupado, a união das duas listas. Cada conjunto é conferido
// contra o banco pela Foundation; um conjunto que não bate é copia.estrutura_divergente, como veio.
Passo<std::vector<QByteArray>> anteriorConhecidoDosOcupados(const CatalogoDeCopia& produto, const EstadoDeAntes& antes,
                                                            const QByteArray& banco)
{
    const std::vector<sql::EntradaCatalogo> entradas = entradasDoCatalogo(produto);
    std::vector<QByteArray> uniao;
    const auto doLugar = [&](SituacaoDoLugar situacao, const std::optional<MarcaDoAnterior>& marca,
                             sql::LugarAnterior lugar) -> Passo<void> {
        if (situacao == SituacaoDoLugar::Livre) {
            return {};
        }
        if (!marca || !marca->dona || !marca->versaoAnterior) {
            return std::unexpected(recusaDe(erroDaMigracao("migracao.estado_inconsistente",
                                                           "o estado do banco não corresponde a nenhum ponto da migração; nada foi apagado")));
        }
        const auto conjunto = sql::conjuntoDoAnteriorConhecido(*marca->dona, banco, *marca->versaoAnterior, lugar,
                                                               antes.tabelasDoReal, entradas);
        if (!conjunto) {
            return std::unexpected(recusaDe(conjunto.error()));
        }
        uniao.insert(uniao.end(), conjunto->begin(), conjunto->end());
        return {};
    };
    const auto primeiro = doLugar(antes.estado.primeiro, antes.marcaPrimeiro, sql::LugarAnterior::Primeiro);
    if (!primeiro) {
        return std::unexpected(primeiro.error());
    }
    const auto segundo = doLugar(antes.estado.segundo, antes.marcaSegundo, sql::LugarAnterior::Segundo);
    if (!segundo) {
        return std::unexpected(segundo.error());
    }
    return uniao;
}

// Passo 5c (NL-3.1d, 6b2, DA-3.1d.6; 6c1, DA-3.1d.7): o plano de preservação do par (k, N) e o literal do RENAME do par nos
// dois bancos de trabalho, antes de qualquer P1, arquivo ou DDL. A Foundation recusa a mudança que não se preserva
// (migracao.mudanca_nao_suportada), o catálogo que não confere (copia.catalogo_invalido) e o par sem literal
// (copia.par_fora_do_catalogo).
Passo<PlanoDaMigracao> planoDaMigracao(const CatalogoDeCopia& produto, int versaoK, const CatalogoDeCopia& catalogoK,
                                       sql::LugarAnterior lugar)
{
    const int versaoN = static_cast<int>(produto.migracoes.size());
    auto catalogoN = catalogoDeCopiaDaVersao(produto, versaoN);
    if (!catalogoN) {
        return std::unexpected(recusaDe(catalogoN.error()));
    }
    const nl::foundation::sql::ParVersoes par{versaoK, versaoN};
    const std::vector<sql::EntradaCatalogo> entradas = entradasDoCatalogo(produto);
    auto regras = sql::planoDePreservacao(entradas, par, produto.padroesDasColunasNovas);
    if (!regras) {
        return std::unexpected(recusaDe(regras.error()));
    }
    auto primeiro = sql::literalDaTroca(produto.trocas, par, lugar, sql::BancoDeTrabalho::Primeiro);
    if (!primeiro) {
        return std::unexpected(recusaDe(primeiro.error()));
    }
    auto segundo = sql::literalDaTroca(produto.trocas, par, lugar, sql::BancoDeTrabalho::Segundo);
    if (!segundo) {
        return std::unexpected(recusaDe(segundo.error()));
    }
    return PlanoDaMigracao{par,
                           std::move(*regras),
                           catalogoK,
                           std::move(*catalogoN),
                           lugar,
                           std::move(*primeiro),
                           std::move(*segundo)};
}

// Átomo de P1 (6a4): a geração do catálogo de k, com o ponto P1 antes da chamada.
Passo<CopiaGerada> gerarCopiaDeK(OperacoesDaMigracao& operacoes, const CatalogoDeCopia& catalogoK,
                                 ObservadorDaMigracao& observador)
{
    observador.chegou(PontoDaMigracao::P1);
    OperacoesDaGeracao geracao{operacoes.tempo, operacoes.conexao, operacoes.origem, operacoes.arquivos};
    auto copia = gerarCopia(geracao, catalogoK);
    if (!copia) {
        return std::unexpected(recusaDe(copia.error()));
    }
    return std::move(*copia);
}

// Átomo do corpo da prova (6a4): confere a restauração, marca P3 e confere o real em uso (passo 8).
Resultado<void> provaEConferenciaAoVivo(BancoDeTrabalho& banco, OperacoesDaConferencia& conferencia,
                                        OperacoesDaMigracao& operacoes, const CatalogoDeCopia& catalogoK,
                                        const CopiaGerada& copia, ObservadorDaMigracao& observador)
{
    if (auto conferida = conferir(banco, conferencia, catalogoK, copia); !conferida) {
        return std::unexpected(conferida.error());
    }
    observador.chegou(PontoDaMigracao::P3);
    return conferirAoVivo(banco, operacoes.origem, operacoes.conexao, operacoes.consulta, catalogoK);
}

// Átomo do passo 9 (6b2): o P4 e a migração do temporário para N (migrarAsPrimeiras(N)). Nada além disso.
Resultado<void> migracaoDoTemporario(BancoDeTrabalho& banco, OperacoesDaMigracao& operacoes, const PlanoDaMigracao& plano,
                                     ObservadorDaMigracao& observador)
{
    observador.chegou(PontoDaMigracao::P4);
    return migrarTemporarioParaN(banco, operacoes.ddl, static_cast<std::size_t>(plano.par.versaoNova));
}

// Átomo do passo 10 (6b2): o P5 e a conferência da preservação, numa leitura consistente nova. Nada além disso.
Resultado<void> preservacaoDoTemporario(BancoDeTrabalho& banco, OperacoesDaMigracao& operacoes, const PlanoDaMigracao& plano,
                                        ObservadorDaMigracao& observador)
{
    observador.chegou(PontoDaMigracao::P5);
    return conferirPreservacao(banco, operacoes.origem, operacoes.consulta, plano);
}

// Corpo de comBancoDeTrabalho (6b2, 6c2 e 6c3): a prova e a C1 (P3), o passo 9, o passo 10, a pré-troca (passo 11) e a troca
// com a pós-troca (passos 12 a 14). O primeiro erro sai na hora.
Resultado<ResultadoDaMigracao> corpoDoTemporario(BancoDeTrabalho& banco, OperacoesDaMigracao& operacoes,
                                                 OperacoesDaConferencia& conferencia, const CatalogoDeCopia& catalogoK,
                                                 const CopiaGerada& copia, const PlanoDaMigracao& plano,
                                                 ObservadorDaMigracao& observador, const DadosDoPasso2& passo2)
{
    if (auto provada = provaEConferenciaAoVivo(banco, conferencia, operacoes, catalogoK, copia, observador); !provada) {
        return std::unexpected(provada.error());
    }
    if (auto migrada = migracaoDoTemporario(banco, operacoes, plano, observador); !migrada) {
        return std::unexpected(migrada.error());
    }
    if (auto preservada = preservacaoDoTemporario(banco, operacoes, plano, observador); !preservada) {
        return std::unexpected(preservada.error());
    }
    if (auto preTrocada = preTroca(operacoes, banco, copia, plano, passo2.banco, passo2.produto); !preTrocada) {
        return std::unexpected(preTrocada.error());
    }
    return trocaEPosTroca(banco, operacoes, plano, passo2, passo2.produto, observador);
}

// Passo 2 (6a4) com o corpo do temporário (6b2): restaura, roda o corpo e descarta o temporário em todo caminho.
Passo<ResultadoDaMigracao> provarEConferirAoVivo(OperacoesDaMigracao& operacoes, const CatalogoDeCopia& catalogoK,
                                                 const CopiaGerada& copia, const PlanoDaMigracao& plano, const DadosDoPasso2& passo2,
                                                 ObservadorDaMigracao& observador)
{
    observador.chegou(PontoDaMigracao::P2);
    OperacoesDaRestauracao restauracao{operacoes.tempo, operacoes.conexao, operacoes.consulta, operacoes.ddl,
                                       operacoes.arquivos};
    OperacoesDaConferencia conferencia{operacoes.origem, operacoes.consulta, operacoes.arquivos};
    // O corpo guarda o resultado da troca; o comBancoDeTrabalho só devolve sucesso depois que o corpo rodou.
    std::optional<ResultadoDaMigracao> resultado;
    const auto provada = comBancoDeTrabalho(restauracao, catalogoK, copia, [&](BancoDeTrabalho& banco) -> Resultado<void> {
        auto fim = corpoDoTemporario(banco, operacoes, conferencia, catalogoK, copia, plano, observador, passo2);
        if (!fim) {
            return std::unexpected(fim.error());
        }
        resultado = *fim;
        return {};
    });
    if (!provada) {
        // Descarte que falha depois do resultado gravado (NL-3.1d, 6c3c): o desfecho não cai; o temporário que sobra fica para a
        // abertura seguinte (DA-3.1d.11). Só esse erro, e só com resultado: antes da pós-troca, o erro segue como hoje.
        if (resultado && provada.error().codigo() == "copia.descarte_incompleto") {
            return *resultado;
        }
        return std::unexpected(recusaDe(provada.error()));
    }
    if (!resultado) {
        return std::unexpected(recusaDe(erroDaMigracao("migracao.resultado_invalido", "a troca não devolveu resultado")));
    }
    return *resultado;
}

// Passos 6 a 8 (NL-3.1d, 6a4): encadeia a geração (P1) e a prova com a conferência ao vivo (P2, P3 e passo 8). As travas
// saem em migrarBanco; o temporário sai dentro de provarEConferirAoVivo.
Passo<ResultadoDaMigracao> copiarERestaurar(OperacoesDaMigracao& operacoes, const CatalogoDeCopia& catalogoK,
                                            const PlanoDaMigracao& plano, const DadosDoPasso2& passo2, ObservadorDaMigracao& observador,
                                            EventoDaMigracao& evento)
{
    auto copia = gerarCopiaDeK(operacoes, catalogoK, observador);
    if (!copia) {
        return std::unexpected(copia.error());
    }
    // Tabelas do catálogo de k e tamanho da cópia entram no evento só depois da cópia (6c4, DA-3.1d.15).
    evento.tabelas = static_cast<qint64>(catalogoK.tabelas.size());
    evento.tamanhoBytes = copia->tamanho;
    return provarEConferirAoVivo(operacoes, catalogoK, *copia, plano, passo2, observador);
}

// Passos 4 a 14 da ordem: decisão de nada a migrar, lugares, catálogo da versão k, anterior conhecido, plano (5c), a cópia
// até a C1, a migração para N (9), a preservação (10), a pré-troca (11), a troca (12) e a pós-troca (13 e 14).
Passo<ResultadoDaMigracao> passosDeEstado(OperacoesDaMigracao& operacoes, const DadosDoPasso2& passo2,
                                          ObservadorDaMigracao& observador, EventoDaMigracao& evento)
{
    const CatalogoDeCopia& produto = passo2.produto;
    const QByteArray& banco = passo2.banco;
    const auto antes = lerEstadoDeAntes(operacoes, produto, banco, evento);
    if (!antes) {
        return std::unexpected(antes.error());
    }
    if (!antes->estado.precisaMigrar) {
        return ResultadoDaMigracao::NadaAMigrar;
    }
    const auto lugar = conferirLugares(operacoes, produto, *antes);
    if (!lugar) {
        return std::unexpected(lugar.error());
    }
    auto catalogoK = catalogoDeCopiaDaVersao(produto, antes->versaoDoReal);
    if (!catalogoK) {
        return std::unexpected(recusaDe(catalogoK.error()));
    }
    const auto anterior = anteriorConhecidoDosOcupados(produto, *antes, banco);
    if (!anterior) {
        return std::unexpected(anterior.error());
    }
    catalogoK->anteriorConhecido = *anterior;
    const auto plano = planoDaMigracao(produto, antes->versaoDoReal, *catalogoK, *lugar);
    if (!plano) {
        return std::unexpected(plano.error());
    }
    evento.versaoNova = plano->par.versaoNova;
    const auto copiado = copiarERestaurar(operacoes, *catalogoK, *plano, passo2, observador, evento);
    if (!copiado) {
        return std::unexpected(copiado.error());
    }
    return *copiado;
}

// Evento do desfecho (NL-3.1d, 6c4, DA-3.1d.15), pura. Sucesso `Migrado` vira `migracao.fim` sem código; o aviso
// `MigradoComAnteriorRetido` vira `migracao.fim` com `migracao.anterior_divergente`; `NadaAMigrar` não registra; recusa vira
// `migracao.recusa` com o código dela. Quem chama só registra o evento depois das travas.
std::optional<EventoDaMigracao> eventoDoDesfecho(EventoDaMigracao evento,
                                                 const std::expected<ResultadoDaMigracao, RecusaDaMigracao>& desfecho)
{
    if (!desfecho) {
        evento.tipo = TipoDoEvento::Recusa;
        evento.codigo = QByteArray::fromStdString(desfecho.error().erro.codigo());
        return evento;
    }
    switch (*desfecho) {
    case ResultadoDaMigracao::NadaAMigrar:
        return std::nullopt;
    case ResultadoDaMigracao::Migrado:
        evento.tipo = TipoDoEvento::Fim;
        return evento;
    case ResultadoDaMigracao::MigradoComAnteriorRetido:
        evento.tipo = TipoDoEvento::Fim;
        evento.codigo = QByteArray("migracao.anterior_divergente");
        return evento;
    }
    return std::nullopt;  // falha fechada: resultado desconhecido não registra evento
}

} // namespace

std::expected<ResultadoDaMigracao, RecusaDaMigracao> migrarBanco(OperacoesDaMigracao& operacoes,
                                                                 const CatalogoDeCopia& produto,
                                                                 std::optional<ConfirmacaoDaMigracao> confirmacao,
                                                                 ObservadorDaMigracao& observador)
{
    // Relógio do evento (6c4): a leitura inicial; a final sai depois da soltura, e a diferença é a duração.
    const std::int64_t inicioMs = operacoes.relogio.agoraMs();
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
    // Dados do passo 2 (produto e banco visto) que a pré-troca confere, sem I/O (6c2b).
    const DadosDoPasso2 passo2{produto, *banco};
    // Passo 3: a base, depois a migração em curso. Se a segunda falha, a base sai e o erro dela é o devolvido.
    const auto base = operacoes.conexao.travar(Trava::BaseDoMigrador);
    if (!base) {
        return std::unexpected(recusaDe(base.error()));
    }
    const auto migrando = travarMigracao(operacoes);
    if (!migrando) {
        static_cast<void>(operacoes.conexao.destravar(Trava::BaseDoMigrador));
        return std::unexpected(recusaDe(migrando.error()));
    }
    // Depois das travas há evento (6c4): a recusa antes delas, acima, não registra nada. Exceção não registra.
    EventoDaMigracao evento{TipoDoEvento::Recusa, QByteArray{}};
    // Só os passos ficam no try: a exceção deles solta as duas travas antes de sair (T3). A soltura normal vem depois.
    std::optional<Passo<ResultadoDaMigracao>> resultado;
    try {
        resultado.emplace(passosDeEstado(operacoes, passo2, observador, evento));
    } catch (...) {
        soltarTravasNaExcecao(operacoes);
        throw;
    }
    // As duas travas saem em todo caminho. Erro primário não se troca por erro de soltura (regra do 5b).
    const auto soltura = soltarTravas(operacoes);
    Passo<ResultadoDaMigracao> desfecho = *resultado;
    if (desfecho && !soltura) {
        desfecho = std::unexpected(recusaDe(soltura.error()));
    }
    evento.duracaoMs = operacoes.relogio.agoraMs() - inicioMs;
    if (const std::optional<EventoDaMigracao> registrado = eventoDoDesfecho(evento, desfecho)) {
        operacoes.registro.registrar(*registrado);
    }
    return desfecho;
}

} // namespace nl::mid::persistencia
