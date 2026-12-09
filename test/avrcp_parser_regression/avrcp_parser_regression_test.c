/* Exercise the controller's actual byte parser without a Bluetooth transport. */
#include <assert.h>
#include <stdlib.h>

#include "../../src/classic/avrcp_controller.c"

static void packet_handler(uint8_t packet_type, uint16_t channel, uint8_t * packet, uint16_t size){
    (void) packet_type;
    (void) channel;
    (void) packet;
    (void) size;
}

int main(void){
    avrcp_connection_t * connection = calloc(1, sizeof(*connection));
    assert(connection != NULL);
    avrcp_controller_context.avrcp_callback = packet_handler;

    // START response: one attribute with a 500-byte value, 130 bytes in this fragment.
    avrcp_parser_reset(connection);
    connection->list_size = 139;
    const uint8_t header[] = {0, 0, 0, 0xff, 0, 0, 1, 0xf4};
    for (size_t i = 0; i < sizeof(header); i++){
        avrcp_parser_process_byte(header[i], connection, AVRCP_CTYPE_RESPONSE_IMPLEMENTED_STABLE);
    }
    for (size_t i = 0; i < AVRCP_MAX_ATTRIBUTE_SIZE; i++){
        avrcp_parser_process_byte('A', connection, AVRCP_CTYPE_RESPONSE_IMPLEMENTED_STABLE);
    }
    assert(connection->parser_state == AVRCP_PARSER_IGNORE_REST_OF_ATTRIBUTE_VALUE);
    assert(connection->attribute_value_offset == AVRCP_MAX_ATTRIBUTE_SIZE);

    // END response: the remaining 370 bytes pass list_size during the skip.
    for (size_t i = AVRCP_MAX_ATTRIBUTE_SIZE; i < 500; i++){
        avrcp_parser_process_byte('B', connection, AVRCP_CTYPE_RESPONSE_IMPLEMENTED_STABLE);
    }
    assert(connection->parser_state == AVRCP_PARSER_GET_ATTRIBUTE_HEADER);
    assert(connection->attribute_value_offset == 0);

    // A later response must write its first value byte at index zero.
    avrcp_parser_reset(connection);
    connection->list_size = 10;
    const uint8_t next_attribute[] = {0, 0, 0, 0xff, 0, 0, 0, 1, 'Z'};
    for (size_t i = 0; i < sizeof(next_attribute); i++){
        avrcp_parser_process_byte(next_attribute[i], connection, AVRCP_CTYPE_RESPONSE_IMPLEMENTED_STABLE);
    }
    assert(connection->attribute_value[0] == 'Z');

    free(connection);
    return 0;
}
