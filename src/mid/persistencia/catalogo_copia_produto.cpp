// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Catálogo de cópia do produto (NL-3.1c, passo 4): a nl_migracao é a única tabela, e o schema do binário é vazio até a
// primeira migração embutida (NL-3.3).

#include "nl/mid/persistencia/catalogo_copia_produto.h"

#include "banco_temporario.h"

#include <algorithm>
#include <cstddef>
#include <expected>
#include <initializer_list>
#include <string>
#include <string_view>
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
    // NL-3.1d, 6c1 (DA-3.1d.7 e .18): as páginas do anterior da nl_migracao, um registro por lugar. Só a tabela muda em
    // relação às consultas da entrada, e conferirLiteraisDoAnterior confere o texto.
    catalogo.paginasDoAnterior = {
        PaginasDoAnterior{"nl_migracao", nl::foundation::sql::LugarAnterior::Primeiro, "nl_ant_nl_migracao",
                          nl::foundation::sql::Consulta::de("SELECT versao, descricao, checksum, CAST(aplicada_em AS CHAR(26)), sucesso "
                                                            "FROM nl_ant_nl_migracao ORDER BY versao LIMIT 500"),
                          nl::foundation::sql::Consulta::de("SELECT versao, descricao, checksum, CAST(aplicada_em AS CHAR(26)), sucesso "
                                                            "FROM nl_ant_nl_migracao WHERE versao > ? ORDER BY versao LIMIT 500")},
        PaginasDoAnterior{"nl_migracao", nl::foundation::sql::LugarAnterior::Segundo, "nl_ant2_nl_migracao",
                          nl::foundation::sql::Consulta::de("SELECT versao, descricao, checksum, CAST(aplicada_em AS CHAR(26)), sucesso "
                                                            "FROM nl_ant2_nl_migracao ORDER BY versao LIMIT 500"),
                          nl::foundation::sql::Consulta::de("SELECT versao, descricao, checksum, CAST(aplicada_em AS CHAR(26)), sucesso "
                                                            "FROM nl_ant2_nl_migracao WHERE versao > ? ORDER BY versao LIMIT 500")},
    };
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
    // NL-3.1d, 6c1: os literais da troca e do anterior seguem inteiros, sem filtro por versão (a 6c3 os lê pelo produto).
    catalogo.trocas = produto.trocas;
    catalogo.dropsDoAnterior = produto.dropsDoAnterior;
    catalogo.paginasDoAnterior = produto.paginasDoAnterior;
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
    const std::expected<void, nl::base::Erro> chave = nl::foundation::sql::recusarChaveEstrangeiraNaMigracao(produto.migracoes);
    if (!chave) {
        return chave;
    }
    // NL-3.1d, 6c1: os literais da troca e dos DROP do anterior, pela Foundation, e as páginas do anterior, por texto. Antes
    // de qualquer tomada: um catálogo com literal errado recusa com copia.catalogo_invalido e nada toca o banco.
    const nl::foundation::sql::NomesDoTrabalho nomes{NL_NOME_DO_TEMPORARIO, NL_NOME_DO_TEMPORARIO2, NL_TABELA_DA_MARCA};
    const std::expected<void, nl::base::Erro> literais =
        nl::foundation::sql::conferirLiteraisDaTroca(entradas, produto.trocas, produto.dropsDoAnterior, nomes);
    if (!literais) {
        return literais;
    }
    return conferirLiteraisDoAnterior(produto);
}

