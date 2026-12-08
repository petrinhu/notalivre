// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Entrada do estado da migração (NL-3.1d, passo 6a3, emenda 4.6 itens 3 e 5): funções puras sobre as marcas lidas, o
// instante do servidor e o catálogo. Privado do Mid; o cabeçalho público não o inclui (NF-02).

#ifndef NL_MID_PERSISTENCIA_ENTRADA_DO_ESTADO_H
#define NL_MID_PERSISTENCIA_ENTRADA_DO_ESTADO_H

#include "estado_migracao.h"
#include "nl/mid/persistencia/migracao_banco.h"

#include <expected>
#include <optional>

namespace nl::mid::persistencia {

struct LugaresDoEstado {
    LugarOcupado primeiro;
    LugarOcupado segundo;
};

/// Marca crua de uma linha: nenhuma linha dá nullopt; forma estranha dá migracao.estado_inconsistente.
[[nodiscard]] std::expected<std::optional<MarcaDoAnterior>, nl::base::Erro> marcaDaLinha(
    const nl::foundation::sql::Linhas& linhas);

/// Instante do servidor como inteiro: uma linha com uma coluna inteira. Outra forma dá migracao.estado_inconsistente,
/// sem passar por semTextoDoServidor (emenda 4.6 item 5).
[[nodiscard]] std::expected<qint64, nl::base::Erro> instanteDaLinha(const nl::foundation::sql::Linhas& linhas);

/// Coluna cifrada que sai entre a versão k e a em uso (tabela ou coluna). Pura: sem coluna cifrada, nenhuma ausente na versão em uso.
[[nodiscard]] bool cifradaSaiDoAnterior(const CatalogoDeCopia& produto, int versaoDoAnterior, int versaoEmUso);

/// Mesma regra de cifradaSai para uma marca que pode não existir (a marca do lugar, ou nenhuma).
[[nodiscard]] bool cifradaSaiDaMarca(const CatalogoDeCopia& produto, const std::optional<MarcaDoAnterior>& marca, int versaoEmUso);

/// Estado dos cofres para o prazo: só lido quando alguma cifrada sai. Indisponível segura como atrasado; outro erro sai como veio.
[[nodiscard]] std::expected<EstadoDosCofres, nl::base::Erro> estadoDosCofres(VersoesDosCofres& cofres, bool cifradaSaiAlgum);

/// Só é chamada com os dois lugares ocupados; é aí que o orquestrador lê agoraDoServidor (4.3, passo 4b).
[[nodiscard]] std::expected<LugaresDoEstado, nl::base::Erro> lugaresOcupados(
    const CatalogoDeCopia& produto, const EstadoDoBanco& estado, int versaoEmUso,
    const std::optional<MarcaDoAnterior>& marcaPrimeiro, const std::optional<MarcaDoAnterior>& marcaSegundo,
    InstanteDoServidor agora, VersoesDosCofres& cofres);

} // namespace nl::mid::persistencia

#endif // NL_MID_PERSISTENCIA_ENTRADA_DO_ESTADO_H
