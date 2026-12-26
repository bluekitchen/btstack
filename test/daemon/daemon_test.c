#include <assert.h>
#define main btstack_daemon_main
#include "../../platform/daemon/src/daemon.c"
#undef main

static unsigned queries;
static bool query_ready = true;
static uint8_t query_status;
static uint16_t outgoing_mtu = 1024;
static unsigned socket_packets;
static uint8_t socket_packet[1100];
static uint16_t socket_size, socket_type;
static uint8_t socket_value[1100];
static uint16_t socket_value_size;
static uint8_t socket_attribute[1100];
static uint16_t socket_attribute_size;
static char client_token;
#define CLIENT ((connection_t *) &client_token)

void hci_dump_packet(uint8_t type, uint8_t in, uint8_t * packet, uint16_t size){
    UNUSED(type); UNUSED(in); UNUSED(packet); UNUSED(size);
}
void socket_connection_send_packet(connection_t * connection, uint16_t type, uint16_t channel, uint8_t * packet, uint16_t size){
    assert(connection == CLIENT);
    assert(channel == 0);
    assert(size <= sizeof(socket_packet));
    socket_packets++;
    socket_type = type;
    socket_size = size;
    memcpy(socket_packet, packet, size);
    if (type == SDP_CLIENT_PACKET){
        memcpy(socket_attribute, packet, size);
        socket_attribute_size = size;
    }
    if ((type == HCI_EVENT_PACKET) && ((packet[0] == GATT_EVENT_LONG_CHARACTERISTIC_VALUE_QUERY_RESULT) ||
        (packet[0] == GATT_EVENT_LONG_CHARACTERISTIC_DESCRIPTOR_QUERY_RESULT))){
        memcpy(socket_value, packet, size);
        socket_value_size = size;
    }
}
bool sdp_client_ready(void){ return query_ready; }
uint16_t l2cap_max_mtu(void){ return outgoing_mtu; }
uint8_t sdp_client_query(btstack_packet_handler_t callback, bd_addr_t addr, const uint8_t * search, const uint8_t * attributes){
    assert(callback == handle_sdp_client_query_result);
    assert(addr[0] == 6 && addr[5] == 1);
    assert(search == serviceSearchPattern && attributes == attributeIDList);
    queries++;
    return query_status;
}
uint8_t sdp_client_query_rfcomm_channel_and_name_for_search_pattern(btstack_packet_handler_t callback, bd_addr_t addr, const uint8_t * search){
    assert(callback == handle_sdp_rfcomm_service_result);
    assert(addr[0] == 6 && addr[5] == 1);
    assert(search == serviceSearchPattern);
    queries++;
    return query_status;
}

static uint16_t sequence(uint8_t * buffer, unsigned size_type, uint32_t payload){
    buffer[0] = (DE_DES << 3) | size_type;
    if (size_type == DE_SIZE_VAR_8) buffer[1] = payload;
    if (size_type == DE_SIZE_VAR_16) big_endian_store_16(buffer, 1, payload);
    if (size_type == DE_SIZE_VAR_32) big_endian_store_32(buffer, 1, payload);
    return 1u + (1u << (size_type - DE_SIZE_VAR_8));
}

