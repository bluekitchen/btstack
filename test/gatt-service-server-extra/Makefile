
include ../common.make

INCLUDES := -I${BTSTACK_ROOT}/src
INCLUDES += -I${BTSTACK_ROOT}/test/mock
INCLUDES += -I${BTSTACK_ROOT}/3rd-party/rijndael
INCLUDES += -I${BTSTACK_ROOT}/test/include/coverage-ble

CFLAGS += ${INCLUDES}
CXXFLAGS += ${INCLUDES}

VPATH += ${BTSTACK_ROOT}/src
VPATH += ${BTSTACK_ROOT}/src/ble
VPATH += ${BTSTACK_ROOT}/src/ble/gatt-service
VPATH += ${BTSTACK_ROOT}/src/le-audio/gatt-service
VPATH += ${BTSTACK_ROOT}/platform/posix
VPATH += ${BTSTACK_ROOT}/3rd-party/rijndael
VPATH += ${BTSTACK_ROOT}/test/mock

COMMON = 										\
	ad_parser.c                 				\
	att_db.c 				 	    			\
	audio_input_control_service_server.c 		\
	btstack_hid_parser.c						\
	btstack_linked_list.c       				\
	btstack_memory.c            				\
	btstack_memory_pool.c       				\
	btstack_util.c              				\
	hci_dump.c                  				\
	microphone_control_service_server.c 		\
	mock_att_server.c           				\

COMMON_OBJ_COVERAGE = $(addprefix build-coverage/,$(COMMON:.c=.o))
COMMON_OBJ_ASAN     = $(addprefix build-asan/,    $(COMMON:.c=.o))

all: build-coverage/microphone_control_service_server_test 	build-asan/microphone_control_service_server_test 	\

build-coverage/microphone_control_service_server_test.o: build-coverage/microphone_control_service_server_test.h
build-coverage/microphone_control_service_server_test: ${COMMON_OBJ_COVERAGE}

build-asan/microphone_control_service_server_test.o: build-asan/microphone_control_service_server_test.h
build-asan/microphone_control_service_server_test: ${COMMON_OBJ_ASAN}

test: all
	build-asan/microphone_control_service_server_test

coverage: all
	rm -f build-coverage/*.gcda
	build-coverage/microphone_control_service_server_test

clean:
	rm -rf build-coverage build-asan
