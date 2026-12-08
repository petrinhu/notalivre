// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Arranjo comum dos executáveis do passo 8a (NL-3.1d, ordem seção 2.3): as duas contas do par, a da conexão do app (produto,
// 8 privilégios) e a de administração do teste (cria e apaga os bancos de teste). Só para os executáveis novos; os gêmeos de
// tst_copia_banco.cpp e tst_travas_banco.cpp vão à W9A (ordem seção 11, item W9A-1). Nenhuma senha vai a log.
#ifndef NL_TESTE_BANCO_ARRANJO_DO_PRODUTO_H
#define NL_TESTE_BANCO_ARRANJO_DO_PRODUTO_H

#include "ambiente_banco.h"
#include "impressao_banco.h"

#include <nl/base/erro.h>
#include <nl/foundation/sql/dados_conexao.h>
#include <nl/foundation/sql/executor.h>
#include <nl/mid/persistencia/operacoes_copia_banco.h>

#include <QByteArray>
#include <QByteArrayView>
#include <QString>
#include <QtGlobal>

#include <expected>
#include <optional>

namespace sql = nl::foundation::sql;

namespace {

struct ArranjoDoTeste {
    std::optional<DadosBanco> dados;
    QByteArray senha;       // conta do produto
    QByteArray senhaAdmin;  // conta de administração do teste
    QByteArray falta;
};

// Dados do servidor e as duas senhas. Sem variável ou sem arquivo, a falta vai na mensagem e o slot falha, nunca pula.
ArranjoDoTeste arranjoDoTeste()
{
    ArranjoDoTeste arranjo;
    arranjo.dados = dadosDoAmbiente();
    if (!arranjo.dados) {
        arranjo.falta = QByteArrayLiteral("NL_BANCO_* ausente ou inválido: o teste do banco falha, nunca pula");
        return arranjo;
    }
    const auto senha = senhaDoArquivo(arranjo.dados->arquivoSenhaProduto);
    if (!senha) {
        arranjo.falta = QByteArrayLiteral("arquivo da senha da conta do produto ausente ou vazio");
        return arranjo;
    }
    const auto senhaAdmin = senhaDoArquivo(arranjo.dados->arquivoSenha);
    if (!senhaAdmin) {
        arranjo.falta = QByteArrayLiteral("arquivo da senha da conta de administração ausente ou vazio");
        return arranjo;
    }
    arranjo.senha = *senha;
    arranjo.senhaAdmin = *senhaAdmin;
    return arranjo;
}

// Falta de ambiente: a linha de recusa sai antes da asserção que falha, como nas conexões recusadas.
ArranjoDoTeste arranjoDoSlot(const char* slot)
{
    ArranjoDoTeste arranjo = arranjoDoTeste();
    if (!arranjo.falta.isEmpty()) {
        qInfo("NL-TLS conexao=%s resultado=recusa cliente=nulo servidor=vazio versao=vazio status=nd msg=arranjo erro=0",
              slot);
    }
    return arranjo;
}

// MySQL é o par com servidor TLS e certificado em disco: modo fixado. Os outros pares usam o modo aberto.
bool ehMysql(const DadosBanco& dados)
{
    return dados.servidorTls == QStringLiteral("sim") && dados.certificado == QStringLiteral("disco");
}

// Dados de conexão de uma conta (produto ou administração) no banco dado.
sql::DadosConexao dadosDaConta(const ArranjoDoTeste& a, const QString& usuario, const QByteArray& senha, QByteArrayView banco)
{
    const bool mysql = ehMysql(*a.dados);
    return sql::DadosConexao{
        .host = a.dados->host.toUtf8(),
        .porta = static_cast<int>(a.dados->porta),
        .banco = banco.toByteArray(),
        .usuario = usuario.toUtf8(),
        .senhaNulTerminada = senha.constData(),
        .pluginsPermitidos = mysql ? QByteArray("caching_sha2_password") : QByteArray("mysql_native_password"),
        .modo = mysql ? sql::ModoTls(sql::ModoFixado(impressaoParaFixar(*a.dados))) : sql::ModoTls(sql::ModoAberto{}),
    };
}

sql::DadosConexao dadosDe(const ArranjoDoTeste& a, QByteArrayView banco)
{
    return dadosDaConta(a, a.dados->usuarioProduto, a.senha, banco);
}

sql::DadosConexao dadosDeAdministracao(const ArranjoDoTeste& a, QByteArrayView banco)
{
    return dadosDaConta(a, a.dados->usuario, a.senhaAdmin, banco);
}

// Conexão do produto sem linha NL-TLS: as outras conexões do slot e as da fábrica de conexões.
std::optional<sql::Executor> abrirSemLinha(const ArranjoDoTeste& a, QByteArrayView banco)
{
    auto resultado = sql::Executor::conectar(dadosDe(a, banco));
    if (!resultado) {
        return std::nullopt;
    }
    return std::move(*resultado);
}

// Conexão de administração do teste, sem linha NL-TLS (a linha é da conexão do produto, a primeira do processo).
std::optional<sql::Executor> abrirAdminSemLinha(const ArranjoDoTeste& a, QByteArrayView banco)
{
    auto resultado = sql::Executor::conectar(dadosDeAdministracao(a, banco));
    if (!resultado) {
        return std::nullopt;
    }
    return std::move(*resultado);
}

// Só a primeira conexão do produto no processo imprime a linha NL-TLS (DA-3.1c.58). Recusa também imprime.
inline bool gLinhaTlsImpressa = false;

std::optional<sql::Executor> abrir(const ArranjoDoTeste& a, QByteArrayView banco, const char* slot)
{
    if (gLinhaTlsImpressa) {
        return abrirSemLinha(a, banco);
    }
    gLinhaTlsImpressa = true;
    auto resultado = sql::Executor::conectar(dadosDe(a, banco));
    if (resultado) {
        const QByteArray cifra = resultado->cifraTlsDaSessao();
        qInfo("NL-TLS conexao=%s resultado=tls cliente=%s servidor=nd versao=nd status=nd msg=nenhuma erro=0", slot,
              cifra.isEmpty() ? "nulo" : cifra.constData());
        return std::move(*resultado);
    }
    qInfo("NL-TLS conexao=%s resultado=recusa cliente=nulo servidor=vazio versao=vazio status=nd msg=%s erro=0", slot,
          resultado.error().codigo().c_str());
    return std::nullopt;
}

// Fábrica de conexões do produto pelo nome, como a cópia e a migração a recebem. Quem a monta tem a senha.
nl::mid::persistencia::AbrirConexaoPeloNome abridorDo(const ArranjoDoTeste& a)
{
    return [a](QByteArrayView nome) -> std::expected<sql::Executor, nl::base::Erro> {
        return sql::Executor::conectar(dadosDe(a, nome));
    };
}

// Código do erro, ou "ok": seguro para qualquer resultado, então pode ir na mensagem da asserção.
template <typename T>
QByteArray situacao(const std::expected<T, nl::base::Erro>& resultado)
{
    return resultado ? QByteArrayLiteral("ok") : QByteArray::fromStdString(resultado.error().codigo());
}

} // namespace

#endif // NL_TESTE_BANCO_ARRANJO_DO_PRODUTO_H
