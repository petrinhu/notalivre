// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa

// Porta de escrita (NL-3.1d, passo 5b, DA-3.1d.3): toda escrita do app no banco real passa por aqui. A porta toma a trava
// da base, recusa se a migração está em curso, confere a versão do schema e roda o corpo numa transação. A trava tomada
// sai em todo caminho.

#include <nl/mid/persistencia/escrita_no_banco.h>

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace nl::mid::persistencia {

namespace {

using Corpo = std::function<std::expected<void, nl::base::Erro>()>;

nl::base::Erro erroDaPorta(const char* codigo, const char* mensagem)
{
    return nl::base::Erro{codigo, std::nullopt, mensagem};
}

nl::base::Erro migracaoEmCursoErro()
{
    return erroDaPorta("migracao.em_curso", "o banco está sendo atualizado; tente de novo quando a atualização terminar");
}

nl::base::Erro escritaOcupadaErro()
{
    return erroDaPorta("escrita.ocupada", "outra gravação está em curso neste banco; tente de novo em instantes");
}

nl::base::Erro schemaDiferenteErro()
{
    return erroDaPorta("migracao.schema_diferente", "o banco está numa versão diferente da deste app");
}

nl::base::Erro travaNaoSoltaErro()
{
    return erroDaPorta("escrita.trava_nao_solta", "a gravação foi feita, mas a trava do banco não foi solta");
}

// Versão do real: a sequência exata 1 a N, toda com sucesso 1. Qualquer outra forma é schema diferente (fail-closed).
std::expected<int, nl::base::Erro> versaoDoReal(const std::vector<nl::foundation::sql::LinhaMigracaoBanco>& linhas)
{
    if (linhas.empty()) {
        return std::unexpected(schemaDiferenteErro());
    }
    for (std::size_t i = 0; i < linhas.size(); ++i) {
        const auto& linha = linhas[i];
        if (linha.versao != static_cast<int>(i) + 1 || linha.sucesso != 1) {
            return std::unexpected(schemaDiferenteErro());
        }
    }
    return static_cast<int>(linhas.size());
}

// A trava da base não saiu para esta sessão: se a migração está em curso, a recusa é migracao.em_curso; senão, escrita.ocupada.
// Erro da consulta de uso sai como veio.
nl::base::Erro recusaDaTrava(ConexaoDaEscrita& conexao, const nl::base::Erro& daTrava)
{
    if (daTrava.codigo() != "migracao.trava_ocupada") {
        return daTrava;
    }
    const auto emCurso = conexao.migracaoEmCurso();
    if (!emCurso) {
        return emCurso.error();
    }
    if (*emCurso) {
        return migracaoEmCursoErro();
    }
    return escritaOcupadaErro();
}

// Lê as migrações, confere a versão do real contra a do binário e roda o corpo numa transação da frente.
std::expected<void, nl::base::Erro> escreverComTrava(ConexaoDaEscrita& conexao, int versaoDoBinario, const Corpo& corpo)
{
    auto migracoes = conexao.lerMigracoes();
    if (!migracoes) {
        return std::unexpected(migracoes.error());
    }
    auto versao = versaoDoReal(*migracoes);
    if (!versao) {
        return std::unexpected(versao.error());
    }
    if (*versao != versaoDoBinario) {
        return std::unexpected(schemaDiferenteErro());
    }
    return conexao.transacao(corpo);
}

} // namespace

std::expected<void, nl::base::Erro> comEscritaNoBanco(ConexaoDaEscrita& conexao, int versaoDoBinario, const Corpo& corpo)
{
    auto tomada = conexao.tomarTravaDaBase();
    if (!tomada) {
        return std::unexpected(recusaDaTrava(conexao, tomada.error()));
    }

    // R4 da revisão do CISO: a migração em curso se confere com a base já tomada. A soltura que falha aqui não vira
    // escrita.trava_nao_solta, porque nada foi gravado (pendência 2 do CTO): o erro primário é o que sai.
    const auto emCurso = conexao.migracaoEmCurso();
    if (!emCurso) {
        static_cast<void>(conexao.soltarTravaDaBase());
        return std::unexpected(emCurso.error());
    }
    if (*emCurso) {
        static_cast<void>(conexao.soltarTravaDaBase());
        return std::unexpected(migracaoEmCursoErro());
    }

    auto resultado = escreverComTrava(conexao, versaoDoBinario, corpo);
    const auto soltada = conexao.soltarTravaDaBase();
    if (!resultado) {
        return std::unexpected(resultado.error());
    }
    if (!soltada) {
        return std::unexpected(travaNaoSoltaErro());
    }
    return {};
}

} // namespace nl::mid::persistencia
