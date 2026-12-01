// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Estado do banco frente à migração e ao anterior (NL-3.1d, passo 3, DA-3.1d.7, .11, .16 e .17, seção 2 do plano). Privado do
// Mid. Função pura: as tabelas, as marcas e o catálogo chegam lidos; nenhuma consulta ao banco aqui, nenhum DROP, nenhum RENAME.

#ifndef NL_MID_PERSISTENCIA_ESTADO_MIGRACAO_H
#define NL_MID_PERSISTENCIA_ESTADO_MIGRACAO_H

#include "nl/base/erro.h"
#include "nl/foundation/sql/copia_catalogo.h"
#include "retencao.h"

#include <QByteArray>
#include <QByteArrayView>

#include <expected>
#include <optional>
#include <span>

namespace nl::mid::persistencia {

/// Linha da nl_ant_marca ou da nl_ant2_marca, como o Mid a lê; as colunas da troca são anuláveis (DA-3.1d.17).
struct MarcaDoAnterior {
    std::optional<QByteArray> dona;
    std::optional<int> versaoAnterior;   // k
    std::optional<int> versaoNova;       // N
    std::optional<InstanteDoServidor> troca;
    std::optional<QByteArray> nomeDaCopia;
    ResultadoPosTroca resultado = ResultadoPosTroca::SemResultado;
};

struct EntradaDoEstado {
    QByteArrayView bancoDaConexao;                                   // SELECT DATABASE() da conexão real
    int versaoDoReal = 0;                                            // da nl_migracao do real
    int versaoDoBinario = 0;                                         // N do binário
    std::span<const QByteArray> tabelasDoReal;                       // todas as tabelas do banco real
    std::optional<MarcaDoAnterior> marcaPrimeiro;                    // linha lida da nl_ant_marca; vazio se a tabela não tem linha
    std::optional<MarcaDoAnterior> marcaSegundo;                     // idem, nl_ant2_marca
    bool restoNoTrabalho = false;                                    // o banco de trabalho tem resto nosso (com a marca)
    std::span<const nl::foundation::sql::EntradaCatalogo> catalogo;  // catálogo de cópia por versão do binário
};

enum class SituacaoDoLugar { Livre, AConferir, Guardado, Retido, LimpezaInterrompida };

struct EstadoDoBanco {
    bool precisaMigrar = false;
    bool restoNoTrabalho = false;
    SituacaoDoLugar primeiro = SituacaoDoLugar::Livre;
    SituacaoDoLugar segundo = SituacaoDoLugar::Livre;
};

/// Erros (códigos fixos, DA-3.1d.11, .7 e .16): migracao.estado_inconsistente, migracao.anterior_alheio, copia.schema_mais_novo.
[[nodiscard]] std::expected<EstadoDoBanco, nl::base::Erro> estadoDoBanco(const EntradaDoEstado& entrada);

struct LugarOcupado {
    SituacaoDoLugar situacao = SituacaoDoLugar::Livre;
    std::optional<InstanteDoServidor> vencimento;
};

/// Recusa com o instante, que não cabe no Erro (código, campo e mensagem fixa): a terceira migração espera até ele (P1).
struct LugaresOcupados {
    nl::base::Erro erro;
    std::optional<InstanteDoServidor> venceEm;
};

[[nodiscard]] std::expected<nl::foundation::sql::LugarAnterior, LugaresOcupados> lugarDaProximaTroca(
    const LugarOcupado& primeiro, const LugarOcupado& segundo);

} // namespace nl::mid::persistencia

#endif // NL_MID_PERSISTENCIA_ESTADO_MIGRACAO_H
