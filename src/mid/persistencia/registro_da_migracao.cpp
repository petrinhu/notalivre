// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Registro dos eventos da migração (NL-3.1d, 6c4, DA-3.1d.15): átomos da allowlist, do nome e dos campos, e o adaptador.

#include "registro_da_migracao.h"

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace nl::mid::persistencia {

namespace flog = nl::foundation::log;

namespace {

// Código que o Log recebe quando o código do evento não segue o formato (6c4b).
constexpr std::string_view codigoForaDoCatalogo = "migracao.codigo_fora_do_catalogo";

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
    // Vazio passa vazio (o sucesso não tem código). Fora de [a-z0-9._], ou acima de 64 caracteres, vira o código fixo.
    constexpr std::size_t tamanhoMaximo = 64;
    if (codigo.empty()) {
        return {};
    }
    bool segueOFormato = codigo.size() <= tamanhoMaximo;
    for (const char c : codigo) {
        const bool minusculoOuDigito = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
        if (!minusculoOuDigito && c != '.' && c != '_') {
            segueOFormato = false;
            break;
        }
    }
    return segueOFormato ? std::string{codigo} : std::string{codigoForaDoCatalogo};
}

void RegistroEmLog::registrar(const EventoDaMigracao& evento) noexcept
{
    // O log não derruba a migração (6c4b): o erro de escrita do Log, e a falha de alocação ao montar a linha, não saem daqui.
    // A falha de alocação não se simula em unidade, por isso não há teste para este ramo.
    try {
        EventoDaMigracao filtrado = evento;
        filtrado.codigo = QByteArray::fromStdString(codigoParaOLog(evento.codigo.toStdString()));
        static_cast<void>(log_.registrar(nivelDo(filtrado), nomeDoEvento(filtrado.tipo), camposDoEvento(filtrado)));
    } catch (...) {
        // Sem ação: o desfecho da migração já está decidido, e o registro é só observação.
    }
}

void RegistroEmLog::registrarLimpeza(const EventoDaLimpeza&) noexcept
{
    // Stub do R7d: o evento migracao.limpeza ainda não é gravado no log (G7d).
}

} // namespace nl::mid::persistencia
