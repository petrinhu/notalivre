// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Troca e pós-troca (NL-3.1d, 6c3). Átomos (NF-32): estadoDaTroca, trocar, depoisDoErroDaTroca, conferirTrocaFeita,
// conferenciaPosTroca e registrarResultadoPosTroca; trocaEPosTroca só encadeia. avisoDaMigracao é o aviso da decisão 9.

#include "troca_do_banco.h"

#include "adaptadores_copia.h"
#include "retencao.h"

#include <nl/foundation/sql/copia_catalogo.h>

#include <algorithm>
#include <optional>
#include <utility>

namespace nl::mid::persistencia {

namespace sql = nl::foundation::sql;

namespace {

nl::base::Erro erroParDaTroca()
{
    return nl::base::Erro{"copia.par_fora_do_catalogo", std::nullopt, "o catálogo não declara a troca deste par; nada foi trocado"};
}

nl::base::Erro erroTrocaDivergente()
{
    return nl::base::Erro{"migracao.troca_divergente", std::nullopt, "o banco não ficou na versão nova depois da troca; nada foi apagado"};
}

nl::base::Erro erroTrocaIncerta()
{
    return nl::base::Erro{"migracao.troca_incerta", std::nullopt,
                          "não foi possível confirmar se a troca aconteceu; a próxima abertura confere o banco antes de tudo"};
}

nl::base::Erro erroResultadoInvalido()
{
    return nl::base::Erro{"migracao.resultado_invalido", std::nullopt, "a conferência pós-troca não tem resultado para gravar"};
}

// Estado do lugar depois da troca: Feita (versão N com a marca do lugar), NaoFeita (versão k sem a marca), Divergente.
enum class EstadoDaTroca { Feita, NaoFeita, Divergente };

// Verdadeiro se o banco tem a tabela-marca do lugar (nl_ant_marca ou nl_ant2_marca).
bool temMarcaDoLugar(const sql::BancoDescrito& banco, sql::LugarAnterior lugar)
{
    const QByteArray marca = lugar == sql::LugarAnterior::Primeiro ? QByteArray(NL_PREFIXO_DO_ANTERIOR "marca")
                                                                   : QByteArray(NL_PREFIXO_DO_ANTERIOR2 "marca");
    return std::any_of(banco.tabelas.begin(), banco.tabelas.end(),
                       [&marca](const sql::TabelaBanco& tabela) { return tabela.nome == marca; });
}

// Só leitura: a versão pelas migrações do real e a marca do lugar pelas tabelas (uma releitura, L-17).
Resultado<EstadoDaTroca> estadoDaTroca(OperacoesDaMigracao& operacoes, const PlanoDaMigracao& plano,
                                       const CatalogoDeCopia& produto)
{
    auto linhas = operacoes.origem.lerMigracoesOrigem();
    if (!linhas) {
        return std::unexpected(linhas.error());
    }
    auto migracoes = sql::migracoesDoBanco(*linhas, produto.migracoes);
    if (!migracoes) {
        return std::unexpected(migracoes.error());
    }
    auto descrito = operacoes.origem.descreverOrigem();
    if (!descrito) {
        return std::unexpected(descrito.error());
    }
    const bool marca = temMarcaDoLugar(*descrito, plano.lugar);
    const int versao = static_cast<int>(migracoes->size());
    if (versao == plano.par.versaoNova && marca) {
        return EstadoDaTroca::Feita;
    }
    if (versao == plano.par.versaoAnterior && !marca) {
        return EstadoDaTroca::NaoFeita;
    }
    return EstadoDaTroca::Divergente;
}

// Erro do RENAME: relê o estado. NaoFeita devolve o erro como veio; Feita (a troca aconteceu antes do erro) segue para P7;
// Divergente e releitura que falha têm código próprio. A abertura seguinte decide pelo estado (DA-3.1d.11).
Resultado<void> depoisDoErroDaTroca(OperacoesDaMigracao& operacoes, const PlanoDaMigracao& plano, const CatalogoDeCopia& produto,
                                    ObservadorDaMigracao& observador, const nl::base::Erro& erro)
{
    auto estado = estadoDaTroca(operacoes, plano, produto);
    if (!estado) {
        return std::unexpected(erroTrocaIncerta());
    }
    switch (*estado) {
    case EstadoDaTroca::NaoFeita:
        return std::unexpected(erro);
    case EstadoDaTroca::Feita:
        observador.chegou(PontoDaMigracao::P7);
        return {};
    case EstadoDaTroca::Divergente:
        return std::unexpected(erroTrocaDivergente());
    }
    return std::unexpected(erro);
}

// Passo 12: a conferência de antes do RENAME, P6, o RENAME com o literal do par e P7 se ele aprovou. Nada mais.
Resultado<void> trocar(BancoDeTrabalho& banco, OperacoesDaMigracao& operacoes, const PlanoDaMigracao& plano,
                       const DadosDoPasso2& passo2, const CatalogoDeCopia& produto, ObservadorDaMigracao& observador)
{
    if (auto antes = conferenciaDeAntesDoRename(operacoes, banco, passo2, plano.par.versaoAnterior, produto); !antes) {
        return std::unexpected(antes.error());
    }
    observador.chegou(PontoDaMigracao::P6);
    const std::optional<sql::Ddl>& renomear =
        banco.reservado() == sql::BancoDeTrabalho::Primeiro ? plano.renomearNoPrimeiro : plano.renomearNoSegundo;
    if (!renomear) {
        return std::unexpected(erroParDaTroca());
    }
    if (auto feita = operacoes.trocaNoReal.executarTroca(*renomear, plano.par, plano.lugar, banco.reservado()); !feita) {
        return depoisDoErroDaTroca(operacoes, plano, produto, observador, feita.error());
    }
    observador.chegou(PontoDaMigracao::P7);
    return {};
}

// Passo 12, conferência: a troca tem de ter acontecido (versão N com a marca do lugar); senão, nada é apagado.
Resultado<void> conferirTrocaFeita(OperacoesDaMigracao& operacoes, const PlanoDaMigracao& plano, const CatalogoDeCopia& produto)
{
    auto estado = estadoDaTroca(operacoes, plano, produto);
    if (!estado) {
        return std::unexpected(estado.error());
    }
    if (*estado != EstadoDaTroca::Feita) {
        return std::unexpected(erroTrocaDivergente());
    }
    return {};
}

// Passo 13 (P7): a conferência pós-troca das páginas do anterior (lado k pelo entradaNoAnterior) contra o banco em uso (N), numa
// leitura consistente nova. Divergência da preservação vira Retido; aprovada vira Aprovada; qualquer outro erro sai como veio.
Resultado<ResultadoPosTroca> conferenciaPosTroca(LeituraDaOrigem& origem, const PlanoDaMigracao& plano, const CatalogoDeCopia& produto)
{
    const LerPagina lerDoReal = [&origem](const EntradaDeCopia& entrada, const std::optional<sql::Linha>& apos) {
        return origem.lerPaginaOrigem(entrada, apos);
    };
    const EntradaDaVersao doAnterior = [&plano, &produto](const QByteArray& nome) -> Resultado<EntradaDeCopia> {
        auto deK = entradaDaVersao(plano.catalogoK, nome);
        if (!deK) {
            return std::unexpected(deK.error());
        }
        return entradaNoAnterior(*deK, plano.lugar, produto);
    };
    const EntradaDaVersao doN = [&plano](const QByteArray& nome) { return entradaDaVersao(plano.catalogoN, nome); };
    const Resultado<void> conferida = origem.leituraConsistente([&]() -> Resultado<void> {
        for (const sql::PreservacaoDaTabela& regra : plano.regras) {
            if (auto preservada = preservarTabela(lerDoReal, lerDoReal, doAnterior, doN, regra); !preservada) {
                return std::unexpected(preservada.error());
            }
        }
        return preservarNlMigracao(lerDoReal, lerDoReal, doAnterior, doN, plano.par, plano.catalogoN.migracoes);
    });
    if (!conferida) {
        if (conferida.error().codigo() == "migracao.preservacao_divergente") {
            return ResultadoPosTroca::Retido;
        }
        return std::unexpected(conferida.error());
    }
    return ResultadoPosTroca::Aprovada;
}

// Passo 14: grava o resultado na marca do anterior. Sem resultado não grava nada (a abertura seguinte refaz a conferência).
Resultado<ResultadoDaMigracao> registrarResultadoPosTroca(TrocaNoReal& frente, sql::LugarAnterior lugar, ResultadoPosTroca resultado)
{
    if (resultado == ResultadoPosTroca::SemResultado) {
        return std::unexpected(erroResultadoInvalido());
    }
    if (auto gravado = frente.gravarResultadoPosTroca(lugar, resultado); !gravado) {
        return std::unexpected(gravado.error());
    }
    if (resultado == ResultadoPosTroca::Aprovada) {
        return ResultadoDaMigracao::Migrado;
    }
    return ResultadoDaMigracao::MigradoComAnteriorRetido;
}

} // namespace

Resultado<ResultadoDaMigracao> trocaEPosTroca(BancoDeTrabalho& banco, OperacoesDaMigracao& operacoes, const PlanoDaMigracao& plano,
                                             const DadosDoPasso2& passo2, const CatalogoDeCopia& produto,
                                             ObservadorDaMigracao& observador)
{
    if (auto troca = trocar(banco, operacoes, plano, passo2, produto, observador); !troca) {
        return std::unexpected(troca.error());
    }
    if (auto feita = conferirTrocaFeita(operacoes, plano, produto); !feita) {
        return std::unexpected(feita.error());
    }
    auto resultado = conferenciaPosTroca(operacoes.origem, plano, produto);
    if (!resultado) {
        return std::unexpected(resultado.error());
    }
    return registrarResultadoPosTroca(operacoes.trocaNoReal, plano.lugar, *resultado);
}

std::optional<nl::base::Erro> avisoDaMigracao(ResultadoDaMigracao resultado)
{
    if (resultado == ResultadoDaMigracao::MigradoComAnteriorRetido) {
        return nl::base::Erro{"migracao.anterior_divergente", std::nullopt,
                              "o original guardado não confere com o banco atualizado e fica guardado sem prazo"};
    }
    return std::nullopt;
}

} // namespace nl::mid::persistencia