static void reset_sdp(void){
    memset(serviceSearchPattern, 0xa5, sizeof(serviceSearchPattern));
    memset(attributeIDList, 0xa5, sizeof(attributeIDList));
    sdp_client_query_connection = NULL;
    memset(&sdp_query, 0, sizeof(sdp_query));
    query_ready = true;
    query_status = ERROR_CODE_SUCCESS;
    outgoing_mtu = 1024;
    queries = socket_packets = 0;
    socket_attribute_size = 0;
}
static void assert_sdp_rejected(uint8_t * packet, uint16_t size, bool rfcomm){
    reset_sdp();
    assert(daemon_sdp_query(CLIENT, packet, size, rfcomm) == ERROR_CODE_INVALID_HCI_COMMAND_PARAMETERS);
    assert(queries == 0 && sdp_client_query_connection == NULL);
    for (unsigned i = 0; i < sizeof(serviceSearchPattern); i++) assert(serviceSearchPattern[i] == 0xa5);
    for (unsigned i = 0; i < sizeof(attributeIDList); i++) assert(attributeIDList[i] == 0xa5);
}
static void test_sdp_query_bounds(void){
    uint8_t packet[300] = {0};
    for (unsigned i = 0; i < 6; i++) packet[3 + i] = i + 1u;
    for (unsigned type = DE_SIZE_VAR_8; type <= DE_SIZE_VAR_32; type++){
        unsigned header = sequence(packet + 9, type, 3);
        packet[9 + header] = 0x19;
        packet[10 + header] = 0x11;
        packet[11 + header] = 0x01;
        for (unsigned size = 0; size < 9 + header + 3; size++) assert_sdp_rejected(packet, size, true);
        reset_sdp();
        assert(daemon_sdp_query(CLIENT, packet, 9 + header + 3, true) == ERROR_CODE_SUCCESS);
        assert(queries == 1 && sdp_client_query_connection == CLIENT);
        assert(memcmp(serviceSearchPattern, packet + 9, header + 3) == 0);

        sequence(packet + 9, type, 201);
        assert_sdp_rejected(packet, sizeof(packet), true);
        sequence(packet + 9, type, UINT32_MAX);
        assert_sdp_rejected(packet, 14, true);
    }
    packet[9] = (DE_UINT << 3) | DE_SIZE_16;
    assert_sdp_rejected(packet, 12, true);
    packet[9] = (DE_DES << 3) | DE_SIZE_8;
    assert_sdp_rejected(packet, 12, true);

    sequence(packet + 9, DE_SIZE_VAR_8, 198);
    sequence(packet + 209, DE_SIZE_VAR_8, 48);
    reset_sdp();
    assert(daemon_sdp_query(CLIENT, packet, 259, false) == ERROR_CODE_SUCCESS);
    assert(queries == 1);
    assert(memcmp(serviceSearchPattern, packet + 9, 200) == 0);
    assert(memcmp(attributeIDList, packet + 209, 50) == 0);
    assert_sdp_rejected(packet, 258, false);
    sequence(packet + 209, DE_SIZE_VAR_8, 49);
    assert_sdp_rejected(packet, 260, false);
    sequence(packet + 9, DE_SIZE_VAR_8, 199);
    assert_sdp_rejected(packet, 260, false);

    sequence(packet + 9, DE_SIZE_VAR_8, 0);
    sequence(packet + 11, DE_SIZE_VAR_8, 0);
    reset_sdp();
    query_ready = false;
    assert(daemon_sdp_query(CLIENT, packet, 13, false) == SDP_QUERY_BUSY);
    assert(queries == 0 && serviceSearchPattern[0] == 0xa5);
    reset_sdp();
    outgoing_mtu = 27;
    assert(daemon_sdp_query(CLIENT, packet, 13, false) == ERROR_CODE_INVALID_HCI_COMMAND_PARAMETERS);
    assert(queries == 0 && serviceSearchPattern[0] == 0xa5);
    reset_sdp();
    query_status = ERROR_CODE_COMMAND_DISALLOWED;
    assert(daemon_sdp_query(CLIENT, packet, 13, false) == query_status);
    assert(sdp_client_query_connection == NULL);
}

static btstack_linked_list_gatt_client_helper_t gatt_helper;
static hci_connection_t hci_connection;
static unsigned writes;
static uint8_t write_status;
static uint16_t expected_write_length;
static unsigned expected_write_kind;

