
include ../common.make

DEFINES := -DUNIT_TEST
INCLUDES := -I${BTSTACK_ROOT}/src
INCLUDES += -I..
INCLUDES += -I${BTSTACK_ROOT}/3rd-party/yxml
INCLUDES += -I${BTSTACK_ROOT}/test/map_client

CFLAGS += ${INCLUDES} ${DEFINES}
CXXFLAGS += ${INCLUDES} ${DEFINES}

VPATH += ${BTSTACK_ROOT}/src/ble
VPATH += ${BTSTACK_ROOT}/src
VPATH += ${BTSTACK_ROOT}/src/classic
VPATH += ${BTSTACK_ROOT}/platform/posix
VPATH += ${BTSTACK_ROOT}/3rd-party/yxml
VPATH += ${BTSTACK_ROOT}/test/map_client

COMMON = \
    yxml.c \
    btstack_util.c \
    hci_event_builder.c \
    btstack_tlv_builder.c \
    hci_dump.c \
    map_util.c  \
    sdp_util.c  \
    btstack_util.c

COMMON_OBJ_COVERAGE = $(addprefix build-coverage/,$(COMMON:.c=.o))
COMMON_OBJ_ASAN     = $(addprefix build-asan/,    $(COMMON:.c=.o))

all: build-coverage/map_xml_test build-asan/map_xml_test

build-coverage/map_xml_test: ${COMMON_OBJ_COVERAGE}

build-asan/map_xml_test: ${COMMON_OBJ_ASAN}

test: all
	build-asan/map_xml_test
	
coverage: all
	rm -f build-coverage/*.gcda
	build-coverage/map_xml_test

clean:
	rm -rf build-coverage build-asan
	
