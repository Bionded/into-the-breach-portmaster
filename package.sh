#!/bin/bash
# Build the port from sources and make the package PortMaster installs (put it into PortMaster's autoinstall folder).
# usage: package.sh [output folder, default: dist beside this script]   Needs: docker, zip, python3.
# Leaves in the output folder: intothebreach.zip, and work/ with the build (delete it for a clean one).
# BIN=<folder>: take the programs from an earlier build (work/out) instead of building.
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd); OUT=${1:-$HERE/dist}; PORT=$HERE/intothebreach
mkdir -p "$OUT"; OUT=$(cd "$OUT" && pwd); W=$OUT/work
if [ -z "${BIN:-}" ]; then
	# amd64: the toolchain is for it only, and a local arm64 base image would be emulated and very slow.
	# docker cp instead of bind mounts: the docker server may run on another machine.
	docker build -q --platform linux/amd64 -t itb-port-build -f "$HERE/src/build.Dockerfile" "$HERE/src"
	C=$(docker create --platform linux/amd64 --memory 4g --network "${BUILD_NETWORK:-bridge}" -e JOBS="${JOBS:-3}" itb-port-build sh /src/build.sh /work /out)
	trap 'docker rm -f "$C" >/dev/null' EXIT
	docker cp -q "$HERE/src" "$C:/src"
	docker start -a "$C"
	rm -rf "$W/out"; mkdir -p "$W"
	docker cp -q "$C:/out" "$W/out"
	BIN=$W/out
fi

S=$W/zip; rm -rf "$S"; mkdir -p "$S"
cp "$PORT/Into the Breach.sh" "$S/"; cp -r "$PORT/intothebreach" "$S/"
D=$S/intothebreach
# PortMaster's installed layout: the port's descriptions are in the port's folder.
cp "$PORT/port.json" "$PORT/gameinfo.xml" "$D/"
# Both guides lie side by side there, and the README has the port's name: their links to each other follow.
sed 's|](\.\./INSTALL\.md|](INSTALL.md|g' "$PORT/README.md" >"$D/intothebreach.md"
sed 's|](intothebreach/README\.md|](intothebreach.md|g' "$HERE/INSTALL.md" >"$D/INSTALL.md"
for f in cover.png screenshot.png; do [ ! -f "$PORT/$f" ] || cp "$PORT/$f" "$D/"; done
for f in itb.aarch64 itb_settings fonts machismo.conf dylib_map.conf libs gl4es.aarch64; do cp -r "$BIN/$f" "$D/"; done
mv "$D/fonts/LICENSE.dejavu.txt" "$D/licenses/"
# machismo is under the GPL: our sources and patches go with it, build.sh names the exact upstream versions.
cp -r "$HERE/src" "$D/src"; cp "$0" "$D/src/package.sh"

no() { echo "package.sh: $1" >&2; exit 1; }
[ -z "$(find "$S" -type l)" ] || no "symlinks, exFAT refuses them: $(find "$S" -type l)"
[ "$(ls "$D/gamedata")" = PUT_GAME_FILES_HERE.txt ] || no "files in gamedata"
# k and not M: BusyBox' find knows no M.
BAD=$(find "$S" -name '*.app' -o -name 'resource.dat' -o -name '*.bank' -o -name '*fmod*' -o -name Breach -o -name '*.pkg' -o -size +20480k)
[ -z "$BAD" ] || no "game files: $BAD"
BAD=$(python3 -I - "$S" <<'EOF'
import pathlib, re, sys
for f in sorted(pathlib.Path(sys.argv[1]).rglob("*.md")):
    for link in re.findall(r"\]\(([^)\s]+)\)", f.read_text(encoding="utf-8")):
        path = link.split("#")[0]
        if path and not re.match(r"[a-z]+:", path) and not (f.parent / path).exists():
            print(f"{f.name}: {link}")
EOF
)
[ -z "$BAD" ] || no "links to files the package does not have: $BAD"
python3 -I -m json.tool "$D/port.json" >/dev/null || no "port.json is not valid"
for f in "$S/Into the Breach.sh" "$D/check_game" "$D/restore_save" "$D/language_fallback" "$D/itb_exit"; do bash -n "$f" || no "$f"; done
rm -f "$OUT/intothebreach.zip"
(cd "$S" && zip -qr -X "$OUT/intothebreach.zip" .)
sha256sum "$OUT/intothebreach.zip"; unzip -l "$OUT/intothebreach.zip" | tail -1
