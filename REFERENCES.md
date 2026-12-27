# References

The compiler and the libraries that came with it:

- [GCC 2.6.3](https://ftp.gnu.org/old-gnu/gcc/gcc-2.6.3.tar.bz2). `src/lib/gcc` follows its `libgcc2.c`, `longlong.h`
  and `config/fp-bit.c`.
- [GCC 2.7.2](https://ftp.gnu.org/old-gnu/gcc/gcc-2.7.2.tar.gz). The changes in `docker/gcc-2.6.3-sh.patch` come from
  its `config/sh`.
- [newlib](https://sourceware.org/git/?p=newlib-cygwin.git). The notices in `src/lib/libc/COPYING` come from it.

Hardware and system manuals from the [Antime archive](https://antime.kapsi.fi/sega/docs.html):

- [SH-1/SH-2 Programming Manual](https://antime.kapsi.fi/sega/files/h12p0.pdf)
- [SH7604 Hardware Manual](https://antime.kapsi.fi/sega/files/sh7604.pdf)
- [Dual CPU User's Guide](https://antime.kapsi.fi/sega/files/ST-202-R1-120994.pdf), for the slave CPU and its cache
- [SCU User's Manual](https://antime.kapsi.fi/sega/files/ST-097-R5-072694.pdf), for DMA and interrupts
- [SMPC User's Manual](https://antime.kapsi.fi/sega/files/ST-169-R1-072694.pdf), for the pads and starting the slave
- [VDP1 User's Manual](https://antime.kapsi.fi/sega/files/ST-013-R3-061694.pdf) and
  [VDP2 User's Manual](https://antime.kapsi.fi/sega/files/ST-058-R2-060194.pdf)
- [Sound Driver System Interface](https://antime.kapsi.fi/sega/files/ST-166-R4-012395.pdf), for the commands in
  `include/sound.h`
- [System Library User's Guide](https://antime.kapsi.fi/sega/files/ST-162-R1-092994.pdf), for the BIOS services and
  backup memory, and an [earlier issue](https://antime.kapsi.fi/sega/files/ST-162-062094.pdf) that covers the CD block

The headers of [libyaul](https://github.com/yaul-org/libyaul) were read for the addresses in `include/lib/bios.h`.
