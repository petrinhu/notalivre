// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Entrada do estado da migração (NL-3.1d, passo 6a3, emenda 4.6 itens 3 e 5): funções puras sobre as marcas lidas, o
// instante do servidor e o catálogo. Nenhuma consulta ao banco aqui.

#include "entrada_do_estado.h"

#include "retencao.h"

#include <algorithm>
#include <limits>
#include <variant>

namespace nl::mid::persistencia {

namespace sql = nl::foundation::sql;

namespace {

// Código e texto fixos (NF-18): sem nome, caminho, instante ou valor.
nl::base::Erro estadoInconsistente()
{
    return nl::base::Erro{"migracao.estado_inconsistente", std::nullopt,
                          "o estado do banco não corresponde a nenhum ponto da migração; nada foi apagado"};
}

// Maior instante que o DATETIME do servidor guarda (9999-12-31 23:59:59 UTC). Fora de [0, este valor] é estado inconsistente
// (emenda 5.7 item 2 e 5.8 item 2): um instante negativo ou estourado não entra em conta de prazo.
constexpr qint64 kMaiorInstanteDoServidor = 253402300799;

bool instanteNaFaixa(qint64 instante)
{
    return instante >= 0 && instante <= kMaiorInstanteDoServidor;
}

// Coluna inteira ou nula. Outro tipo de valor é estado inconsistente.
std::expected<std::optional<qint64>, nl::base::Erro> inteiroOpcional(const sql::Valor& valor)
{
    if (std::holds_alternative<sql::Nulo>(valor)) {
        return std::optional<qint64>{};
    }
    if (std::holds_alternative<qint64>(valor)) {
        return std::optional<qint64>{std::get<qint64>(valor)};
    }
    return std::unexpected(estadoInconsistente());
}

// Coluna de bytes ou nula. Outro tipo de valor é estado inconsistente.
std::expected<std::optional<QByteArray>, nl::base::Erro> bytesOpcional(const sql::Valor& valor)
{
    if (std::holds_alternative<sql::Nulo>(valor)) {
        return std::optional<QByteArray>{};
    }
    if (std::holds_alternative<QByteArray>(valor)) {
        return std::optional<QByteArray>{std::get<QByteArray>(valor)};
    }
    return std::unexpected(estadoInconsistente());
}

// Versão (k ou N): inteiro que cabe em int, ou nulo. Fora disso é estado inconsistente.
std::expected<std::optional<int>, nl::base::Erro> versaoOpcional(const sql::Valor& valor)
{
    const auto inteiro = inteiroOpcional(valor);
    if (!inteiro) {
        return std::unexpected(inteiro.error());
    }
    if (!inteiro->has_value()) {
        return std::optional<int>{};
    }
    const qint64 versao = **inteiro;
    if (versao < std::numeric_limits<int>::min() || versao > std::numeric_limits<int>::max()) {
        return std::unexpected(estadoInconsistente());
    }
    return std::optional<int>{static_cast<int>(versao)};
}

// Resultado da conferência pós-troca: nulo é sem resultado, 1 é aprovada, qualquer outro inteiro é retido (decisão c
// do CISO: só o 1 libera o prazo).
std::expected<ResultadoPosTroca, nl::base::Erro> resultadoDaLinha(const sql::Valor& valor)
{
    const auto inteiro = inteiroOpcional(valor);
    if (!inteiro) {
        return std::unexpected(inteiro.error());
    }
    if (!inteiro->has_value()) {
        return ResultadoPosTroca::SemResultado;
    }
    return **inteiro == 1 ? ResultadoPosTroca::Aprovada : ResultadoPosTroca::Retido;
}

// Verdadeiro se a coluna existe na tabela da versão dada. Tabela que sumiu da versão conta como coluna que sumiu.
bool colunaSobreviveNaVersao(const CatalogoDeCopia& produto, QByteArrayView tabela, QByteArrayView coluna, int versao)
{
    for (const EntradaDeCopia& entrada : produto.tabelas) {
        if (entrada.catalogo.tabela != tabela || !presenteNaVersao(entrada.catalogo, versao)) {
            continue;
        }
        const auto colunas = entrada.catalogo.colunas;
        if (std::any_of(colunas.begin(), colunas.end(),
                        [coluna](const sql::ColunaCatalogo& candidata) { return candidata.nome == coluna; })) {
            return true;
        }
    }
    return false;
}

// Verdadeiro se alguma coluna cifrada da versão do anterior não sobrevive até a versão em uso.
bool cifradaSai(const CatalogoDeCopia& produto, int versaoDoAnterior, int versaoEmUso)
{
    for (const EntradaDeCopia& entrada : produto.tabelas) {
        if (!presenteNaVersao(entrada.catalogo, versaoDoAnterior)) {
            continue;
        }
        for (const sql::ColunaCatalogo& coluna : entrada.catalogo.colunas) {
            if (coluna.cifrada && !colunaSobreviveNaVersao(produto, entrada.catalogo.tabela, coluna.nome, versaoEmUso)) {
                return true;
            }
        }
    }
    return false;
}

} // namespace

// Mesma regra de cifradaSai, para uma marca que pode não existir.
bool cifradaSaiDaMarca(const CatalogoDeCopia& produto, const std::optional<MarcaDoAnterior>& marca, int versaoEmUso)
{
    return marca && marca->versaoAnterior && cifradaSai(produto, *marca->versaoAnterior, versaoEmUso);
}

// Estado dos cofres para o prazo. O gancho só é lido quando uma coluna cifrada sai (passo 4b). Cofre indisponível
// segura como atrasado (decisão 3 da noite, ratificada); outro erro sai como veio.
std::expected<EstadoDosCofres, nl::base::Erro> estadoDosCofres(VersoesDosCofres& cofres, bool cifradaSaiAlgum)
{
    if (!cifradaSaiAlgum) {
        return EstadoDosCofres::EmDia;
    }
    const auto atrasado = cofres.cofreAtrasado();
    if (atrasado) {
        return *atrasado ? EstadoDosCofres::Atrasado : EstadoDosCofres::EmDia;
    }
    if (atrasado.error().codigo() == "cofre.indisponivel") {
        return EstadoDosCofres::Indisponivel;
    }
    return std::unexpected(atrasado.error());
}

namespace {

// Lugar ocupado com o vencimento da marca. Sem troca na marca, o estado é inconsistente.
std::expected<LugarOcupado, nl::base::Erro> lugarDaMarca(const std::optional<MarcaDoAnterior>& marca,
                                                        SituacaoDoLugar situacao, bool cifradaSaiNoLugar,
                                                        EstadoDosCofres cofres, InstanteDoServidor agora)
{
    if (!marca || !marca->troca) {
        return std::unexpected(estadoInconsistente());
    }
    const PrazoDoAnterior prazo = prazoDoAnterior(*marca->troca, marca->resultado, cifradaSaiNoLugar, cofres, agora);
    return LugarOcupado{situacao, prazo.vencimento};
}

} // namespace

std::expected<std::optional<MarcaDoAnterior>, nl::base::Erro> marcaDaLinha(const sql::Linhas& linhas)
{
    if (linhas.isEmpty()) {
        return std::optional<MarcaDoAnterior>{};
    }
    // Seis colunas, na ordem do SELECT do adaptador: dona, versao_anterior, versao_nova, troca_em, nome_da_copia e
    // resultado_pos_troca.
    if (linhas.size() != 1 || linhas.front().size() != 6) {
        return std::unexpected(estadoInconsistente());
    }
    const sql::Linha& linha = linhas.front();
    const auto dona = bytesOpcional(linha[0]);
    const auto versaoAnterior = versaoOpcional(linha[1]);
    const auto versaoNova = versaoOpcional(linha[2]);
    const auto troca = inteiroOpcional(linha[3]);
    const auto nome = bytesOpcional(linha[4]);
    const auto resultado = resultadoDaLinha(linha[5]);
    if (!dona || !versaoAnterior || !versaoNova || !troca || !nome || !resultado) {
        return std::unexpected(estadoInconsistente());
    }
    MarcaDoAnterior marca;
    marca.dona = *dona;
    marca.versaoAnterior = *versaoAnterior;
    marca.versaoNova = *versaoNova;
    if (troca->has_value()) {
        if (!instanteNaFaixa(**troca)) {
            return std::unexpected(estadoInconsistente());
        }
        marca.troca = InstanteDoServidor{**troca};
    }
    marca.nomeDaCopia = *nome;
    marca.resultado = *resultado;
    return std::optional<MarcaDoAnterior>{marca};
}

std::expected<qint64, nl::base::Erro> instanteDaLinha(const sql::Linhas& linhas)
{
    if (linhas.size() != 1 || linhas.front().size() != 1) {
        return std::unexpected(estadoInconsistente());
    }
    const auto instante = inteiroOpcional(linhas.front()[0]);
    if (!instante || !instante->has_value() || !instanteNaFaixa(**instante)) {
        return std::unexpected(estadoInconsistente());
    }
    return **instante;
}

bool cifradaSaiDoAnterior(const CatalogoDeCopia& produto, int versaoDoAnterior, int versaoEmUso)
{
    return cifradaSai(produto, versaoDoAnterior, versaoEmUso);
}

std::expected<LugaresDoEstado, nl::base::Erro> lugaresOcupados(
    const CatalogoDeCopia& produto, const EstadoDoBanco& estado, int versaoEmUso,
    const std::optional<MarcaDoAnterior>& marcaPrimeiro, const std::optional<MarcaDoAnterior>& marcaSegundo,
    InstanteDoServidor agora, VersoesDosCofres& cofres)
{
    // Só é chamada com os dois lugares ocupados: o agora do servidor é lido antes, só nesse caso (passo 4b).
    // Lugar ocupado sem marca completa é estado inconsistente, e nunca "cifrada não sai" (emenda 5.8 item 3).
    const bool ocupadoSemMarcaCompleta =
        (estado.primeiro != SituacaoDoLugar::Livre
         && (!marcaPrimeiro || !marcaPrimeiro->versaoAnterior || !marcaPrimeiro->troca))
        || (estado.segundo != SituacaoDoLugar::Livre
            && (!marcaSegundo || !marcaSegundo->versaoAnterior || !marcaSegundo->troca));
    if (ocupadoSemMarcaCompleta) {
        return std::unexpected(estadoInconsistente());
    }
    const bool cifradaPrimeiro = cifradaSaiDaMarca(produto, marcaPrimeiro, versaoEmUso);
    const bool cifradaSegundo = cifradaSaiDaMarca(produto, marcaSegundo, versaoEmUso);
    const auto cofresDoLugar = estadoDosCofres(cofres, cifradaPrimeiro || cifradaSegundo);
    if (!cofresDoLugar) {
        return std::unexpected(cofresDoLugar.error());
    }
    const auto primeiro = lugarDaMarca(marcaPrimeiro, estado.primeiro, cifradaPrimeiro, *cofresDoLugar, agora);
    if (!primeiro) {
        return std::unexpected(primeiro.error());
    }
    const auto segundo = lugarDaMarca(marcaSegundo, estado.segundo, cifradaSegundo, *cofresDoLugar, agora);
    if (!segundo) {
        return std::unexpected(segundo.error());
    }
    return LugaresDoEstado{*primeiro, *segundo};
}

} // namespace nl::mid::persistencia
