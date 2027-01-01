# Links a small Contiki-NG image that encodes the exipe test message with libexip.
# Build libexip first: cd build/gcc && make TARGET=zoul clean all
CONTIKI_PROJECT = ci-app
all: $(CONTIKI_PROJECT)

# exip, relative to this directory (build/gcc/zoul/ci-app)
EXIP = ../../../..

# The exipe test data and encoder, shared with the pc example
PROJECTDIRS += $(EXIP)/examples/simpleEncoding
PROJECT_SOURCEFILES += exipe_data.c
PROJECT_LIBRARIES += $(EXIP)/bin/lib/libexip.a
CFLAGS += -I$(EXIP)/include -I..

# EXIP_MALLOC and friends map to heapmem (see ../exipConfig.h)
MODULES += os/lib/heapmem

# Contiki-NG next to exip, as for the library build (see ../README.md)
CONTIKI ?= $(EXIP)/../contiki-ng
include $(CONTIKI)/Makefile.include
