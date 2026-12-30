#!/bin/bash
# Tests restore_save with made-up saves. usage: restore_save_test.sh
R=$(dirname "$0")/../../intothebreach/intothebreach/restore_save; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; bad=0
P="$T/Application Support/profile_Ä b"
t() { # name, expected save ("-": none), then files as name=content
	local name=$1 want=$2 got; shift 2; rm -rf "$P"; mkdir -p "$P"
	for f in "$@"; do printf %s "${f#*=}" > "$P/saveData.lua${f%%=*}"; done
	bash "$R" "$T/Application Support" >/dev/null || bad=1
	ls "$P" | grep -q continue && { echo "FAILED: $name: the kept file is still there"; bad=1; }
	got=$([ -e "$P/saveData.lua" ] && cat "$P/saveData.lua" || echo -)
	if [ "$got" = "$want" ]; then echo "ok: $name"; else echo "FAILED: $name: got '$got', want '$want'"; bad=1; fi
}
t "ended after Continue" run .continue=run
t "ended while the next save was written" run .continue=run =
t "newer save" new .continue=run =new
t "the game's own backup is left to the game" - .continue=run .backup=new
t "run lost or abandoned" -
t "empty copy" - .continue=
rm -rf "$T/Application Support"/*; bash "$R" "$T/Application Support" && [ -z "$(ls "$T/Application Support")" ] && echo "ok: no profile yet" || bad=1
exit $bad
