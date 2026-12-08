// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Catálogo de cópia do produto (NL-3.1c, passo 4): a nl_migracao é a única tabela, e o schema do binário é vazio até a
// primeira migração embutida (NL-3.3).

#include "nl/mid/persistencia/catalogo_copia_produto.h"

#include "banco_temporario.h"

#include <algorithm>
#include <expected>
#include <utility>

namespace nl::mid::persistencia {

CatalogoDeCopia catalogoDoProduto(QByteArray versaoDoApp)
{
    CatalogoDeCopia catalogo;
    catalogo.tabelas.push_back(EntradaDeCopia{
        nl::foundation::sql::entradaMigracoes(),
        nl::foundation::sql::Consulta::de("SELECT COUNT(*) FROM nl_migracao"),
        true,
        nl::foundation::sql::Ddl::de("DROP TABLE " NL_NOME_DO_TEMPORARIO ".nl_migracao"),
        nl::foundation::sql::Ddl::de("DROP TABLE " NL_NOME_DO_TEMPORARIO2 ".nl_migracao"),
    });
    catalogo.versaoDoApp = std::move(versaoDoApp);
    catalogo.tabelasDoDescarte = uniaoDasTabelas(catalogo);
    return catalogo;
}

// Catálogo como a Foundation o confere: a entrada fixa de cada tabela, na ordem de restauração.
std::vector<nl::foundation::sql::EntradaCatalogo> entradasDoCatalogo(const CatalogoDeCopia& catalogo)
{
    std::vector<nl::foundation::sql::EntradaCatalogo> entradas;
    entradas.reserve(catalogo.tabelas.size());
    for (const EntradaDeCopia& tabela : catalogo.tabelas) {
        entradas.push_back(tabela.catalogo);
    }
    return entradas;
}

std::vector<QByteArray> nomesDasTabelas(std::span<const EntradaDeCopia> tabelas)
{
    std::vector<QByteArray> nomes;
    nomes.reserve(tabelas.size());
    for (const EntradaDeCopia& tabela : tabelas) {
        nomes.push_back(tabela.catalogo.tabela.toByteArray());
    }
    return nomes;
}

std::vector<QByteArray> nomesDasTabelas(const CatalogoDeCopia& catalogo)
{
    return nomesDasTabelas(std::span<const EntradaDeCopia>(catalogo.tabelas));
}

std::vector<EntradaDeCopia> uniaoDasTabelas(const CatalogoDeCopia& produto)
{
    std::vector<EntradaDeCopia> uniao;
    uniao.reserve(produto.tabelas.size());
    for (const EntradaDeCopia& tabela : produto.tabelas) {
        const bool jaTem = std::any_of(uniao.begin(), uniao.end(), [&tabela](const EntradaDeCopia& vista) {
            return QByteArrayView(vista.catalogo.tabela) == QByteArrayView(tabela.catalogo.tabela);
        });
        if (!jaTem) {
            uniao.push_back(tabela);
        }
    }
    return uniao;
}

std::expected<std::span<const EntradaDeCopia>, nl::base::Erro> tabelasParaDescarte(const CatalogoDeCopia& catalogo)
{
    // Sem fallback para `tabelas`: o descarte que não conhece a união recusa antes de qualquer trava ou DDL (NL-3.1d, 6b1).
    if (catalogo.tabelasDoDescarte.empty()) {
        return std::unexpected(nl::foundation::sql::detalhe::catalogoInvalido());
    }
    // S1 (NL-3.1d, 6b2): cada tabela de `tabelas` tem na união uma entrada do mesmo nome, com os dois DROP literais iguais.
    // Só nome e DROP entram: o INSERT não é do descarte. Faltar o nome ou divergir um literal recusa antes de qualquer trava.
    const std::span<const EntradaDeCopia> uniao(catalogo.tabelasDoDescarte);
    for (const EntradaDeCopia& tabela : catalogo.tabelas) {
        const bool naUniao = std::any_of(uniao.begin(), uniao.end(), [&tabela](const EntradaDeCopia& entrada) {
            return QByteArrayView(entrada.catalogo.tabela) == QByteArrayView(tabela.catalogo.tabela)
                   && entrada.apagarNoPrimeiro.texto() == tabela.apagarNoPrimeiro.texto()
                   && entrada.apagarNoSegundo.texto() == tabela.apagarNoSegundo.texto();
        });
        if (!naUniao) {
            return std::unexpected(nl::foundation::sql::detalhe::catalogoInvalido());
        }
    }
    return std::span<const EntradaDeCopia>(catalogo.tabelasDoDescarte);
}

bool presenteNaVersao(const nl::foundation::sql::EntradaCatalogo& entrada, int versao)
{
    return entrada.versaoInicial <= versao && versao <= entrada.versaoFinal;
}

std::expected<CatalogoDeCopia, nl::base::Erro> catalogoDeCopiaDaVersao(const CatalogoDeCopia& produto, int versao)
{
    // k fora do catálogo de migrações do produto: o erro de versão da Foundation, com o mesmo código e texto.
    if (versao < 1 || static_cast<std::size_t>(versao) > produto.migracoes.size()) {
        return std::unexpected(nl::foundation::sql::detalhe::versaoForaDoCatalogo());
    }
    // A Foundation decide quando não há entrada alguma para k, e o erro dela sai como veio.
    const std::vector<nl::foundation::sql::EntradaCatalogo> entradas = entradasDoCatalogo(produto);
    const auto escolhidas = nl::foundation::sql::catalogoDaVersao(entradas, versao);
    if (!escolhidas) {
        return std::unexpected(escolhidas.error());
    }
    // S2 (NL-3.1d, 6b2): os literais de descarte do produto inteiro, antes de montar a união; o erro dela sai como veio.
    if (auto literais = conferirLiteraisDoDescarte(produto.tabelas); !literais) {
        return std::unexpected(literais.error());
    }
    CatalogoDeCopia catalogo;
    for (const EntradaDeCopia& tabela : produto.tabelas) {
        if (presenteNaVersao(tabela.catalogo, versao)) {
            catalogo.tabelas.push_back(tabela);
        }
    }
    catalogo.migracoes.assign(produto.migracoes.begin(), produto.migracoes.begin() + versao);
    catalogo.versaoDoApp = produto.versaoDoApp;
    catalogo.tabelasDoDescarte = uniaoDasTabelas(produto);
    return catalogo;
}

std::expected<void, nl::base::Erro> validarCatalogoDoProduto(const CatalogoDeCopia& produto)
{
    // Primeiro as faixas e a coluna cifrada da Foundation; depois a chave estrangeira na migração (DA-3.1d.19).
    const std::vector<nl::foundation::sql::EntradaCatalogo> entradas = entradasDoCatalogo(produto);
    const std::expected<void, nl::base::Erro> validado = nl::foundation::sql::validarCatalogo(entradas);
    if (!validado) {
        return validado;
    }
    return nl::foundation::sql::recusarChaveEstrangeiraNaMigracao(produto.migracoes);
}

// Esboço do R6c1 (NL-3.1d): devolve sucesso sem conferir nada; o G6c1 põe a regra de texto.
std::expected<void, nl::base::Erro> conferirLiteraisDoAnterior(const CatalogoDeCopia&)
{
    return {};
}

} // namespace nl::mid::persistencia
