#!/bin/sh
# Build the Mach-O tests with clang and lld, no Apple SDK. Runs inside the image of build.Dockerfile.
# usage: build.sh <output dir of ../build.sh>; then on arm64, in that dir: LD_LIBRARY_PATH=$PWD/libs ./itb.aarch64 $PWD/tests/ctor_throw
set -eu
SRC=$(cd "$(dirname "$0")" && pwd); OUT=$1/tests; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
mkdir -p "$OUT"
stub() { # file, install name, symbols
	printf -- "--- !tapi-tbd\ntbd-version: 4\ntargets: [ arm64-macos ]\ninstall-name: '%s'\nexports:\n  - targets: [ arm64-macos ]\n    symbols: [ %s ]\n...\n" "$2" "$3" >"$T/$1"
}
stub libSystem.tbd /usr/lib/libSystem.B.dylib "_puts, _fflush, dyld_stub_binder"
stub libc++.tbd /usr/lib/libc++.1.dylib "__ZNSt3__16localeC1EPKc, __ZNSt3__16localeD1Ev, __ZTISt13runtime_error, \
___gxx_personality_v0, ___cxa_begin_catch, ___cxa_end_catch, __Unwind_Resume, __ZSt9terminatev"
clang++ -target arm64-apple-macos11 -O1 -fexceptions -nostdinc++ -c "$SRC/ctor_throw.cpp" -o "$T/ctor_throw.o"
"$(clang -print-prog-name=ld64.lld)" -arch arm64 -platform_version macos 11.0 11.0 -o "$OUT/ctor_throw" "$T/ctor_throw.o" "$T/libSystem.tbd" "$T/libc++.tbd"
