/* Exercise the controller's actual byte parser without a Bluetooth transport. */
#include <assert.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/classic/avrcp_controller.c"

const char * avrcp_ctype2str(uint8_t index){ (void) index; return ""; }
void avrcp_request_can_send_now(avrcp_connection_t * connection, uint16_t cid){ (void) connection; (void) cid; }
int btstack_run_loop_remove_timer(btstack_timer_source_t * timer){ (void) timer; return 0; }
void * btstack_run_loop_get_timer_context(btstack_timer_source_t * timer){ return timer->context; }
void hci_dump_log(int level, const char * format, ...){ (void) level; (void) format; }

static uint8_t events[8][HCI_EVENT_BUFFER_SIZE];
static uint16_t event_sizes[8];
static unsigned event_count;

static void packet_handler(uint8_t packet_type, uint16_t channel, uint8_t * packet, uint16_t size){
    assert(packet_type == HCI_EVENT_PACKET);
    assert(channel == 0);
    assert(event_count < 8 && size <= HCI_EVENT_BUFFER_SIZE);
    memcpy(events[event_count], packet, size);
    event_sizes[event_count++] = size;
}

static void test_metadata_events(void){
    const avrcp_media_attribute_id_t ids[] = { AVRCP_MEDIA_ATTR_TITLE, AVRCP_MEDIA_ATTR_ARTIST,
        AVRCP_MEDIA_ATTR_ALBUM, AVRCP_MEDIA_ATTR_GENRE, AVRCP_MEDIA_ATTR_DEFAULT_COVER_ART };
    const uint8_t subevents[] = { AVRCP_SUBEVENT_NOW_PLAYING_TITLE_INFO, AVRCP_SUBEVENT_NOW_PLAYING_ARTIST_INFO,
        AVRCP_SUBEVENT_NOW_PLAYING_ALBUM_INFO, AVRCP_SUBEVENT_NOW_PLAYING_GENRE_INFO,
        AVRCP_SUBEVENT_NOW_PLAYING_COVER_ART_INFO };
    uint8_t value[] = { 'a', 'b', 'c' };
    event_count = 0;
    for (unsigned i = 0; i < sizeof(ids) / sizeof(ids[0]); i++){
        avrcp_controller_emit_now_playing_info_event(packet_handler, 0x1234,
            AVRCP_CTYPE_RESPONSE_IMPLEMENTED_STABLE, ids[i], value, sizeof(value));
        assert(event_count == i + 1);
        assert(event_sizes[i] == 10);
        assert(events[i][1] == 8 && events[i][2] == subevents[i]);
        assert(events[i][6] == sizeof(value));
        assert(memcmp(&events[i][7], value, sizeof(value)) == 0);
    }
    avrcp_controller_emit_now_playing_info_event(packet_handler, 0x1234,
        AVRCP_CTYPE_RESPONSE_IMPLEMENTED_STABLE, (avrcp_media_attribute_id_t) 0xff, value, sizeof(value));
    assert(event_count == 5);
}

static void send_metadata_response(avrcp_connection_t * connection, uint8_t ctype, uint8_t fragment,
                                   const uint8_t * payload, uint16_t len){
    uint8_t packet[64] = { 0x02, 0x11, 0x0e, 0, 0x48, 0x00, 0x00, 0x19, 0x58,
                           AVRCP_PDU_ID_GET_ELEMENT_ATTRIBUTES, 0, 0, 0 };
    assert(len <= sizeof(packet) - 13);
    packet[3] = ctype;
    packet[10] = fragment;
    big_endian_store_16(packet, 11, len);
    if (len) memcpy(packet + 13, payload, len);
    connection->state = AVCTP_W2_RECEIVE_RESPONSE;
    avrcp_handle_l2cap_data_packet_for_signaling_connection(connection, packet, 13 + len);
}

