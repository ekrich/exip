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
exipe test message schema-less into a buffer and prints the result, its size and the peak heap use on the
serial console. CI builds it, checks its symbols and sizes, and runs it in Renode (see "Running in Renode"
below). Flashed on a Zoul board (RE-Mote rev B, the default `BOARD`), it runs the same way. Build the
library first, then the app, from the directory that holds both clones:

```
container run --rm --arch amd64 --rosetta -v "$PWD/exip:/w/exip" -v "$PWD/contiki-ng:/w/contiki-ng" \
  -e CONTIKI=/w/contiki-ng -w /w/exip/build/gcc/zoul/ci-app contiker/contiki-ng:latest make TARGET=zoul CCACHE=
```

`CCACHE=` turns off Contiki-NG's default `ccache`, which can't write its cache in the container.
`project-conf.h` sets `LPM_CONF_MAX_PM 1` so the app fits in RAM, and a 10 KB heap
(`HEAPMEM_CONF_ARENA_SIZE 10240`); see "Fitting in RAM" and "Heap use" below.

### Running in Renode

[Renode](https://renode.io), in the `contiki-ng` image, emulates the CC2538. `ci-app.robot` (Robot
Framework, as Contiki-NG's own Renode test) loads TI's ROM, which Renode downloads from Antmicro, and the
app's image, then waits for the two lines on the serial port:

```
EXIP encode: error 0, 527 bytes
EXIP heap: peak N of 10240 bytes
```

`error 0` is `EXIP_OK`; any other error, or no line within the timeout, fails the test. CI runs it with
`renode-test --show-log --results-dir build/renode ci-app.robot` in `ci-app/`.

Locally on Apple silicon, the `contiki-ng` image's Renode doesn't run: its Mono runtime aborts under
Rosetta. Renode's native arm64 build does. Build the image as above, then download and unpack Renode next
to the clones and run the test in an arm64 Python container:

```
curl -LO https://github.com/renode/renode/releases/download/v1.17.1/renode-1.17.1.linux-arm64-portable.tar.gz
tar -xzf renode-1.17.1.linux-arm64-portable.tar.gz
container run --rm --arch arm64 -v "$PWD/renode_1.17.1-portable:/opt/renode:ro" -v "$PWD/exip:/w/exip" \
  -w /w/exip/build/gcc/zoul/ci-app python:3.11-slim bash -c 'apt-get -qq update && \
  apt-get -qq install -y gcc libicu-dev && pip install -q -r /opt/renode/tests/requirements.txt && \
  /opt/renode/renode-test --results-dir build/renode ci-app.robot'
```

`gcc` builds `psutil`, one of Renode's test requirements, which has no arm64 wheel. This is Renode 1.17.1,
while CI uses 1.15.2 from the `contiki-ng` image.

## Details

The numbers below are from the CI app built with the network stack, `LPM_CONF_MAX_PM 1` and the 10 KB heap.

### Sections

CI prints the image's sections with `arm-none-eabi-size`:

```
   text	   data	    bss	    dec	    hex	filename
  63147	  10371	  21641	  95159	  173b7	build/zoul/remote-revb/ci-app.zoul
```

- `text`: code and read-only data, in flash.
- `data`: initialized variables, in RAM. Startup code copies their initial values from flash, so they take
  flash too.
- `bss`: variables that start at zero, in RAM. `size` also counts the 2 KB stack here.

RAM used is `data` + `bss` (32,012 of 32,768 bytes, 756 free). Flash used is `text` + `data`
(about 73 KB of 512 KB).

`arm-none-eabi-objdump -h` shows where each section sits. The LMA of `.data` is its initial copy in flash:

```
Idx Name          Size      VMA       LMA
  2 .data         00002883  20000040  00211678   (10,371 bytes)
  4 .bss          00004c49  200028c8  200028c8   (19,529 bytes)
  5 .stack        00000800  20007518  20007518   (2,048 bytes)
```

### Symbols

`arm-none-eabi-nm -S` lists single symbols with their address, size (hex) and section. CI checks that
these are linked:

```
00203c3c 000004d0 T encode_MultipleXSDsTest
00203b7c 000000c0 T fillTestData
200028d8 00002800 b heapmem_general_buf_
0020ed88 00000004 T heapmem_zone_alloc
20002418 0000005c D ops_schema
```

| Symbol | Letter | Section | Where | Size |
|---|---|---|---|---|
| `encode_MultipleXSDsTest` | `T` | `.text` (code) | flash | 1,232 |
| `fillTestData` | `T` | `.text` | flash | 192 |
| `heapmem_general_buf_` | `b` | `.bss` (zeroed at startup) | RAM | 10,240, the heap arena |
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

### Heap use

In Renode, the encode peaks at 9,032 of the 10,240 bytes (`EXIP heap: peak 9032 of 10240 bytes`), so
about 1.2 KB is left. With a 4 KB or an 8 KB arena it ran out of heap (error 6,
`EXIP_MEMORY_ALLOCATION_ERROR`).

Where the heap goes was measured on a pc, with the Zoul config built 32-bit and `EXIP_MALLOC` and friends
counting what heapmem charges (16 bytes per chunk plus the size rounded up to 4): a peak of 8,876 bytes in
106 chunks, with everything freed at close. The device peak is a little higher because the pc build is
laid out differently (ARM aligns 64-bit values to 8 bytes where i386 uses 4, and Contiki-NG builds with
`-fshort-enums`), and heapmem's `realloc` and chunk splitting differ from the counter.

| Requests | Bytes each | Charged | What |
|---|---|---|---|
| 22 | 120 | 2,992 | productions of learned grammars (`DEFAULT_PROD_ARRAY_DIM` 10) |
| 2 | 800 | 1,632 | value table (`DEFAULT_VALUE_ENTRIES_NUMBER` 50) |
| 3 | 404 | 1,260 | string tables |
| 6 | 160 | 1,056 | local-name tables (`DEFAULT_LN_ENTRIES_NUMBER` 10) |

Schema-less, exip learns a grammar for each new element, and each rule starts with room for 10
productions. Those initial sizes are fixed in `grammars.h` and `sTables.h` today; making them settable in
`exipConfig.h` would let a small platform trade some `realloc` calls for less heap.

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
