# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
"""Decides what this CI run has to test and, at the end, checks that it was tested (NL-I.369).

Adapted from the CI template of the bigtech plugin. Standard library only, Python 3.11 or newer.
  decidir   writes the outputs of SAIDAS and `fechamento` (true or false) and `motivo`
  conferir  final job: fails when a job failed, or was expected and did not pass

A commit is proven for a job when it is an ancestor of HEAD and that job, not only the run, ended
in success on it. Only what changed since is tested. Any doubt (no proof, API down, shallow clone,
.github/ touched since) runs everything.
"""

import functools
import json
import os
import re
import subprocess
import sys
import unicodedata
import uuid
from pathlib import Path, PurePosixPath

# What the project adjusts. Patterns: `dir/` is everything under it, `*` stops at the slash and
# `**/` is any depth. Without `**/` the pattern counts from the root.
FORA = ("docs/", "**/*.md")  # no ctest reads it; the gates that do are in `higiene`, always run
CVE = (  # dependencies, images and the CI
    ".github/", "**/requirements*.txt", "**/requirements/*.txt", "**/pyproject.toml",
    "**/setup.*", "**/*.lock", "**/package*.json", "**/pnpm-lock.yaml", "**/composer.json",
    "**/vcpkg*.json", "**/conanfile.*", "**/.gitmodules", "**/*compose*.y*ml", "**/*Dockerfile*",
    "**/Containerfile*",
)
TUDO = CVE + (  # changing it runs every test
    "**/CMakeLists.txt", "**/*.cmake", "**/CMake*Presets.json", "**/conftest.py", "**/pytest.ini",
    "**/tox.ini", "**/phpunit*.xml*", "**/vite*.config.*", "**/tsconfig*.json",
    "**/__init__.py", "**/__main__.py",  # imported by the name of the folder
)
TESTES = ("tests/**/*.cpp", "tests/**/test_*.py")
APOIO = ("**/test*/", "**/__tests__/", "**/conftest.py")  # helpers of the tests
SELECIONA = False  # True: run only the test files that cite what changed
# The link graph of tests/integracao/banco, and what builds and runs those tests.
BANCO = ("CMake*", "src/foundation/", "src/mid/CMakeLists.txt", "src/mid/persistencia/",
         "src/mid/include/nl/mid/persistencia/", "tests/CMakeLists.txt", "tests/cmake/",
         "tests/funcoes_fora_do_ctest.txt", "tests/integracao/", "tools/conteiner/", "tools/ci/",
         "tools/portoes/", "third_party/")
FERRAMENTAS = ("tools/", "flatpak/", "tests/", "**/*.sh", ".gitleaks.toml")
# Output: the job whose green proves it, and the only paths that call for it (none: any code).
SAIDAS = {"testes": ("nativo", ()), "banco": ("banco", BANCO),
          "ferramentas": ("autotestes", FERRAMENTAS),
          # One step inside the job: the self-test of a tool, only when that tool changes.
          "controle_ensaio": ("nativo", ("tools/producao_restrita/",)),
          "autoteste_camadas": ("camadas", ("tools/portoes/camadas.py", "tools/portoes/autoteste_camadas.sh"))}
# Job: the output that calls for it. With None, or absent from this table, it has to pass always.
TRABALHOS = {
    "modo": None, "higiene": None,
    "qt-cache": "testes", "nativo": "testes", "camadas": "testes",
    "qt-cache-host": "banco", "xsd-cache": "banco", "banco": "banco",
    "autotestes": "ferramentas", "mutacao": "ferramentas",
    "nativo-fechamento": "fechamento", "asan": "fechamento", "banco-fechamento": "fechamento",
    "flatpak": "fechamento", "smoke-host": "fechamento", "fechamento": "fechamento",
}
# Tool settings that name files without reading them, and this script.
NAO_LEEM = ("**/.git*", "**/.dockerignore", ".claude/", ".github/ci_modo.py")


class RodaTudo(Exception):
    """Something requires, or may require, the whole suite."""


def rodar(*comando: str) -> str:
    return os.fsdecode(subprocess.run(comando, capture_output=True, check=True, timeout=60).stdout)


@functools.cache
def casa(nome: str, padroes: tuple[str, ...]) -> bool:
    troca = {"**/": "(?:.*/)?", "**": ".*", "*": "[^/]*"}
    partes = (re.split(r"(\*\*/|\*\*|\*)", re.sub("/$", "/**", p)) for p in padroes)
    regex = "|".join("".join(troca.get(p) or re.escape(p) for p in parte) for parte in partes)
    return bool(re.fullmatch(regex, nome, re.DOTALL))


