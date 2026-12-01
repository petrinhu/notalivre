// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Literais da troca do par (k, N) do catálogo de cópia (NL-3.1d, passo 1; DA-3.1d.7 e .8, adendo 2): busca do RENAME e dos
// DROP TABLE do anterior, e a prova de cobertura. Funções puras: nenhum SQL é montado aqui (NF-34 (c)). O texto vem do
// catálogo, juntado na compilação; a conferência só compara pedaços por igualdade exata.

#include "nl/foundation/sql/copia_catalogo.h"

#include <algorithm>
#include <cstddef>
#include <expected>
#include <initializer_list>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace nl::foundation::sql {
namespace {

using nl::base::Erro;

constexpr std::string_view kPrefixoPrimeiro = NL_PREFIXO_DO_ANTERIOR;
constexpr std::string_view kPrefixoSegundo = NL_PREFIXO_DO_ANTERIOR2;
constexpr std::string_view kSufixoDaMarca = "marca";
constexpr std::string_view kInicioDoRename = "RENAME TABLE ";
constexpr std::string_view kInicioDoDrop = "DROP TABLE ";

Erro parForaDoCatalogo()
{
    return detalhe::erroCopia("copia.par_fora_do_catalogo", "par de versões sem literal de troca no catálogo de cópia");
}

Erro versaoSemDrop()
{
    return detalhe::erroCopia("copia.versao_fora_do_catalogo", "versão sem DROP TABLE do anterior no catálogo de cópia");
}

Erro catalogoInvalido()
{
    return detalhe::erroCopia("copia.catalogo_invalido", "literal da troca diverge do catálogo de cópia");
}

std::string_view prefixoDo(LugarAnterior lugar)
{
    return lugar == LugarAnterior::Primeiro ? kPrefixoPrimeiro : kPrefixoSegundo;
}

std::string_view bancoDo(const NomesDoTrabalho& nomes, BancoDeTrabalho banco)
{
    return banco == BancoDeTrabalho::Primeiro ? detalhe::vista(nomes.primeiro) : detalhe::vista(nomes.segundo);
}

bool mesmoPar(ParVersoes a, ParVersoes b)
{
    return a.versaoAnterior == b.versaoAnterior && a.versaoNova == b.versaoNova;
}

// Pares que o catálogo declara, na ordem em que aparecem nas trocas, sem repetir.
std::vector<ParVersoes> paresDeclarados(std::span<const LiteralDaTroca> trocas)
{
    std::vector<ParVersoes> pares;
    for (const LiteralDaTroca& literal : trocas) {
        const bool visto = std::any_of(pares.begin(), pares.end(),
                                       [&](ParVersoes par) { return mesmoPar(par, literal.par); });
        if (!visto) {
            pares.push_back(literal.par);
        }
    }
    return pares;
}

bool versaoDeclarada(const std::vector<ParVersoes>& pares, int versao)
{
    return std::any_of(pares.begin(), pares.end(), [versao](ParVersoes par) { return par.versaoAnterior == versao; });
}

// Exatamente um registro por combinação de lugar e banco para o par (regra 2).
bool umRegistroPorCombinacao(std::span<const LiteralDaTroca> trocas, ParVersoes par)
{
    int contagem[2][2] = {{0, 0}, {0, 0}};
    for (const LiteralDaTroca& literal : trocas) {
        if (mesmoPar(literal.par, par)) {
            ++contagem[static_cast<std::size_t>(literal.lugar)][static_cast<std::size_t>(literal.banco)];
        }
    }
    return contagem[0][0] == 1 && contagem[0][1] == 1 && contagem[1][0] == 1 && contagem[1][1] == 1;
}

// Único registro de drops da versão no lugar, ou nulo se não há exatamente um (regra 4).
const LiteraisDoAnterior* registroUnicoDeDrop(std::span<const LiteraisDoAnterior> drops, int versao, LugarAnterior lugar)
{
    const LiteraisDoAnterior* achado = nullptr;
    int quantos = 0;
    for (const LiteraisDoAnterior& registro : drops) {
        if (registro.versao == versao && registro.lugar == lugar) {
            achado = &registro;
            ++quantos;
        }
    }
    return quantos == 1 ? achado : nullptr;
}

// Separa o corpo do RENAME pelos ", ". Um pedaço vazio ou fora do padrão recusa na comparação.
std::vector<std::string_view> pedacosSeparados(std::string_view corpo)
{
    std::vector<std::string_view> pedacos;
    std::size_t inicio = 0;
    while (true) {
        const std::size_t fim = corpo.find(", ", inicio);
        if (fim == std::string_view::npos) {
            pedacos.push_back(corpo.substr(inicio));
            return pedacos;
        }
        pedacos.push_back(corpo.substr(inicio, fim - inicio));
        inicio = fim + 2;
    }
}

// Parte "origem TO destino" em duas, se houver exatamente um " TO ".
std::optional<std::pair<std::string_view, std::string_view>> partirNoTo(std::string_view pedaco)
{
    const std::size_t no = pedaco.find(" TO ");
    if (no == std::string_view::npos || pedaco.find(" TO ", no + 1) != std::string_view::npos) {
        return std::nullopt;
    }
    return std::pair{pedaco.substr(0, no), pedaco.substr(no + 4)};
}

// Nome qualificado "banco.tabela": o resto depois de "banco.", se o texto começa por ele.
std::optional<std::string_view> depoisDoBanco(std::string_view texto, std::string_view banco)
{
    const std::optional<std::string_view> resto = detalhe::depoisDe(texto, banco);
    if (!resto || resto->empty() || resto->front() != '.') {
        return std::nullopt;
    }
    return resto->substr(1);
}

// "t TO Pt": a tabela da versão k sai do banco real sem qualificação e entra no lugar com o prefixo.
bool pedacoDoAnterior(std::string_view pedaco, std::string_view tabela, std::string_view prefixo)
{
    const auto partes = partirNoTo(pedaco);
    if (!partes) {
        return false;
    }
    const std::optional<std::string_view> noLugar = detalhe::depoisDe(partes->second, prefixo);
    return partes->first == tabela && noLugar && *noLugar == tabela;
}

// "B.u TO u": a tabela da versão N sai do banco de trabalho qualificado e entra no real sem qualificação.
bool pedacoDoTrabalho(std::string_view pedaco, std::string_view tabela, std::string_view banco)
{
    const auto partes = partirNoTo(pedaco);
    if (!partes) {
        return false;
    }
    const std::optional<std::string_view> daBanco = depoisDoBanco(partes->first, banco);
    return daBanco && *daBanco == tabela && partes->second == tabela;
}

// "B.M TO Pmarca": a tabela-marca do banco de trabalho vira a marca do lugar.
bool pedacoDaMarca(std::string_view pedaco, std::string_view marca, std::string_view banco, std::string_view prefixo)
{
    const auto partes = partirNoTo(pedaco);
    if (!partes) {
        return false;
    }
    const std::optional<std::string_view> daBanco = depoisDoBanco(partes->first, banco);
    const std::optional<std::string_view> noLugar = detalhe::depoisDe(partes->second, prefixo);
    return daBanco && *daBanco == marca && noLugar && *noLugar == kSufixoDaMarca;
}

// Regra 3 do RENAME de um registro: os pedaços de k, depois os de N, por último a marca, nessa ordem e sem sobra.
bool conferirRenomear(const std::vector<EntradaCatalogo>& anterior, const std::vector<EntradaCatalogo>& nova,
                      const LiteralDaTroca& literal, const NomesDoTrabalho& nomes)
{
    const std::optional<std::string_view> corpo = detalhe::depoisDe(detalhe::vista(literal.renomear.texto()), kInicioDoRename);
    if (!corpo) {
        return false;
    }
    const std::vector<std::string_view> pedacos = pedacosSeparados(*corpo);
    if (pedacos.size() != anterior.size() + nova.size() + 1) {
        return false;
    }
    const std::string_view prefixo = prefixoDo(literal.lugar);
    const std::string_view banco = bancoDo(nomes, literal.banco);
    const std::string_view marca = detalhe::vista(nomes.marca);
    std::size_t indice = 0;
    for (const EntradaCatalogo& entrada : anterior) {
        if (!pedacoDoAnterior(pedacos[indice++], detalhe::vista(entrada.tabela), prefixo)) {
            return false;
        }
    }
    for (const EntradaCatalogo& entrada : nova) {
        if (!pedacoDoTrabalho(pedacos[indice++], detalhe::vista(entrada.tabela), banco)) {
            return false;
        }
    }
    return pedacoDaMarca(pedacos[indice], marca, banco, prefixo);
}

// "DROP TABLE Pt": um nome sem qualificação, no lugar com o prefixo.
bool apagaNoLugar(std::string_view texto, std::string_view nome, std::string_view prefixo)
{
    const std::optional<std::string_view> corpo = detalhe::depoisDe(texto, kInicioDoDrop);
    if (!corpo) {
        return false;
    }
    const std::optional<std::string_view> noLugar = detalhe::depoisDe(*corpo, prefixo);
    return noLugar && *noLugar == nome;
}

// Regra 4 do registro de drops de um lugar: um DROP por tabela de k, na ordem, e por último o da marca. Lista fechada.
bool conferirApagar(const std::vector<EntradaCatalogo>& anterior, const LiteraisDoAnterior& registro)
{
    if (registro.apagar.size() != anterior.size() + 1) {
        return false;
    }
    const std::string_view prefixo = prefixoDo(registro.lugar);
    for (std::size_t indice = 0; indice < anterior.size(); ++indice) {
        if (!apagaNoLugar(detalhe::vista(registro.apagar[indice].texto()), detalhe::vista(anterior[indice].tabela), prefixo)) {
            return false;
        }
    }
    return apagaNoLugar(detalhe::vista(registro.apagar.back().texto()), kSufixoDaMarca, prefixo);
}

// Regras 1 a 4 para um par declarado.
bool conferirPar(std::span<const EntradaCatalogo> catalogo, std::span<const LiteralDaTroca> trocas,
                 std::span<const LiteraisDoAnterior> drops, const NomesDoTrabalho& nomes, ParVersoes par)
{
    if (par.versaoAnterior < 1 || par.versaoAnterior >= par.versaoNova) {
        return false;
    }
    const auto anterior = catalogoDaVersao(catalogo, par.versaoAnterior);
    const auto nova = catalogoDaVersao(catalogo, par.versaoNova);
    if (!anterior || !nova || !umRegistroPorCombinacao(trocas, par)) {
        return false;
    }
    for (const LiteralDaTroca& literal : trocas) {
        if (mesmoPar(literal.par, par) && !conferirRenomear(*anterior, *nova, literal, nomes)) {
            return false;
        }
    }
    for (const LugarAnterior lugar : {LugarAnterior::Primeiro, LugarAnterior::Segundo}) {
        const LiteraisDoAnterior* registro = registroUnicoDeDrop(drops, par.versaoAnterior, lugar);
        if (registro == nullptr || !conferirApagar(*anterior, *registro)) {
            return false;
        }
    }
    return true;
}

} // namespace

