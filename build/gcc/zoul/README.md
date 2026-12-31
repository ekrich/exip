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
