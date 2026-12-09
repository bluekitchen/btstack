BTSTACK_ROOT = ../..

CC ?= cc
CFLAGS += -g -Wall -Wextra -fsanitize=address,undefined -fno-omit-frame-pointer
CFLAGS += -ffunction-sections -fdata-sections -I. -I$(BTSTACK_ROOT)/src

ifeq ($(shell uname -s),Darwin)
GC_SECTIONS = -Wl,-dead_strip
else
GC_SECTIONS = -Wl,--gc-sections
endif

avrcp_parser_regression_test: avrcp_parser_regression_test.c btstack_config.h $(BTSTACK_ROOT)/src/classic/avrcp_controller.c $(BTSTACK_ROOT)/src/btstack_util.c
	$(CC) $(CFLAGS) $(GC_SECTIONS) avrcp_parser_regression_test.c $(BTSTACK_ROOT)/src/btstack_util.c -o $@

test: avrcp_parser_regression_test
	./avrcp_parser_regression_test

clean:
	$(RM) avrcp_parser_regression_test
	$(RM) -r avrcp_parser_regression_test.dSYM

.PHONY: test clean
