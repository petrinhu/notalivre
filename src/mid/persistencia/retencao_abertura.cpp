// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Retenção na abertura (NL-3.1d, passos 7b e 7c, ordem seção 3.2 e emendas 3.5 a 3.9). Átomos na ordem do fluxo: a base, a leitura do
// estado, a pós-troca refeita antes de tudo, a decisão de cada lugar, a limpeza do anterior (pré-voo da cópia, dados, R e marca) com
// a guarda antes de cada DROP e do R, e por último a remoção das cópias vencidas (7c). Remoção de cópia só aqui.

#include "nl/mid/persistencia/migracao_banco.h"

#include "entrada_do_estado.h"
#include "estado_migracao.h"
#include "leitura_do_estado.h"
#include "retencao.h"
#include "trava_da_migracao.h"
#include "troca_do_banco.h"

#include <nl/base/erro.h>
#include <nl/foundation/sql/copia_catalogo.h>

#include <QByteArray>
#include <QByteArrayView>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <expected>
#include <optional>
#include <span>
#include <vector>

namespace nl::mid::persistencia {

namespace sql = nl::foundation::sql;

namespace {

using nl::base::Erro;

// Lugar parado pela cópia (ordem 3.8, S-2, item 2): o código do Erro que o parou, para a trilha lugar_parado da 7d.
struct LugarParado {
    QByteArray codigo;
};

// Resposta da guarda antes de um DROP ou de um R (ordem 3.7, S2): vazia, segue; com valor, o lugar para (cópia ausente ou insegura,
// com o código dela) e a abertura segue para o outro lugar. Qualquer outro erro não vira esta resposta: sai como erro.
using Guarda = std::optional<LugarParado>;

// Átomo (ordem 3.9, item 2; L-17): o par de códigos de cópia que não se usa, o mesmo nos três sítios (guarda, pré-voo e remoção).
bool copiaAusenteOuInsegura(const Erro& erro)
{
    return erro.codigo() == "copia.ausente" || erro.codigo() == "copia.arquivo_inseguro";
}

// Número do lugar na trilha (ordem 5.2): 1 ou 2, o mesmo do registro de lugares.
int numeroDoLugar(sql::LugarAnterior lugar) noexcept
{
    return lugar == sql::LugarAnterior::Primeiro ? 1 : 2;
}

// Código do Erro como texto da trilha (ordem 5.2). Só o código entra: a mensagem pode trazer caminho ou texto do servidor.
// Sem memória para montar o texto, a trilha grava vazio e a limpeza segue: a trilha é observação e nunca muda o resultado da limpeza.
// Gêmeo da mesma conversão, a unificar na onda de atomização (L-17): eventoDoDesfecho de migracao_banco.cpp. O codigoDoErro de leitor_erro_sefin.h é só homônimo (lê o corpo JSON) e fica fora (ordem do passo 7, seção 3.13).
QByteArray codigoDoErro(const Erro& erro) noexcept
{
    try {
        return QByteArray::fromStdString(erro.codigo());
    } catch (...) {
        return QByteArray{};
    }
}

// Código do resultado para a trilha: vazio no sucesso, o código do Erro na falha.
template <typename T>
QByteArray codigoDoResultado(const std::expected<T, Erro>& resultado) noexcept
{
    return resultado ? QByteArray{} : codigoDoErro(resultado.error());
}

// Uma ação da limpeza na trilha (NL-3.1d, 7d, ordem 5.2): um evento por chamada, com o resultado. O instante é o do servidor lido na abertura.
void trilhaDaLimpeza(OperacoesDaMigracao& operacoes, AcaoDaLimpeza acao, int lugar, InstanteDoServidor agora,
                     const QByteArray& codigo) noexcept
{
    // A montagem do evento copia o código: uma falha de memória aqui é engolida, e o resultado da limpeza não muda.
    try {
        operacoes.registro.registrarLimpeza(EventoDaLimpeza{acao, lugar, agora.segundosUtc, codigo});
    } catch (...) {
        // Sem ação: só a trilha se perde.
    }
}

// Lugar parado pela cópia (ordem 3.8, S-2, item 2): soma em anterioresSemCopia e registra lugar_parado com o código que parou.
// A abertura segue para o outro lugar. Quem chama segue com return.
void pararLugar(OperacoesDaMigracao& operacoes, sql::LugarAnterior lugar, InstanteDoServidor agora, const LugarParado& parado,
                ResumoDaRetencao& resumo)
{
    resumo.anterioresSemCopia += 1;
    trilhaDaLimpeza(operacoes, AcaoDaLimpeza::LugarParado, numeroDoLugar(lugar), agora, parado.codigo);
}

// Textos fixos (NF-18): sem nome, caminho, instante ou valor. Os de trava e banco são os da limpeza (emenda 3.6).
Erro erroTravaPerdidaNaLimpeza()
{
    return Erro{"migracao.trava_perdida", std::nullopt,
                "a abertura perdeu a trava do banco durante a limpeza; nada mais foi apagado nesta abertura"};
}

Erro erroBancoTrocadoNaLimpeza()
{
    return Erro{"migracao.banco_trocado", std::nullopt,
                "a conexão mudou de banco durante a limpeza; nada mais foi apagado nesta abertura"};
}

// Quinta cópia do erro migracao.estado_inconsistente (L-17; ordem 3.7, item 8): as gêmeas são as de entrada_do_estado.cpp, estado_do_real_sql.cpp,
// estado_migracao.cpp e migracao_banco.cpp, com o mesmo código e o mesmo texto. Uma correção numa vai às outras; a unificação é
// item da onda final de atomização (ordem 3.7, item 8).
Erro estadoInconsistente()
{
    return Erro{"migracao.estado_inconsistente", std::nullopt,
                "o estado do banco não corresponde a nenhum ponto da migração; nada foi apagado"};
}

// Gêmea de conferirBancoDoReal (pre_troca.cpp, L-17): o banco da conexão tem de ser o da marca dona. Textos próprios da limpeza,
// e a comparação é a mesma; uma correção numa tem de ir à outra.
Resultado<void> bancoDaConexaoIgualADona(OperacoesDaMigracao& operacoes, const QByteArray& dona)
{
    const auto banco = operacoes.conexao.bancoDaConexaoReal();
    if (!banco) {
        return std::unexpected(banco.error());
    }
    if (*banco != dona) {
        return std::unexpected(erroBancoTrocadoNaLimpeza());
    }
    return {};
}

// Posse da base e banco da conexão igual ao da dona (ordem 8b, seção 3.2, átomo conferirPosseEBanco). Usado antes de cada DROP e
// antes de cada remoção de cópia: com a posse caída ou a conexão trocada de banco, a lista de protegidas pode ser de outro banco.
Resultado<void> conferirPosseEBanco(OperacoesDaMigracao& operacoes, const QByteArray& dona)
{
    const auto possui = operacoes.posse.possuiABase();
    if (!possui) {
        return std::unexpected(possui.error());
    }
    if (!*possui) {
        return std::unexpected(erroTravaPerdidaNaLimpeza());
    }
    return bancoDaConexaoIgualADona(operacoes, dona);
}

// Guarda antes de cada DROP e do R (ordem 3.7, itens 2 e 3; seção 15, S1, S2 e E2): posse da base, banco da conexão igual ao da dona e,
// por último, a cópia citada (nome sem R antes do R, com R depois). Cópia ausente ou insegura: o lugar para, com o código do Erro
// (ordem 3.8, S-2). Outro erro sai como veio.
Resultado<Guarda> conferirAntesDoDrop(OperacoesDaMigracao& operacoes, const QByteArray& dona, const QByteArray& nomeAtual)
{
    if (auto segura = conferirPosseEBanco(operacoes, dona); !segura) {
        return std::unexpected(segura.error());
    }
    auto conferida = operacoes.retencao.conferirCopia(nomeAtual);
    if (!conferida) {
        if (copiaAusenteOuInsegura(conferida.error())) {
            return Guarda{LugarParado{codigoDoErro(conferida.error())}};
        }
        return std::unexpected(conferida.error());
    }
    return Guarda{};
}

// Nome da tabela do literal `DROP TABLE <tabela>` (emenda 3.2, átomo 13). Texto fora dessa forma é catálogo inválido.
Resultado<QByteArray> tabelaDoLiteral(const sql::Ddl& apagar)
{
    constexpr QByteArrayView prefixo("DROP TABLE ");
    const QByteArrayView texto = apagar.texto();
    if (!texto.startsWith(prefixo)) {
        return std::unexpected(Erro{"copia.catalogo_invalido", std::nullopt,
                                    "catálogo de cópia inválido, fora de uma regra de faixa ou de literal"});
    }
    return texto.mid(prefixo.size()).toByteArray();
}

// Pós-troca sem resultado, refeita antes de tudo (ordem 3.2, fase 1; seção 15, E4). Só com o real na versão nova da marca e no N do
// binário (seção 11, decisão 7).
// Plano, conferência e gravação; soma em resultadosGravados e, se Retido, em retidos.
Resultado<void> refazerPosTroca(OperacoesDaMigracao& operacoes, const CatalogoDeCopia& produto, const EstadoDeAntes& antes,
                                sql::LugarAnterior lugar, const std::optional<MarcaDoAnterior>& marca, ResumoDaRetencao& resumo)
{
    if (!marca || !marca->versaoAnterior || !marca->versaoNova) {
        return std::unexpected(estadoInconsistente());
    }
    const int versaoN = static_cast<int>(produto.migracoes.size());
    if (*marca->versaoNova != antes.versaoDoReal || antes.versaoDoReal != versaoN) {
        return {};
    }
    const int k = *marca->versaoAnterior;
    auto catalogoK = catalogoDeCopiaDaVersao(produto, k);
    if (!catalogoK) {
        return std::unexpected(catalogoK.error());
    }
    auto plano = planoDaMigracao(produto, k, *catalogoK, lugar);
    if (!plano) {
        return std::unexpected(plano.error().erro);
    }
    auto resultado = conferenciaPosTroca(operacoes.origem, *plano, produto);
    if (!resultado) {
        return std::unexpected(resultado.error());
    }
    auto gravado = registrarResultadoPosTroca(operacoes.trocaNoReal, lugar, *resultado);
    if (!gravado) {
        return std::unexpected(gravado.error());
    }
    resumo.resultadosGravados += 1;
    if (*gravado == ResultadoDaMigracao::MigradoComAnteriorRetido) {
        resumo.retidos += 1;
    }
    return {};
}

// Cópia citada pela marca, achada na pasta e conferida (ordem 3.2, átomo 9; seção 15, S5). O nome é o citado ou o citado com R (morte
// depois do R, mesma geração). `comR` diz se o nome achado já traz o R (ordem 3.7, item 6: derivado do nome, sem campo extra).
struct CopiaAchada {
    QByteArray nome;
    bool comR = false;
};

// Mesma geração com R (ordem 3.11, S1; termo fixado na ordem 3.12): o nome é o mesmo nome do citado sem .nlcopia
// (instante e hex), mais "-R". Outra cópia do mesmo instante, com outro hex, não entra: é outra geração. Átomo puro: usado por
// acharCopiaCitada e por protegidasPelasMarcas.
bool mesmaGeracaoComR(const QByteArray& nome, const QByteArray& citado)
{
    const auto lidoCitado = lerNomeDaCopia(citado);
    if (!lidoCitado) {
        return false;
    }
    const auto lido = lerNomeDaCopia(nome);
    const QByteArray prefixo = citado.chopped(QByteArray(".nlcopia").size()) + QByteArray("-R");
    return nome.startsWith(prefixo) && lido && lido->saidaDoAnterior && lido->geracao == lidoCitado->geracao;
}

// Átomo puro (ordem 3.7, item 6): o nome da cópia citada entre os nomes da pasta, ou nullopt se nenhum serve (nome fora do padrão
// também). A igualdade vem primeiro; depois, a mesma geração com R (ordem 3.11, S1).
std::optional<QByteArray> acharCopiaCitada(std::span<const QByteArray> nomes, const QByteArray& citado)
{
    // Guarda única (ordem 3.12, S1): citado fora do padrão nunca é achado, nem pela igualdade, para o erro não subir por ele.
    if (!lerNomeDaCopia(citado)) {
        return std::nullopt;
    }
    for (const QByteArray& nome : nomes) {
        if (nome == citado) {
            return nome;
        }
    }
    for (const QByteArray& nome : nomes) {
        if (mesmaGeracaoComR(nome, citado)) {
            return nome;
        }
    }
    return std::nullopt;
}

// Cópias protegidas pelas marcas (ordem 3.11, S1): os citados mais todo nome listado que é a mesma geração com R de um deles. Um nome
// dessa lista não sai por prazo (copiaVencida).
std::vector<QByteArray> protegidasPelasMarcas(std::span<const QByteArray> nomes, std::span<const QByteArray> citados)
{
    std::vector<QByteArray> protegidas(citados.begin(), citados.end());
    for (const QByteArray& nome : nomes) {
        const bool daMarca = std::any_of(citados.begin(), citados.end(),
                                         [&nome](const QByteArray& citado) { return mesmaGeracaoComR(nome, citado); });
        if (daMarca) {
            protegidas.push_back(nome);
        }
    }
    return protegidas;
}

// Pré-voo da cópia (ordem 3.2, átomo 9; ordem 3.7, itens 3 e 4; ordem 3.8, item 4): acha a citada, confere o nome e, uma vez por lugar, a
// integridade (rodapé SHA-256). Sem a cópia, ausente ou insegura, ou com qualquer erro da integridade, o lugar para com o código do Erro
// (ordem 3.8, S-2): nenhum DROP nem R. Nenhum nome serve: copia.ausente. Outro erro da conferência de nome sai.
using PreVoo = std::expected<CopiaAchada, LugarParado>;

Resultado<PreVoo> preVooDaCopia(OperacoesDaMigracao& operacoes, const QByteArray& citado)
{
    auto nomes = operacoes.retencao.listarCopias();
    if (!nomes) {
        return std::unexpected(nomes.error());
    }
    const std::optional<QByteArray> nome = acharCopiaCitada(*nomes, citado);
    if (!nome) {
        return PreVoo{std::unexpect, LugarParado{QByteArray{"copia.ausente"}}};
    }
    auto conferida = operacoes.retencao.conferirCopia(*nome);
    if (!conferida) {
        if (copiaAusenteOuInsegura(conferida.error())) {
            return PreVoo{std::unexpect, LugarParado{codigoDoErro(conferida.error())}};
        }
        return std::unexpected(conferida.error());
    }
    if (auto integra = operacoes.retencao.conferirIntegridade(*nome); !integra) {
        return PreVoo{std::unexpect, LugarParado{codigoDoErro(integra.error())}};
    }
    return PreVoo{CopiaAchada{*nome, *nome != citado}};
}

// DROP de dados do anterior: cada tabela do literal, na ordem do registro, só se estava no real lido no passo 2. Guarda antes de
// cada DROP. O observador recebe P8 depois do primeiro DROP (plano, seção 2; o passo 9 mata ali). Cada DROP sai na trilha, com o resultado.
Resultado<Guarda> apagarDadosDoAnterior(OperacoesDaMigracao& operacoes, const EstadoDeAntes& antes, const CatalogoDeCopia& produto,
                                        sql::LugarAnterior lugar, int k, const QByteArray& dona, const CopiaAchada& copia,
                                        InstanteDoServidor agora, ObservadorDaMigracao& observador)
{
    const auto literais = sql::literaisDoDropDoAnterior(produto.dropsDoAnterior, k, lugar);
    if (!literais) {
        return std::unexpected(literais.error());
    }
    if (literais->empty()) {
        return std::unexpected(estadoInconsistente());
    }
    bool primeiroFeito = false;
    for (std::size_t i = 0; i + 1 < literais->size(); ++i) {
        const sql::Ddl& apagar = (*literais)[i];
        auto tabela = tabelaDoLiteral(apagar);
        if (!tabela) {
            return std::unexpected(tabela.error());
        }
        if (std::find(antes.tabelasDoReal.begin(), antes.tabelasDoReal.end(), *tabela) == antes.tabelasDoReal.end()) {
            continue;
        }
        auto guarda = conferirAntesDoDrop(operacoes, dona, copia.nome);
        if (!guarda) {
            return std::unexpected(guarda.error());
        }
        if (*guarda) {
            return *guarda;
        }
        auto apagado = operacoes.limpeza.apagarDoAnterior(apagar, lugar, k);
        trilhaDaLimpeza(operacoes, AcaoDaLimpeza::ApagarTabelaDoAnterior, numeroDoLugar(lugar), agora, codigoDoResultado(apagado));
        if (!apagado) {
            return std::unexpected(apagado.error());
        }
        if (!primeiroFeito) {
            primeiroFeito = true;
            observador.chegou(PontoDaMigracao::P8);
        }
    }
    return Guarda{};
}

// R da cópia achada sem R, com o relógio local (ressalva d do Narciso: só para o arquivo). Guarda antes do R. Depois do R, a cópia
// passa a ter o nome novo, que é o que a guarda da marca confere. O R sai na trilha, com o resultado.
Resultado<Guarda> renomearCopiaDoAnterior(OperacoesDaMigracao& operacoes, CopiaAchada& copia, const QByteArray& dona,
                                          sql::LugarAnterior lugar, InstanteDoServidor agora, ResumoDaRetencao& resumo)
{
    if (copia.comR) {
        return Guarda{};
    }
    auto guarda = conferirAntesDoDrop(operacoes, dona, copia.nome);
    if (!guarda) {
        return std::unexpected(guarda.error());
    }
    if (*guarda) {
        return *guarda;
    }
    auto novo = operacoes.retencao.renomearComR(copia.nome, operacoes.tempo.agora());
    trilhaDaLimpeza(operacoes, AcaoDaLimpeza::RenomearCopia, numeroDoLugar(lugar), agora, codigoDoResultado(novo));
    if (!novo) {
        return std::unexpected(novo.error());
    }
    copia.nome = *novo;
    copia.comR = true;
    resumo.copiasRenomeadas += 1;
    return Guarda{};
}

// DROP da marca, por último: o literal do registro é o último da lista. Guarda antes do DROP, com o nome atual da cópia. O DROP sai na
// trilha, com o resultado.
Resultado<Guarda> apagarMarcaDoAnterior(OperacoesDaMigracao& operacoes, const CatalogoDeCopia& produto, sql::LugarAnterior lugar,
                                        int k, const QByteArray& dona, const CopiaAchada& copia, InstanteDoServidor agora)
{
    const auto literais = sql::literaisDoDropDoAnterior(produto.dropsDoAnterior, k, lugar);
    if (!literais) {
        return std::unexpected(literais.error());
    }
    if (literais->empty()) {
        return std::unexpected(estadoInconsistente());
    }
    auto guarda = conferirAntesDoDrop(operacoes, dona, copia.nome);
    if (!guarda) {
        return std::unexpected(guarda.error());
    }
    if (*guarda) {
        return *guarda;
    }
    auto apagado = operacoes.limpeza.apagarDoAnterior(literais->back(), lugar, k);
    trilhaDaLimpeza(operacoes, AcaoDaLimpeza::ApagarMarcaDoAnterior, numeroDoLugar(lugar), agora, codigoDoResultado(apagado));
    if (!apagado) {
        return std::unexpected(apagado.error());
    }
    return Guarda{};
}

// Limpeza de um lugar (NL-3.1d, 7b, ordem 3.2, átomo 8): pré-voo da cópia; sem ela, o lugar para (ordem 3.2, átomo 9); senão dados, R e
// marca. Se a guarda ou o pré-voo para o lugar no meio, registra lugar_parado com o código (ordem 3.8, S-2) e a abertura segue (ordem 3.7,
// item 3): o anterior fica e nada mais sai dele.
Resultado<void> limparAnterior(OperacoesDaMigracao& operacoes, const EstadoDeAntes& antes, const CatalogoDeCopia& produto,
                               sql::LugarAnterior lugar, const MarcaDoAnterior& marca, InstanteDoServidor agora,
                               ObservadorDaMigracao& observador, ResumoDaRetencao& resumo)
{
    if (!marca.dona || !marca.versaoAnterior || !marca.nomeDaCopia) {
        return std::unexpected(estadoInconsistente());
    }
    const QByteArray& dona = *marca.dona;
    const int k = *marca.versaoAnterior;
    auto achada = preVooDaCopia(operacoes, *marca.nomeDaCopia);
    if (!achada) {
        return std::unexpected(achada.error());
    }
    if (!*achada) {
        pararLugar(operacoes, lugar, agora, (*achada).error(), resumo);
        return {};
    }
    CopiaAchada copia = **achada;
    auto dados = apagarDadosDoAnterior(operacoes, antes, produto, lugar, k, dona, copia, agora, observador);
    if (!dados) {
        return std::unexpected(dados.error());
    }
    if (*dados) {
        pararLugar(operacoes, lugar, agora, **dados, resumo);
        return {};
    }
    auto renomeada = renomearCopiaDoAnterior(operacoes, copia, dona, lugar, agora, resumo);
    if (!renomeada) {
        return std::unexpected(renomeada.error());
    }
    if (*renomeada) {
        pararLugar(operacoes, lugar, agora, **renomeada, resumo);
        return {};
    }
    auto apagada = apagarMarcaDoAnterior(operacoes, produto, lugar, k, dona, copia, agora);
    if (!apagada) {
        return std::unexpected(apagada.error());
    }
    if (*apagada) {
        pararLugar(operacoes, lugar, agora, **apagada, resumo);
        return {};
    }
    resumo.anterioresApagados += 1;
    return {};
}

// Decisão de um lugar com a situação lida no passo 2 (átomo 5). Livre e AConferir: nada, a fase 1 já tratou.
Resultado<void> decidirLugar(OperacoesDaMigracao& operacoes, const CatalogoDeCopia& produto, const EstadoDeAntes& antes,
                             SituacaoDoLugar situacao, sql::LugarAnterior lugar, const std::optional<MarcaDoAnterior>& marca,
                             bool cifrada, EstadoDosCofres cofres, const std::optional<InstanteDoServidor>& agora,
                             ObservadorDaMigracao& observador, ResumoDaRetencao& resumo)
{
    switch (situacao) {
    case SituacaoDoLugar::Livre:
    case SituacaoDoLugar::AConferir:
        return {};
    case SituacaoDoLugar::Guardado: {
        if (!marca || !marca->troca || !agora) {
            return std::unexpected(estadoInconsistente());
        }
        const PrazoDoAnterior prazo = prazoDoAnterior(*marca->troca, marca->resultado, cifrada, cofres, *agora);
        if (!prazo.sai) {
            return {};
        }
        return limparAnterior(operacoes, antes, produto, lugar, *marca, *agora, observador, resumo);
    }
    case SituacaoDoLugar::Retido:
        resumo.retidos += 1;
        return {};
    case SituacaoDoLugar::LimpezaInterrompida:
        // Ordem 3.7, item 7 (DA-3.1d.10): sem prazo, porque ele já venceu antes da morte (P8). A cifrada que sai com cofre fora
        // de EmDia fica, como na regra 3 de prazoDoAnterior (retencao.cpp, gêmea deste teste).
        // O relógio do servidor existe sempre que um lugar está ocupado (lerAgoraSeOcupado), então agora vazio é estado inconsistente.
        if (!marca || !agora) {
            return std::unexpected(estadoInconsistente());
        }
        if (cifrada && cofres != EstadoDosCofres::EmDia) {
            return {};
        }
        return limparAnterior(operacoes, antes, produto, lugar, *marca, *agora, observador, resumo);
    }
    return std::unexpected(estadoInconsistente());
}

// Átomo 2 (ordem 3.2): o relógio do servidor, só se algum lugar está ocupado.
Resultado<std::optional<InstanteDoServidor>> lerAgoraSeOcupado(OperacoesDaMigracao& operacoes, const EstadoDeAntes& estado)
{
    const bool algumOcupado = estado.estado.primeiro != SituacaoDoLugar::Livre || estado.estado.segundo != SituacaoDoLugar::Livre;
    if (!algumOcupado) {
        return std::optional<InstanteDoServidor>{};
    }
    const auto lido = operacoes.estado.agoraDoServidor();
    if (!lido) {
        return std::unexpected(lido.error());
    }
    return std::optional<InstanteDoServidor>{InstanteDoServidor{*lido}};
}

// Átomo 3 (ordem 3.2, fase 1; seção 15, E4): a pós-troca sem resultado é refeita antes de tudo, primeiro e depois segundo.
Resultado<void> fase1PosTroca(OperacoesDaMigracao& operacoes, const CatalogoDeCopia& produto, const EstadoDeAntes& estado,
                              ResumoDaRetencao& resumo)
{
    if (estado.estado.primeiro == SituacaoDoLugar::AConferir) {
        if (auto refeita = refazerPosTroca(operacoes, produto, estado, sql::LugarAnterior::Primeiro, estado.marcaPrimeiro, resumo);
            !refeita) {
            return std::unexpected(refeita.error());
        }
    }
    if (estado.estado.segundo == SituacaoDoLugar::AConferir) {
        if (auto refeita = refazerPosTroca(operacoes, produto, estado, sql::LugarAnterior::Segundo, estado.marcaSegundo, resumo);
            !refeita) {
            return std::unexpected(refeita.error());
        }
    }
    return {};
}

// Átomo 4 (ordem 3.2, fase 2): a cifrada que sai em cada lugar e os cofres, lidos uma vez (seção 15, E14: nunca EmDia fixo).
struct CifradasEDosCofres {
    bool primeiro = false;
    bool segundo = false;
    EstadoDosCofres cofres = EstadoDosCofres::EmDia;
};

Resultado<CifradasEDosCofres> fase2Cofres(OperacoesDaMigracao& operacoes, const CatalogoDeCopia& produto, const EstadoDeAntes& estado)
{
    const bool cifradaPrimeiro = cifradaSaiDaMarca(produto, estado.marcaPrimeiro, estado.versaoDoReal);
    const bool cifradaSegundo = cifradaSaiDaMarca(produto, estado.marcaSegundo, estado.versaoDoReal);
    const auto cofres = estadoDosCofres(operacoes.cofres, cifradaPrimeiro || cifradaSegundo);
    if (!cofres) {
        return std::unexpected(cofres.error());
    }
    return CifradasEDosCofres{cifradaPrimeiro, cifradaSegundo, *cofres};
}

// Átomo 5 (ordem 3.2): a decisão dos dois lugares, com as situações lidas no passo 2 (sem reler).
Resultado<void> decidirLugares(OperacoesDaMigracao& operacoes, const CatalogoDeCopia& produto, const EstadoDeAntes& estado,
                               const CifradasEDosCofres& fase2, const std::optional<InstanteDoServidor>& agora,
                               ObservadorDaMigracao& observador, ResumoDaRetencao& resumo)
{
    if (auto primeiro = decidirLugar(operacoes, produto, estado, estado.estado.primeiro, sql::LugarAnterior::Primeiro,
                                     estado.marcaPrimeiro, fase2.primeiro, fase2.cofres, agora, observador, resumo);
        !primeiro) {
        return std::unexpected(primeiro.error());
    }
    if (auto segundo = decidirLugar(operacoes, produto, estado, estado.estado.segundo, sql::LugarAnterior::Segundo,
                                    estado.marcaSegundo, fase2.segundo, fase2.cofres, agora, observador, resumo);
        !segundo) {
        return std::unexpected(segundo.error());
    }
    return {};
}

// Instante do servidor no relógio local (ordem 4.2, S3; seção 16, L2): é o único ponto em que um instante do servidor entra na conta
// do arquivo. Os dois segundos UTC são os mesmos; o tipo separa as duas fontes no resto do código.
InstanteLocal comoInstanteLocal(InstanteDoServidor servidor)
{
    return InstanteLocal{servidor.segundosUtc};
}

// Relógio local, em segundos UTC (ordem 3.2, átomo 9: só o arquivo da cópia usa este instante). Gêmea de textoDoInstanteUtc
// (arquivo_copia.cpp), que formata o mesmo instante; não unificar agora (ordem 3.11, T2).
InstanteLocal agoraLocal(OperacoesDaMigracao& operacoes)
{
    return InstanteLocal{static_cast<qint64>(
        std::chrono::duration_cast<std::chrono::seconds>(operacoes.tempo.agora().time_since_epoch()).count())};
}

// Nomes das cópias citadas pelas marcas dos dois lugares, relidos depois da limpeza (ordem 4.2; seção 15, E8): nunca a
// leitura do início.
Resultado<std::vector<QByteArray>> nomesCitadosAgora(OperacoesDaMigracao& operacoes, const CatalogoDeCopia& produto)
{
    auto marcas = relerMarcasDosLugares(operacoes, produto);
    if (!marcas) {
        return std::unexpected(marcas.error().erro);
    }
    const std::optional<MarcaDoAnterior>* const porLugar[] = {&marcas->primeiro, &marcas->segundo};
    std::vector<QByteArray> citados;
    for (const std::optional<MarcaDoAnterior>* marca : porLugar) {
        if (*marca && (*marca)->nomeDaCopia) {
            citados.push_back(*(*marca)->nomeDaCopia);
        }
    }
    return citados;
}

// Cópia vencida pelos dois relógios (ordem 4.2, S3; seção 16, L2): sai só se vencer no relógio local e no relógio do servidor. Uma
// protegida (lista de protegidasPelasMarcas) nunca sai por prazo.
bool copiaVencida(const QByteArray& nome, std::span<const QByteArray> protegidas, InstanteLocal local, InstanteDoServidor servidor)
{
    return prazoDaCopia(nome, protegidas, local).sai && prazoDaCopia(nome, protegidas, comoInstanteLocal(servidor)).sai;
}

// Lista do padrão (ordem 3.11, T1): nome fora do padrão soma em copiasIgnoradas e não é tocado. Devolve só os do padrão, na ordem da
// listagem.
std::vector<QByteArray> separarForaDoPadrao(const std::vector<QByteArray>& nomes, ResumoDaRetencao& resumo)
{
    std::vector<QByteArray> doPadrao;
    for (const QByteArray& nome : nomes) {
        if (lerNomeDaCopia(nome)) {
            doPadrao.push_back(nome);
        } else {
            resumo.copiasIgnoradas += 1;
        }
    }
    return doPadrao;
}

// Agora do servidor (ordem 3.11, T3; ordem 3.9, item 3): reusa o valor lido na abertura ou lê uma vez e guarda.
Resultado<InstanteDoServidor> agoraDoServidorSePreciso(OperacoesDaMigracao& operacoes,
                                                       std::optional<InstanteDoServidor>& lidoNaAbertura)
{
    if (!lidoNaAbertura) {
        const auto lido = operacoes.estado.agoraDoServidor();
        if (!lido) {
            return std::unexpected(lido.error());
        }
        lidoNaAbertura = InstanteDoServidor{*lido};
    }
    return *lidoNaAbertura;
}

// Remoção das cópias do padrão que venceram (ordem 3.11, T1 e T3). Ausente ou insegura: contada e pulada. Outro erro de removerCopia
// sai na hora (seção 11, decisão 9). Protegidas e prazo ficam em copiaVencida. Antes de cada remoção, conferirPosseEBanco (ordem 8b,
// seção 3.2): erro sai na hora, sem trilha e sem remover mais nada. Cada remoção sai na trilha, com o resultado (lugar 0).
Resultado<void> removerAsVencidas(OperacoesDaMigracao& operacoes, const QByteArray& dona, const std::vector<QByteArray>& doPadrao,
                                  std::span<const QByteArray> protegidas, InstanteLocal local, InstanteDoServidor servidor,
                                  ResumoDaRetencao& resumo)
{
    for (const QByteArray& nome : doPadrao) {
        if (!copiaVencida(nome, protegidas, local, servidor)) {
            resumo.copiasGuardadas += 1;
            continue;
        }
        if (auto segura = conferirPosseEBanco(operacoes, dona); !segura) {
            return std::unexpected(segura.error());
        }
        auto removida = operacoes.retencao.removerCopia(nome);
        trilhaDaLimpeza(operacoes, AcaoDaLimpeza::RemoverCopia, 0, servidor, codigoDoResultado(removida));
        if (!removida) {
            if (copiaAusenteOuInsegura(removida.error())) {
                resumo.copiasIgnoradas += 1;
                continue;
            }
            return std::unexpected(removida.error());
        }
        resumo.copiasRemovidas += 1;
    }
    return {};
}

// Remoção das cópias vencidas, só na abertura (NL-3.1d, 7c; ordem 4.2, 3.9 e 3.11). Só encadeia os átomos. Lista vazia do padrão sai
// com sucesso, sem ler o servidor.
Resultado<void> removerCopiasVencidas(OperacoesDaMigracao& operacoes, const CatalogoDeCopia& produto, const QByteArray& dona,
                                      std::optional<InstanteDoServidor>& lidoNaAbertura, ResumoDaRetencao& resumo)
{
    auto citados = nomesCitadosAgora(operacoes, produto);
    if (!citados) {
        return std::unexpected(citados.error());
    }
    auto nomes = operacoes.retencao.listarCopias();
    if (!nomes) {
        return std::unexpected(nomes.error());
    }
    const std::vector<QByteArray> protegidas = protegidasPelasMarcas(*nomes, *citados);
    const std::vector<QByteArray> doPadrao = separarForaDoPadrao(*nomes, resumo);
    if (doPadrao.empty()) {
        return {};
    }
    const auto servidor = agoraDoServidorSePreciso(operacoes, lidoNaAbertura);
    if (!servidor) {
        return std::unexpected(servidor.error());
    }
    return removerAsVencidas(operacoes, dona, doPadrao, protegidas, agoraLocal(operacoes), *servidor, resumo);
}

// Corpo da retenção, sem a base (ordem 3.7, item 6): só encadeia os átomos. A leitura do banco e do estado (lerEstadoDeAntes) são os
// dois primeiros elos, já existentes na 7b; os quatro átomos da ordem vêm em seguida.
Resultado<ResumoDaRetencao> corpoDaRetencao(OperacoesDaMigracao& operacoes, const CatalogoDeCopia& produto,
                                            ObservadorDaMigracao& observador)
{
    ResumoDaRetencao resumo;
    const auto banco = operacoes.conexao.bancoDaConexaoReal();
    if (!banco) {
        return std::unexpected(banco.error());
    }
    EventoDaMigracao eventoLocal{TipoDoEvento::Recusa, QByteArray{}};
    const auto antes = lerEstadoDeAntes(operacoes, produto, *banco, eventoLocal);
    if (!antes) {
        return std::unexpected(antes.error().erro);
    }
    const EstadoDeAntes& estado = *antes;
    auto agora = lerAgoraSeOcupado(operacoes, estado);
    if (!agora) {
        return std::unexpected(agora.error());
    }
    if (auto fase1 = fase1PosTroca(operacoes, produto, estado, resumo); !fase1) {
        return std::unexpected(fase1.error());
    }
    const auto fase2 = fase2Cofres(operacoes, produto, estado);
    if (!fase2) {
        return std::unexpected(fase2.error());
    }
    if (auto decididos = decidirLugares(operacoes, produto, estado, *fase2, *agora, observador, resumo); !decididos) {
        return std::unexpected(decididos.error());
    }
    if (auto removidas = removerCopiasVencidas(operacoes, produto, *banco, *agora, resumo); !removidas) {
        return std::unexpected(removidas.error());
    }
    return resumo;
}

} // namespace

std::expected<ResumoDaRetencao, nl::base::Erro> retencaoNaAbertura(OperacoesDaMigracao& operacoes, const CatalogoDeCopia& produto,
                                                                   ObservadorDaMigracao& observador)
{
    // Átomo 1 (ordem 3.2): só a base, e ela sai em todo caminho, inclusive com exceção (T3 da ordem 3.2, átomo 1).
    if (auto base = operacoes.conexao.travar(Trava::BaseDoMigrador); !base) {
        return std::unexpected(base.error());
    }
    std::expected<ResumoDaRetencao, Erro> corpo{ResumoDaRetencao{}};
    try {
        corpo = corpoDaRetencao(operacoes, produto, observador);
    } catch (...) {
        soltarTravaNaExcecao(operacoes.conexao, Trava::BaseDoMigrador);
        throw;
    }
    const auto soltura = operacoes.conexao.destravar(Trava::BaseDoMigrador);
    if (!corpo) {
        return std::unexpected(corpo.error());
    }
    if (!soltura) {
        return std::unexpected(soltura.error());
    }
    return *corpo;
}

} // namespace nl::mid::persistencia
