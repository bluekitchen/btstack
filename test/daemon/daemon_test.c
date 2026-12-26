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
    query_ready = true;
    query_status = ERROR_CODE_SUCCESS;
    outgoing_mtu = 1024;
    queries = socket_packets = 0;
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

int main(void){
    test_sdp_query_bounds();
    test_gatt_write_bounds();
    return 0;
}