hci_connection_t * hci_connection_for_handle(hci_con_handle_t handle){
    assert(handle == 0x10);
    return &hci_connection;
}
void gatt_client_deserialize_characteristic(const uint8_t * packet, int offset, gatt_client_characteristic_t * characteristic){
    memset(characteristic, 0, sizeof(*characteristic));
    characteristic->value_handle = little_endian_read_16(packet, offset + 2);
}
void gatt_client_deserialize_characteristic_descriptor(const uint8_t * packet, int offset, gatt_client_characteristic_descriptor_t * descriptor){
    memset(descriptor, 0, sizeof(*descriptor));
    descriptor->handle = little_endian_read_16(packet, offset);
}
static uint8_t record_write(unsigned kind, hci_con_handle_t handle, uint16_t value_handle, uint16_t length, const uint8_t * value){
    assert(kind == expected_write_kind);
    assert(handle == 0x10 && value_handle == 0x1234);
    assert(length == expected_write_length);
    assert(value == gatt_helper.characteristic_buffer);
    for (unsigned i = 0; i < length; i++) assert(value[i] == (uint8_t)(i + 1u));
    writes++;
    return write_status;
}
uint8_t gatt_client_write_value_of_characteristic_without_response(hci_con_handle_t handle, uint16_t value_handle, uint16_t length, const uint8_t * value){
    return record_write(0, handle, value_handle, length, value);
}
uint8_t gatt_client_write_value_of_characteristic(btstack_packet_handler_t callback, hci_con_handle_t handle, uint16_t value_handle, uint16_t length, const uint8_t * value){
    assert(callback == handle_gatt_client_event);
    return record_write(1, handle, value_handle, length, value);
}
uint8_t gatt_client_write_long_value_of_characteristic(btstack_packet_handler_t callback, hci_con_handle_t handle, uint16_t value_handle, uint16_t length, const uint8_t * value){
    assert(callback == handle_gatt_client_event);
    return record_write(2, handle, value_handle, length, value);
}
uint8_t gatt_client_write_characteristic_descriptor(btstack_packet_handler_t callback, hci_con_handle_t handle, gatt_client_characteristic_descriptor_t * descriptor, uint16_t length, uint8_t * value){
    assert(callback == handle_gatt_client_event);
    return record_write(3, handle, descriptor->handle, length, value);
}
uint8_t gatt_client_write_long_characteristic_descriptor(btstack_packet_handler_t callback, hci_con_handle_t handle, gatt_client_characteristic_descriptor_t * descriptor, uint16_t length, uint8_t * value){
    assert(callback == handle_gatt_client_event);
    return record_write(4, handle, descriptor->handle, length, value);
}
static void reset_gatt(void){
    memset(&gatt_helper, 0, sizeof(gatt_helper));
    memset(gatt_helper.characteristic_buffer, 0xa5, sizeof(gatt_helper.characteristic_buffer));
    gatt_helper.con_handle = 0x10;
    gatt_client_helpers = &gatt_helper.item;
    clients = NULL;
    hci_connection.state = OPEN;
    writes = socket_packets = 0;
    socket_value_size = 0;
    write_status = ERROR_CODE_SUCCESS;
}
static void test_gatt_write_bounds(void){
    const uint16_t commands[] = {GATT_WRITE_VALUE_OF_CHARACTERISTIC_WITHOUT_RESPONSE,
        GATT_WRITE_VALUE_OF_CHARACTERISTIC, GATT_WRITE_LONG_VALUE_OF_CHARACTERISTIC,
        GATT_RELIABLE_WRITE_LONG_VALUE_OF_CHARACTERISTIC, GATT_WRITE_CHARACTERISTIC_DESCRIPTOR,
        GATT_WRITE_LONG_CHARACTERISTIC_DESCRIPTOR};
    const unsigned kinds[] = {0, 1, 2, 2, 3, 4};
    const uint16_t lengths[] = {0, 1, 511, 512, 513, 522, 523, UINT16_MAX};
    uint8_t packet[31 + 523] = {0};
    little_endian_store_16(packet, 3, 0x10);
    for (unsigned c = 0; c < sizeof(commands) / sizeof(commands[0]); c++){
        unsigned value_offset = c < 4 ? 31 : 25;
        little_endian_store_16(packet, c < 4 ? 7 : 5, 0x1234);
        expected_write_kind = kinds[c];
        for (unsigned size = 0; size < value_offset; size++){
            reset_gatt();
            assert(daemon_gatt_write(CLIENT, packet, size, commands[c]) == ERROR_CODE_INVALID_HCI_COMMAND_PARAMETERS);
            assert(writes == 0 && gatt_helper.active_connection == NULL);
        }
        for (unsigned i = 0; i < sizeof(lengths) / sizeof(lengths[0]); i++){
            reset_gatt();
            uint16_t length = lengths[i];
            little_endian_store_16(packet, value_offset - 2u, length);
            for (unsigned j = 0; j < 523; j++) packet[value_offset + j] = j + 1u;
            expected_write_length = length;
            uint16_t size = value_offset + (length > 523 ? 523 : length);
            uint8_t status = daemon_gatt_write(CLIENT, packet, size, commands[c]);
            if (length > 512){
                assert(status == ERROR_CODE_INVALID_HCI_COMMAND_PARAMETERS);
                assert(writes == 0 && gatt_helper.active_connection == NULL);
                for (unsigned j = 0; j < sizeof(gatt_helper.characteristic_buffer); j++) assert(gatt_helper.characteristic_buffer[j] == 0xa5);
            } else {
                assert(status == ERROR_CODE_SUCCESS && writes == 1);
                assert(gatt_helper.active_connection == (c == 0 ? NULL : CLIENT));
                if (length > 0){
                    reset_gatt();
                    assert(daemon_gatt_write(CLIENT, packet, size - 1u, commands[c]) == ERROR_CODE_INVALID_HCI_COMMAND_PARAMETERS);
                    assert(writes == 0 && gatt_helper.active_connection == NULL);
                }
            }
        }
        reset_gatt();
        little_endian_store_16(packet, value_offset - 2u, 1);
        expected_write_length = 1;
        write_status = ERROR_CODE_COMMAND_DISALLOWED;
        assert(daemon_gatt_write(CLIENT, packet, value_offset + 1u, commands[c]) == write_status);
        assert(writes == 1 && gatt_helper.active_connection == NULL);
        reset_gatt();
        gatt_helper.active_connection = CLIENT;
        assert(daemon_gatt_write(CLIENT, packet, value_offset + 1u, commands[c]) == ERROR_CODE_SUCCESS);
        assert(writes == 0 && gatt_helper.active_connection == CLIENT);
        assert(gatt_helper.characteristic_buffer[0] == 0xa5);
        assert(socket_packets == 1 && socket_packet[4] == GATT_CLIENT_BUSY);
    }
}

