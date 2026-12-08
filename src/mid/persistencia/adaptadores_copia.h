// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Funções puras e fonte de tempo dos adaptadores da cópia (NL-3.1c, passo 5, DA-3.1c.54 e .55). Privado do Mid: só os
// adaptadores de src/mid/persistencia usam. Nenhum erro do servidor sai daqui com texto dele (nota 1 do CISO).

#ifndef NL_MID_PERSISTENCIA_ADAPTADORES_COPIA_H
#define NL_MID_PERSISTENCIA_ADAPTADORES_COPIA_H

#include "nl/base/erro.h"
#include "nl/foundation/sql/consulta.h"
#include "nl/foundation/sql/migrador.h"
#include "nl/mid/persistencia/catalogo_copia_produto.h"
#include "nl/mid/persistencia/copia_seguranca.h"
#include "nl/mid/persistencia/migracao_banco.h"
#include "nl/mid/persistencia/operacoes_copia_banco.h"

#include <chrono>
#include <cstdint>
#include <expected>
#include <span>
#include <memory>
#include <optional>
#include <vector>

namespace nl::mid::persistencia {

/// Todo erro do servidor passa por aqui antes de sair do Mid: mantém o código e troca o texto por uma mensagem fixa em
/// pt-br, por grupo de código. Código copia.* passa como está. Sem caminho, nome ou valor (NF-18).
[[nodiscard]] nl::base::Erro semTextoDoServidor(const nl::base::Erro& erro);

/// Verdadeiro só para os dois CREATE literais e para o DROP TABLE qualificado de cada tabela nos dois nomes reservados
/// (banco_temporario.h); apagar o banco inteiro e qualquer outro DDL são recusados.
[[nodiscard]] bool ehDdlDoTemporario(const nl::foundation::sql::Ddl& ddl);

/// DDL do real aceito só se o texto for, por igualdade inteira, o RENAME de um par declarado ou um DROP TABLE do anterior
/// declarado (NL-3.1d, 6c1, DA-3.1d.7). Compara só o texto: prova do par e do lugar é a conferência da troca (6c3).
[[nodiscard]] bool ehDdlDoReal(const nl::foundation::sql::Ddl& ddl, const CatalogoDeCopia& produto);

/// Átomo puro da troca no real (NL-3.1d, 6c3, DA-3.1d.7): o RENAME tem de ser exatamente o literal do par, lugar e banco
/// declarados no catálogo (sql::literalDaTroca). Qualquer outro DDL recusa com migracao.ddl_fora_da_lista (NL-3.1d, 6c3).
[[nodiscard]] Resultado<void> renomearConferido(const nl::foundation::sql::Ddl& renomear, nl::foundation::sql::ParVersoes par,
                                                nl::foundation::sql::LugarAnterior lugar,
                                                nl::foundation::sql::BancoDeTrabalho banco, const CatalogoDeCopia& produto);

/// Átomo puro (NL-3.1d, 6c3): troca sql.espera_esgotada por migracao.troca_ocupada e devolve o outro erro como veio (NL-3.1d, 6c3)
/// devolve o erro como veio em todos os casos).
[[nodiscard]] nl::base::Erro erroDaTroca(const nl::base::Erro& erro);

/// Átomo puro do DROP do anterior (NL-3.1d, 7b, DA-3.1d.7): o texto tem de ser um dos literais do registro para k e lugar
/// (literaisDoDropDoAnterior). Qualquer outro texto recusa com migracao.ddl_fora_da_lista. Lugar ou versão sem registro devolve o
/// erro de literaisDoDropDoAnterior como veio.
[[nodiscard]] Resultado<void> dropConferido(const nl::foundation::sql::Ddl& apagar, int k, nl::foundation::sql::LugarAnterior lugar,
                                            const CatalogoDeCopia& produto);

/// Átomo puro (NL-3.1d, 7b, E15 b): troca sql.espera_esgotada por migracao.limpeza_ocupada e devolve o outro erro como veio
/// (gêmeo de erroDaTroca, NL-3.1d, 7b).
[[nodiscard]] nl::base::Erro erroDaLimpeza(const nl::base::Erro& erro);

/// Átomo puro da gravação do resultado na marca do anterior (NL-3.1d, 6c3c): uma linha afetada passa; zero linhas passa só se a
/// releitura trouxer o valor esperado; qualquer outro caso é migracao.resultado_invalido.
[[nodiscard]] Resultado<void> gravacaoDoResultadoConfere(std::uint64_t afetadas, std::optional<int> lidoDepois, int esperado);

/// As n primeiras migrações embutidas, para migrarAsPrimeiras. n além da lista recusa com copia.schema_mais_novo (um
/// first() além do tamanho de um std::span é comportamento indefinido, por isso a checagem é antes).
[[nodiscard]] std::expected<std::span<const nl::foundation::sql::MigracaoEmbutida>, nl::base::Erro>
primeirasEmbutidas(std::span<const nl::foundation::sql::MigracaoEmbutida> embutidas, std::size_t quantidade);

/// Relógio e aleatório do sistema para a cópia. aleatorio16 devolve exatamente 16 bytes.
class FonteDeTempoDoSistema final : public FonteDeTempo {
public:
    std::chrono::system_clock::time_point agora() override;
    std::uint64_t aleatorio64() override;
    QByteArray aleatorio16() override;
};

/// Relógio da duração da migração sobre o relógio monotônico do sistema, em milissegundos (NL-3.1d, passo 8a).
class RelogioDaMigracaoDoSistema final : public RelogioDaMigracao {
public:
    [[nodiscard]] std::int64_t agoraMs() noexcept override;
};

/// Valores da chave primária tirados da última linha da página, na ordem de chavePrimaria (DA-3.1c.60). Linha mais curta
/// que uma posição, ou nome de chave fora das colunas, recusa com sql.leitura.
[[nodiscard]] std::expected<nl::foundation::sql::Linha, nl::base::Erro> valoresDaChave(
    const nl::foundation::sql::EntradaCatalogo& entrada, const nl::foundation::sql::Linha& linha);

/// Família do servidor pelo texto de VERSION(): "MariaDB" quando o texto traz MariaDB, "MySQL" no resto (DA-3.1c.60).
[[nodiscard]] QByteArray familiaPelaVersao(const QByteArray& versao);

/// Nome da trava de servidor da restauração (DA-3.1c.25), com o GET_LOCK e o RELEASE_LOCK da Foundation.
inline constexpr QByteArrayView kNomeDaTravaDoRestauro = "nl_restauro";

/// Consulta do banco reservado sobre a conexão do app. Só os dois nomes reservados (o do BancoReservado escolhido) chegam à função de abrir conexão, e a sessão confere o nome exato ao abrir.
class ConsultaSqlDoTemporario final : public ConsultaDoTemporario {
public:
    ConsultaSqlDoTemporario(nl::foundation::sql::Executor& executor, AbrirConexaoPeloNome abrir);
    [[nodiscard]] Resultado<std::optional<TemporarioLido>> lerTemporario(BancoReservado banco) override;
    [[nodiscard]] Resultado<std::unique_ptr<SessaoDeLeitura>> abrirSessaoDeLeitura(BancoReservado banco) override;

private:
    nl::foundation::sql::Executor& executor_;
    AbrirConexaoPeloNome abrir_;
};

/// Sessão de leitura presa ao reservado: dona da conexão que a abriu.
class SessaoSqlDeLeitura final : public SessaoDeLeitura {
public:
    explicit SessaoSqlDeLeitura(nl::foundation::sql::Executor&& executor);
    [[nodiscard]] Resultado<QByteArray> bancoDaSessao() override;
    [[nodiscard]] Resultado<nl::foundation::sql::Linhas> lerPagina(
        const EntradaDeCopia& entrada, const std::optional<nl::foundation::sql::Linha>& aposChave) override;

private:
    nl::foundation::sql::Executor executor_;
};

/// DDL do temporário: só os literais de banco_temporario.h. Único caminho de DROP do app (DA-3.1d.8: o banco nunca é apagado inteiro).
class DdlSqlDoTemporario final : public DdlDoTemporario {
public:
    DdlSqlDoTemporario(nl::foundation::sql::Executor& executor, AbrirConexaoPeloNome abrir,
                       std::span<const nl::foundation::sql::MigracaoEmbutida> embutidas);
    [[nodiscard]] Resultado<void> executarDdl(const nl::foundation::sql::Ddl& ddl) override;
    [[nodiscard]] Resultado<std::unique_ptr<SessaoDeEscrita>> abrirSessaoDeEscrita(BancoReservado banco) override;

private:
    nl::foundation::sql::Executor& executor_;
    AbrirConexaoPeloNome abrir_;
    std::span<const nl::foundation::sql::MigracaoEmbutida> embutidas_;
};

/// Sessão de escrita presa ao reservado. A abertura confere o DATABASE() e recusa fora do reservado, antes de devolver a
/// sessão (DA-3.1c.63, B1). O criarMarca roda o DDL da tabela-marca direto nesta sessão, fora do portão do executarDdl: é
/// literal fixo e não é DROP (DA-3.1c.63, B2).
class SessaoSqlDeEscrita final : public SessaoDeEscrita {
public:
    SessaoSqlDeEscrita(nl::foundation::sql::Executor&& executor,
                       std::span<const nl::foundation::sql::MigracaoEmbutida> embutidas);
    [[nodiscard]] Resultado<QByteArray> bancoDaSessao() override;
    [[nodiscard]] Resultado<void> criarMarca(const QByteArray& valor) override;
    [[nodiscard]] Resultado<void> migrarAsPrimeiras(std::size_t quantidade) override;
    [[nodiscard]] Resultado<void> inserirPagina(const EntradaDeCopia& entrada,
                                                const nl::foundation::sql::Linhas& pagina) override;
    [[nodiscard]] Resultado<qint64> atualizarMigracao(const nl::foundation::sql::Linha& linhaDaCopia) override;

private:
    nl::foundation::sql::Executor executor_;
    std::span<const nl::foundation::sql::MigracaoEmbutida> embutidas_;
};

/// Posse das travas pela conexão do app (NL-3.1d, 6c2): a base pela Foundation, e o restauro pelo nome literal da trava
/// nl_restauro, o mesmo que o travar usa. Só consulta o servidor; nenhuma trava é tomada nem solta aqui.
class PosseSqlDasTravas final : public PosseDasTravas {
public:
    explicit PosseSqlDasTravas(nl::foundation::sql::Executor& executor);
    [[nodiscard]] Resultado<bool> possuiABase() override;
    [[nodiscard]] Resultado<bool> possuiORestauro() override;

private:
    nl::foundation::sql::Executor& executor_;
};

/// Marca do temporário pela sessão de escrita do banco reservado (NL-3.1d, 6c2): a sessão confere o nome do banco ao abrir,
/// roda o literal e fecha antes de devolver. Gravação com linha afetada diferente de uma é migracao.marca_divergente.
class TrocaSqlNoTemporario final : public TrocaNoTemporario {
public:
    explicit TrocaSqlNoTemporario(AbrirConexaoPeloNome abrir);
    [[nodiscard]] Resultado<QByteArray> lerValorDaMarca(BancoReservado banco) override;
    [[nodiscard]] Resultado<void> gravarDadosDaTroca(BancoReservado banco, const QByteArray& valorDaMarca,
                                                     const DadosDaTroca& dados) override;

private:
    AbrirConexaoPeloNome abrir_;
};

/// Troca no real pela conexão do app (NL-3.1d, 6c3): o RENAME só com o literal conferido (renomearConferido), espera de 30 s que
/// volta ao padrão em todo caminho, e o resultado da pós-troca na marca do anterior por literal fixo de cada lugar.
class TrocaSqlNoReal final : public TrocaNoReal {
public:
    TrocaSqlNoReal(nl::foundation::sql::Executor& executor, const CatalogoDeCopia& produto);
    [[nodiscard]] Resultado<void> executarTroca(const nl::foundation::sql::Ddl& renomear, nl::foundation::sql::ParVersoes par,
                                                nl::foundation::sql::LugarAnterior lugar,
                                                nl::foundation::sql::BancoDeTrabalho banco) override;
    [[nodiscard]] Resultado<void> gravarResultadoPosTroca(nl::foundation::sql::LugarAnterior lugar, ResultadoPosTroca resultado) override;

private:
    nl::foundation::sql::Executor& executor_;
    const CatalogoDeCopia& produto_;
};

/// DROP do anterior pela conexão do app (NL-3.1d, 7b): só o literal conferido por dropConferido, com a espera limitada de 30 s
/// que volta ao padrão em todo caminho.
class LimpezaSqlNoReal final : public LimpezaNoReal {
public:
    LimpezaSqlNoReal(nl::foundation::sql::Executor& executor, const CatalogoDeCopia& produto);
    [[nodiscard]] Resultado<void> apagarDoAnterior(const nl::foundation::sql::Ddl& apagar, nl::foundation::sql::LugarAnterior lugar,
                                                   int versaoAnterior) override;

private:
    nl::foundation::sql::Executor& executor_;
    const CatalogoDeCopia& produto_;
};

/// Arquivos da retenção sobre a pasta privada (NL-3.1d, 7b): só as funções da 7a, sem lógica própria.
class ArquivosDaRetencaoEmDisco final : public ArquivosDaRetencao {
public:
    explicit ArquivosDaRetencaoEmDisco(PastaCopias pasta);
    [[nodiscard]] Resultado<std::vector<QByteArray>> listarCopias() override;
    [[nodiscard]] Resultado<void> conferirCopia(const QByteArray& nome) override;
    [[nodiscard]] Resultado<QByteArray> renomearComR(const QByteArray& nome, std::chrono::system_clock::time_point saida) override;
    [[nodiscard]] Resultado<void> removerCopia(const QByteArray& nome) override;
    [[nodiscard]] Resultado<void> conferirIntegridade(const QByteArray& nome) override;

private:
    PastaCopias pasta_;
};

/// Arquivos da cópia sobre a pasta privada (DA-3.1c.54). Dono da pasta: a pasta fica aberta enquanto o adaptador viver.
class ArquivosEmDisco final : public ArquivosDaCopia {
public:
    explicit ArquivosEmDisco(PastaCopias pasta);
    Resultado<std::unique_ptr<SaidaCopia>> abrirArquivoNovo(const NomeDaCopia& nome) override;
    Resultado<std::unique_ptr<LeituraCopia>> abrirArquivoParaLeitura(const NomeDaCopia& nome) override;

private:
    PastaCopias pasta_;
};

} // namespace nl::mid::persistencia

#endif // NL_MID_PERSISTENCIA_ADAPTADORES_COPIA_H
