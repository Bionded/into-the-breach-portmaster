FROM debian:trixie-slim
RUN dpkg --add-architecture arm64 && apt-get update -q && apt-get install -qy --no-install-recommends clang lld cmake ninja-build git ca-certificates curl xz-utils python3 pkg-config file libsdl2-dev:arm64 libgl-dev:arm64 >/dev/null && apt-get clean
# GCC 10.2 with glibc 2.31, so that the result runs on old firmwares.
RUN mkdir /opt/gcc && curl -fsSL --retry 3 -o /tmp/gcc.tar.xz "https://developer.arm.com/-/media/Files/downloads/gnu-a/10.2-2020.11/binrel/gcc-arm-10.2-2020.11-x86_64-aarch64-none-linux-gnu.tar.xz" \
 && echo "fe7f72330216612de44891ebe5e228eed7c0c051ac090c395b2b33115c6f5408  /tmp/gcc.tar.xz" | sha256sum -c - \
 && tar -xJf /tmp/gcc.tar.xz -C /opt/gcc --strip-components=1 && rm /tmp/gcc.tar.xz
# Debian's SDL2 and GL: headers and link names only, apart from Debian's own (too new) libc headers.
RUN mkdir -p /opt/dep/include /opt/dep/lib && cd /usr/include && cp -r SDL2 GL KHR /opt/dep/include/ \
 && cp aarch64-linux-gnu/SDL2/_real_SDL_config.h /opt/dep/include/SDL2/ && ln -s /usr/lib/aarch64-linux-gnu/libSDL2.so /usr/lib/aarch64-linux-gnu/libGL.so /opt/dep/lib/
# For the settings screen: stb_truetype and its font. Sizes and names are the same on every processor.
RUN apt-get install -qy --no-install-recommends libstb-dev fonts-dejavu-extra >/dev/null && apt-get clean && mkdir /opt/fonts \
 && cp "$(dpkg -L libstb-dev | grep '/stb_truetype.h$')" /opt/dep/include/ \
 && cp /usr/share/fonts/truetype/dejavu/DejaVuSansCondensed.ttf /usr/share/fonts/truetype/dejavu/DejaVuSansCondensed-Bold.ttf /opt/fonts/ \
 && cp /usr/share/doc/fonts-dejavu-extra/copyright /opt/fonts/LICENSE.dejavu.txt
