include ../common.make

DEFINES := -DUNIT_TEST
INCLUDES := -I${BTSTACK_ROOT}/src
INCLUDES += -I..

CFLAGS += ${INCLUDES} ${DEFINES}
CXXFLAGS += ${INCLUDES} ${DEFINES}

VPATH += ${BTSTACK_ROOT}/src
VPATH += ${BTSTACK_ROOT}/src/classic

COMMON = \
	btstack_util.c \
	hci_dump.c \
	avdtp_source.c

COMMON_OBJ_COVERAGE = $(addprefix build-coverage/,$(COMMON:.c=.o))
COMMON_OBJ_ASAN     = $(addprefix build-asan/,$(COMMON:.c=.o))

all: coverage test

build-coverage/avdtp_source_test: ${COMMON_OBJ_COVERAGE}

build-asan/avdtp_source_test: ${COMMON_OBJ_ASAN}

test: build-asan/avdtp_source_test
	build-asan/avdtp_source_test

coverage: build-coverage/avdtp_source_test.info

clean: clean-common
