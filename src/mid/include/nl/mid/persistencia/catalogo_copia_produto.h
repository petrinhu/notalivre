// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Catálogo de cópia do produto (NL-3.1c, passo 4): as tabelas que a cópia leva, na ordem da restauração, e o schema
// deste binário. Hoje o produto só tem a nl_migracao (plano 1.4), e ainda não tem migração embutida: por isso o schema
// do binário é vazio, e nenhum banco de produto tem o que copiar até a primeira migração (NL-3.3).

#ifndef NL_MID_PERSISTENCIA_CATALOGO_COPIA_PRODUTO_H
#define NL_MID_PERSISTENCIA_CATALOGO_COPIA_PRODUTO_H

#include "nl/foundation/sql/consulta.h"
#include "nl/foundation/sql/copia_catalogo.h"
#include "nl/foundation/sql/migracao.h"

#include <QByteArray>

#include <vector>

namespace nl::mid::persistencia {

/// Tabela da cópia: a entrada fixa da Foundation (colunas, chave, páginas e INSERT) mais o COUNT(*) literal da mesma
/// tabela (plano 1.4, COUNT no mesmo snapshot). `migracao` vale só para a nl_migracao: a restauração não insere nela,
/// porque o migrador já gravou as linhas; confere versão e checksum e atualiza descricao e aplicada_em (plano 2.1, h).
struct EntradaDeCopia {
    nl::foundation::sql::EntradaCatalogo catalogo;
    nl::foundation::sql::Consulta contagem;
    bool migracao = false;
    /// DROP TABLE literal desta tabela no banco de trabalho, um por nome reservado (DA-3.1d.8, P6).
    nl::foundation::sql::Ddl apagarNoPrimeiro;
    nl::foundation::sql::Ddl apagarNoSegundo;
};

/// Catálogo inteiro: as tabelas em ordem de restauração, o schema deste binário (versões 1..N com checksum) e a versão do
/// app que vai no cabeçalho da cópia.
struct CatalogoDeCopia {
    std::vector<EntradaDeCopia> tabelas;
    std::vector<nl::foundation::sql::Migracao> migracoes;
    QByteArray versaoDoApp;
};

/// Catálogo do produto nesta fatia. A versão do app vem de quem monta o binário, não é fixada aqui.
[[nodiscard]] CatalogoDeCopia catalogoDoProduto(QByteArray versaoDoApp);

} // namespace nl::mid::persistencia

#endif // NL_MID_PERSISTENCIA_CATALOGO_COPIA_PRODUTO_H