static void long_value(uint8_t type, uint16_t handle, uint16_t offset, uint16_t length){
    uint8_t * packet = calloc(1, 14u + length);
    assert(packet != NULL);
    packet[0] = type;
    packet[1] = 12u + length;
    little_endian_store_16(packet, 2, 0x10);
    little_endian_store_16(packet, 4, 0x3344);
    little_endian_store_16(packet, 6, 0x5566);
    little_endian_store_16(packet, 8, handle);
    little_endian_store_16(packet, 10, offset);
    little_endian_store_16(packet, 12, length);
    for (unsigned i = 0; i < length; i++) packet[14u + i] = offset + i;
    handle_gatt_client_event(HCI_EVENT_PACKET, 0, packet, 14u + length);
    free(packet);
}
static void gatt_complete(uint8_t status){
    uint8_t packet[] = {GATT_EVENT_QUERY_COMPLETE, 7, 0x10, 0, 0x44, 0x33, 0x66, 0x55, status};
    handle_gatt_client_event(HCI_EVENT_PACKET, 0, packet, sizeof(packet));
    assert(gatt_helper.active_connection == NULL);
    assert(gatt_helper.characteristic_length == 0);
    assert(gatt_helper.long_query_type == 0);
    assert(socket_packet[0] == GATT_EVENT_QUERY_COMPLETE);
}
static void test_gatt_long_value_bounds(void){
    const uint8_t types[] = {GATT_EVENT_LONG_CHARACTERISTIC_VALUE_QUERY_RESULT, GATT_EVENT_LONG_CHARACTERISTIC_DESCRIPTOR_QUERY_RESULT};
    for (unsigned t = 0; t < sizeof(types); t++){
        reset_gatt();
        gatt_helper.active_connection = CLIENT;
        long_value(types[t], 0xf123, 0, 300);
        long_value(types[t], 0xf123, 300, 212);
        assert(socket_packets == 0);
        assert(gatt_helper.characteristic_length == 512);
        gatt_complete(ATT_ERROR_SUCCESS);
        assert(socket_packets == 2 && socket_value_size == 522);
        assert(socket_value[0] == types[t]);
        assert(socket_value[1] == (uint8_t)(socket_value_size - 2u));
        assert(little_endian_read_16(socket_value, 2) == 0x10);
        assert(little_endian_read_16(socket_value, 4) == 0xf123);
        assert(little_endian_read_16(socket_value, 6) == 0);
        assert(little_endian_read_16(socket_value, 8) == 512);
        for (unsigned i = 0; i < 512; i++) assert(socket_value[10u + i] == (uint8_t)i);
        assert(gatt_event_query_complete_get_att_status(socket_packet) == ATT_ERROR_SUCCESS);

        reset_gatt(); gatt_helper.active_connection = CLIENT;
        long_value(types[t], 0xf123, 0, 0);
        gatt_complete(ATT_ERROR_SUCCESS);
        assert(socket_packets == 2 && socket_value_size == 10);

        const uint16_t offsets[] = {0, 512, 513, UINT16_MAX, 1};
        const uint16_t lengths[] = {513, 1, 0, 1, 1};
        for (unsigned i = 0; i < sizeof(offsets) / sizeof(offsets[0]); i++){
            reset_gatt(); gatt_helper.active_connection = CLIENT;
            long_value(types[t], 0xf123, offsets[i], lengths[i]);
            long_value(types[t], 0xf123, 0, 1); // a rejected query stays rejected until completion
            gatt_complete(ATT_ERROR_SUCCESS);
            assert(socket_packets == 1 && socket_value_size == 0);
            assert(gatt_event_query_complete_get_att_status(socket_packet) != ATT_ERROR_SUCCESS);
        }
        reset_gatt(); gatt_helper.active_connection = CLIENT;
        long_value(types[t], 0xf123, 0, 1);
        long_value(types[t], 0xf124, 1, 1);
        gatt_complete(ATT_ERROR_SUCCESS);
        assert(socket_packets == 1 && socket_value_size == 0);
        assert(gatt_event_query_complete_get_att_status(socket_packet) != ATT_ERROR_SUCCESS);

        reset_gatt(); gatt_helper.active_connection = CLIENT;
        long_value(types[t], 0xf123, 0, 1);
        long_value(types[t], 0xf123, 0, 1); // duplicate chunk
        gatt_complete(ATT_ERROR_SUCCESS);
        assert(socket_packets == 1 && socket_value_size == 0);

        reset_gatt(); gatt_helper.active_connection = CLIENT;
        long_value(types[t], 0xf123, 0, 1);
        gatt_complete(ATT_ERROR_UNLIKELY_ERROR);
        assert(socket_packets == 1 && socket_value_size == 0);
        assert(gatt_event_query_complete_get_att_status(socket_packet) == ATT_ERROR_UNLIKELY_ERROR);
    }
    for (unsigned size = 0; size < 15; size++){
        uint8_t packet[15] = {GATT_EVENT_LONG_CHARACTERISTIC_VALUE_QUERY_RESULT, 13, 0x10, 0};
        little_endian_store_16(packet, 8, 0xf123);
        little_endian_store_16(packet, 12, 2); // payload also truncated when the fixed header fits
        reset_gatt(); gatt_helper.active_connection = CLIENT;
        handle_gatt_client_event(HCI_EVENT_PACKET, 0, packet, size);
        gatt_complete(ATT_ERROR_SUCCESS);
        assert(socket_packets == 1 && socket_value_size == 0);
        if (size >= 4) assert(gatt_event_query_complete_get_att_status(socket_packet) != ATT_ERROR_SUCCESS);
    }
}

