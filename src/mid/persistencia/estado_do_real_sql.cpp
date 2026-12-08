// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Adaptador real do estado da migração sobre o executor (NL-3.1d, passo 6a3, ordem seção 4.3). Os dois métodos são esboços do
// R6a3 (SQL literal entra no G6a3); o gancho dos cofres de hoje é contrato e já está completo.

#include "entrada_do_estado.h"
#include "nl/mid/persistencia/migracao_banco.h"

#include <QByteArray>

namespace nl::mid::persistencia {

namespace {

// Adaptador de hoje: o executor entra por referência e nenhum método o usa ainda (esboço).
class EstadoDoRealSql final : public EstadoDoReal {
public:
    explicit EstadoDoRealSql(nl::foundation::sql::Executor& executor) : executor_(executor) {}

    Resultado<nl::foundation::sql::Linhas> lerMarca(nl::foundation::sql::LugarAnterior lugar) override
    {
        static_cast<void>(lugar);
        return std::unexpected(nl::base::Erro{"migracao.nao_implementado", std::nullopt, "não implementado"});
    }

    Resultado<qint64> agoraDoServidor() override
    {
        return std::unexpected(nl::base::Erro{"migracao.nao_implementado", std::nullopt, "não implementado"});
    }

private:
    nl::foundation::sql::Executor& executor_;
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

std::unique_ptr<EstadoDoReal> estadoDoRealSobre(nl::foundation::sql::Executor& executor)
{
    return std::make_unique<EstadoDoRealSql>(executor);
}

std::unique_ptr<VersoesDosCofres> cofresSemGancho()
{
    return std::make_unique<CofresSemGancho>();
}

} // namespace nl::mid::persistencia
