#!/bin/sh
# Cross-build the port's programs for aarch64. Runs inside the image of build.Dockerfile, started by ../package.sh.
# usage: build.sh <work dir> <output dir>
set -eu
SRC=$(cd "$(dirname "$0")" && pwd); W=$1; OUT=$2
fetch() { # url, commit, folder, sparse paths, prefix of its patches
	[ -d "$3/.git" ] && return
	git init -q "$3"; git -C "$3" remote add origin "$1"
	if [ $# -gt 3 ]; then git -C "$3" config core.sparseCheckout true; echo "$4" | tr ' ' '\n' >"$3/.git/info/sparse-checkout"; fi
	git -C "$3" fetch -q --depth 1 --filter=blob:none origin "$2"; git -C "$3" checkout -q FETCH_HEAD
	for p in "$SRC"/patches/$5-*.patch; do [ ! -e "$p" ] || git -C "$3" apply "$p"; done
}
mkdir -p "$W" "$OUT/libs"
fetch https://github.com/bmdhacks/machismo 75d38cafa916d77659b3d7ccfabaaaa113a1832d "$W/machismo" "/*" machismo
fetch https://github.com/bmdhacks/llvm-project 248d1a44e31805bcffdd38234bcddcb211a25a8b "$W/llvm" \
	"/libcxx/ /libcxxabi/ /runtimes/ /cmake/ /llvm/cmake/ /llvm/utils/llvm-lit/ /libc/ /libunwind/ /third-party/" libcxx
fetch https://github.com/ptitSeb/gl4es afa2a3466a91b6e84c284e95e7586107c4cbd869 "$W/gl4es" "/*" gl4es
# SKIP_RPATH: else libGL.so.1 looks in the work dir first and finds gl4es' own libEGL.so.1 there, which calls itself and hangs.
T=aarch64-none-linux-gnu; TC=/opt/gcc # GCC 10.2, glibc 2.31
CROSS="-G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_SYSTEM_NAME=Linux -DCMAKE_SYSTEM_PROCESSOR=aarch64 -DCMAKE_SKIP_RPATH=ON"
# No libdrm: its splash needs a submodule and is not used here.
PKG_CONFIG_LIBDIR=/none cmake $CROSS -S "$W/machismo" -B "$W/b-machismo" -DBUILD_TESTS=OFF \
	-DCMAKE_C_COMPILER=$TC/bin/$T-gcc -DCMAKE_CXX_COMPILER=$TC/bin/$T-g++
ninja -C "$W/b-machismo" -j "${JOBS:-3}" machismo system_shim
# gl4es without X11: SDL makes the context through EGL.
cmake $CROSS -S "$W/gl4es" -B "$W/b-gl4es" -DCMAKE_C_COMPILER=$TC/bin/$T-gcc \
	-DNOX11=ON -DGLX_STUBS=ON -DEGL_WRAPPER=ON -DGBM=OFF
ninja -C "$W/b-gl4es" -j "${JOBS:-3}"
mkdir -p "$OUT/gl4es.aarch64"; cp -L "$W/gl4es/lib/libGL.so.1" "$OUT/gl4es.aarch64/" # not libEGL.so.1, see above
# libc++ needs a newer compiler than GCC 10: clang, with the old toolchain's glibc and libgcc.
cmake $CROSS -S "$W/llvm/runtimes" -B "$W/b-libcxx" -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
	-DCMAKE_C_COMPILER_TARGET=$T -DCMAKE_CXX_COMPILER_TARGET=$T -DCMAKE_ASM_COMPILER_TARGET=$T \
	-DCMAKE_SYSROOT=$TC/$T/libc "-DCMAKE_C_FLAGS=--gcc-toolchain=$TC" "-DCMAKE_CXX_FLAGS=--gcc-toolchain=$TC" \
	"-DLLVM_ENABLE_RUNTIMES=libcxx;libcxxabi" -DLIBCXXABI_USE_LLVM_UNWINDER=OFF -DLIBCXX_ABI_VERSION=1 \
	"-DLIBCXX_ABI_DEFINES=_LIBCPP_ABI_ALTERNATE_STRING_LAYOUT;_LIBCPP_ABI_DARWIN_MBSTATE_COMPAT" \
	-DLIBCXX_HAS_ATOMIC_LIB=OFF -DLIBCXX_ENABLE_STATIC=OFF -DLIBCXX_INCLUDE_TESTS=OFF -DLIBCXX_INCLUDE_BENCHMARKS=OFF \
	-DLIBCXXABI_ENABLE_STATIC=OFF -DLIBCXXABI_INCLUDE_TESTS=OFF
ninja -C "$W/b-libcxx" -j "${JOBS:-3}" cxx cxxabi
# A name of its own, so that it can be told from other ports with machismo.
cp "$W/b-machismo/machismo" "$OUT/itb.aarch64"; cp "$SRC"/*.conf "$OUT/"
cp -L "$W/b-machismo/libsystem_shim.so" "$W/b-libcxx/lib/libc++.so.1" "$W/b-libcxx/lib/libc++abi.so.1" "$OUT/libs/"
$TC/bin/$T-gcc -O2 -g -Wall -Wextra -I/opt/dep/include -shared -fPIC -o "$OUT/libs/libitb_macos_shim.so" "$SRC/itb_macos_shim.c" "$SRC/scale.c" "$SRC/pace.c" "$SRC/fonts.c" "$SRC/settings.c" "$SRC/input.c" "$SRC/init.c" "$SRC/sound.c" \
	-L/opt/dep/lib -Wl,--allow-shlib-undefined -Wl,--no-as-needed "$OUT/libs/libsystem_shim.so" -lSDL2 -lGL -ldl -Wl,-rpath,'$ORIGIN'
# The settings screen before the game. SCALE_TEST: of scale.c only the choice of the size.
$TC/bin/$T-gcc -O2 -Wall -Wextra -DSCALE_TEST -I/opt/dep/include -o "$OUT/itb_settings" "$SRC/itb_settings.c" "$SRC/settings.c" "$SRC/scale.c" -L/opt/dep/lib -Wl,--allow-shlib-undefined -lSDL2 -lm
mkdir -p "$OUT/fonts"; cp /opt/fonts/* "$OUT/fonts/"
for f in "$OUT/itb.aarch64" "$OUT/itb_settings" "$OUT"/libs/*.so* "$OUT"/gl4es.aarch64/*.so*; do
	if $TC/bin/$T-readelf -dW "$f" | grep -E '\((RPATH|RUNPATH)\)' | grep -vF '[$ORIGIN]'; then echo "$f searches a build folder" >&2; exit 1; fi
done
# The highest glibc version each file needs. Old firmwares have 2.31.
for f in "$OUT/itb.aarch64" "$OUT/itb_settings" "$OUT"/libs/*.so* "$OUT"/gl4es.aarch64/*.so*; do
	v=$($TC/bin/$T-readelf -VW "$f" | grep -oE 'GLIBC_[0-9.]+' | sort -Vu | tail -1)
	echo "${f#"$OUT"/} needs $v"
	[ "$(printf '%s\n' "$v" GLIBC_2.31 | sort -V | tail -1)" = GLIBC_2.31 ] || { echo "$f needs more than glibc 2.31" >&2; exit 1; }
done
