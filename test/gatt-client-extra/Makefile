
include ../common.make

DEFINES := -DFUZZING_BUILD_MODE_UNSAFE_FOR_PRODUCTION
INCLUDES := -Ibuild-coverage
INCLUDES += -I${BTSTACK_ROOT}/src
INCLUDES += -I${BTSTACK_ROOT}/3rd-party/rijndael
INCLUDES += -I${BTSTACK_ROOT}/3rd-party/micro-ecc
INCLUDES += -I${BTSTACK_ROOT}/test/include/coverage-ble

CFLAGS += ${INCLUDES} ${DEFINES}
CXXFLAGS += ${INCLUDES} ${DEFINES}

VPATH += ${BTSTACK_ROOT}/src
VPATH += ${BTSTACK_ROOT}/src/ble
VPATH += ${BTSTACK_ROOT}/src/ble/gatt-service
VPATH += ${BTSTACK_ROOT}/src/le-audio/gatt-service
VPATH += ${BTSTACK_ROOT}/3rd-party/rijndael
VPATH += ${BTSTACK_ROOT}/3rd-party/micro-ecc
VPATH += ${BTSTACK_ROOT}/platform/posix

COMMON = \
	ad_parser.c                 \
	ancs_client.c               \
	att_db.c                    \
	att_dispatch.c              \
	btstack_linked_list.c       \
	btstack_crypto.c            \
	btstack_memory.c            \
	btstack_memory_pool.c       \
	btstack_util.c              \
	gatt_client.c               \
	gatt_service_client.c 		\
	hci_cmd.c                   \
	hci_event_builder.c         \
	hci_dump.c                  \
	le_device_db_memory.c       \
	rijndael.c  				\
    uECC.c      				\
	coordinated_set_identification_service_client.c \
	mock.c

COMMON_OBJ_COVERAGE = $(addprefix build-coverage/,$(COMMON:.c=.o))
COMMON_OBJ_ASAN     = $(addprefix build-asan/,    $(COMMON:.c=.o))

all: build-coverage/gatt_client_crypto_test build-asan/gatt_client_crypto_test

build-coverage/gatt_client_crypto_test: ${COMMON_OBJ_COVERAGE}
build-asan/gatt_client_crypto_test: ${COMMON_OBJ_ASAN}

test: all
	build-asan/gatt_client_crypto_test

coverage: all
	rm -f build-coverage/*.gcda
	build-coverage/gatt_client_crypto_test

clean:
	rm -rf build-coverage build-asan

