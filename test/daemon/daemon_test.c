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

int main(void){
    test_sdp_query_bounds();
    return 0;
}
