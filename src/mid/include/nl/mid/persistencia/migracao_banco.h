// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Migração do banco do usuário (NL-3.1d, passo 6a3, ordem seção 4.2): a API pública da orquestração. Só tipos da
// Foundation e deste cabeçalho público; nenhum cabeçalho privado do Mid entra aqui (NF-02).

#ifndef NL_MID_PERSISTENCIA_MIGRACAO_BANCO_H
#define NL_MID_PERSISTENCIA_MIGRACAO_BANCO_H

#include "nl/base/erro.h"
#include "nl/foundation/sql/copia_catalogo.h"
#include "nl/foundation/sql/parametro.h"
#include "nl/mid/persistencia/catalogo_copia_produto.h"
#include "nl/mid/persistencia/copia_seguranca.h"

#include <QByteArray>

#include <expected>
#include <memory>
#include <optional>

namespace nl::foundation::sql {
class Executor;
}

namespace nl::mid::persistencia {

/// Confirmação do usuário para migrar. Objeto vazio de marca: só a interface constrói, por doUsuario() (DA-3.1d.12).
class ConfirmacaoDaMigracao {
public:
    [[nodiscard]] static ConfirmacaoDaMigracao doUsuario() { return ConfirmacaoDaMigracao{}; }

private:
    ConfirmacaoDaMigracao() = default;
};

/// Pontos da migração, na ordem do plano (seção 2, P1 a P8). O 6a3 declara e não chama; o 6a4 chama P1, P2 e P3.
enum class PontoDaMigracao { P1, P2, P3, P4, P5, P6, P7, P8 };

/// Observador dos pontos. No produto é vazio; o passo 9 o usa para os testes.
class ObservadorDaMigracao {
public:
    virtual ~ObservadorDaMigracao() = default;
    virtual void chegou(PontoDaMigracao) noexcept {}
};

/// Frente nova do estado real (2 métodos): a marca crua de um lugar e o instante do servidor, em segundos UTC.
class EstadoDoReal {
public:
    virtual ~EstadoDoReal() = default;
    [[nodiscard]] virtual Resultado<nl::foundation::sql::Linhas> lerMarca(nl::foundation::sql::LugarAnterior lugar) = 0;
    [[nodiscard]] virtual Resultado<qint64> agoraDoServidor() = 0;
};

/// Gancho dos cofres (DA-3.1d.10, 1 método). Contrato (C1 do CLO): cofre removido pela NF-28 nunca conta como atrasado.
/// O gancho de hoje recusa com "cofre.indisponivel", que o orquestrador lê como Indisponivel e segura como Atrasado.
class VersoesDosCofres {
public:
    virtual ~VersoesDosCofres() = default;
    [[nodiscard]] virtual Resultado<bool> cofreAtrasado() = 0;
};

/// Frente da posse das travas na pré-troca (NL-3.1d, 6c2, plano 11 r): um método por trava, sem enum nem switch, para que
/// nenhum valor desconhecido caia calado na trava errada. Cada método diz se a migração ainda tem a trava.
class PosseDasTravas {
public:
    virtual ~PosseDasTravas() = default;
    [[nodiscard]] virtual Resultado<bool> possuiABase() = 0;
    [[nodiscard]] virtual Resultado<bool> possuiORestauro() = 0;
};

/// Dados da troca gravados na linha da marca do temporário (NL-3.1d, 6c2, emenda (f) do G4a). `copia` leva só o nome do
/// arquivo, sem pasta; sem ele a gravação recusa (a pré-troca sempre o preenche).
struct DadosDaTroca {
    QByteArray dona;
    int versaoAnterior = 0;
    int versaoNova = 0;
    std::optional<NomeDaCopia> copia;
};

/// Frente da marca no temporário (NL-3.1d, 6c2): relê o valor da linha da marca e grava os dados da troca nela, pelo valor.
class TrocaNoTemporario {
public:
    virtual ~TrocaNoTemporario() = default;
    [[nodiscard]] virtual Resultado<QByteArray> lerValorDaMarca(BancoReservado banco) = 0;
    [[nodiscard]] virtual Resultado<void> gravarDadosDaTroca(BancoReservado banco, const QByteArray& valorDaMarca,
                                                             const DadosDaTroca& dados) = 0;
};

/// Frente da troca no banco real (NL-3.1d, 6c3, passos 12 e 14): o único DDL no real é o RENAME do catálogo, conferido contra o
/// literal do par, e a gravação do resultado da pós-troca na marca do anterior. `ResultadoPosTroca` é definido em retencao.h
/// (privado); o público só a declara (NF-02, decisão do CTO de 08/12/2026, opção b).
enum class ResultadoPosTroca;

class TrocaNoReal {
public:
    virtual ~TrocaNoReal() = default;
    [[nodiscard]] virtual Resultado<void> executarTroca(const nl::foundation::sql::Ddl& renomear,
                                                        nl::foundation::sql::ParVersoes par,
                                                        nl::foundation::sql::LugarAnterior lugar,
                                                        nl::foundation::sql::BancoDeTrabalho banco) = 0;
    [[nodiscard]] virtual Resultado<void> gravarResultadoPosTroca(nl::foundation::sql::LugarAnterior lugar,
                                                                  ResultadoPosTroca resultado) = 0;
};

/// Operações da migração: as seis frentes de hoje, mais o estado real, os cofres, as frentes da pré-troca (6c2) e a troca
/// no real (6c3), por referência.
struct OperacoesDaMigracao {
    FonteDeTempo& tempo;
    ConexaoDoBancoReal& conexao;
    LeituraDaOrigem& origem;
    ConsultaDoTemporario& consulta;
    DdlDoTemporario& ddl;
    ArquivosDaCopia& arquivos;
    EstadoDoReal& estado;
    VersoesDosCofres& cofres;
    PosseDasTravas& posse;
    TrocaNoTemporario& trocaNoTemporario;
    TrocaNoReal& trocaNoReal;
};

/// Recusa com o instante de vencimento, que não cabe no Erro (molde de LugaresOcupados do passo 3).
struct RecusaDaMigracao {
    nl::base::Erro erro;
    std::optional<qint64> esperaAteSegundosUtc;
};

/// `MigradoComAnteriorRetido` é sucesso com aviso (decisão 9 do CTO, 6c3): a troca não se desfaz; o original fica retido.
enum class ResultadoDaMigracao { NadaAMigrar, Migrado, MigradoComAnteriorRetido };

/// Aviso do resultado (NL-3.1d, 6c3, decisão 9): só o terceiro valor tem aviso, `migracao.anterior_divergente`. A interface e a
/// CLI leem este aviso; o texto fixo fica no código da troca.
[[nodiscard]] std::optional<nl::base::Erro> avisoDaMigracao(ResultadoDaMigracao resultado);

/// Migração até o catálogo da versão k (passos 1 a 5 da seção 1 do plano). N é produto.migracoes.size().
[[nodiscard]] std::expected<ResultadoDaMigracao, RecusaDaMigracao> migrarBanco(
    OperacoesDaMigracao& operacoes, const CatalogoDeCopia& produto, std::optional<ConfirmacaoDaMigracao> confirmacao,
    ObservadorDaMigracao& observador);

/// Fábrica real do estado: a conexão do app é a do executor dado. Adaptador real sobre o executor (SQL literal).
[[nodiscard]] std::unique_ptr<EstadoDoReal> estadoDoRealSobre(nl::foundation::sql::Executor& executor);

/// Gancho dos cofres de hoje (completo no R6a3, é contrato): recusa com "cofre.indisponivel".
[[nodiscard]] std::unique_ptr<VersoesDosCofres> cofresSemGancho();

} // namespace nl::mid::persistencia

#endif // NL_MID_PERSISTENCIA_MIGRACAO_BANCO_H
