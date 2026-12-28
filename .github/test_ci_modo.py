# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
"""Cases of ci_modo.py (NL-I.369), on a throwaway repository and with a fake `gh`.

Usage: python3 -I .github/test_ci_modo.py
"""

import json
import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

SCRIPT = Path(__file__).resolve().with_name("ci_modo.py")
SAIDAS = ("testes", "banco", "ferramentas", "controle_ensaio", "autoteste_camadas", "fechamento")
SEMPRE = ("modo", "higiene")
RAPIDOS = ("nativo (ubuntu26.04)", "camadas (gate)", "banco (ubuntu26.04)", "autotestes (tools)")
CONFERIDOS = SEMPRE + (
    "qt-cache", "nativo", "camadas", "qt-cache-host", "xsd-cache", "banco", "autotestes", "mutacao",
    "nativo-fechamento", "asan", "banco-fechamento", "flatpak", "smoke-host", "fechamento")
GH = """#!/usr/bin/env python3
import json, os, sys
runs = json.load(open(os.environ["GH_RUNS"]))
if runs is None:
    sys.exit("HTTP 503")
if sys.argv[2] == "list":
    print(json.dumps([{"databaseId": i, "headSha": r[0], "event": "push"} for i, r in enumerate(runs)]))
else:
    print(json.dumps({"jobs": [{"name": n, "conclusion": c} for n, c in runs[int(sys.argv[3])][1].items()]}))
"""


