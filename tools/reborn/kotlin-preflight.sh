#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
command -v kotlinc >/dev/null || { echo "::error::Kotlin CLI missing"; exit 1; }
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
main=app/src/main/java/com/nuvio/tv/ui/screens/home
tests=app/src/test/java/com/nuvio/tv/ui/screens/home
kotlinc "$main/RebornHeroSelection.kt" "$tests/RebornHeroSelectionCases.kt" "$main/RebornRowStyle.kt" "$tests/RebornRowStyleCases.kt" -include-runtime -d "$tmp/hero.jar"
java -jar "$tmp/hero.jar"
