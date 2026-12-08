// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Retenção na abertura (NL-3.1d, passo 7b, ordem seção 3.2 e emendas 3.5 e 3.6). Átomos na ordem do fluxo: a base, a leitura do
// estado, a pós-troca refeita antes de tudo, a decisão de cada lugar, a limpeza do anterior (pré-voo, dados, R e marca) com a
// guarda antes de cada DROP e do R. Sem limpeza fora da abertura, sem remoção de cópia (é a 7c).

#include "nl/mid/persistencia/migracao_banco.h"

#include "entrada_do_estado.h"
#include "estado_migracao.h"
#include "leitura_do_estado.h"
#include "retencao.h"
#include "trava_da_migracao.h"
#include "troca_do_banco.h"

#include <nl/base/erro.h>
#include <nl/foundation/sql/copia_catalogo.h>

#include <QByteArray>
#include <QByteArrayView>

#include <algorithm>
#include <cstddef>
#include <expected>
#include <optional>
#include <vector>

namespace nl::mid::persistencia {

namespace sql = nl::foundation::sql;

namespace {

using nl::base::Erro;

// Textos fixos (NF-18): sem nome, caminho, instante ou valor. Os de trava e banco são os da limpeza (emenda 3.6).
Erro erroTravaPerdidaNaLimpeza()
{
    return Erro{"migracao.trava_perdida", std::nullopt,
                "a abertura perdeu a trava do banco durante a limpeza do original guardado; nada mais foi apagado"};
}

Erro erroBancoTrocadoNaLimpeza()
{
    return Erro{"migracao.banco_trocado", std::nullopt,
                "a conexão mudou de banco durante a limpeza do original guardado; nada mais foi apagado"};
}

Erro estadoInconsistente()
{
    return Erro{"migracao.estado_inconsistente", std::nullopt,
                "o estado do banco não corresponde a nenhum ponto da migração; nada foi apagado"};
}

// Gêmea de conferirBancoDoReal (pre_troca.cpp, L-17): o banco da conexão tem de ser o da marca dona. Textos próprios da limpeza,
// e a comparação é a mesma; uma correção numa tem de ir à outra.
Resultado<void> bancoDaConexaoIgualADona(OperacoesDaMigracao& operacoes, const QByteArray& dona)
{
    const auto banco = operacoes.conexao.bancoDaConexaoReal();
    if (!banco) {
        return std::unexpected(banco.error());
    }
    if (*banco != dona) {
        return std::unexpected(erroBancoTrocadoNaLimpeza());
    }
    return {};
}

// Guarda antes de cada DROP e do R (S1, S2, E2): a base ainda é nossa e o banco da conexão ainda é o da marca.
Resultado<void> conferirAntesDoDrop(OperacoesDaMigracao& operacoes, const QByteArray& dona)
{
    const auto possui = operacoes.posse.possuiABase();
    if (!possui) {
        return std::unexpected(possui.error());
    }
    if (!*possui) {
        return std::unexpected(erroTravaPerdidaNaLimpeza());
    }
    return bancoDaConexaoIgualADona(operacoes, dona);
}

// Nome da tabela do literal `DROP TABLE <tabela>` (emenda 3.2, átomo 13). Texto fora dessa forma é catálogo inválido.
Resultado<QByteArray> tabelaDoLiteral(const sql::Ddl& apagar)
{
    constexpr QByteArrayView prefixo("DROP TABLE ");
    const QByteArrayView texto = apagar.texto();
    if (!texto.startsWith(prefixo)) {
        return std::unexpected(Erro{"copia.catalogo_invalido", std::nullopt,
                                    "catálogo de cópia inválido, fora de uma regra de faixa ou de literal"});
    }
    return texto.mid(prefixo.size()).toByteArray();
}

// Pós-troca sem resultado, refeita antes de tudo (P7, E4). Só com o real na versão nova da marca e no N do binário (decisão 7).
// Plano, conferência e gravação; soma em resultadosGravados e, se Retido, em retidos.
Resultado<void> refazerPosTroca(OperacoesDaMigracao& operacoes, const CatalogoDeCopia& produto, const EstadoDeAntes& antes,
                                sql::LugarAnterior lugar, const std::optional<MarcaDoAnterior>& marca, ResumoDaRetencao& resumo)
{
    if (!marca || !marca->versaoAnterior || !marca->versaoNova) {
        return std::unexpected(estadoInconsistente());
    }
    const int versaoN = static_cast<int>(produto.migracoes.size());
    if (*marca->versaoNova != antes.versaoDoReal || antes.versaoDoReal != versaoN) {
        return {};
    }
    const int k = *marca->versaoAnterior;
    auto catalogoK = catalogoDeCopiaDaVersao(produto, k);
    if (!catalogoK) {
        return std::unexpected(catalogoK.error());
    }
    auto plano = planoDaMigracao(produto, k, *catalogoK, lugar);
    if (!plano) {
        return std::unexpected(plano.error().erro);
    }
    auto resultado = conferenciaPosTroca(operacoes.origem, *plano, produto);
    if (!resultado) {
        return std::unexpected(resultado.error());
    }
    auto gravado = registrarResultadoPosTroca(operacoes.trocaNoReal, lugar, *resultado);
    if (!gravado) {
        return std::unexpected(gravado.error());
    }
    resumo.resultadosGravados += 1;
    if (*gravado == ResultadoDaMigracao::MigradoComAnteriorRetido) {
        resumo.retidos += 1;
    }
    return {};
}

// Cópia citada pela marca: sem R, ou com R (morte depois do R). Achada, conferida (S5). Sem nenhuma, ou insegura: nullopt.
struct CopiaAchada {
    QByteArray nome;
    bool comR = false;
};

Resultado<std::optional<CopiaAchada>> preVooDaCopia(OperacoesDaMigracao& operacoes, const QByteArray& citado)
{
    auto nomes = operacoes.retencao.listarCopias();
    if (!nomes) {
        return std::unexpected(nomes.error());
    }
    std::optional<CopiaAchada> achada;
    for (const QByteArray& nome : *nomes) {
        if (nome == citado) {
            achada = CopiaAchada{nome, false};
            break;
        }
    }
    const auto lidoCitado = lerNomeDaCopia(citado);
    if (!achada && lidoCitado) {
        // O nome com R é o do padrão sem o .nlcopia, mais "-R", mais o instante: mesma geração, com saída.
        const QByteArray prefixo = citado.chopped(QByteArray(".nlcopia").size()) + QByteArray("-R");
        for (const QByteArray& nome : *nomes) {
            const auto lido = lerNomeDaCopia(nome);
            if (nome.startsWith(prefixo) && lido && lido->saidaDoAnterior && lido->geracao == lidoCitado->geracao) {
                achada = CopiaAchada{nome, true};
                break;
            }
        }
    }
    if (!achada) {
        return std::optional<CopiaAchada>{};
    }
    auto conferida = operacoes.retencao.conferirCopia(achada->nome);
    if (!conferida) {
        if (conferida.error().codigo() == "copia.arquivo_inseguro") {
            return std::optional<CopiaAchada>{};
        }
        return std::unexpected(conferida.error());
    }
    return achada;
}

// DROP de dados do anterior: cada tabela do literal, na ordem do registro, só se estava no real lido no passo 2. Guarda antes de
// cada DROP. O observador recebe P8 depois do primeiro DROP (o passo 9 mata ali).
Resultado<void> apagarDadosDoAnterior(OperacoesDaMigracao& operacoes, const EstadoDeAntes& antes, const CatalogoDeCopia& produto,
                                      sql::LugarAnterior lugar, int k, const QByteArray& dona, ObservadorDaMigracao& observador)
{
    const auto literais = sql::literaisDoDropDoAnterior(produto.dropsDoAnterior, k, lugar);
    if (!literais) {
        return std::unexpected(literais.error());
    }
    if (literais->empty()) {
        return std::unexpected(estadoInconsistente());
    }
    bool primeiroFeito = false;
    for (std::size_t i = 0; i + 1 < literais->size(); ++i) {
        const sql::Ddl& apagar = (*literais)[i];
        auto tabela = tabelaDoLiteral(apagar);
        if (!tabela) {
            return std::unexpected(tabela.error());
        }
        if (std::find(antes.tabelasDoReal.begin(), antes.tabelasDoReal.end(), *tabela) == antes.tabelasDoReal.end()) {
            continue;
        }
        if (auto guardado = conferirAntesDoDrop(operacoes, dona); !guardado) {
            return std::unexpected(guardado.error());
        }
        if (auto apagado = operacoes.limpeza.apagarDoAnterior(apagar, lugar, k); !apagado) {
            return std::unexpected(apagado.error());
        }
        if (!primeiroFeito) {
            primeiroFeito = true;
            observador.chegou(PontoDaMigracao::P8);
        }
    }
    return {};
}

// R da cópia achada sem R, com o relógio local (ressalva d do Narciso: só para o arquivo). Guarda antes do R.
Resultado<void> renomearCopiaDoAnterior(OperacoesDaMigracao& operacoes, const CopiaAchada& achada, const QByteArray& dona,
                                        ResumoDaRetencao& resumo)
{
    if (achada.comR) {
        return {};
    }
    if (auto guardado = conferirAntesDoDrop(operacoes, dona); !guardado) {
        return std::unexpected(guardado.error());
    }
    auto novo = operacoes.retencao.renomearComR(achada.nome, operacoes.tempo.agora());
    if (!novo) {
        return std::unexpected(novo.error());
    }
    resumo.copiasRenomeadas += 1;
    return {};
}

// DROP da marca, por último: o literal do registro é o último da lista. Guarda antes do DROP.
Resultado<void> apagarMarcaDoAnterior(OperacoesDaMigracao& operacoes, const CatalogoDeCopia& produto, sql::LugarAnterior lugar,
                                      int k, const QByteArray& dona)
{
    const auto literais = sql::literaisDoDropDoAnterior(produto.dropsDoAnterior, k, lugar);
    if (!literais) {
        return std::unexpected(literais.error());
    }
    if (literais->empty()) {
        return std::unexpected(estadoInconsistente());
    }
    if (auto guardado = conferirAntesDoDrop(operacoes, dona); !guardado) {
        return std::unexpected(guardado.error());
    }
    return operacoes.limpeza.apagarDoAnterior(literais->back(), lugar, k);
}

// Limpeza de um lugar (NL-3.1d, 7b, átomo 8): pré-voo da cópia; sem ela, o lugar fica (S5); senão dados, R e marca.
Resultado<void> limparAnterior(OperacoesDaMigracao& operacoes, const EstadoDeAntes& antes, const CatalogoDeCopia& produto,
                               sql::LugarAnterior lugar, const MarcaDoAnterior& marca, ObservadorDaMigracao& observador,
                               ResumoDaRetencao& resumo)
{
    if (!marca.dona || !marca.versaoAnterior || !marca.nomeDaCopia) {
        return std::unexpected(estadoInconsistente());
    }
    const QByteArray& dona = *marca.dona;
    const int k = *marca.versaoAnterior;
    auto achada = preVooDaCopia(operacoes, *marca.nomeDaCopia);
    if (!achada) {
        return std::unexpected(achada.error());
    }
    if (!*achada) {
        resumo.anterioresSemCopia += 1;
        return {};
    }
    if (auto dados = apagarDadosDoAnterior(operacoes, antes, produto, lugar, k, dona, observador); !dados) {
        return std::unexpected(dados.error());
    }
    if (auto renomeada = renomearCopiaDoAnterior(operacoes, **achada, dona, resumo); !renomeada) {
        return std::unexpected(renomeada.error());
    }
    if (auto apagada = apagarMarcaDoAnterior(operacoes, produto, lugar, k, dona); !apagada) {
        return std::unexpected(apagada.error());
    }
    resumo.anterioresApagados += 1;
    return {};
}

// Decisão de um lugar com a situação lida no passo 2 (átomo 5). Livre e AConferir: nada, a fase 1 já tratou.
Resultado<void> decidirLugar(OperacoesDaMigracao& operacoes, const CatalogoDeCopia& produto, const EstadoDeAntes& antes,
                             SituacaoDoLugar situacao, sql::LugarAnterior lugar, const std::optional<MarcaDoAnterior>& marca,
                             bool cifrada, EstadoDosCofres cofres, const std::optional<InstanteDoServidor>& agora,
                             ObservadorDaMigracao& observador, ResumoDaRetencao& resumo)
{
    switch (situacao) {
    case SituacaoDoLugar::Livre:
    case SituacaoDoLugar::AConferir:
        return {};
    case SituacaoDoLugar::Guardado: {
        if (!marca || !marca->troca || !agora) {
            return std::unexpected(estadoInconsistente());
        }
        const PrazoDoAnterior prazo = prazoDoAnterior(*marca->troca, marca->resultado, cifrada, cofres, *agora);
        if (!prazo.sai) {
            return {};
        }
        return limparAnterior(operacoes, antes, produto, lugar, *marca, observador, resumo);
    }
    case SituacaoDoLugar::Retido:
        resumo.retidos += 1;
        return {};
    case SituacaoDoLugar::LimpezaInterrompida:
        if (!marca) {
            return std::unexpected(estadoInconsistente());
        }
        return limparAnterior(operacoes, antes, produto, lugar, *marca, observador, resumo);
    }
    return std::unexpected(estadoInconsistente());
}

// Corpo da retenção, sem a base: leitura, fase 1 e fase 2 (átomos 2 a 5).
Resultado<ResumoDaRetencao> corpoDaRetencao(OperacoesDaMigracao& operacoes, const CatalogoDeCopia& produto,
                                            ObservadorDaMigracao& observador)
{
    ResumoDaRetencao resumo;
    const auto banco = operacoes.conexao.bancoDaConexaoReal();
    if (!banco) {
        return std::unexpected(banco.error());
    }
    EventoDaMigracao eventoLocal{TipoDoEvento::Recusa, QByteArray{}};
    const auto antes = lerEstadoDeAntes(operacoes, produto, *banco, eventoLocal);
    if (!antes) {
        return std::unexpected(antes.error().erro);
    }
    const EstadoDeAntes& estado = *antes;
    std::optional<InstanteDoServidor> agora;
    const bool algumOcupado =
        estado.estado.primeiro != SituacaoDoLugar::Livre || estado.estado.segundo != SituacaoDoLugar::Livre;
    if (algumOcupado) {
        const auto lido = operacoes.estado.agoraDoServidor();
        if (!lido) {
            return std::unexpected(lido.error());
        }
        agora = InstanteDoServidor{*lido};
    }
    // Fase 1: a pós-troca sem resultado é refeita antes de tudo (P7, E4), primeiro e depois segundo.
    if (estado.estado.primeiro == SituacaoDoLugar::AConferir) {
        if (auto refeita = refazerPosTroca(operacoes, produto, estado, sql::LugarAnterior::Primeiro, estado.marcaPrimeiro, resumo);
            !refeita) {
            return std::unexpected(refeita.error());
        }
    }
    if (estado.estado.segundo == SituacaoDoLugar::AConferir) {
        if (auto refeita = refazerPosTroca(operacoes, produto, estado, sql::LugarAnterior::Segundo, estado.marcaSegundo, resumo);
            !refeita) {
            return std::unexpected(refeita.error());
        }
    }
    // Fase 2: cifrada que sai por lugar, cofres uma vez, e a decisão com as situações lidas no passo 2 (sem reler).
    const bool cifradaPrimeiro = cifradaSaiDaMarca(produto, estado.marcaPrimeiro, estado.versaoDoReal);
    const bool cifradaSegundo = cifradaSaiDaMarca(produto, estado.marcaSegundo, estado.versaoDoReal);
    const auto cofres = estadoDosCofres(operacoes.cofres, cifradaPrimeiro || cifradaSegundo);
    if (!cofres) {
        return std::unexpected(cofres.error());
    }
    if (auto primeiro = decidirLugar(operacoes, produto, estado, estado.estado.primeiro, sql::LugarAnterior::Primeiro,
                                     estado.marcaPrimeiro, cifradaPrimeiro, *cofres, agora, observador, resumo);
        !primeiro) {
        return std::unexpected(primeiro.error());
    }
    if (auto segundo = decidirLugar(operacoes, produto, estado, estado.estado.segundo, sql::LugarAnterior::Segundo,
                                    estado.marcaSegundo, cifradaSegundo, *cofres, agora, observador, resumo);
        !segundo) {
        return std::unexpected(segundo.error());
    }
    return resumo;
}

} // namespace

std::expected<ResumoDaRetencao, nl::base::Erro> retencaoNaAbertura(OperacoesDaMigracao& operacoes, const CatalogoDeCopia& produto,
                                                                   ObservadorDaMigracao& observador)
{
    // Átomo 1: só a base, e ela sai em todo caminho, inclusive com exceção (T3).
    if (auto base = operacoes.conexao.travar(Trava::BaseDoMigrador); !base) {
        return std::unexpected(base.error());
    }
    std::expected<ResumoDaRetencao, Erro> corpo{ResumoDaRetencao{}};
    try {
        corpo = corpoDaRetencao(operacoes, produto, observador);
    } catch (...) {
        soltarTravaNaExcecao(operacoes.conexao, Trava::BaseDoMigrador);
        throw;
    }
    const auto soltura = operacoes.conexao.destravar(Trava::BaseDoMigrador);
    if (!corpo) {
        return std::unexpected(corpo.error());
    }
    if (!soltura) {
        return std::unexpected(soltura.error());
    }
    return *corpo;
}

} // namespace nl::mid::persistencia
