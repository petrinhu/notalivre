#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
# Asks the public OSV database for known vulnerabilities in the libraries that the Flatpak manifest downloads.
# Usage: cve_pins.sh MANIFEST
# Fails on a finding, on any error, on a source it has no question for, and when it could not have found anything.
set -euo pipefail

# The normal empty answer is `{}`. No body (`jq -e`) or any other shape is an error, a cut answer (next_page_token) included.
osv() { # ecosystem, package, version
  curl -fsS --retry 3 -m 60 -d "{\"package\":{\"ecosystem\":\"$1\",\"name\":\"$2\"},\"version\":\"$3\"}" \
    https://api.osv.dev/v1/query |
    jq -er 'if . == {} then "" elif (keys == ["vulns"]) and (.vulns | type == "array" and length > 0)
      then [.vulns[] | "\(.id)"] | join(" ") else error("not an answer from OSV") end'
}

found=0
judge() { # ecosystem, package, pinned version, version with a known flaw
  local control ids
  control=$(osv "$1" "$2" "$4")
  [ -n "$control" ] || { echo "$1 $2 $4 is known to be vulnerable and OSV says nothing: the check is blind"; exit 1; }
  ids=$(osv "$1" "$2" "$3")
  echo "$1 $2 $3: ${ids:-nothing known} (control $4: $control)"
  [ -z "$ids" ] || found=$((found + 1))
}

# Every `url:` of the manifest, except the official tables and schemas, which are data.
urls=$(sed -nE 's/^[ -]*url: *//p' "$1" | grep -v '^https://www\.gov\.br/')
while read -r url; do
  [[ "${url##*/}" =~ ^([a-z-]+)-([0-9]+(\.[0-9]+)+)[.-] ]] || { echo "no name and version in $url"; exit 1; }
  version=${BASH_REMATCH[2]}
  case ${BASH_REMATCH[1]} in
    libsodium)
      # OSV does not know the upstream versions after 1.0.17, so ask two distributions, about the first package of that
      # version. Alpine follows upstream; Debian also lists what nobody fixed yet.
      judge Alpine:v3.24 libsodium "$version-r0" 1.0.20-r0
      judge Debian:14 libsodium "$version-1" 1.0.18-1 ;;
    mariadb-connector-c)
      judge GIT https://github.com/mariadb-corporation/mariadb-connector-c "$version" 3.1.7 ;;
    *) echo "no question for $url: add it here, with a version known to be vulnerable"; exit 1 ;;
  esac
done <<<"$urls"

echo "vulnerable: $found"
[ "$found" -eq 0 ]
