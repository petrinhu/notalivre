// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Entrada do estado da migração (NL-3.1d, passo 6a3). Esboços do R6a3: cada função devolve o código de esboço, e o corpo de
// contrato entra no G6a3 (ordem 4.3 e 4.6 item 5).

#include "entrada_do_estado.h"

namespace nl::mid::persistencia {

namespace {

nl::base::Erro naoImplementado()
{
    return nl::base::Erro{"migracao.nao_implementado", std::nullopt, "não implementado"};
}

} // namespace

std::expected<std::optional<MarcaDoAnterior>, nl::base::Erro> marcaDaLinha(const nl::foundation::sql::Linhas& linhas)
{
    static_cast<void>(linhas);
    return std::unexpected(naoImplementado()); // esboço do R6a3
}

std::expected<qint64, nl::base::Erro> instanteDaLinha(const nl::foundation::sql::Linhas& linhas)
{
    static_cast<void>(linhas);
    return std::unexpected(naoImplementado());
}

bool cifradaSaiDoAnterior(const CatalogoDeCopia& produto, int versaoDoAnterior, int versaoEmUso)
{
    static_cast<void>(produto);
    static_cast<void>(versaoDoAnterior);
    static_cast<void>(versaoEmUso);
    return false;
}

std::expected<LugaresDoEstado, nl::base::Erro> lugaresOcupados(
    const CatalogoDeCopia& produto, const EstadoDoBanco& estado, int versaoEmUso,
    const std::optional<MarcaDoAnterior>& marcaPrimeiro, const std::optional<MarcaDoAnterior>& marcaSegundo,
    InstanteDoServidor agora, VersoesDosCofres& cofres)
{
    static_cast<void>(produto);
    static_cast<void>(estado);
    static_cast<void>(versaoEmUso);
    static_cast<void>(marcaPrimeiro);
    static_cast<void>(marcaSegundo);
    static_cast<void>(agora);
    static_cast<void>(cofres);
    return std::unexpected(naoImplementado());
}

} // namespace nl::mid::persistencia
