.DEFAULT_GOAL := all
include ../common.make

CFLAGS += -I. -I${BTSTACK_ROOT}/src -I${BTSTACK_ROOT}/platform/daemon/src -I${BTSTACK_ROOT}/platform/posix -fsanitize=undefined -ffunction-sections -fdata-sections
LDFLAGS += -fsanitize=undefined
VPATH += ${BTSTACK_ROOT}/src ${BTSTACK_ROOT}/src/classic

ifeq ($(shell uname -s),Darwin)
LDFLAGS += -Wl,-dead_strip
else
LDFLAGS += -Wl,--gc-sections
endif

build-asan/daemon_test: build-asan/btstack_util.o build-asan/btstack_linked_list.o build-asan/sdp_util.o build-asan/sdp_parser.o
build-asan/daemon_test.o: ${BTSTACK_ROOT}/platform/daemon/src/daemon.c btstack_config.h
build-asan/sdp_parser.o: ${BTSTACK_ROOT}/src/classic/sdp_client.c btstack_config.h

all: test

test: build-asan/daemon_test
	./build-asan/daemon_test

clean: clean-common

.PHONY: all test clean
