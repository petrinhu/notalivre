// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Adaptador real do estado da migração sobre o executor (NL-3.1d, passo 6a3, ordem seção 4.3). SQL literal por lugar, com
// o prefixo da macro da Foundation; o instante sai como inteiro (decisão 9). O gancho dos cofres de hoje é contrato.

#include "adaptadores_copia.h"
#include "entrada_do_estado.h"
#include "nl/mid/persistencia/migracao_banco.h"

#include <nl/foundation/sql/consulta.h>
#include <nl/foundation/sql/copia_catalogo.h>
#include <nl/foundation/sql/executor.h>
#include <nl/foundation/sql/parametro.h>

#include <QByteArray>

#include <span>

namespace nl::mid::persistencia {

namespace sql = nl::foundation::sql;

namespace {

// Erro de estado do adaptador: código já existente, texto fixo (NF-18).
nl::base::Erro erroDeEstado()
{
    return nl::base::Erro{"migracao.estado_inconsistente", std::nullopt,
                          "o estado do banco não corresponde a nenhum ponto da migração; nada foi apagado"};
}

// Um SELECT literal por lugar: o prefixo vem da macro da Foundation e o instante sai como inteiro, pelo mesmo
// 62167219200 de TO_SECONDS de 1970 (decisão 9). Lugar fora do enum devolve nulo, que o chamador recusa.
const sql::Consulta* consultaDaMarca(sql::LugarAnterior lugar)
{
    static const sql::Consulta primeiro = sql::Consulta::de(
        "SELECT dona, versao_nova, versao_anterior, TO_SECONDS(troca_em) - 62167219201, nome_da_copia, resultado_pos_troca "
        "FROM " NL_PREFIXO_DO_ANTERIOR "marca");
    static const sql::Consulta segundo = sql::Consulta::de(
        "SELECT dona, versao_nova, versao_anterior, TO_SECONDS(troca_em) - 62167219201, nome_da_copia, resultado_pos_troca "
        "FROM " NL_PREFIXO_DO_ANTERIOR2 "marca");
    switch (lugar) {
    case sql::LugarAnterior::Primeiro:
        return &primeiro;
    case sql::LugarAnterior::Segundo:
        return &segundo;
    }
    return nullptr;
}

class EstadoDoRealSql final : public EstadoDoReal {
public:
    explicit EstadoDoRealSql(sql::Executor& executor) : executor_(executor) {}

    Resultado<sql::Linhas> lerMarca(sql::LugarAnterior lugar) override
    {
        const sql::Consulta* consulta = consultaDaMarca(lugar);
        if (consulta == nullptr) {
            return std::unexpected(erroDeEstado());
        }
        const auto linhas = executor_.consultar(*consulta, std::span<const sql::Parametro>{});
        if (!linhas) {
            return std::unexpected(semTextoDoServidor(linhas.error()));
        }
        return *linhas;
    }

    Resultado<qint64> agoraDoServidor() override
    {
        static const sql::Consulta agora = sql::Consulta::de("SELECT TO_SECONDS(UTC_TIMESTAMP()) - 62167219200");
        const auto linhas = executor_.consultar(agora, std::span<const sql::Parametro>{});
        if (!linhas) {
            return std::unexpected(semTextoDoServidor(linhas.error()));
        }
        // Erro de forma sai como veio: não passa por semTextoDoServidor (emenda 4.6 item 5).
        const auto instante = instanteDaLinha(*linhas);
        if (!instante) {
            return std::unexpected(instante.error());
        }
        return *instante;
    }

private:
    sql::Executor& executor_;
};

// Gancho sem implementação: recusa com cofre.indisponivel, que o orquestrador segura como atrasado.
class CofresSemGancho final : public VersoesDosCofres {
public:
    Resultado<bool> cofreAtrasado() override
    {
        return std::unexpected(nl::base::Erro{"cofre.indisponivel", std::nullopt,
                                              "a versão dos cofres não está disponível"});
    }
};

} // namespace

std::unique_ptr<EstadoDoReal> estadoDoRealSobre(sql::Executor& executor)
{
    return std::make_unique<EstadoDoRealSql>(executor);
}

std::unique_ptr<VersoesDosCofres> cofresSemGancho()
{
    return std::make_unique<CofresSemGancho>();
}

} // namespace nl::mid::persistencia