def eh_texto(nome: str) -> bool:
    """Known kinds only: code, or an unknown file, is not text even inside docs/."""
    return bool(re.search(r"\.md\Z|^docs/.*\.(txt|rst|png|jpe?g|gif|svg|webp|pdf)\Z", nome.lower()))


def ler_leitores() -> dict[str, str]:
    """Content of every tracked file that could read another one: tests, helpers, code."""
    leitores = {}
    for nome in rodar("git", "ls-files", "-z").split("\0")[:-1]:
        if casa(nome, FORA + NAO_LEEM) or (eh_texto(nome) and not casa(nome, TESTES)):
            continue
        if os.path.islink(nome):
            leitores[nome] = os.readlink(nome)
        elif os.path.isfile(nome):
            leitores[nome] = unicodedata.normalize("NFC", Path(nome).read_text("utf-8", "replace"))
    return leitores


@functools.cache
def citacao(nome: str, em_teste: bool) -> re.Pattern[str]:
    """How a reader cites the file: its name, one of its folders or, in a test, its suffix."""
    caminho = PurePosixPath(unicodedata.normalize("NFC", nome))
    termos = [rf"(?<!\w){re.escape(caminho.name)}(?!\w)"]
    if em_teste:  # in the product, `.md` is a kind of file it handles, not this file
        termos.append(rf"[*}}\"'\\]{re.escape(caminho.suffix or caminho.name)}(?!\w)")
    if not eh_texto(nome):  # code is cited by module name
        termos.append(rf"(?<!\w){re.escape(caminho.stem)}(?!\w)")
    # A folder counts in a path, in quotes or at the end of a line (`cd book`, `source: book`).
    # `docs` cites all below it; `docs/content`, not the rest of docs/; `docs/cap` + n, cap01.md.
    for pasta, abaixo in zip(map(re.escape, caminho.parts), caminho.parts[1:]):
        inicio = "|".join(re.escape(abaixo[:n + 1]) for n in range(len(abaixo)))
        termos.append(rf"(?:[\"'`/\\]{pasta}(?!\w)|(?<!\w){pasta}(?=/|\s*$))"
                      rf"(?:(?!/\w)|/(?:{inicio})(?!\w))")
    return re.compile("|".join(termos), re.IGNORECASE | re.MULTILINE)


def mudados(intervalo: str) -> list[str]:
    return rodar("git", "diff", "--name-only", "--no-renames", "--no-ext-diff",
                 "--ignore-submodules=none", "-z", intervalo).split("\0")[:-1]


def testes_de(nome: str, leitores: dict[str, str]) -> set[str]:
    """Tests that a changed file requires; RodaTudo when they cannot be told apart."""
    eh_teste = casa(nome, TESTES)
    codigo = eh_teste or not eh_texto(nome)
    if casa(nome, FORA) and not casa(nome, TUDO):
        return set()
    if casa(nome, TUDO):
        raise RodaTudo(f"{nome!r} changed")
    if codigo and not SELECIONA:
        return {"tudo"}
    quem = {n for n, conteudo in leitores.items()
            if citacao(nome, casa(n, TESTES + APOIO)).search(conteudo)} - {nome}
    escolhidos = {n for n in quem if casa(n, TESTES)}
    if quem - escolhidos or (quem and not SELECIONA):
        raise RodaTudo(f"{nome!r} is cited by {min(quem - escolhidos or quem)!r}")
    if eh_teste and nome in leitores:  # a deleted test cannot run; the ones that cite it can
        escolhidos.add(nome)
    if not escolhidos and codigo:
        raise RodaTudo(f"no test cites {nome!r}")
    return escolhidos


def pedidos_desde(base: str, leitores: dict[str, str], so: tuple[str, ...]) -> set[str]:
    """Tests required by what changed between a proven commit and HEAD."""
    # By history, not by content: a workflow weakened and then restored also voids the proof.
    if rodar("git", "rev-list", "-1", "--no-merges", "--full-history", f"{base}..HEAD",
             "--", ".github/"):
        raise RodaTudo(f".github/ was touched after {base}")
    nomes = mudados(f"{base}..HEAD")
    if any(casa(n, (".github/",)) for n in nomes):  # a change made in the merge commit itself
        raise RodaTudo(f".github/ differs from {base}")
    if so:
        return {"tudo"} if any(casa(n, so) and not casa(n, FORA) for n in nomes) else set()
    return set().union(*(testes_de(nome, leitores) for nome in nomes))