class TesteCiModo(unittest.TestCase):
    def setUp(self):
        pasta = tempfile.TemporaryDirectory(dir=os.environ.get("TMPDIR", "/var/tmp"))
        self.addCleanup(pasta.cleanup)
        self.base = Path(pasta.name)
        self.raiz = self.base / "repo"
        self.raiz.mkdir()
        (self.base / "bin").mkdir()
        (self.base / "bin" / "gh").write_text(GH, encoding="utf-8")
        (self.base / "bin" / "gh").chmod(0o755)
        quem = {f"GIT_{papel}_{campo}": "ci@example.invalid"
                for papel in ("AUTHOR", "COMMITTER") for campo in ("NAME", "EMAIL")}
        self.env = {**os.environ, **quem, "GIT_CONFIG_GLOBAL": os.devnull, "GIT_CONFIG_NOSYSTEM": "1",
                    "PATH": f"{self.base / 'bin'}:{os.environ['PATH']}", "GH_RUNS": str(self.base / "runs")}
        self.git("init", "-q", "-b", "onda-3")
        self.provado = self.commit("README.md", "docs/a.md", "src/mid/sefin/x.cpp",
                                   "src/foundation/cripto/x.cpp", "tools/x.sh", ".github/workflows/ci.yml")

    def git(self, *args):
        return subprocess.run(["git", *args], cwd=self.raiz, env=self.env, check=True,
                              capture_output=True, text=True).stdout.strip()

    def commit(self, *nomes):
        for nome in nomes:
            (self.raiz / nome).parent.mkdir(parents=True, exist_ok=True)
            with open(self.raiz / nome, "a", encoding="utf-8") as arquivo:
                arquivo.write("line\n")
        self.git("add", "-A")
        self.git("commit", "-q", "-m", "change")
        return self.git("rev-parse", "HEAD")

    def rodar(self, comando, **env):
        return subprocess.run([sys.executable, "-I", str(SCRIPT), comando], cwd=self.raiz,
                              env={**self.env, **env}, capture_output=True, text=True)

    def ligadas(self, evento, *runs, api=True, ref="refs/heads/onda-3"):
        """Outputs that came out `true`; all of them have to be written."""
        (self.base / "runs").write_text(json.dumps(list(runs) if api else None), encoding="utf-8")
        (self.base / "out").write_text("", encoding="utf-8")
        feito = self.rodar("decidir", GITHUB_EVENT_NAME=evento, GITHUB_REF=ref, MODO="testes",
                           GITHUB_OUTPUT=str(self.base / "out"))
        self.assertEqual(feito.returncode, 0, feito.stderr)
        linhas = (self.base / "out").read_text(encoding="utf-8").splitlines()
        valores = {a.split("<<")[0]: b for a, b in zip(linhas, linhas[1:]) if "<<" in a}
        self.assertLessEqual(set(SAIDAS), set(valores), feito.stdout)
        return {nome for nome in SAIDAS if valores[nome] == "true"}

    @staticmethod
    def run_verde(sha, fechamento=False):
        """A green run; the closing jobs appear as skipped when it was not a closing run."""
        fim = "success" if fechamento else "skipped"
        return sha, {**dict.fromkeys(RAPIDOS, "success"), "nativo-fechamento (x)": fim, "fechamento": fim}

    def test_text_only_runs_nothing(self):
        self.commit("README.md", "docs/a.md")
        self.assertEqual(self.ligadas("pull_request", self.run_verde(self.provado)), set())

    def test_code_outside_the_database_graph(self):
        self.commit("src/mid/sefin/x.cpp")
        self.assertEqual(self.ligadas("pull_request", self.run_verde(self.provado)), {"testes"})

    def test_code_that_the_database_tests_link(self):
        self.commit("src/foundation/cripto/x.cpp")
        self.assertEqual(self.ligadas("pull_request", self.run_verde(self.provado)), {"testes", "banco"})

    def merge_da_fatia(self):
        self.git("switch", "-q", "-c", "fatia")
        cabeca = self.commit("src/foundation/cripto/x.cpp")
        self.git("switch", "-q", "onda-3")
        self.git("merge", "-q", "--no-ff", "-m", "merge", "fatia")
        return cabeca

    def test_merge_of_a_tree_with_a_proven_closing(self):
        self.assertEqual(self.ligadas("push", self.run_verde(self.merge_da_fatia(), fechamento=True)), set())

    def test_merge_of_a_tree_proven_on_one_distribution(self):
        self.assertEqual(self.ligadas("push", self.run_verde(self.merge_da_fatia())), set(SAIDAS))

    def test_ci_touched_and_restored_voids_the_proof(self):
        self.commit(".github/workflows/ci.yml")
        self.git("revert", "--no-edit", "HEAD")
        self.assertEqual(self.ligadas("push", self.run_verde(self.provado, fechamento=True)), set(SAIDAS))

    def test_ci_touched_only_in_the_merge_commit_voids_the_proof(self):
        self.git("switch", "-q", "-c", "fatia")
        self.commit("docs/a.md")
        self.git("switch", "-q", "onda-3")
        self.git("merge", "-q", "--no-ff", "--no-commit", "fatia")
        self.commit(".github/workflows/ci.yml")
        self.assertEqual(self.ligadas("pull_request", self.run_verde(self.provado)),
                         set(SAIDAS) - {"fechamento"})

    def test_manual_run_always_closes_where_the_proof_is_reused(self):
        for ref, fecha in (("refs/heads/onda-3", True), ("refs/heads/main", True), ("refs/tags/v1.0", True),
                           ("refs/heads/fatia/x", False), ("refs/heads/main-x", False)):
            with self.subTest(ref=ref):
                self.assertEqual("fechamento" in self.ligadas("workflow_dispatch", ref=ref), fecha)

    def test_gates_that_the_database_job_runs(self):
        for nome in ("tools/portoes/x.py", "tests/funcoes_fora_do_ctest.txt"):
            with self.subTest(nome=nome):
                provado = self.git("rev-parse", "HEAD")
                self.commit(nome)
                self.assertIn("banco", self.ligadas("pull_request", self.run_verde(provado)))

    def test_self_test_of_a_tool_only_when_that_tool_changes(self):
        for nome, passo in (("tools/producao_restrita/x.sh", {"controle_ensaio"}),
                            ("tools/portoes/camadas.py", {"autoteste_camadas"}), ("src/mid/sefin/x.cpp", set())):
            with self.subTest(nome=nome):
                provado = self.git("rev-parse", "HEAD")
                self.commit(nome)
                ligadas = self.ligadas("pull_request", self.run_verde(provado))
                self.assertEqual(ligadas & {"controle_ensaio", "autoteste_camadas"}, passo)

    def test_api_error_runs_everything(self):
        self.assertEqual(self.ligadas("push", api=False), set(SAIDAS))

    def test_shallow_clone_runs_everything(self):
        self.git("clone", "-q", "--depth", "1", self.raiz.as_uri(), str(self.base / "raso"))
        self.raiz = self.base / "raso"
        self.assertEqual(self.ligadas("push", self.run_verde(self.provado, fechamento=True)), set(SAIDAS))

    def conferir(self, saidas, fins):
        needs = {nome: {"result": fins.get(nome, "success"), "outputs": {}} for nome in CONFERIDOS}
        needs["modo"]["outputs"] = saidas
        return self.rodar("conferir", NEEDS=json.dumps(needs))

    def test_final_job_only_accepts_the_skips_that_were_decided(self):
        dispensa = {"banco": "false", "ferramentas": "false", "fechamento": "false",
                    "controle_ensaio": "false", "autoteste_camadas": "false", "testes": "true"}
        pulados = dict.fromkeys(CONFERIDOS[5:], "skipped")
        feito = self.conferir(dispensa, pulados)
        self.assertEqual(feito.returncode, 0, feito.stdout)
        for nome, fim in (("nativo", "skipped"), ("nativo", "cancelled"), ("higiene", "skipped"),
                          ("banco", "cancelled"), ("asan", "failure")):
            with self.subTest(nome=nome, fim=fim):
                feito = self.conferir(dispensa, {**pulados, nome: fim})
                self.assertEqual(feito.returncode, 1, feito.stdout)
                self.assertIn(f"{nome}: {fim}", feito.stdout)
        self.assertEqual(self.conferir({}, {}).returncode, 1)


if __name__ == "__main__":
    unittest.main()
