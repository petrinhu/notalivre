// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Registro dos eventos da migração (NL-3.1d, 6c4, DA-3.1d.15): átomos da allowlist, do nome e dos campos, e o adaptador.

#include "registro_da_migracao.h"

#include <string>
#include <string_view>
#include <vector>

namespace nl::mid::persistencia {

namespace flog = nl::foundation::log;

namespace {

// Nível do registro: o evento de fim sem aviso é informação; a recusa e o fim com aviso (anterior retido) são aviso.
flog::Nivel nivelDo(const EventoDaMigracao& evento)
{
    if (evento.tipo == TipoDoEvento::Recusa || !evento.codigo.isEmpty()) {
        return flog::Nivel::Aviso;
    }
    return flog::Nivel::Info;
}

} // namespace

std::string_view nomeDoEvento(TipoDoEvento tipo) noexcept
{
    switch (tipo) {
    case TipoDoEvento::Fim:
        return "migracao.fim";
    case TipoDoEvento::Recusa:
        return "migracao.recusa";
    }
    return "migracao.recusa";  // falha fechada: tipo desconhecido vira recusa, nunca some
}

std::vector<flog::Campo> camposDoEvento(const EventoDaMigracao& evento)
{
    return {
        flog::Campo{"codigo", evento.codigo.toStdString()},
        flog::Campo{"versaoAnterior", std::to_string(evento.versaoAnterior)},
        flog::Campo{"versaoNova", std::to_string(evento.versaoNova)},
        flog::Campo{"tabelas", std::to_string(evento.tabelas)},
        flog::Campo{"tamanhoBytes", std::to_string(evento.tamanhoBytes)},
        flog::Campo{"duracaoMs", std::to_string(evento.duracaoMs)},
    };
}

std::vector<flog::DeclaracaoCampo> allowlistDaMigracao()
{
    return {
        flog::DeclaracaoCampo{"codigo", flog::Regra::Cru},
        flog::DeclaracaoCampo{"versaoAnterior", flog::Regra::Cru},
        flog::DeclaracaoCampo{"versaoNova", flog::Regra::Cru},
        flog::DeclaracaoCampo{"tabelas", flog::Regra::Cru},
        flog::DeclaracaoCampo{"tamanhoBytes", flog::Regra::Cru},
        flog::DeclaracaoCampo{"duracaoMs", flog::Regra::Cru},
    };
}

std::vector<std::string> catalogoDeEventosDaMigracao()
{
    return {std::string{nomeDoEvento(TipoDoEvento::Fim)}, std::string{nomeDoEvento(TipoDoEvento::Recusa)}};
}

std::string codigoParaOLog(std::string_view codigo)
{
    // Esboço do R6c4b: ainda não filtra o formato; o G6c4b põe a regra [a-z0-9._] com até 64 caracteres.
    return std::string{codigo};
}

void RegistroEmLog::registrar(const EventoDaMigracao& evento) noexcept
{
    // O Log devolve erro só de escrita; a migração já tem o desfecho e não cai por causa do registro (6c4).
    static_cast<void>(log_.registrar(nivelDo(evento), nomeDoEvento(evento.tipo), camposDoEvento(evento)));
}

} // namespace nl::mid::persistencia
