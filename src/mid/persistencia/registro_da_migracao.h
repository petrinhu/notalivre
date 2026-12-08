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
#include <string_view>
#include <vector>

namespace nl::mid::persistencia {

/// Nome do evento no Log: catálogo fechado de dois nomes (`migracao.fim` e `migracao.recusa`).
[[nodiscard]] std::string_view nomeDoEvento(TipoDoEvento tipo) noexcept;

/// Campos do evento, com o nome e o valor de cada um: só os seis da allowlist, nenhum caminho, nome ou valor de dado.
[[nodiscard]] std::vector<nl::foundation::log::Campo> camposDoEvento(const EventoDaMigracao& evento);

/// Allowlist do registro da migração: os seis campos do fim e da recusa, e os três da trilha da limpeza (`acao`, `lugar`,
/// `instanteServidor`), todos com a regra `Cru` (código, número e texto fixo, sem texto livre).
[[nodiscard]] std::vector<nl::foundation::log::DeclaracaoCampo> allowlistDaMigracao();

/// Catálogo fechado dos nomes de evento da migração: `migracao.fim`, `migracao.recusa` e `migracao.limpeza`.
[[nodiscard]] std::vector<std::string> catalogoDeEventosDaMigracao();

/// Código do evento para o Log: devolve o código como veio quando segue o formato (só [a-z0-9._], até 64 caracteres);
/// fora dele, devolve `migracao.codigo_fora_do_catalogo`, para que nenhum texto livre chegue ao log.
[[nodiscard]] std::string codigoParaOLog(std::string_view codigo);

/// Adaptador do registro sobre o Log. A escrita que falha não derruba a migração: o erro do Log não sai daqui.
class RegistroEmLog final : public RegistroDaMigracao {
public:
    explicit RegistroEmLog(nl::foundation::log::Log& log) : log_{log} {}
    void registrar(const EventoDaMigracao& evento) noexcept override;
    void registrarLimpeza(const EventoDaLimpeza& evento) noexcept override;

private:
    nl::foundation::log::Log& log_;
};

} // namespace nl::mid::persistencia

#endif // NL_MID_PERSISTENCIA_REGISTRO_DA_MIGRACAO_H