def avaliar(trabalho: str, so: tuple[str, ...] = ()) -> tuple[str, str, str]:
    """(what to test, reason, proven commit) for a job, from the proofs of that same job."""
    rodadas: dict[str, list[int]] = {}
    @functools.cache
    def passou(rodada: int) -> bool:
        if passou.cache_info().currsize == 20:
            raise RodaTudo("too many runs without proof")
        # A matrix job appears as `name (leg)`; every leg has to be green, and skipped is not.
        trabalhos = json.loads(rodar("gh", "run", "view", str(rodada), "--json", "jobs"))["jobs"]
        return {t["conclusion"] for t in trabalhos
                if t["name"] == trabalho or t["name"].startswith(f"{trabalho} (")} == {"success"}
    try:
        if rodar("git", "rev-parse", "--is-shallow-repository").strip() != "false":
            raise RodaTudo("shallow clone")
        for r in json.loads(rodar("gh", "run", "list", "--workflow", "ci.yml", "--limit", "100",
                                  "--status", "success", "--json", "databaseId,headSha,event")):
            if r["event"] != "schedule":
                rodadas.setdefault(r["headSha"], []).append(r["databaseId"])
        leitores = ler_leitores()
        for commit in filter(rodadas.get, rodar("git", "rev-list", "HEAD").split()):
            try:
                pedidos = pedidos_desde(commit, leitores, so)
            except RodaTudo:
                continue
            if not pedidos and any(map(passou, rodadas[commit])):
                return "", f"already proven at {commit}", commit
        for commit in filter(rodadas.get, rodar("git", "rev-list", "--first-parent", "@").split()):
            if any(map(passou, rodadas[commit])):
                pedidos = pedidos_desde(commit, leitores, so)
                if "tudo" in pedidos:
                    return "tudo", f"code changed since {commit}", commit
                lista = "\n".join(f"./{p}" for p in sorted(pedidos))
                if not re.fullmatch(r"[\w ./+\n-]+", lista):
                    raise RodaTudo("a name that is unusual in a shell")
                return lista, f"changed since {commit}", commit
        raise RodaTudo("no proven commit")
    except Exception as erro:  # RodaTudo or any trouble: runs everything, never skips
        return "tudo", f"{type(erro).__name__}: {erro}", ""


def decidir(env) -> dict[str, str]:
    evento = env.get("GITHUB_EVENT_NAME", "")
    fecha, motivo = env.get("MODO") == "completo", evento  # only a manual run has MODO
    # A lighter green run there would stand beside the pushes that close, with the same name.
    if evento == "workflow_dispatch" and re.match(r"refs/(tags/|heads/(main$|onda-))", env.get("GITHUB_REF", "")):
        fecha = True
    if evento == "push":  # ci.yml limits it to onda-*, main and tags
        pedidos, porque, _ = avaliar("fechamento")
        fecha, motivo = bool(pedidos), f"{motivo}; fechamento: {porque}"
    saidas = {"fechamento": "true" if fecha else "false"}
    for saida, (trabalho, so) in SAIDAS.items():
        if fecha or evento == "workflow_dispatch":  # both are asked for whole
            saidas[saida] = "true"
            continue
        pedidos, porque, _ = avaliar(trabalho, so)
        saidas[saida] = "true" if pedidos else "false"
        motivo += f"; {saida}: {porque}"
    return saidas | {"motivo": " ".join(motivo.split())}


def conferir(needs: dict) -> list[str]:
    """Problems found in the results of the jobs (empty: approved)."""
    fins = {nome: dados["result"] for nome, dados in needs.items()}
    saidas = needs.get("modo", {}).get("outputs", {})
    problemas = [f"modo: no decision for {s}" for s in (*SAIDAS, "fechamento")
                 if saidas.get(s) not in ("true", "false")]
    for nome in sorted({*fins, *TRABALHOS}):
        dispensado = saidas.get(TRABALHOS.get(nome)) == "false"
        if fins.get(nome) not in (("success", "skipped") if dispensado else ("success",)):
            problemas.append(f"{nome}: {fins.get(nome, 'absent')}")
    return problemas


def main(argv: list[str]) -> int:
    if argv == ["conferir"]:
        problemas = conferir(json.loads(os.environ["NEEDS"]))
        print("\n".join(problemas) or "every expected job passed")
        return 1 if problemas else 0
    if argv != ["decidir"]:
        sys.exit("usage: ci_modo.py decidir | conferir")
    fim = uuid.uuid4().hex  # unpredictable, so a value cannot close its own block
    with open(os.environ.get("GITHUB_OUTPUT", os.devnull), "a", encoding="utf-8") as arquivo:
        for nome, valor in decidir(os.environ).items():
            print(f"{nome}: {valor}")
            arquivo.write(f"{nome}<<{fim}\n{valor}\n{fim}\n")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