static void test_metadata_responses(avrcp_connection_t * connection){
    const uint8_t first[] = { 2, 0, 0, 0, AVRCP_MEDIA_ATTR_TITLE, 0, 0, 0, 3, 'A' };
    const uint8_t last[] = { 'B', 'C', 0, 0, 0, AVRCP_MEDIA_ATTR_ARTIST, 0, 0, 0, 1, 'D' };
    const uint8_t incomplete[] = { 1, 0, 0, 0, AVRCP_MEDIA_ATTR_TITLE, 0, 0, 0, 2, 'A' };
    const uint8_t empty[] = { 0 };
    event_count = 0;
    connection->controller_max_num_fragments = 3;
    send_metadata_response(connection, AVRCP_CTYPE_RESPONSE_IMPLEMENTED_STABLE, AVRCP_START_PACKET, first, sizeof(first));
    assert(event_count == 0);
    send_metadata_response(connection, AVRCP_CTYPE_RESPONSE_IMPLEMENTED_STABLE, AVRCP_END_PACKET, last, sizeof(last));
    assert(event_count == 3);
    assert(events[0][2] == AVRCP_SUBEVENT_NOW_PLAYING_TITLE_INFO && event_sizes[0] == 10);
    assert(memcmp(&events[0][7], "ABC", 3) == 0);
    assert(events[1][2] == AVRCP_SUBEVENT_NOW_PLAYING_ARTIST_INFO && events[1][7] == 'D');
    assert(events[2][2] == AVRCP_SUBEVENT_NOW_PLAYING_INFO_DONE && events[2][6] == ERROR_CODE_SUCCESS);

    event_count = 0;
    send_metadata_response(connection, AVRCP_CTYPE_RESPONSE_IMPLEMENTED_STABLE, AVRCP_SINGLE_PACKET, empty, sizeof(empty));
    assert(event_count == 1 && events[0][2] == AVRCP_SUBEVENT_NOW_PLAYING_INFO_DONE);
    assert(events[0][6] == ERROR_CODE_SUCCESS);
    event_count = 0;
    send_metadata_response(connection, AVRCP_CTYPE_RESPONSE_IMPLEMENTED_STABLE, AVRCP_SINGLE_PACKET, incomplete, sizeof(incomplete));
    assert(event_count == 1 && events[0][2] == AVRCP_SUBEVENT_NOW_PLAYING_INFO_DONE);
    assert(events[0][6] == ERROR_CODE_INVALID_HCI_COMMAND_PARAMETERS);
    event_count = 0;
    send_metadata_response(connection, AVRCP_CTYPE_RESPONSE_REJECTED, AVRCP_SINGLE_PACKET, NULL, 0);
    assert(event_count == 1 && events[0][6] == ERROR_CODE_COMMAND_DISALLOWED);
    event_count = 0;
    send_metadata_response(connection, AVRCP_CTYPE_RESPONSE_IMPLEMENTED_STABLE, AVRCP_SINGLE_PACKET, NULL, 0);
    assert(event_count == 1 && events[0][6] == ERROR_CODE_INVALID_HCI_COMMAND_PARAMETERS);
}

static void assert_metadata_error(void){
    assert(event_count == 1);
    assert(events[0][2] == AVRCP_SUBEVENT_NOW_PLAYING_INFO_DONE);
    assert(events[0][6] == ERROR_CODE_INVALID_HCI_COMMAND_PARAMETERS);
}

static void test_metadata_fragment_validation(avrcp_connection_t * connection){
    const uint8_t start[] = { 1, 0, 0, 0, AVRCP_MEDIA_ATTR_TITLE, 0, 0, 0, 2, 'A' };
    const uint8_t end[] = { 'B' };
    const uint8_t zero_with_extra[] = { 0, 0xaa };
    const uint8_t one_with_extra[] = { 1, 0, 0, 0, 0xff, 0, 0, 0, 0, 0xaa };
    const uint8_t zero[] = { 0 };
    const uint8_t extra[] = { 0xaa };
    const uint8_t invalid_initial[] = { AVRCP_CONTINUE_PACKET, AVRCP_END_PACKET };
    const uint8_t invalid_restart[] = { AVRCP_START_PACKET, AVRCP_SINGLE_PACKET };

    connection->controller_max_num_fragments = 4;
    for (unsigned i = 0; i < sizeof(invalid_initial); i++){
        avrcp_parser_reset(connection);
        event_count = 0;
        send_metadata_response(connection, AVRCP_CTYPE_RESPONSE_IMPLEMENTED_STABLE, invalid_initial[i], NULL, 0);
        assert_metadata_error();
        assert(connection->controller_num_received_fragments == 0);
    }
    for (unsigned i = 0; i < sizeof(invalid_restart); i++){
        avrcp_parser_reset(connection);
        event_count = 0;
        send_metadata_response(connection, AVRCP_CTYPE_RESPONSE_IMPLEMENTED_STABLE, AVRCP_START_PACKET, start, sizeof(start));
        assert(event_count == 0);
        send_metadata_response(connection, AVRCP_CTYPE_RESPONSE_IMPLEMENTED_STABLE, invalid_restart[i], zero, sizeof(zero));
        assert_metadata_error();
        assert(connection->controller_num_received_fragments == 0);
    }
    event_count = 0;
    send_metadata_response(connection, AVRCP_CTYPE_RESPONSE_IMPLEMENTED_STABLE, AVRCP_SINGLE_PACKET, zero_with_extra, sizeof(zero_with_extra));
    assert_metadata_error();
    event_count = 0;
    send_metadata_response(connection, AVRCP_CTYPE_RESPONSE_IMPLEMENTED_STABLE, AVRCP_SINGLE_PACKET, one_with_extra, sizeof(one_with_extra));
    assert_metadata_error();
    event_count = 0;
    send_metadata_response(connection, AVRCP_CTYPE_RESPONSE_IMPLEMENTED_STABLE, AVRCP_START_PACKET, zero_with_extra, sizeof(zero_with_extra));
    assert_metadata_error();

    event_count = 0;
    send_metadata_response(connection, AVRCP_CTYPE_RESPONSE_IMPLEMENTED_STABLE, AVRCP_START_PACKET, zero, sizeof(zero));
    assert(event_count == 0);
    send_metadata_response(connection, AVRCP_CTYPE_RESPONSE_IMPLEMENTED_STABLE, AVRCP_CONTINUE_PACKET, extra, sizeof(extra));
    assert_metadata_error();
    assert(connection->controller_num_received_fragments == 0);

    event_count = 0;
    send_metadata_response(connection, AVRCP_CTYPE_RESPONSE_IMPLEMENTED_STABLE, AVRCP_START_PACKET, zero, sizeof(zero));
    send_metadata_response(connection, AVRCP_CTYPE_RESPONSE_IMPLEMENTED_STABLE, AVRCP_END_PACKET, extra, sizeof(extra));
    assert_metadata_error();
    event_count = 0;
    send_metadata_response(connection, AVRCP_CTYPE_RESPONSE_IMPLEMENTED_STABLE, AVRCP_START_PACKET, zero, sizeof(zero));
    send_metadata_response(connection, AVRCP_CTYPE_RESPONSE_IMPLEMENTED_STABLE, AVRCP_END_PACKET, NULL, 0);
    assert(event_count == 1 && events[0][2] == AVRCP_SUBEVENT_NOW_PLAYING_INFO_DONE);
    assert(events[0][6] == ERROR_CODE_SUCCESS);

    // A valid three-fragment response still completes, including an empty continuation.
    event_count = 0;
    send_metadata_response(connection, AVRCP_CTYPE_RESPONSE_IMPLEMENTED_STABLE, AVRCP_START_PACKET, start, sizeof(start));
    send_metadata_response(connection, AVRCP_CTYPE_RESPONSE_IMPLEMENTED_STABLE, AVRCP_CONTINUE_PACKET, NULL, 0);
    assert(event_count == 0);
    send_metadata_response(connection, AVRCP_CTYPE_RESPONSE_IMPLEMENTED_STABLE, AVRCP_END_PACKET, end, sizeof(end));
    assert(event_count == 2 && events[0][2] == AVRCP_SUBEVENT_NOW_PLAYING_TITLE_INFO);
    assert(memcmp(&events[0][7], "AB", 2) == 0);
    assert(events[1][2] == AVRCP_SUBEVENT_NOW_PLAYING_INFO_DONE && events[1][6] == ERROR_CODE_SUCCESS);

    // A timeout must discard an unfinished sequence before the next response.
    event_count = 0;
    send_metadata_response(connection, AVRCP_CTYPE_RESPONSE_IMPLEMENTED_STABLE, AVRCP_START_PACKET, start, sizeof(start));
    connection->controller_response_cmd_timer.context = connection;
    connection->state = AVCTP_W2_RECEIVE_RESPONSE;
    avrcp_controller_response_timeout_handler(&connection->controller_response_cmd_timer);
    assert(connection->controller_num_received_fragments == 0);
    event_count = 0;
    send_metadata_response(connection, AVRCP_CTYPE_RESPONSE_IMPLEMENTED_STABLE, AVRCP_END_PACKET, end, sizeof(end));
    assert_metadata_error();
}

