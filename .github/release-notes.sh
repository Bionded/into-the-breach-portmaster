#!/bin/bash
# Prints the text of a release: the section of CHANGELOG.md with the tag's name. Fails if there is none, or if the tag is not
# <game version> or <game version>-<number>, where the game version is the tested one of check_game.
# usage: release-notes.sh <tag>
set -euo pipefail
cd "$(dirname "$0")/.."
TAG=${1-}
VERSION=$(sed -nE 's/^TESTED_VERSION=([0-9.]+).*/\1/p' intothebreach/intothebreach/check_game)
[ -n "$VERSION" ] || { echo "no TESTED_VERSION in check_game" >&2; exit 1; }
[[ $TAG =~ ^"$VERSION"(-[1-9][0-9]*)?$ ]] || { printf 'the tag %q is not %s or %s-<number>\n' "$TAG" "$VERSION" "$VERSION" >&2; exit 1; }
NOTES=$(awk -v tag="$TAG" '/^## / { on = $0 == "## " tag; next } on' CHANGELOG.md)
[[ $NOTES =~ [^[:space:]] ]] || { echo "CHANGELOG.md has no text under \"## $TAG\"" >&2; exit 1; }
printf '%s\n' "$NOTES"
