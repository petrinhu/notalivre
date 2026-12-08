// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Conferência ao vivo (NL-3.1d, passo 8; ordem 5.2 e 5.5 item 2 e 4). O isolamento é conferido antes de qualquer leitura
// (D2). A estrutura passa pela função pura com o anterior conhecido. Página a página pela chave, linha a linha (D1). Nenhum
// SHA-256 entra aqui: a cópia chega como o CopiaGerada da mesma chamada. O real nunca é escrito.

#include "conferencia_ao_vivo.h"

#include "banco_temporario.h"
#include "comparacao_de_linhas.h"
#include "restauracao.h"

#include <nl/foundation/sql/copia_catalogo.h>

#include <QByteArrayView>

#include <expected>
#include <memory>
#include <optional>
#include <utility>

namespace nl::mid::persistencia {

namespace sql = nl::foundation::sql;

namespace {

// Divergência do real em uso contra a cópia (D1). Código e texto fixos (NF-18): sem nome, valor ou caminho.
nl::base::Erro conferenciaDivergente()
{
    return nl::base::Erro{"migracao.conferencia_ao_vivo_divergente", std::nullopt,
                          "a cópia não confere com o banco em uso"};
}

// Uma tabela do catálogo, página a página pela chave, nos dois lados. Tamanho de página ou linha diferente é divergência.
Resultado<void> compararTabela(LeituraDaOrigem& origem, SessaoDeLeitura& sessao, const EntradaDeCopia& entrada)
{
    std::optional<sql::Linha> ultimaReal;
    std::optional<sql::Linha> ultimaTemp;
    for (;;) {
        auto real = origem.lerPaginaOrigem(entrada, ultimaReal);
        if (!real) {
            return std::unexpected(real.error());
        }
        auto temp = sessao.lerPagina(entrada, ultimaTemp);
        if (!temp) {
            return std::unexpected(temp.error());
        }
        if (real->isEmpty() && temp->isEmpty()) {
            return {};
        }
        if (real->size() != temp->size()) {
            return std::unexpected(conferenciaDivergente());
        }
        for (qsizetype i = 0; i < real->size(); ++i) {
            if (!linhasIguais(real->at(i), temp->at(i))) {
                return std::unexpected(conferenciaDivergente());
            }
        }
        ultimaReal = real->last();
        ultimaTemp = temp->last();
    }
}

// Átomo D2: o isolamento da conexão do real sai antes de qualquer página (5.2).
Resultado<void> conferirIsolamentoAoVivo(ConexaoDoBancoReal& conexao)
{
    auto isolamento = conexao.lerIsolamento();
    if (!isolamento) {
        return std::unexpected(isolamento.error());
    }
    if (auto conferido = sql::conferirIsolamento(*isolamento); !conferido) {
        return std::unexpected(conferido.error());
    }
    return {};
}

// Átomo de estrutura: estrutura e nome da sessão do reservado, tudo que falta ou não bate é divergência (5.5 item 2).
Resultado<void> conferirEstruturaAoVivo(BancoDeTrabalho& banco, LeituraDaOrigem& origem, ConsultaDoTemporario& consulta,
                                        const CatalogoDeCopia& catalogoK)
{
    auto real = origem.descreverOrigem();
    if (!real) {
        return std::unexpected(real.error());
    }
    auto lido = consulta.lerTemporario(banco.reservado());
    if (!lido) {
        return std::unexpected(lido.error());
    }
    if (!lido->has_value()) {
        return std::unexpected(conferenciaDivergente());
    }
    // estrutura diferente é divergência da C1 (5.2); a Foundation só devolve copia.estrutura_divergente.
    const auto estrutura = sql::compararEstrutura(real->tabelas, (*lido)->tabelas, kTabelaDaMarca.toByteArray(),
                                                  catalogoK.anteriorConhecido);
    if (!estrutura) {
        return std::unexpected(conferenciaDivergente());
    }
    return {};
}

// Átomo de sessão: abre a sessão de leitura presa ao reservado e confere o nome do banco; fora dele é divergência.
Resultado<std::unique_ptr<SessaoDeLeitura>> abrirSessaoDoReservado(BancoDeTrabalho& banco, ConsultaDoTemporario& consulta)
{
    auto sessao = consulta.abrirSessaoDeLeitura(banco.reservado());
    if (!sessao) {
        return std::unexpected(sessao.error());
    }
    auto nome = (*sessao)->bancoDaSessao();
    if (!nome) {
        return std::unexpected(nome.error());
    }
    if (QByteArrayView(*nome) != nomeDoBanco(banco.reservado())) {
        return std::unexpected(conferenciaDivergente());
    }
    return std::move(*sessao);
}

// Átomo D1: as tabelas do catálogo, uma a uma, sobre compararTabela (página a página, linha a linha).
Resultado<void> compararTabelasAoVivo(LeituraDaOrigem& origem, SessaoDeLeitura& sessao, const CatalogoDeCopia& catalogoK)
{
    for (const EntradaDeCopia& entrada : catalogoK.tabelas) {
        if (auto comparada = compararTabela(origem, sessao, entrada); !comparada) {
            return std::unexpected(comparada.error());
        }
    }
    return {};
}

} // namespace

// Sequência de átomos dentro de uma única leitura consistente: isolamento, estrutura, sessão e tabelas.
Resultado<void> conferirAoVivo(BancoDeTrabalho& banco, LeituraDaOrigem& origem, ConexaoDoBancoReal& conexao,
                               ConsultaDoTemporario& consulta, const CatalogoDeCopia& catalogoK)
{
    return origem.leituraConsistente([&]() -> Resultado<void> {
        if (auto isolamento = conferirIsolamentoAoVivo(conexao); !isolamento) {
            return std::unexpected(isolamento.error());
        }
        if (auto estrutura = conferirEstruturaAoVivo(banco, origem, consulta, catalogoK); !estrutura) {
            return std::unexpected(estrutura.error());
        }
        auto sessao = abrirSessaoDoReservado(banco, consulta);
        if (!sessao) {
            return std::unexpected(sessao.error());
        }
        return compararTabelasAoVivo(origem, **sessao, catalogoK);
    });
}

} // namespace nl::mid::persistencia
