# FPF - Fast Port Farwards

FPF is a user-space tool to forward traffic between tcp ports. 

FPF aims fast, clean, zero-dependency and minimal RAM usage.

To archive thats, FPF is written in pure C and uses single-threaded non-blocking I/O model with directly using `epoll` and `socket`. And there is no mermory allocation except connection creation because it uses fixed-lengthed (configured at compile time) ring-buffers and scatter/gather I/O (readv, writev).

Currently only epoll is supported, but I have created a `poller` layer so kevent, posix polls (poll, ppoll) and even WinSock2 select or Windows AFD poll w/ IOCP can be implemented easily.

I mainly use it on a old router with a 32-bit mips CPU (mt7620) and limited RAM (~20MiB available).

## Why not netfilter DNAT / socat ?

Because netfilter does not support DNAT port forwarding between IPv4 and IPv6.

Although socat works for me, but it is more heavy, it uses multi-processed and blocking I/O model. When there are many connections, there is too many processes. And socat sometimes seems not terminate worker process immediately and left many process in system.

And fpf do not aim to replace socat. socat is a more generic and powerful tool and fpf is only focusing on port forwarding.

## Build and install

### Generic Linux

```
meson setup builddir --prefix=/usr/local -Dbuildtype=debugoptimized
meson compile -C builddir
sudo meson install -C builddir
```

### Arch Linux / Arch Linux ARM

```
cd pkgbuilds/archlinux
makepkg -si
```

### OpenWrt

Step 0, Download Toolchain (not SDK) of your device target from https://downloads.openwrt.org

OpenWrt does not support build out-of-tree package. Currently only build with toolchain is supported. SDK and OpenWrt source tree is not supported.

> Yes, I known the right way is creating a feed repo but I do not want to create a standalone repo and only store some Makefiles only for OpenWrt, that's creezy!

Step 1, create a cross file `cross.txt` like:

```
[binaries]
c = 'mipsel-openwrt-linux-musl-gcc'
cpp = 'mipsel-openwrt-linux-musl-g++'
ar = 'mipsel-openwrt-linux-musl-ar'
strip = 'mipsel-openwrt-linux-musl-strip'

[host_machine]
system = 'linux'
cpu_family = 'mips'
cpu = 'mips'
endian = 'little'
```

Step 2, set env-vars

```
export STAGING_DIR=/path/to/openwrt/toolchain/toolchain-mipsel_24kc_gcc-13.3.0_musl
export PATH=$STAGING_DIR/bin:$PATH
```

> Change `toolchain-mipsel_24kc_gcc-13.3.0_musl` to your toolchain directory name.

Step 3, run meson

```
meson setup builddir --cross-file=/path/to/cross.txt -Dbuildtype=release
meson compile -C builddir
```

> OpenWrt does not supply dbgsyms for libc, so to make a usable binary for debugging with gdb (at last for mips target), you need link to libc staticlly like:
> ```
> meson setup builddir --cross-file=/path/to/cross.txt -Dbuildtype=debugoptimized -Dc_args="-static" -Dc_link_args="-static"
> ```

Step 4, Copy the `builddir/src/fpf` to your router.

## Usage

Run `fpf` without any arguments you will get a help.

More infomation is `TODO`.

## TODOs

- [ ] Upstream connecting timed out support.
- [ ] Datagram protocols (UDP) support.
- [ ] Option to allow disable memory allocation of connection creation (fixed length connection pool).
- [ ] Refactor current I/O code to a scatter/gather I/O backend and introduce zero-copy I/O backend.
- [ ] BSD and macOS support by cleaning linux-specified things and implementing `poller/poller_kqueue.h`.
- [ ] Win32 support by cleaning linux-specified things, adding WinSock 2 workarounds and implementing `poller/poller_afd_iocp.h`.
- [ ] More tests.

## Benchmarks

TODO

## License

This program is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.

You should have received a copy of the GNU Affero General Public License along with this program. If not, see <https://www.gnu.org/licenses/>.