namespace {

// O nome da tabela termina no marcador: o caractere seguinte é espaço ou fim do texto. Sem isso, " FROM t_itens" casaria
// o começo de " FROM t_itens_extra" (NL-3.1d, 6c1b).
bool fronteiraDoIdentificador(std::string_view depois)
{
    return depois.empty() || depois.front() == ' ';
}

// Uma página do anterior confere com a da entrada: a única ocorrência de " FROM <tabela>" da entrada vira " FROM <no
// anterior>", e o resto do texto é igual. Compara pedaços, sem montar o texto de uma consulta.
bool paginaConfere(std::string_view daEntrada, std::string_view doRegistro, std::string_view tabela,
                   std::string_view noAnterior)
{
    const std::string marcador = std::string(" FROM ") + std::string(tabela);
    const std::size_t pos = daEntrada.find(marcador);
    if (pos == std::string_view::npos || daEntrada.find(marcador, pos + 1) != std::string_view::npos) {
        return false;
    }
    const std::string_view antes = daEntrada.substr(0, pos);
    const std::string_view depois = daEntrada.substr(pos + marcador.size());
    if (!fronteiraDoIdentificador(depois)) {
        return false;
    }
    const std::string_view from = " FROM ";
    if (doRegistro.size() != antes.size() + from.size() + noAnterior.size() + depois.size()) {
        return false;
    }
    std::size_t cursor = 0;
    for (const std::string_view pedaco : {antes, from, noAnterior, depois}) {
        if (doRegistro.substr(cursor, pedaco.size()) != pedaco) {
            return false;
        }
        cursor += pedaco.size();
    }
    return true;
}

// O nome no anterior é o prefixo do lugar seguido do nome da tabela, nada mais (DA-3.1d.7).
bool nomeNoAnteriorConfere(std::string_view noAnterior, std::string_view tabela, nl::foundation::sql::LugarAnterior lugar)
{
    const std::string_view prefixo = lugar == nl::foundation::sql::LugarAnterior::Primeiro ? NL_PREFIXO_DO_ANTERIOR
                                                                                           : NL_PREFIXO_DO_ANTERIOR2;
    return noAnterior.size() == prefixo.size() + tabela.size() && noAnterior.starts_with(prefixo)
           && noAnterior.substr(prefixo.size()) == tabela;
}

// Um registro de páginas confere com a entrada da tabela: o nome no anterior e as duas consultas.
bool paginasConferem(const nl::foundation::sql::EntradaCatalogo& entrada, const PaginasDoAnterior& registro)
{
    const std::string_view tabela = nl::foundation::sql::detalhe::vista(entrada.tabela);
    const std::string_view noAnterior = nl::foundation::sql::detalhe::vista(registro.tabelaNoAnterior);
    if (!nomeNoAnteriorConfere(noAnterior, tabela, registro.lugar)) {
        return false;
    }
    return paginaConfere(nl::foundation::sql::detalhe::vista(entrada.primeiraPagina.texto()),
                         nl::foundation::sql::detalhe::vista(registro.primeiraPagina.texto()), tabela, noAnterior)
           && paginaConfere(nl::foundation::sql::detalhe::vista(entrada.proximaPagina.texto()),
                            nl::foundation::sql::detalhe::vista(registro.proximaPagina.texto()), tabela, noAnterior);
}

} // namespace

std::expected<void, nl::base::Erro> conferirLiteraisDoAnterior(const CatalogoDeCopia& produto)
{
    // Um registro por nome da união e por lugar: nem a menos, nem a mais, nem de nome fora da união (NL-3.1d, 6c1).
    const std::vector<EntradaDeCopia> uniao = uniaoDasTabelas(produto);
    if (produto.paginasDoAnterior.size() != 2 * uniao.size()) {
        return std::unexpected(nl::foundation::sql::detalhe::catalogoInvalido());
    }
    for (const EntradaDeCopia& tabela : uniao) {
        for (const nl::foundation::sql::LugarAnterior lugar :
             {nl::foundation::sql::LugarAnterior::Primeiro, nl::foundation::sql::LugarAnterior::Segundo}) {
            const PaginasDoAnterior* achado = nullptr;
            int quantos = 0;
            for (const PaginasDoAnterior& registro : produto.paginasDoAnterior) {
                if (registro.tabela == tabela.catalogo.tabela && registro.lugar == lugar) {
                    achado = &registro;
                    ++quantos;
                }
            }
            if (quantos != 1 || !paginasConferem(tabela.catalogo, *achado)) {
                return std::unexpected(nl::foundation::sql::detalhe::catalogoInvalido());
            }
        }
    }
    return {};
}

std::expected<EntradaDeCopia, nl::base::Erro> entradaNoAnterior(const EntradaDeCopia& entrada,
                                                                 nl::foundation::sql::LugarAnterior lugar,
                                                                 const CatalogoDeCopia& catalogo)
{
    // Um registro por nome e lugar (conferido por conferirLiteraisDoAnterior); sem registro, o catálogo não serve.
    const auto achado = std::find_if(catalogo.paginasDoAnterior.begin(), catalogo.paginasDoAnterior.end(),
                                     [&](const PaginasDoAnterior& registro) {
                                         return registro.tabela == entrada.catalogo.tabela && registro.lugar == lugar;
                                     });
    if (achado == catalogo.paginasDoAnterior.end()) {
        return std::unexpected(nl::foundation::sql::detalhe::catalogoInvalido());
    }
    EntradaDeCopia noAnterior = entrada;
    noAnterior.catalogo.tabela = achado->tabelaNoAnterior;
    noAnterior.catalogo.primeiraPagina = achado->primeiraPagina;
    noAnterior.catalogo.proximaPagina = achado->proximaPagina;
    return noAnterior;
}

} // namespace nl::mid::persistencia
