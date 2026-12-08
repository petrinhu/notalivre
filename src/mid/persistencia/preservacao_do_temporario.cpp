// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Preservação do temporário (NL-3.1d, passos 9 e 10, ordem 6b2). Só leitura do real; a decisão de cada página é da
// Foundation (copia_preservacao.h). Todo erro sai como veio, com o código da Foundation ou da restauração.

#include "preservacao_do_temporario.h"

#include "banco_temporario.h"

#include "nl/base/erro.h"

#include <QByteArrayView>

#include <algorithm>
#include <memory>
#include <optional>
#include <utility>

namespace nl::mid::persistencia {

namespace sql = nl::foundation::sql;

namespace {

// Regra sem entrada na versão é divergência: a Foundation só dá regra para tabela de cat(N), então isto não acontece.
nl::base::Erro semEntrada()
{
    return sql::detalhe::preservacaoDivergente();
}

// Tabelas do temporário sem a marca, como a conferência de completude as vê (passo 10).
sql::BancoDescrito semMarca(const TemporarioLido& lido)
{
    sql::BancoDescrito banco;
    for (const sql::TabelaBanco& tabela : lido.tabelas) {
        if (QByteArrayView(tabela.nome) != kTabelaDaMarca) {
            banco.tabelas.push_back(tabela);
        }
    }
    return banco;
}

// Estrutura de N: cada entrada de cat(N) confere com o temporário, sem a marca (passo 10). Temporário ausente é divergência.
Resultado<void> conferirEstruturaEmN(ConsultaDoTemporario& consulta, BancoReservado banco, const CatalogoDeCopia& catalogoN)
{
    auto lido = consulta.lerTemporario(banco);
    if (!lido) {
        return std::unexpected(lido.error());
    }
    if (!lido->has_value()) {
        return std::unexpected(nl::base::Erro{"copia.estrutura_divergente", std::nullopt,
                                              "banco temporário ausente na conferência da migração"});
    }
    const std::vector<sql::EntradaCatalogo> entradas = entradasDoCatalogo(catalogoN);
    const auto conferida = sql::conferirCompletude(entradas, semMarca(lido->value()));
    if (!conferida) {
        return std::unexpected(conferida.error());
    }
    return {};
}

} // namespace

// Uma tabela que existe nas duas versões: página a página, a de k pelo lerK e a de N pelo lerN, até as duas acabarem juntas.
// Página que não bate, ou uma acabar antes da outra, é a divergência da Foundation.
Resultado<void> preservarTabelaEmKEEmN(const LerPagina& lerK, const LerPagina& lerN, const EntradaDeCopia& entradaK,
                                       const EntradaDeCopia& entradaN, const sql::PreservacaoDaTabela& regra)
{
    std::optional<sql::Linha> aposReal;
    std::optional<sql::Linha> aposTemp;
    for (;;) {
        auto real = lerK(entradaK, aposReal);
        if (!real) {
            return std::unexpected(real.error());
        }
        auto temp = lerN(entradaN, aposTemp);
        if (!temp) {
            return std::unexpected(temp.error());
        }
        if (auto conferida = sql::conferirPaginaPreservada(regra, *real, *temp); !conferida) {
            return std::unexpected(conferida.error());
        }
        if (real->isEmpty()) {
            return {};
        }
        aposReal = real->last();
        aposTemp = temp->last();
    }
}

// Tabela só de N: a primeira página lida pelo lerN tem de bater com nenhuma linha.
Resultado<void> preservarTabelaSoEmN(const LerPagina& lerN, const EntradaDeCopia& entradaN, const sql::PreservacaoDaTabela& regra)
{
    auto temp = lerN(entradaN, std::nullopt);
    if (!temp) {
        return std::unexpected(temp.error());
    }
    return sql::conferirPaginaPreservada(regra, sql::Linhas{}, *temp);
}

Resultado<void> preservarTabela(const LerPagina& lerK, const LerPagina& lerN, const EntradaDaVersao& entradaK,
                                const EntradaDaVersao& entradaN, const sql::PreservacaoDaTabela& regra)
{
    auto doN = entradaN(regra.tabela);
    if (!doN) {
        return std::unexpected(doN.error());
    }
    if (regra.comparacao == sql::ComparacaoDaTabela::SoEmN) {
        return preservarTabelaSoEmN(lerN, *doN, regra);
    }
    auto doK = entradaK(regra.tabela);
    if (!doK) {
        return std::unexpected(doK.error());
    }
    return preservarTabelaEmKEEmN(lerK, lerN, *doK, *doN, regra);
}

// Lê a tabela inteira, página a página pela chave (a mesma forma da conferência ao vivo).
Resultado<sql::Linhas> lerToda(const LerPagina& ler, const EntradaDeCopia& entrada)
{
    sql::Linhas todas;
    std::optional<sql::Linha> ultima;
    for (;;) {
        auto pagina = ler(entrada, ultima);
        if (!pagina) {
            return std::unexpected(pagina.error());
        }
        if (pagina->isEmpty()) {
            return todas;
        }
        todas.append(*pagina);
        ultima = pagina->last();
    }
}

Resultado<void> preservarNlMigracao(const LerPagina& lerK, const LerPagina& lerN, const EntradaDaVersao& entradaK,
                                    const EntradaDaVersao& entradaN, sql::ParVersoes par,
                                    std::span<const sql::Migracao> migracoesN)
{
    const QByteArray nome = sql::entradaMigracoes().tabela.toByteArray();
    auto doK = entradaK(nome);
    if (!doK) {
        return std::unexpected(doK.error());
    }
    auto doN = entradaN(nome);
    if (!doN) {
        return std::unexpected(doN.error());
    }
    auto real = lerToda(lerK, *doK);
    if (!real) {
        return std::unexpected(real.error());
    }
    auto temp = lerToda(lerN, *doN);
    if (!temp) {
        return std::unexpected(temp.error());
    }
    return sql::conferirNlMigracaoPreservada(par, migracoesN, *real, *temp);
}

Resultado<void> migrarTemporarioParaN(BancoDeTrabalho& banco, DdlDoTemporario& ddl, std::size_t n)
{
    auto sessao = ddl.abrirSessaoDeEscrita(banco.reservado());
    if (!sessao) {
        return std::unexpected(sessao.error());
    }
    auto nome = (*sessao)->bancoDaSessao();
    if (!nome) {
        return std::unexpected(nome.error());
    }
    if (QByteArrayView(*nome) != nomeDoBanco(banco.reservado())) {
        return std::unexpected(erroSessaoFora());
    }
    return (*sessao)->migrarAsPrimeiras(n);
}

Resultado<void> conferirPreservacao(BancoDeTrabalho& banco, LeituraDaOrigem& origem, ConsultaDoTemporario& consulta,
                                    const PlanoDaMigracao& plano)
{
    // Uma leitura consistente nova, só para este passo (ressalva c do Narciso): não reusa a da C1.
    return origem.leituraConsistente([&]() -> Resultado<void> {
        if (auto estrutura = conferirEstruturaEmN(consulta, banco.reservado(), plano.catalogoN); !estrutura) {
            return std::unexpected(estrutura.error());
        }
        auto sessao = abrirLeituraDoReservado(banco, consulta);
        if (!sessao) {
            return std::unexpected(sessao.error());
        }
        const LerPagina lerK = [&origem](const EntradaDeCopia& entrada, const std::optional<sql::Linha>& apos) {
            return origem.lerPaginaOrigem(entrada, apos);
        };
        const LerPagina lerN = [&sessao](const EntradaDeCopia& entrada, const std::optional<sql::Linha>& apos) {
            return (*sessao)->lerPagina(entrada, apos);
        };
        const EntradaDaVersao doK = [&plano](const QByteArray& nome) { return entradaDaVersao(plano.catalogoK, nome); };
        const EntradaDaVersao doN = [&plano](const QByteArray& nome) { return entradaDaVersao(plano.catalogoN, nome); };
        for (const sql::PreservacaoDaTabela& regra : plano.regras) {
            if (auto preservada = preservarTabela(lerK, lerN, doK, doN, regra); !preservada) {
                return std::unexpected(preservada.error());
            }
        }
        return preservarNlMigracao(lerK, lerN, doK, doN, plano.par, plano.catalogoN.migracoes);
    });
}

Resultado<EntradaDeCopia> entradaDaVersao(const CatalogoDeCopia& catalogo, const QByteArray& nome)
{
    const auto achada = std::find_if(catalogo.tabelas.begin(), catalogo.tabelas.end(), [&nome](const EntradaDeCopia& entrada) {
        return QByteArrayView(entrada.catalogo.tabela) == QByteArrayView(nome);
    });
    if (achada == catalogo.tabelas.end()) {
        return std::unexpected(semEntrada());
    }
    return *achada;
}

} // namespace nl::mid::persistencia