static void sdp_attribute_byte(uint8_t type, uint16_t record, uint16_t attribute, uint16_t length, uint16_t offset, uint8_t value){
    uint8_t packet[11] = {0};
    packet[0] = type;
    packet[1] = 9;
    little_endian_store_16(packet, 2, record);
    little_endian_store_16(packet, 4, attribute);
    little_endian_store_16(packet, 6, length);
    little_endian_store_16(packet, 8, offset);
    packet[10] = value;
    handle_sdp_client_query_result(HCI_EVENT_PACKET, 0, packet, sizeof(packet));
}
static void sdp_complete(uint8_t status){
    uint8_t packet[] = {SDP_EVENT_QUERY_COMPLETE, 1, status};
    handle_sdp_client_query_result(HCI_EVENT_PACKET, 0, packet, sizeof(packet));
}
static void test_sdp_attribute_bounds(void){
    // This offset was written directly past attribute_value before the fix.
    reset_sdp(); sdp_client_query_connection = CLIENT;
    sdp_attribute_byte(SDP_EVENT_QUERY_ATTRIBUTE_BYTE, 1, 0x100, 1001, 1000, 0x5a);
    sdp_complete(ERROR_CODE_SUCCESS);
    assert(socket_packets == 1);
    assert(socket_packet[2] == SDP_QUERY_INCOMPLETE);
    assert(sdp_client_query_connection == NULL);

    const uint8_t types[] = {SDP_EVENT_QUERY_ATTRIBUTE_BYTE, SDP_EVENT_QUERY_ATTRIBUTE_VALUE};
    const uint16_t lengths[] = {1, 999, 1000, 1001};
    uint8_t value[1001];
    for (unsigned t = 0; t < sizeof(types); t++){
        for (unsigned n = 0; n < sizeof(lengths) / sizeof(lengths[0]); n++){
            unsigned length = lengths[n];
            memset(value, 0x5a, sizeof(value));
            if (length == 1){
                value[0] = 0; // NIL, complete in its first header byte
            } else {
                value[0] = (DE_STRING << 3) | DE_SIZE_VAR_16;
                big_endian_store_16(value, 1, length - 3u);
            }
            reset_sdp(); sdp_client_query_connection = CLIENT;
            for (unsigned offset = 0; offset < length; offset++){
                // Current producer doesn't know length until the header is emitted.
                unsigned known_length = offset < (length == 1 ? 1u : 3u) ? 0u : length;
                sdp_attribute_byte(types[t], 1, 0x100, known_length, offset, value[offset]);
            }
            sdp_complete(ERROR_CODE_SUCCESS);
            if (length <= 1000){
                assert(socket_packets == 2 && socket_attribute_size == 7u + length);
                assert(socket_attribute[0] == SDP_EVENT_QUERY_ATTRIBUTE_VALUE);
                assert(little_endian_read_16(socket_attribute, 1) == 1);
                assert(little_endian_read_16(socket_attribute, 3) == 0x100);
                assert(little_endian_read_16(socket_attribute, 5) == length);
                assert(memcmp(socket_attribute + 7, value, length) == 0);
                assert(socket_packet[2] == ERROR_CODE_SUCCESS);
            } else {
                assert(socket_packets == 1 && socket_attribute_size == 0);
                assert(socket_packet[2] == SDP_QUERY_INCOMPLETE);
            }
            assert(sdp_client_query_connection == NULL);
        }
    }
    const uint16_t bad_lengths[] = {1001, UINT16_MAX, 3, 3};
    const uint16_t bad_offsets[] = {0, UINT16_MAX, 1, 3};
    for (unsigned i = 0; i < sizeof(bad_lengths) / sizeof(bad_lengths[0]); i++){
        reset_sdp(); sdp_client_query_connection = CLIENT;
        sdp_attribute_byte(SDP_EVENT_QUERY_ATTRIBUTE_BYTE, 1, 0x100, bad_lengths[i], bad_offsets[i], 9);
        sdp_complete(ERROR_CODE_SUCCESS);
        assert(socket_packets == 1 && socket_packet[2] == SDP_QUERY_INCOMPLETE);
    }
    for (unsigned i = 0; i < 4; i++){
        reset_sdp(); sdp_client_query_connection = CLIENT;
        sdp_attribute_byte(SDP_EVENT_QUERY_ATTRIBUTE_BYTE, 1, 0x100, 3, 0, 9);
        sdp_attribute_byte(SDP_EVENT_QUERY_ATTRIBUTE_BYTE, i == 0 ? 2 : 1, i == 1 ? 0x101 : 0x100,
                           i == 2 ? 4 : 3, i == 3 ? 0 : 1, 0);
        sdp_complete(ERROR_CODE_SUCCESS);
        assert(socket_packets == 1 && socket_packet[2] == SDP_QUERY_INCOMPLETE);
    }
    reset_sdp(); sdp_client_query_connection = CLIENT;
    for (unsigned i = 0; i < 5; i++){
        sdp_attribute_byte(SDP_EVENT_QUERY_ATTRIBUTE_BYTE, 1, 0x100, 0, i, i == 0 ? 0x27 : 0xff);
    }
    sdp_complete(ERROR_CODE_SUCCESS);
    assert(socket_packets == 1 && socket_packet[2] == SDP_QUERY_INCOMPLETE);

    for (unsigned size = 0; size < 11; size++){
        uint8_t packet[11] = {SDP_EVENT_QUERY_ATTRIBUTE_BYTE, 9};
        reset_sdp(); sdp_client_query_connection = CLIENT;
        handle_sdp_client_query_result(HCI_EVENT_PACKET, 0, packet, size);
        sdp_complete(ERROR_CODE_SUCCESS);
        assert(socket_packets == 1 && socket_packet[2] == SDP_QUERY_INCOMPLETE);
    }
    reset_sdp(); sdp_client_query_connection = CLIENT;
    sdp_attribute_byte(SDP_EVENT_QUERY_ATTRIBUTE_BYTE, 1, 0x100, 3, 0, 9);
    sdp_complete(ERROR_CODE_SUCCESS);
    assert(socket_packets == 1 && socket_packet[2] == SDP_QUERY_INCOMPLETE);
    sdp_complete(ERROR_CODE_SUCCESS); // late completion is ignored
    assert(socket_packets == 1);

    reset_sdp(); sdp_client_query_connection = CLIENT;
    uint8_t truncated_completion[] = {SDP_EVENT_QUERY_COMPLETE, 255};
    handle_sdp_client_query_result(HCI_EVENT_PACKET, 0, truncated_completion, sizeof(truncated_completion));
    assert(sdp_client_query_connection == CLIENT && socket_packets == 0);
    sdp_complete(ERROR_CODE_SUCCESS);
    assert(socket_packets == 1 && socket_size == 3 && socket_packet[2] == SDP_QUERY_INCOMPLETE);
    reset_sdp(); sdp_client_query_connection = CLIENT;
    sdp_complete(SDP_SERVICE_NOT_FOUND);
    assert(socket_packet[2] == SDP_SERVICE_NOT_FOUND);
}

