// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Catálogo de cópia do produto (NL-3.1c, passo 4): a nl_migracao é a única tabela, e o schema do binário é vazio até a
// primeira migração embutida (NL-3.3).

#include "nl/mid/persistencia/catalogo_copia_produto.h"

#include "banco_temporario.h"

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

std::vector<QByteArray> nomesDasTabelas(const CatalogoDeCopia& catalogo)
{
    std::vector<QByteArray> nomes;
    nomes.reserve(catalogo.tabelas.size());
    for (const EntradaDeCopia& tabela : catalogo.tabelas) {
        nomes.push_back(tabela.catalogo.tabela.toByteArray());
    }
    return nomes;
}

std::expected<CatalogoDeCopia, nl::base::Erro> catalogoDeCopiaDaVersao(const CatalogoDeCopia& produto, int versao)
{
    // Esboço do R6a3 (ordem 4.5): o corpo de contrato entra no G. Sem leitura.
    static_cast<void>(produto);
    static_cast<void>(versao);
    return std::unexpected(nl::base::Erro{"migracao.nao_implementado", std::nullopt, "não implementado"});
}

std::expected<void, nl::base::Erro> validarCatalogoDoProduto(const CatalogoDeCopia& produto)
{
    // Esboço do R6a3 (ordem 4.5): o corpo de contrato entra no G. Sem validação.
    static_cast<void>(produto);
    return std::unexpected(nl::base::Erro{"migracao.nao_implementado", std::nullopt, "não implementado"});
}

} // namespace nl::mid::persistencia