std::expected<Ddl, Erro> literalDaTroca(std::span<const LiteralDaTroca> literais, ParVersoes par, LugarAnterior lugar,
                                        BancoDeTrabalho banco)
{
    for (const LiteralDaTroca& literal : literais) {
        if (mesmoPar(literal.par, par) && literal.lugar == lugar && literal.banco == banco) {
            return literal.renomear;
        }
    }
    return std::unexpected(parForaDoCatalogo());
}

std::expected<std::span<const Ddl>, Erro> literaisDoDropDoAnterior(std::span<const LiteraisDoAnterior> literais,
                                                                   int versao, LugarAnterior lugar)
{
    for (const LiteraisDoAnterior& registro : literais) {
        if (registro.versao == versao && registro.lugar == lugar) {
            return registro.apagar;
        }
    }
    return std::unexpected(versaoSemDrop());
}

std::expected<void, Erro> conferirLiteraisDaTroca(std::span<const EntradaCatalogo> catalogo,
                                                  std::span<const LiteralDaTroca> trocas,
                                                  std::span<const LiteraisDoAnterior> drops,
                                                  const NomesDoTrabalho& nomes)
{
    const std::vector<ParVersoes> pares = paresDeclarados(trocas);
    for (const ParVersoes& par : pares) {
        if (!conferirPar(catalogo, trocas, drops, nomes, par)) {
            return std::unexpected(catalogoInvalido());
        }
    }
    // Lista fechada: um registro de drops cuja versão não é o k de nenhum par declarado recusa.
    for (const LiteraisDoAnterior& registro : drops) {
        if (!versaoDeclarada(pares, registro.versao)) {
            return std::unexpected(catalogoInvalido());
        }
    }
    return {};
}

} // namespace nl::foundation::sql
