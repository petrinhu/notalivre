// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Registro dos eventos da migração (NL-3.1d, 6c4): esboço do R, só para compilar e para as linhas nascerem vermelhas.

#include "registro_da_migracao.h"

namespace nl::mid::persistencia {

std::vector<nl::foundation::log::Campo> camposDoEvento(const EventoDaMigracao&)
{
    return {};
}

std::vector<nl::foundation::log::DeclaracaoCampo> allowlistDaMigracao()
{
    return {};
}

std::vector<std::string> catalogoDeEventosDaMigracao()
{
    return {};
}

} // namespace nl::mid::persistencia
