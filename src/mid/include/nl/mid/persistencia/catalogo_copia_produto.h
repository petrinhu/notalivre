// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Catálogo de cópia do produto (NL-3.1c, passo 4): as tabelas que a cópia leva, na ordem da restauração, e o schema
// deste binário. Hoje o produto só tem a nl_migracao (plano 1.4), e ainda não tem migração embutida: por isso o schema
// do binário é vazio, e nenhum banco de produto tem o que copiar até a primeira migração (NL-3.3).

#ifndef NL_MID_PERSISTENCIA_CATALOGO_COPIA_PRODUTO_H
#define NL_MID_PERSISTENCIA_CATALOGO_COPIA_PRODUTO_H

#include "nl/base/erro.h"
#include "nl/foundation/sql/consulta.h"
#include "nl/foundation/sql/copia_catalogo.h"
#include "nl/foundation/sql/copia_preservacao.h"
#include "nl/foundation/sql/migracao.h"

#include <QByteArray>

#include <expected>
#include <span>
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

/// Páginas do anterior de uma tabela, num lugar (NL-3.1d, 6c1, DA-3.1d.7 e .18): o nome da tabela no anterior e as duas
/// consultas literais da entrada, com só a tabela trocada pelo nome do anterior. Nenhum SQL é montado em execução.
struct PaginasDoAnterior {
    QByteArrayView tabela;
    nl::foundation::sql::LugarAnterior lugar;
    QByteArrayView tabelaNoAnterior;
    nl::foundation::sql::Consulta primeiraPagina;
    nl::foundation::sql::Consulta proximaPagina;
};

/// Catálogo inteiro: as tabelas em ordem de restauração, o schema deste binário (versões 1..N com checksum) e a versão do
/// app que vai no cabeçalho da cópia.
struct CatalogoDeCopia {
    std::vector<EntradaDeCopia> tabelas;
    std::vector<nl::foundation::sql::Migracao> migracoes;
    QByteArray versaoDoApp;
    /// Nomes das tabelas do anterior já conhecidas no real, fora da cópia (NL-3.1d, DA-3.1d.16). Vazio é o de hoje.
    std::vector<QByteArray> anteriorConhecido;
    /// Tabelas que o descarte, o resto e a recolha conhecem: a união de todas as versões do produto, um registro por nome
    /// (NL-3.1d, 6b1). Vazio é recusado com copia.catalogo_invalido antes de qualquer trava, sem cair para as tabelas da cópia.
    std::vector<EntradaDeCopia> tabelasDoDescarte;
    /// Padrões das colunas que só existem na versão N, declarados pelo produto (NL-3.1d, 6b2, passo 5c).
    std::vector<nl::foundation::sql::PadraoDaColunaNova> padroesDasColunasNovas;
    /// Literais de RENAME da troca, um por par declarado, lugar e banco de trabalho (NL-3.1d, 6c1, DA-3.1d.7). Vazio é o de hoje.
    std::vector<nl::foundation::sql::LiteralDaTroca> trocas;
    /// DROP TABLE do anterior da versão k, um registro por lugar (NL-3.1d, 6c1, DA-3.1d.8).
    std::vector<nl::foundation::sql::LiteraisDoAnterior> dropsDoAnterior;
    /// Páginas do anterior, um registro por tabela da união e por lugar (NL-3.1d, 6c1, DA-3.1d.7 e .18).
    std::vector<PaginasDoAnterior> paginasDoAnterior;
};

/// Catálogo do produto nesta fatia. A versão do app vem de quem monta o binário, não é fixada aqui.
[[nodiscard]] CatalogoDeCopia catalogoDoProduto(QByteArray versaoDoApp);

/// Entradas fixas de cada tabela, na ordem de restauração, como a Foundation as confere (NL-3.1d, 6a3, emenda 4.6 item 2).
std::vector<nl::foundation::sql::EntradaCatalogo> entradasDoCatalogo(const CatalogoDeCopia& catalogo);

/// Nomes das tabelas do catálogo, na ordem de restauração (NL-3.1d, 6a3, emenda 4.6 item 2).
std::vector<QByteArray> nomesDasTabelas(const CatalogoDeCopia& catalogo);

/// Nomes das tabelas de uma lista de entradas, na mesma ordem (NL-3.1d, 6b1, U2): o laço único dos dois usos.
std::vector<QByteArray> nomesDasTabelas(std::span<const EntradaDeCopia> tabelas);

/// União das tabelas de todas as versões do produto: as entradas na ordem dele, só a primeira de cada nome (NL-3.1d, 6b1, U2).
[[nodiscard]] std::vector<EntradaDeCopia> uniaoDasTabelas(const CatalogoDeCopia& produto);

/// Tabelas que o descarte conhece: `tabelasDoDescarte` (NL-3.1d, 6b1, U2). Vazio é erro copia.catalogo_invalido, sem cair
/// para `tabelas`. O span aponta para o catálogo passado, e o catálogo tem de viver até o fim do escopo do descarte.
[[nodiscard]] std::expected<std::span<const EntradaDeCopia>, nl::base::Erro> tabelasParaDescarte(const CatalogoDeCopia& catalogo);
/// Catálogo temporário não pode ser a fonte de um span que vive além da chamada: a sobrecarga apagada recusa na compilação.
std::expected<std::span<const EntradaDeCopia>, nl::base::Erro> tabelasParaDescarte(const CatalogoDeCopia&&) = delete;

/// Catálogo da versão k do banco: as tabelas cuja faixa contém k, na ordem do produto, e as k primeiras migrações (DA-3.1d.4).
/// Erro: "copia.versao_fora_do_catalogo" quando k passa do catálogo; o da Foundation sai como veio.
[[nodiscard]] std::expected<CatalogoDeCopia, nl::base::Erro> catalogoDeCopiaDaVersao(const CatalogoDeCopia& produto,
                                                                                    int versao);

/// Valida o catálogo do produto antes de qualquer tomada (DA-3.1d.19): o da Foundation e a chave estrangeira na migração.
[[nodiscard]] std::expected<void, nl::base::Erro> validarCatalogoDoProduto(const CatalogoDeCopia& produto);

/// Conferência por texto das páginas do anterior contra as da entrada, um registro por nome da união e lugar (NL-3.1d, 6c1).
/// Erro: "copia.catalogo_invalido" (registro a mais, a menos, de nome fora da união, ou com texto diferente do esperado).
[[nodiscard]] std::expected<void, nl::base::Erro> conferirLiteraisDoAnterior(const CatalogoDeCopia& produto);

/// Entrada da tabela no anterior, num lugar (NL-3.1d, 6c3, DA-3.1d.18): a cópia de `entrada` com a tabela e as duas consultas
/// trocadas pelo registro de paginasDoAnterior do nome e do lugar. Só copia campos; nenhum SQL é montado em execução.
/// Erro: "copia.catalogo_invalido" quando o catálogo não tem o registro.
[[nodiscard]] std::expected<EntradaDeCopia, nl::base::Erro> entradaNoAnterior(const EntradaDeCopia& entrada,
                                                                             nl::foundation::sql::LugarAnterior lugar,
                                                                             const CatalogoDeCopia& catalogo);

/// Verdadeiro se a entrada existe na versão dada (faixa inclusiva nos dois lados, DA-3.1d.4).
[[nodiscard]] bool presenteNaVersao(const nl::foundation::sql::EntradaCatalogo& entrada, int versao);

} // namespace nl::mid::persistencia

#endif // NL_MID_PERSISTENCIA_CATALOGO_COPIA_PRODUTO_H
