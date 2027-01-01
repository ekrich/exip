# Building EXIP for Zoul (Contiki-NG)

The Zoul build cross-compiles EXIP for the Zolertia Zoul (TI CC2538, ARM Cortex-M3, 32 KB RAM) with
Contiki-NG's toolchain. CI does the same in `.github/workflows/contiki-ng.yml`.

## Contiki-NG clone

Clone Contiki-NG next to `exip`, so both are in one directory (for example `c/exip` and `c/contiki-ng`).
`build-params.mk` finds it there by default (`CONTIKI ?= ../../../contiki-ng`, relative to `build/gcc`).
For another layout, set `CONTIKI` to the clone's absolute path: `make TARGET=zoul CONTIKI=/path/to/contiki-ng`.
A relative path works too, like the default, and is relative to `build/gcc`, where `make` runs.

```
git clone https://github.com/contiki-ng/contiki-ng.git
cd contiki-ng
git submodule update --init --recursive
```

Contiki-NG brings in vendor SDKs and libraries as submodules. One of them, the Silicon Labs Gecko SDK,
stores binaries in Git LFS, so install `git-lfs` first (`brew install git-lfs`). Zoul doesn't need those
binaries. After `git pull`, run the submodule update again so the submodules match.

## Build

Use the image CI uses, from the directory that holds both clones (`docker` or `podman`). On macOS, start
the Podman Linux VM first with `podman machine start` (again after each restart):

```
docker run --rm -v "$PWD/exip:/w/exip" -v "$PWD/contiki-ng:/w/contiki-ng" -e CONTIKI=/w/contiki-ng \
  -w /w/exip/build/gcc contiker/contiki-ng:latest make TARGET=zoul clean all
```

The `contiki-ng` image is x86-64 only. On macOS 26, Apple's `container` tool also works: start its service
with `container system start`, then the same command with `container run` and `--arch amd64 --rosetta`:

```
container run --rm --arch amd64 --rosetta -v "$PWD/exip:/w/exip" -v "$PWD/contiki-ng:/w/contiki-ng" \
  -e CONTIKI=/w/contiki-ng -w /w/exip/build/gcc contiker/contiki-ng:latest make TARGET=zoul clean all
```

## Heap

`exipConfig.h` maps `EXIP_MALLOC` and friends to Contiki-NG's `heapmem`. Its heap is one static array of
`HEAPMEM_CONF_ARENA_SIZE` bytes (4096 by default). Define it before `os/lib/heapmem.h` is included;
without it `heapmem_alloc` isn't declared. An application also sets it in its `project-conf.h`, because
Contiki-NG compiles `heapmem.c` with the application's config.

## CI app

`ci-app/` links a small Contiki-NG image with `libexip.a` and the network stack. The image encodes the
exipe test message schema-less into a buffer and prints its size on the serial console. CI only builds
it: it links the image and checks its symbols and sizes, but doesn't run it. Flashed on a Zoul board
(RE-Mote rev B, the default `BOARD`), it runs. Build the library first, then the app, from the directory
that holds both clones:

```
container run --rm --arch amd64 --rosetta -v "$PWD/exip:/w/exip" -v "$PWD/contiki-ng:/w/contiki-ng" \
  -e CONTIKI=/w/contiki-ng -w /w/exip/build/gcc/zoul/ci-app contiker/contiki-ng:latest make TARGET=zoul CCACHE=
```

`CCACHE=` turns off Contiki-NG's default `ccache`, which can't write its cache in the container.
`project-conf.h` sets `LPM_CONF_MAX_PM 1` so the app fits in RAM; see "Fitting in RAM" below.

## Details

The numbers below are from the CI app built with the network stack and `LPM_CONF_MAX_PM 1`.

### Sections

CI prints the image's sections with `arm-none-eabi-size`:

```
   text	   data	    bss	    dec	    hex	filename
  62979	  10371	  15473	  88823	  15af7	build/zoul/remote-revb/ci-app.zoul
```

- `text`: code and read-only data, in flash.
- `data`: initialized variables, in RAM. Startup code copies their initial values from flash, so they take
  flash too.
- `bss`: variables that start at zero, in RAM. `size` also counts the 2 KB stack here.

RAM used is `data` + `bss` (25,844 of 32,768 bytes, about 6.9 KB free). Flash used is `text` + `data`
(about 73 KB of 512 KB).

