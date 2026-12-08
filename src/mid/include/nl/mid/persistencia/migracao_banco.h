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

#include <chrono>
#include <cstdint>
#include <expected>
#include <memory>
#include <optional>
#include <vector>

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

/// Tipo do evento de log da migração (NL-3.1d, 6c4, DA-3.1d.15): fim (com ou sem aviso) ou recusa.
enum class TipoDoEvento { Fim, Recusa };

/// Evento de log da migração (NL-3.1d, 6c4, ADR-0005 seção 1): só inteiros e o código estável do Erro. Nenhum texto livre,
/// nome, caminho, SHA-256 ou valor entra aqui.
struct EventoDaMigracao {
    TipoDoEvento tipo;
    QByteArray codigo;
    int versaoAnterior = 0;
    int versaoNova = 0;
    qint64 tabelas = 0;
    qint64 tamanhoBytes = 0;
    qint64 duracaoMs = 0;
};

/// Ação da limpeza do anterior e das cópias (NL-3.1d, 7d, seção 16 ponto L3): nome fixo, sem tabela, arquivo nem valor.
enum class AcaoDaLimpeza { ApagarTabelaDoAnterior, RenomearCopia, ApagarMarcaDoAnterior, RemoverCopia, LugarParado };

/// Evento de log da limpeza (NL-3.1d, 7d): lugar 1 ou 2 (0 para cópia sem anterior), instante do servidor e o código
/// do Erro (vazio no sucesso). Nenhum nome, caminho, banco ou valor entra aqui.
struct EventoDaLimpeza {
    AcaoDaLimpeza acao;
    int lugar = 0;
    qint64 instanteServidor = 0;
    QByteArray codigo;
};

/// Frente do registro de eventos da migração (NL-3.1d, 6c4, 2 métodos, 7d). No produto é o adaptador sobre o Log da Foundation.
class RegistroDaMigracao {
public:
    virtual ~RegistroDaMigracao() = default;
    virtual void registrar(const EventoDaMigracao& evento) noexcept = 0;
    virtual void registrarLimpeza(const EventoDaLimpeza& evento) noexcept = 0;
};

/// Relógio da duração da migração (NL-3.1d, 6c4, 1 método): milissegundos de um relógio monotônico, injetado.
class RelogioDaMigracao {
public:
    virtual ~RelogioDaMigracao() = default;
    [[nodiscard]] virtual std::int64_t agoraMs() noexcept = 0;
};

/// Frente da limpeza do anterior no real (NL-3.1d, 7b, 1 método): o único DROP do anterior, sempre com o literal do registro.
class LimpezaNoReal {
public:
    virtual ~LimpezaNoReal() = default;
    [[nodiscard]] virtual Resultado<void> apagarDoAnterior(const nl::foundation::sql::Ddl& apagar,
                                                           nl::foundation::sql::LugarAnterior lugar, int versaoAnterior) = 0;
};

/// Frente dos arquivos da retenção (NL-3.1d, 7b, 4 métodos): listagem, conferência, renomeação com R e remoção, pela pasta de cópias.
class ArquivosDaRetencao {
public:
    virtual ~ArquivosDaRetencao() = default;
    [[nodiscard]] virtual Resultado<std::vector<QByteArray>> listarCopias() = 0;
    [[nodiscard]] virtual Resultado<void> conferirCopia(const QByteArray& nome) = 0;
    [[nodiscard]] virtual Resultado<QByteArray> renomearComR(const QByteArray& nome,
                                                             std::chrono::system_clock::time_point saida) = 0;
    [[nodiscard]] virtual Resultado<void> removerCopia(const QByteArray& nome) = 0;
    [[nodiscard]] virtual Resultado<void> conferirIntegridade(const QByteArray& nome) = 0;
};

/// Operações da migração: as seis frentes de hoje, mais o estado real, os cofres, as frentes da pré-troca (6c2), a troca
/// no real (6c3) e o registro e o relógio dos eventos (6c4), por referência.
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
    RegistroDaMigracao& registro;
    RelogioDaMigracao& relogio;
    LimpezaNoReal& limpeza;
    ArquivosDaRetencao& retencao;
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

/// Resumo da retenção na abertura (NL-3.1d, 7b): contadores; os três últimos ficam 0 até a 7c.
struct ResumoDaRetencao {
    int anterioresApagados = 0;
    int resultadosGravados = 0;
    int retidos = 0;
    int anterioresSemCopia = 0;
    int copiasRenomeadas = 0;
    int copiasRemovidas = 0;
    int copiasGuardadas = 0;
    int copiasIgnoradas = 0;
};

/// Retenção na abertura (NL-3.1d, 7b): limpa o anterior vencido e refaz a pós-troca sem resultado, antes de migrar.
[[nodiscard]] std::expected<ResumoDaRetencao, nl::base::Erro> retencaoNaAbertura(OperacoesDaMigracao& operacoes,
                                                                                 const CatalogoDeCopia& produto,
                                                                                 ObservadorDaMigracao& observador);

/// Fábrica real do estado: a conexão do app é a do executor dado. Adaptador real sobre o executor (SQL literal).
[[nodiscard]] std::unique_ptr<EstadoDoReal> estadoDoRealSobre(nl::foundation::sql::Executor& executor);

/// Gancho dos cofres de hoje (completo no R6a3, é contrato): recusa com "cofre.indisponivel".
[[nodiscard]] std::unique_ptr<VersoesDosCofres> cofresSemGancho();

} // namespace nl::mid::persistencia

#endif // NL_MID_PERSISTENCIA_MIGRACAO_BANCO_H
