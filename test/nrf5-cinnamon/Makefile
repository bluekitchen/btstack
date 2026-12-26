.DEFAULT_GOAL := all
include ../common.make

CFLAGS += -I. -I${BTSTACK_ROOT}/src -I${BTSTACK_ROOT}/chipset/cinnamon -I${BTSTACK_ROOT}/platform/embedded -fsanitize=undefined -ffunction-sections -fdata-sections
LDFLAGS += -fsanitize=undefined

# Include the controller implementation and discard unused hardware entry points.
ifeq ($(shell uname -s),Darwin)
LDFLAGS += -Wl,-dead_strip
else
LDFLAGS += -Wl,--gc-sections
endif

build-asan/ll_nrf5_test.o: ${BTSTACK_ROOT}/port/nrf5-cinnamon/port/ll_nrf5.c btstack_config.h nrf.h

all: test

test: build-asan/ll_nrf5_test
	./build-asan/ll_nrf5_test

clean: clean-common

.PHONY: all test clean