`arm-none-eabi-objdump -h` shows where each section sits. The LMA of `.data` is its initial copy in flash:

```
Idx Name          Size      VMA       LMA
  2 .data         00002883  20000040  002115d0   (10,371 bytes)
  4 .bss          00003431  200028c8  200028c8   (13,361 bytes)
  5 .stack        00000800  20005d00  20005d00   (2,048 bytes)
```

### Symbols

`arm-none-eabi-nm -S` lists single symbols with their address, size (hex) and section. CI checks that
these are linked:

```
00203c20 000004d0 T encode_MultipleXSDsTest
00203b60 000000c0 T fillTestData
200028d8 00001000 b heapmem_general_buf_
0020ed00 00000004 T heapmem_zone_alloc
20002418 0000005c D ops_schema
```

| Symbol | Letter | Section | Where | Size |
|---|---|---|---|---|
| `encode_MultipleXSDsTest` | `T` | `.text` (code) | flash | 1,232 |
| `fillTestData` | `T` | `.text` | flash | 192 |
| `heapmem_general_buf_` | `b` | `.bss` (zeroed at startup) | RAM | 4,096, the heap arena |
| `heapmem_zone_alloc` | `T` | `.text` | flash | 4 |
| `ops_schema` | `D` | `.data` (initialized) | RAM | 92 |

Uppercase means global and lowercase means `static`. Flash addresses start at `0x0020…`, RAM at
`0x2000…`.

### What is in `data`

`arm-none-eabi-nm -S --size-sort -r` lists the largest first. The largest `.data` symbols (392 in all):

```
2144 ops_simpleTypes
 900 ops_grammarTable
 736 ops_LnEntry_3
 624 ops_LnEntry_4
 200 ops_uriEntry
  92 ops_schema
  84 ops_prod_51_1
  84 ops_prod_51_0
  76 button_user        <- Contiki
  72 ops_prod_52_0
  ...                   (more ops_prod_*/ops_rule_*, rpl_mrhof 36 from Contiki)
```

Of the 10,371 bytes, 9,796 (94%) are the `ops_` symbols, the EXI options grammar from
`src/contentIO/src/staticEXIOptions.c`. Contiki-NG and the app use 575. The generated file defines `CONST`
as empty, so the whole grammar is writable and sits in RAM. exip writes to some of it while a stream runs:
new string table entries go straight into `strm->schema`
(`addUriEntry`/`addLnEntry`/`addPfxEntry` in `bodyEncode.c`), and `closeEXIStream` resets the counts
(`memManagement.c`). The rest is only read:

| Part | Bytes | Written at runtime? |
|---|---|---|
| `ops_simpleTypes` (value types and facets) | 2,144 | read-only, it seems |
| `ops_prod_*` / `ops_rule_*` (grammar productions) | about 4,160 | read-only (the options stream is strict) |
| `ops_URI_*` / `ops_PFX_*` / `ops_LN_*` (character strings) | 872 | read-only |
| `ops_grammarTable` | 900 | probably read-only |
| `ops_LnEntry_*` (local-name tables) | about 1,430 | written (`vxTable` pointers, counts) |
| `ops_uriEntry` | 200 | written (`lnTable`/`pfxTable` counts) |
| `ops_schema` | 92 | written (`uriTable.count`) |

### Fitting in RAM

The linker checks at build time that `.data`, `.bss` and the stack fit in the RAM region that
`cc2538.lds` defines. If they don't, the link fails with `region 'FRSRAM' overflowed by N bytes` and no
image is made. The heap arena is a static array, so it is counted. How much of the arena exip uses, and
how deep the stack goes, only show when the app runs.

Zoul's default, `LPM_CONF_MAX_PM 2`, allows the PM2 deep sleep, which keeps only 16 KB of RAM. The linker
then puts all data in that 16 KB, and the app with the network stack doesn't fit. The options:

- `LPM_CONF_MAX_PM 1` in `project-conf.h` (taken): the region is all 32 KB. The node can't use PM2, so it
  draws more current while idle, which doesn't matter for CI.
- No network stack (`MAKE_NET = MAKE_NET_NULLNET`): not taken, a real node needs it.
- exipg emits `const` for the read-only parts of the grammar (later): about 8 KB moves to flash and about
  1.7 KB stays in RAM. On its own this isn't enough for PM2 with the network stack.
