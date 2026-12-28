#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
# Self-test of baixar_zip_xsd.cmake (NL-I.398): an origin that answers 200 with a web page must not stop the build while
# the mirror has the right file, and a file with the wrong SHA-256 must never be accepted. Offline: file:// only.
set -u
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
D="$(mktemp -d "${NL_TMP_BASE:-/var/tmp}/nl-baixar-zip.XXXXXX")" || exit 2
trap 'rm -rf -- "$D"' EXIT
printf 'right\n' > "$D/right"; printf '<html>login</html>\n' > "$D/page"
SHA="$(sha256sum "$D/right" | cut -d' ' -f1)"
failures=0

# check NAME EXPECTED_RC URLS: runs the download and checks the exit code and what is left at the destination.
check() {
    rm -f -- "$D/out"
    cmake -DNL_URLS="$3" -DNL_DESTINO="$D/out" -DNL_SHA256="$SHA" -P "$ROOT/tools/ci/baixar_zip_xsd.cmake" > "$D/log" 2>&1
    rc=$?; [ "$rc" = 0 ] || rc=1
    if [ "$rc" = 0 ]; then echo "$SHA  $D/out" | sha256sum -c --status; left=$?; else [ ! -e "$D/out" ]; left=$?; fi
    if [ "$rc" = "$2" ] && [ "$left" = 0 ]; then echo "OK $1"; else echo "FAIL $1 (rc=$rc, expected $2)"; sed 's/^/    /' "$D/log"; failures=$((failures + 1)); fi
}
check origin_right 0 "file://$D/right;file://$D/page"
check page_then_mirror 0 "file://$D/page;file://$D/right"
grep -q '::warning::' "$D/log" || { echo "FAIL page_then_mirror: no warning"; failures=$((failures + 1)); }
check both_wrong 1 "file://$D/page;file://$D/page"
echo "failures=$failures"
[ "$failures" = 0 ]
