# GNU C 2.6.3 for the SH-2 and GNU Binutils 2.43. scripts/toolchain.sh builds this image.

# GCC 2.6.3 assumes a host with 32-bit longs, so it is built as a static i386 program.
FROM --platform=linux/386 i386/debian:bookworm-slim AS gcc263
RUN apt-get update && apt-get install -y --no-install-recommends gcc libc6-dev make bzip2 patch curl ca-certificates \
    && rm -rf /var/lib/apt/lists/*
WORKDIR /build
RUN curl -fsSLO https://ftp.gnu.org/old-gnu/gcc/gcc-2.6.3.tar.bz2 \
    && echo "71f673849f4dc7f20aba6ba1ecb6221c6704ef3152779aef15602e974ae3c140  gcc-2.6.3.tar.bz2" | sha256sum -c \
    && tar xjf gcc-2.6.3.tar.bz2
WORKDIR /build/gcc-2.6.3
# docs/compiler.md explains the patch.
COPY gcc-2.6.3-sh.patch /build/
RUN patch -p1 < /build/gcc-2.6.3-sh.patch
# These edits are for the host compiler. sdbout.c includes a COFF header of the host that GCC has a copy of, and
# obstack.h increments the result of a cast, which is no longer valid C.
RUN sed -i 's|#include <syms.h>|#include "gsyms.h"|' sdbout.c \
    && sed -i -e 's|\*((void \*\*)__o->next_free)++ = ((void \*)datum);|*(void **)__o->next_free = ((void *)datum); __o->next_free += sizeof (void *);|' \
              -e 's|\*((int \*)__o->next_free)++ = ((int)datum);|*(int *)__o->next_free = ((int)datum); __o->next_free += sizeof (int);|' \
              -e 's|(\*((void \*\*)(h)->next_free)++ = (void \*)aptr)|(*(void **)(h)->next_free = (void *)aptr, (h)->next_free += sizeof (void *))|' \
              -e 's|(\*((char \*\*)(h)->next_free)++ = (char \*)aptr)|(*(char **)(h)->next_free = (char *)aptr, (h)->next_free += sizeof (char *))|' \
              -e 's|(\*((int \*)(h)->next_free)++ = (int)aint)|(*(int *)(h)->next_free = (int)aint, (h)->next_free += sizeof (int))|' obstack.h \
    && test "$(grep -c 'next_free += sizeof' obstack.h)" = 6 \
    && ./configure --target=sh-hms --host=i386-linux \
    && make cc1 CC="gcc -std=gnu89 -w -fcommon -static" CFLAGS=-O1

FROM debian:bookworm-slim AS binutils
RUN apt-get update && apt-get install -y --no-install-recommends gcc libc6-dev make xz-utils curl ca-certificates \
    && rm -rf /var/lib/apt/lists/*
WORKDIR /build
RUN curl -fsSLO https://ftp.gnu.org/gnu/binutils/binutils-2.43.tar.xz \
    && echo "b53606f443ac8f01d1d5fc9c39497f2af322d99e14cea5c0b4b124d630379365  binutils-2.43.tar.xz" | sha256sum -c \
    && tar xJf binutils-2.43.tar.xz
RUN mkdir obj && cd obj \
    && ../binutils-2.43/configure --target=sh-elf --prefix=/opt/binutils-sh-elf --disable-nls --disable-werror \
         --disable-gprofng --disable-gdb \
    && make -j"$(nproc)" MAKEINFO=true && make install-strip MAKEINFO=true

FROM debian:bookworm-slim
RUN apt-get update && apt-get install -y --no-install-recommends cpp make && rm -rf /var/lib/apt/lists/*
COPY --from=binutils /opt/binutils-sh-elf /opt/binutils-sh-elf
# On an ARM host this i386 program needs emulation. Docker Desktop has it built in.
COPY --from=gcc263 /build/gcc-2.6.3/cc1 /opt/gcc-2.6.3/cc1
ENV PATH=/opt/binutils-sh-elf/bin:/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin
WORKDIR /work