int main(void){
    avrcp_connection_t * connection = calloc(1, sizeof(*connection));
    assert(connection != NULL);
    avrcp_controller_context.avrcp_callback = packet_handler;
    test_metadata_events();
    test_metadata_responses(connection);
    test_metadata_fragment_validation(connection);
    event_count = 0;

    // START response: one attribute with a 500-byte value, 130 bytes in this fragment.
    avrcp_parser_reset(connection);
    connection->list_size = 1;
    const uint8_t header[] = {0, 0, 0, 0xff, 0, 0, 1, 0xf4};
    for (size_t i = 0; i < sizeof(header); i++){
        avrcp_parser_process_byte(header[i], connection, AVRCP_CTYPE_RESPONSE_IMPLEMENTED_STABLE);
    }
    for (size_t i = 0; i < AVRCP_MAX_ATTRIBUTE_SIZE; i++){
        avrcp_parser_process_byte('A', connection, AVRCP_CTYPE_RESPONSE_IMPLEMENTED_STABLE);
    }
    assert(connection->parser_state == AVRCP_PARSER_IGNORE_REST_OF_ATTRIBUTE_VALUE);
    assert(connection->attribute_value_offset == AVRCP_MAX_ATTRIBUTE_SIZE);

    // END response: skip the remaining 370 bytes of the attribute.
    for (size_t i = AVRCP_MAX_ATTRIBUTE_SIZE; i < 500; i++){
        avrcp_parser_process_byte('B', connection, AVRCP_CTYPE_RESPONSE_IMPLEMENTED_STABLE);
    }
    assert(connection->parser_state == AVRCP_PARSER_GET_ATTRIBUTE_HEADER);
    assert(connection->attribute_value_offset == 0);

    // A later response must write its first value byte at index zero.
    avrcp_parser_reset(connection);
    connection->list_size = 1;
    const uint8_t next_attribute[] = {0, 0, 0, 0xff, 0, 0, 0, 1, 'Z'};
    for (size_t i = 0; i < sizeof(next_attribute); i++){
        avrcp_parser_process_byte(next_attribute[i], connection, AVRCP_CTYPE_RESPONSE_IMPLEMENTED_STABLE);
    }
    assert(connection->attribute_value[0] == 'Z');

    free(connection);
    return 0;
}
