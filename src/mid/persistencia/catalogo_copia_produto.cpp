// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Esboço R (NL-3.1c, passo 4): devolve o catálogo vazio até o corpo entrar no passo G.

#include "nl/mid/persistencia/catalogo_copia_produto.h"

namespace nl::mid::persistencia {

CatalogoDeCopia catalogoDoProduto(QByteArray versaoDoApp)
{
    CatalogoDeCopia catalogo;
    catalogo.versaoDoApp = std::move(versaoDoApp);
    return catalogo;
}

} // namespace nl::mid::persistencia
