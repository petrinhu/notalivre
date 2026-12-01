// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Catálogo de cópia do produto (NL-3.1c, passo 4): a nl_migracao é a única tabela, e o schema do binário é vazio até a
// primeira migração embutida (NL-3.3).

#include "nl/mid/persistencia/catalogo_copia_produto.h"

#include "banco_temporario.h"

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

} // namespace nl::mid::persistencia
