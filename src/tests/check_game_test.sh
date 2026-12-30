#!/bin/bash
# Tests check_game with made-up files. usage: check_game_test.sh   (no game files needed)
# With a busybox in the PATH everything runs a second time with its tools, as on muOS. CHECK=<file>: another check_game.
if [ -z "$TOOLS" ]; then
	# /usr/bin first: where BusyBox' tools come before it in the PATH, both runs would be with them.
	bad=0; PATH="/usr/bin:/bin:$PATH" TOOLS=system bash "$0" || bad=1
	if command -v busybox >/dev/null; then TOOLS=busybox bash "$0" || bad=1; else echo "skipped: BusyBox' tools, there is no busybox here"; fi
	exit $bad
fi
C=${CHECK:-$(dirname "$0")/../../intothebreach/intothebreach/check_game}; W=$(mktemp -d); trap 'rm -rf "$W"' EXIT; bad=0
T="$W/gamedata"; mkdir "$T" "$W/tools" "$W/sha" "$W/nostat"
if [ $TOOLS = busybox ]; then
	for t in awk df find od sha256sum stat tr wc; do ln -s "$(command -v busybox)" "$W/tools/$t"; done
fi
P="$W/tools:$PATH"
echo "== $TOOLS tools: $(PATH="$P" bash -c 'for t in stat wc; do readlink -f "$(type -p $t)"; done' | xargs)"
A="$T/Into the Breach.app/Contents"
want() { # <exit code> <text in the message> <name>
	m=$(PATH="$P" bash "$C" "$T"); r=$?
	if [ $r = "$1" ] && [[ $m == *"$2"* ]]; then echo "ok: $3"; else echo "FAILED: $3: exit $r, $m"; bad=1; fi
	rm -rf "${T:?}"/*; A="$T/Into the Breach.app/Contents"
}
app() { mkdir -p "$A/MacOS" "$A/Resources" "$A/Frameworks"; printf "$1" >"$A/MacOS/Into the Breach"
	echo x >"$A/Resources/resource.dat"
	for f in libfmod libfmodstudio; do lib 200 >"$A/Frameworks/$f.dylib"; done; }
# a universal file of that many bytes: x86_64 at 100, 20 bytes, and arm64 at 150, 50 bytes
lib() { printf '\xca\xfe\xba\xbe\0\0\0\2\1\0\0\7\0\0\0\3\0\0\0\x64\0\0\0\x14\0\0\0\1\1\0\0\x0c\0\0\0\0\0\0\0\x96\0\0\0\x32\0\0\0\1'; head -c $(($1 - 48)) /dev/zero; }
want 1 "files are missing" "empty folder"
touch "$T/into_the_breach_1_2_93.sh"; want 1 "Linux version" "Linux installer"
mkdir "$T/game"; touch "$T/game/Breach"; want 1 "Linux version" "Linux game in a folder"
touch "$T/game.pkg"; want 1 "GOG's macOS installer" "GOG macOS installer"
touch "$T/Breach.exe"; want 1 "Windows version" "Windows files"
D="$T/app_590380/depot_59038"
mkdir -p "${D}1/linux_x64"; touch "${D}1/Breach" "${D}1/linux_x64/libfmod.so"; want 1 "Linux version" "Linux game in Steam's depot folders"
mkdir -p "${D}1/linux_x64"; touch "${D}1/linux_x64/libfmod.so"; want 1 "Linux version" "only the Linux libraries in Steam's depot folders"
mkdir -p "${D}5"; touch "${D}5/Breach.exe"; want 1 "Windows version" "Windows game in Steam's depot folders"
mkdir -p "$T/steamapps/content/app_590380/depot_590385"; touch "$T/steamapps/content/app_590380/depot_590385/Breach.exe"; want 1 "Windows version" "Windows game with Steam's folders above it"
mkdir "$T/Breach"; touch "$T/Breach/Breach.exe"; want 1 "Windows version" "Windows game in a folder called Breach"
mkdir -p "${D}5"; touch "${D}5/._Breach.exe"; want 1 "files are missing" "only macOS's extra file of a Windows program"
mkdir -p "$A"; want 1 "incomplete" "app without its program"
app '\xcf\xfa\xed\xfe\x07\x00\x00\x01'; want 1 "no ARM build" "x86_64 only (GOG app)"
app '\xca\xfe\xba\xbe\x00\x00\x00\x01\x01\x00\x00\x07'; want 1 "no ARM build" "universal file without arm64"
app ''; want 1 "Into the Breach is damaged" "empty program"
app '\xcf\xfa\xed\xfe\x0c\x00'; want 1 "Into the Breach is damaged" "program cut in its head"
app '\0\0\0\0\0\0\0\0\0\0\0\0'; want 1 "Into the Breach is damaged" "program of zeros"
app x; lib 48 | head -c 28 >"$A/MacOS/Into the Breach"; want 1 "Into the Breach is damaged" "universal program cut before its arm64 part"
app x; lib 48 | head -c 6 >"$A/MacOS/Into the Breach"; want 1 "Into the Breach is damaged" "universal program cut in its first bytes"
app '\xce\xfa\xed\xfe\x07\x00\x00\x00'; want 1 "no ARM build" "program for 32-bit Intel only"
app '\xcf\xfa\xed\xfe\x0c\x00\x00\x01'; rm "$A/Resources/resource.dat"; want 1 "resource.dat is missing" "app without resources"
app '\xcf\xfa\xed\xfe\x0c\x00\x00\x01'; want 2 "not the tested version" "arm64, untested version"
app x; lib 200 >"$A/MacOS/Into the Breach"; want 2 "not the tested version" "universal with arm64, untested version"
app x; lib 199 >"$A/MacOS/Into the Breach"; want 1 "Into the Breach is damaged" "program cut off by one byte"
arm='\xcf\xfa\xed\xfe\x0c\x00\x00\x01'
A="$T/depot & 1/app_590380/depot_590382/into the breach.app/Contents"; app $arm; want 2 "$T/depot & 1/app_590380/depot_590382/into the breach.app/Contents" "Steam's depot folders, lower case, first line is the folder"
A="$T"; app $arm; want 2 "$T"$'\n'"This is not the tested" "only what is in the app"
A="$T/Contents"; app $arm; want 2 "$T/Contents" "only Contents"
mkdir -p "$T/__MACOSX/MacOS"; echo x >"$T/__MACOSX/MacOS/._Into the Breach"; want 1 "files are missing" "only macOS's extra files"
app $arm; touch "$T/Breach" "$T/game.exe"; want 2 "not the tested version" "other files beside the right ones"
app '\xcf\xfa\xed\xfe\x07\x00\x00\x01'; A="$T/z"; app $arm; want 2 "not the tested version" "GOG's app beside the right one"
touch "$T/Into the Breach.zip"; want 1 "still in an archive" "zip"
# The tested version: a stand-in for sha256sum recognises it, the large files are sparse.
printf '#!/bin/sh\necho "%s  $1"\n' "$(sed -n 's/^TESTED=\([0-9a-f]*\).*/\1/p' "$C")" >"$W/sha/sha256sum"
printf '#!/bin/sh\nexit 1\n' >"$W/nostat/stat"; chmod +x "$W/sha/sha256sum" "$W/nostat/stat"
P="$W/sha:$P"
tested() { # [number of files in Resources]
	local f i; app $arm
	for f in data.dat=4 resource.dat=355249205 music.bank=136557504 sfx.bank=22460000 ambience.bank=9669376; do truncate -s ${f#*=} "$A/Resources/${f%=*}"; done
	for ((i = 5; i < ${1:-633}; i++)); do : >"$A/Resources/$i"; done
	[ "$1" ] || truncate -s $((538519692 - 4 - 355249205 - 136557504 - 22460000 - 9669376)) "$A/Resources/5"; }
tested
# rchar: all bytes read by a shell and the programs it waited for
n=$(PATH="$P" bash -c 'bash "$1" "$2" >/dev/null; while read -r k v; do [ $k = rchar: ] && echo $v; done </proc/$$/io' - "$C" "$T")
if [ "${n:-99999999}" -lt 5000000 ]; then echo "ok: sizes without reading the files, $n bytes read"; else echo "FAILED: sizes without reading the files: ${n:-unknown} bytes read"; bad=1; fi
want 0 "Contents" "tested version, complete"
tested; mv "$A/Resources/music.bank" "$W/m"; ln -s "$W/m" "$A/Resources/music.bank"; : >"$A/Resources/more"; want 0 "Contents" "large file behind a link"
tested; truncate -s 136557503 "$A/Resources/music.bank"; want 1 "music.bank is missing or damaged" "large file cut off"
tested; mv "$A/Resources/sfx.bank" "$A/Resources/other"; want 1 "sfx.bank is missing or damaged" "large file missing"
tested; lib 100 >"$A/Frameworks/libfmod.dylib"; want 1 "libfmod.dylib is damaged" "library cut in half"
tested; lib 48 | head -c 20 >"$A/Frameworks/libfmodstudio.dylib"; want 1 "libfmodstudio.dylib is damaged" "library cut in its head"
tested; head -c 200 /dev/zero >"$A/Frameworks/libfmod.dylib"; want 1 "libfmod.dylib is damaged" "library of zeros"
tested; truncate -s 2 "$A/Resources/data.dat"; want 1 "data.dat is missing or damaged" "data.dat cut in half"
tested; truncate -s $(($(stat -c %s "$A/Resources/5") - 1)) "$A/Resources/5"; want 2 "smaller than expected" "small file cut off: warning"
tested 632; want 1 "only 632 of 633 files" "small file missing"
P="$W/nostat:$P"; tested; want 0 "Contents" "stat that knows no -c: wc"
NEED_MB=99999999; export NEED_MB; tested; want 1 "card is full" "too little free space"
exit $bad
