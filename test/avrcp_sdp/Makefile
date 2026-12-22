BTSTACK_ROOT = ../..
CC ?= cc
CFLAGS += -std=c11 -g -Wall -Wextra -fsanitize=address,undefined -fno-omit-frame-pointer
CFLAGS += -ffunction-sections -fdata-sections -I. -I$(BTSTACK_ROOT)/src

ifeq ($(shell uname -s),Darwin)
GC_SECTIONS = -Wl,-dead_strip
else
GC_SECTIONS = -Wl,--gc-sections
endif

avrcp_sdp_test: avrcp_sdp_test.c btstack_config.h $(BTSTACK_ROOT)/src/classic/avrcp.c $(BTSTACK_ROOT)/src/classic/sdp_util.c $(BTSTACK_ROOT)/src/btstack_util.c $(BTSTACK_ROOT)/src/btstack_linked_list.c $(BTSTACK_ROOT)/src/btstack_run_loop.c
	$(CC) $(CFLAGS) $(GC_SECTIONS) avrcp_sdp_test.c $(BTSTACK_ROOT)/src/classic/sdp_util.c $(BTSTACK_ROOT)/src/btstack_util.c $(BTSTACK_ROOT)/src/btstack_linked_list.c $(BTSTACK_ROOT)/src/btstack_run_loop.c -o $@

test: avrcp_sdp_test
	./avrcp_sdp_test

clean:
	$(RM) avrcp_sdp_test

.PHONY: test clean
