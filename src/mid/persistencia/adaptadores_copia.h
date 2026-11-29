// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Funções puras e fonte de tempo dos adaptadores da cópia (NL-3.1c, passo 5, DA-3.1c.54 e .55). Privado do Mid: só os
// adaptadores de src/mid/persistencia usam. Nenhum erro do servidor sai daqui com texto dele (nota 1 do CISO).

#ifndef NL_MID_PERSISTENCIA_ADAPTADORES_COPIA_H
#define NL_MID_PERSISTENCIA_ADAPTADORES_COPIA_H

#include "nl/base/erro.h"
#include "nl/foundation/sql/consulta.h"
#include "nl/foundation/sql/migrador.h"
#include "nl/mid/persistencia/copia_seguranca.h"

#include <chrono>
#include <cstdint>
#include <expected>
#include <span>

namespace nl::mid::persistencia {

/// Todo erro do servidor passa por aqui antes de sair do Mid: mantém o código e troca o texto por uma mensagem fixa em
/// pt-br, por grupo de código. Código copia.* passa como está. Sem caminho, nome ou valor (NF-18).
[[nodiscard]] nl::base::Erro semTextoDoServidor(const nl::base::Erro& erro);

/// Verdadeiro só para o CREATE e o DROP literais do temporário (banco_temporario.h); qualquer outro DDL é recusado.
[[nodiscard]] bool ehDdlDoTemporario(const nl::foundation::sql::Ddl& ddl);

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

/// Valores da chave primária tirados da última linha da página, na ordem de chavePrimaria (DA-3.1c.60). Linha mais curta
/// que uma posição, ou nome de chave fora das colunas, recusa com sql.leitura.
[[nodiscard]] std::expected<nl::foundation::sql::Linha, nl::base::Erro> valoresDaChave(
    const nl::foundation::sql::EntradaCatalogo& entrada, const nl::foundation::sql::Linha& linha);

/// Família do servidor pelo texto de VERSION(): "MariaDB" quando o texto traz MariaDB, "MySQL" no resto (DA-3.1c.60).
[[nodiscard]] QByteArray familiaPelaVersao(const QByteArray& versao);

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
