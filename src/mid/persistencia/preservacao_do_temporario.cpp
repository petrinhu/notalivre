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

// Entrada da tabela de nome dado dentro do catálogo de uma versão, ou nulo se ela não está nessa versão.
const EntradaDeCopia* entradaDaTabela(const CatalogoDeCopia& catalogo, const QByteArray& nome)
{
    const auto achada = std::find_if(catalogo.tabelas.begin(), catalogo.tabelas.end(), [&nome](const EntradaDeCopia& entrada) {
        return QByteArrayView(entrada.catalogo.tabela) == QByteArrayView(nome);
    });
    return achada == catalogo.tabelas.end() ? nullptr : &*achada;
}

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

// Uma tabela que existe nas duas versões: página a página, a do real pela entrada de cat(k) e a do temporário pela de cat(N),
// até as duas acabarem juntas. Página que não bate, ou uma acabar antes da outra, é a divergência da Foundation.
Resultado<void> preservarTabelaEmKEEmN(LeituraDaOrigem& origem, SessaoDeLeitura& sessao, const EntradaDeCopia& entradaK,
                                       const EntradaDeCopia& entradaN, const sql::PreservacaoDaTabela& regra)
{
    std::optional<sql::Linha> aposReal;
    std::optional<sql::Linha> aposTemp;
    for (;;) {
        auto real = origem.lerPaginaOrigem(entradaK, aposReal);
        if (!real) {
            return std::unexpected(real.error());
        }
        auto temp = sessao.lerPagina(entradaN, aposTemp);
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

// Tabela só de N: o temporário tem de estar vazio. Lê só a primeira página e a confere contra nenhuma linha do real.
Resultado<void> preservarTabelaSoEmN(SessaoDeLeitura& sessao, const EntradaDeCopia& entradaN, const sql::PreservacaoDaTabela& regra)
{
    auto temp = sessao.lerPagina(entradaN, std::nullopt);
    if (!temp) {
        return std::unexpected(temp.error());
    }
    return sql::conferirPaginaPreservada(regra, sql::Linhas{}, *temp);
}

// Uma regra do plano: a tabela de cat(N) é conferida pela comparação dela, com o real de cat(k) quando ela existe nas duas.
Resultado<void> preservarTabela(LeituraDaOrigem& origem, SessaoDeLeitura& sessao, const PlanoDaMigracao& plano,
                                const sql::PreservacaoDaTabela& regra)
{
    const EntradaDeCopia* entradaN = entradaDaTabela(plano.catalogoN, regra.tabela);
    if (entradaN == nullptr) {
        return std::unexpected(semEntrada());
    }
    if (regra.comparacao == sql::ComparacaoDaTabela::SoEmN) {
        return preservarTabelaSoEmN(sessao, *entradaN, regra);
    }
    const EntradaDeCopia* entradaK = entradaDaTabela(plano.catalogoK, regra.tabela);
    if (entradaK == nullptr) {
        return std::unexpected(semEntrada());
    }
    return preservarTabelaEmKEEmN(origem, sessao, *entradaK, *entradaN, regra);
}

// Lê a tabela inteira do real, página a página pela chave (a mesma forma da conferência ao vivo).
Resultado<sql::Linhas> lerTodaOrigem(LeituraDaOrigem& origem, const EntradaDeCopia& entrada)
{
    sql::Linhas todas;
    std::optional<sql::Linha> ultima;
    for (;;) {
        auto pagina = origem.lerPaginaOrigem(entrada, ultima);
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

// Lê a tabela inteira do temporário, página a página pela chave de cat(N).
Resultado<sql::Linhas> lerTodaTemp(SessaoDeLeitura& sessao, const EntradaDeCopia& entrada)
{
    sql::Linhas todas;
    std::optional<sql::Linha> ultima;
    for (;;) {
        auto pagina = sessao.lerPagina(entrada, ultima);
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

// A nl_migracao tem regra própria (conferirNlMigracaoPreservada): as linhas 1 a k do real e as k+1 a N do catálogo.
Resultado<void> preservarNlMigracao(LeituraDaOrigem& origem, SessaoDeLeitura& sessao, const PlanoDaMigracao& plano)
{
    const QByteArray nome = sql::entradaMigracoes().tabela.toByteArray();
    const EntradaDeCopia* entradaK = entradaDaTabela(plano.catalogoK, nome);
    const EntradaDeCopia* entradaN = entradaDaTabela(plano.catalogoN, nome);
    if (entradaK == nullptr || entradaN == nullptr) {
        return std::unexpected(semEntrada());
    }
    auto real = lerTodaOrigem(origem, *entradaK);
    if (!real) {
        return std::unexpected(real.error());
    }
    auto temp = lerTodaTemp(sessao, *entradaN);
    if (!temp) {
        return std::unexpected(temp.error());
    }
    return sql::conferirNlMigracaoPreservada(plano.par, plano.catalogoN.migracoes, *real, *temp);
}

} // namespace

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
        for (const sql::PreservacaoDaTabela& regra : plano.regras) {
            if (auto preservada = preservarTabela(origem, **sessao, plano, regra); !preservada) {
                return std::unexpected(preservada.error());
            }
        }
        return preservarNlMigracao(origem, **sessao, plano);
    });
}

} // namespace nl::mid::persistencia