void sdp_parser_init(btstack_packet_handler_t callback);
bool sdp_parser_handle_chunk(uint8_t * data, uint16_t size);
void sdp_unregister_service(uint32_t handle){ UNUSED(handle); assert(false); }

static void test_real_sdp_parser(void){
    const uint16_t lengths[] = {1, 999, 1000, 1001};
    for (unsigned n = 0; n < sizeof(lengths) / sizeof(lengths[0]); n++){
        unsigned length = lengths[n];
        uint8_t * packet = calloc(1, 9u + length);
        assert(packet != NULL);
        sequence(packet, DE_SIZE_VAR_16, 6u + length);
        sequence(packet + 3, DE_SIZE_VAR_16, 3u + length);
        packet[6] = 9; packet[7] = 1; packet[8] = 0; // attribute 0x0100
        if (length > 1){
            packet[9] = (DE_STRING << 3) | DE_SIZE_VAR_16;
            big_endian_store_16(packet, 10, length - 3u);
            memset(packet + 12, 0x5a, length - 3u);
        }
        reset_sdp(); sdp_client_query_connection = CLIENT;
        sdp_parser_init(handle_sdp_client_query_result);
        for (unsigned offset = 0; offset < 9u + length; offset++){
            assert(sdp_parser_handle_chunk(&packet[offset], 1));
        }
        sdp_complete(ERROR_CODE_SUCCESS);
        assert(socket_packets == (length <= 1000 ? 2u : 1u));
        assert(socket_packet[2] == (length <= 1000 ? ERROR_CODE_SUCCESS : SDP_QUERY_INCOMPLETE));
        if (length <= 1000){
            assert(socket_attribute_size == 7u + length);
            assert(memcmp(socket_attribute + 7, packet + 9, length) == 0);
        }
        free(packet);
    }
    reset_sdp(); sdp_client_query_connection = CLIENT;
    client_state_t client = {0};
    client.connection = CLIENT;
    daemon_sdp_close_connection(&client);
    sdp_attribute_byte(SDP_EVENT_QUERY_ATTRIBUTE_VALUE, 1, 0x100, 1, 0, 0);
    sdp_complete(ERROR_CODE_SUCCESS);
    assert(socket_packets == 0 && sdp_client_query_connection == NULL);

    reset_sdp(); sdp_client_query_connection = CLIENT;
    uint8_t complete[] = {SDP_EVENT_QUERY_COMPLETE, 1, ERROR_CODE_SUCCESS};
    handle_sdp_rfcomm_service_result(HCI_EVENT_PACKET, 0, complete, sizeof(complete));
    assert(socket_packets == 1 && sdp_client_query_connection == NULL);
    handle_sdp_rfcomm_service_result(HCI_EVENT_PACKET, 0, complete, sizeof(complete));
    assert(socket_packets == 1);
}

int main(void){
    test_sdp_query_bounds();
    test_gatt_write_bounds();
    test_gatt_long_value_bounds();
    test_sdp_attribute_bounds();
    test_real_sdp_parser();
    return 0;
}
