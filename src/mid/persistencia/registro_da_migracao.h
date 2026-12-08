// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Registro dos eventos da migração (NL-3.1d, 6c4, DA-3.1d.15): a allowlist da ADR-0005 e o adaptador sobre o Log da Foundation.
// Privado do Mid (NF-02): só a migração e os testes o incluem.

#ifndef NL_MID_PERSISTENCIA_REGISTRO_DA_MIGRACAO_H
#define NL_MID_PERSISTENCIA_REGISTRO_DA_MIGRACAO_H

#include "nl/mid/persistencia/migracao_banco.h"

#include <nl/foundation/log/log.h>
#include <nl/foundation/log/redacao.h>

#include <string>
#include <vector>

namespace nl::mid::persistencia {

/// Campos do evento, com o nome e o valor de cada um (esboço do R6c4: ainda não monta nada).
[[nodiscard]] std::vector<nl::foundation::log::Campo> camposDoEvento(const EventoDaMigracao& evento);

/// Allowlist dos eventos da migração (esboço do R6c4).
[[nodiscard]] std::vector<nl::foundation::log::DeclaracaoCampo> allowlistDaMigracao();

/// Catálogo fechado dos nomes de evento da migração (esboço do R6c4).
[[nodiscard]] std::vector<std::string> catalogoDeEventosDaMigracao();

/// Adaptador do registro sobre o Log. A escrita que falha não derruba a migração: o erro do Log não sai daqui.
class RegistroEmLog final : public RegistroDaMigracao {
public:
    explicit RegistroEmLog(nl::foundation::log::Log& log) : log_{log} {}
    void registrar(const EventoDaMigracao&) noexcept override {}  // esboço do R6c4: ainda não registra

private:
    nl::foundation::log::Log& log_;
};

} // namespace nl::mid::persistencia

#endif // NL_MID_PERSISTENCIA_REGISTRO_DA_MIGRACAO_H
